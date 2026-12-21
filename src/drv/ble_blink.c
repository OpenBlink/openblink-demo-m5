/*
 * SPDX-License-Identifier: BSD-3-Clause
 * SPDX-FileCopyrightText: Copyright (c) 2025 ViXion Inc. All Rights Reserved.
 */
#include "ble_blink.h"

#include "../app/core.h"
#include "console_chunk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include <stdatomic.h>
#include <string.h>

enum { ATT_OVERHEAD = 3, CONSOLE_CHUNK = 128 };

struct console_chunk {
  unsigned subscription;
  size_t length;
  uint8_t data[CONSOLE_CHUNK];
};

static QueueHandle_t console_queue;
static struct ble_npl_event console_event;
static atomic_uint console_subscription;
static uint16_t link_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t program_handle;
static uint16_t console_handle;
static bool program_subscribed;

static int blink_write_program(uint16_t conn, uint16_t attr,
                               struct ble_gatt_access_ctxt *ctxt, void *arg) {
  uint8_t frame[BLE_ATT_MTU_MAX - ATT_OVERHEAD];
  uint16_t length;
  if (OS_MBUF_PKTLEN(ctxt->om) > sizeof(frame) ||
      ble_hs_mbuf_to_flat(ctxt->om, frame, sizeof(frame), &length) != 0) {
    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  }
  return app_receive(frame, length) == OPENBLINK_OK ? 0 : BLE_ATT_ERR_UNLIKELY;
}

static int blink_read_mtu(uint16_t conn, uint16_t attr,
                          struct ble_gatt_access_ctxt *ctxt, void *arg) {
  const uint16_t mtu = ble_att_mtu(conn);
  const uint8_t bytes[] = {mtu & 0xff, mtu >> 8};
  return os_mbuf_append(ctxt->om, bytes, sizeof(bytes)) == 0 ? 0
                                                           : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = BLE_UUID128_DECLARE(0xbe, 0x7f, 0xbb, 0x56, 0x22, 0xba, 0xfb, 0xbe,
                                0x2b, 0x41, 0x3a, 0xe1, 0x2c, 0xa5, 0x7d, 0x22),
     .characteristics = (struct ble_gatt_chr_def[]){
         {.uuid = BLE_UUID128_DECLARE(0xe7, 0x85, 0x43, 0x24, 0x5a, 0xce, 0x3c, 0x92,
                                     0x84, 0x4a, 0x35, 0x11, 0x56, 0xdd, 0x9f, 0xad),
          .access_cb = blink_write_program,
          .val_handle = &program_handle,
          .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_NOTIFY},
         {.uuid = BLE_UUID128_DECLARE(0x48, 0xe1, 0x8c, 0xd3, 0x87, 0x7a, 0x04, 0xaa,
                                     0x52, 0x42, 0x5a, 0x18, 0xde, 0xb3, 0x15, 0xa0),
          .access_cb = blink_read_mtu,
          .val_handle = &console_handle,
          .flags = BLE_GATT_CHR_F_NOTIFY},
         {.uuid = BLE_UUID128_DECLARE(0xff, 0x53, 0xd2, 0x03, 0x62, 0x6a, 0x1a, 0xb2,
                                     0x8b, 0x44, 0x13, 0x31, 0x51, 0x11, 0x14, 0xca),
          .access_cb = blink_read_mtu,
          .flags = BLE_GATT_CHR_F_READ},
         {0},
     }},
    {0},
};

static int notify(uint16_t attr, const void *data, size_t length) {
  struct os_mbuf *om = ble_hs_mbuf_from_flat(data, length);
  return om ? ble_gatts_notify_custom(link_handle, attr, om) : BLE_HS_ENOMEM;
}

static void flush_console(struct ble_npl_event *event) {
  struct console_chunk chunk;
  while (xQueueReceive(console_queue, &chunk, 0) == pdPASS) {
    if (chunk.subscription != atomic_load(&console_subscription)) {
      continue;
    }
    const uint16_t mtu = ble_att_mtu(link_handle);
    if (mtu <= ATT_OVERHEAD) {
      continue;
    }
    for (size_t offset = 0; offset < chunk.length;) {
      const size_t count = console_chunk_size(chunk.data + offset,
                                              chunk.length - offset, mtu - ATT_OVERHEAD);
      if (notify(console_handle, chunk.data + offset, count) != 0) {
        break;
      }
      offset += count;
    }
  }
}

int ble_blink_init(void) {
  console_queue = xQueueCreate(16, sizeof(struct console_chunk));
  if (!console_queue) {
    return BLE_HS_ENOMEM;
  }
  ble_npl_event_init(&console_event, flush_console, NULL);
  ble_svc_gap_init();
  ble_svc_gatt_init();
  const int rc = ble_gatts_count_cfg(gatt_svcs);
  return rc != 0 ? rc : ble_gatts_add_svcs(gatt_svcs);
}

static void set_console_subscription(bool enabled) {
  const unsigned generation = (atomic_load(&console_subscription) & ~1u) + 2u;
  atomic_store(&console_subscription, generation | enabled);
}

void ble_blink_link(uint16_t conn) {
  set_console_subscription(false);
  program_subscribed = false;
  link_handle = conn;
}

void ble_blink_subscribe(uint16_t conn, uint16_t attr, bool enabled) {
  if (conn != link_handle) {
    return;
  }
  if (attr == console_handle) {
    set_console_subscription(enabled);
  } else if (attr == program_handle) {
    program_subscribed = enabled;
  }
}

void ble_program_notify(const char *text, size_t length) {
  const uint16_t mtu = ble_att_mtu(link_handle);
  if (program_subscribed && mtu > ATT_OVERHEAD && length <= mtu - ATT_OVERHEAD) {
    notify(program_handle, text, length);
  }
}

void ble_console_notify(const void *data, size_t length) {
  const unsigned subscription = atomic_load(&console_subscription);
  if (!(subscription & 1u)) {
    return;
  }
  const uint8_t *bytes = data;
  while (length != 0) {
    struct console_chunk chunk = {
        .subscription = subscription,
        .length = console_chunk_size(bytes, length, CONSOLE_CHUNK),
    };
    memcpy(chunk.data, bytes, chunk.length);
    if (xQueueSend(console_queue, &chunk, 0) != pdPASS) {
      break;
    }
    ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &console_event);
    bytes += chunk.length;
    length -= chunk.length;
  }
}
