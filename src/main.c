/*
 * SPDX-License-Identifier: BSD-3-Clause
 * SPDX-FileCopyrightText: Copyright (c) 2025 ViXion Inc. All Rights Reserved.
 */
#include "app/core.h"
#include "app/init.h"
#include "app/storage.h"
#include "api/input.h"
#include "api/led.h"
#include "drv/ble.h"
#include "drv/ble_blink.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <mrubyc.h>
#include <openblink/openblink.h>
#include <openblink/vm.h>
#include <unistd.h>

#include "slot1.h"
#include "slot2.h"
#include "slot_err.h"

extern void init_c_m5u(void);

static const char *const TAG = "openblink";
static uint8_t staging[BLINK_BYTECODE_CAPACITY];
static uint8_t images[2][BLINK_BYTECODE_CAPACITY];
static uint8_t heap[15 * 1024] __attribute__((aligned(8)));
static SemaphoreHandle_t storage_mutex;
static SemaphoreHandle_t mailbox_mutex;
static TaskHandle_t owner;
static bool rescue;

static void storage_enter(void *user) {
  xSemaphoreTake(storage_mutex, portMAX_DELAY);
}

static void storage_leave(void *user) {
  xSemaphoreGive(storage_mutex);
}

static void mailbox_enter(void *user) {
  xSemaphoreTake(mailbox_mutex, portMAX_DELAY);
}

static void mailbox_leave(void *user) {
  xSemaphoreGive(mailbox_mutex);
}

static uint32_t now_ms(void *user) {
  return (uint32_t)(esp_timer_get_time() / 1000);
}

static void reboot(void *user) {
  esp_restart();
}

static enum openblink_status lookup_length(void *user, uint32_t id, size_t *length) {
  if (rescue && id == STORAGE_SLOT2) {
    return OPENBLINK_NOT_FOUND;
  }
  return storage_length(user, id, length);
}

static enum openblink_status default_bytecode(void *user, uint8_t slot,
                                             const uint8_t **data, size_t *length) {
  switch (slot) {
    case 1:
      *data = slot1;
      *length = sizeof(slot1);
      return OPENBLINK_OK;
    case 2:
      *data = rescue ? slot_err : slot2;
      *length = rescue ? sizeof(slot_err) : sizeof(slot2);
      return OPENBLINK_OK;
    default:
      return OPENBLINK_NOT_FOUND;
  }
}

static void factory_reset(mrbc_vm *vm, mrbc_value v[], int argc) {
  storage_enter(NULL);
  const enum openblink_status result = storage_factory_reset();
  storage_leave(NULL);
  if (result == OPENBLINK_OK) {
    esp_restart();
  }
  SET_FALSE_RETURN();
}

static void ble_state(mrbc_vm *vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(ble_get_state());
}

static enum openblink_status register_api(void *user) {
  if (api_led_define() != kSuccess || api_input_define() != kSuccess) {
    return OPENBLINK_IO_ERROR;
  }
  init_c_m5u();
  mrbc_class *blink = mrbc_get_class_by_name("Blink");
  mrbc_class *ble = mrbc_define_class(NULL, "BLE", mrbc_class_object);
  if (!blink || !ble) {
    return OPENBLINK_IO_ERROR;
  }
  mrbc_define_method(NULL, blink, "factory_reset!", factory_reset);
  mrbc_define_method(NULL, ble, "state", ble_state);
  return OPENBLINK_OK;
}

static void console_sink(void *user, int fd, const void *bytes, size_t length) {
  (void)write(fd, bytes, length);
  ble_console_notify(bytes, length);
}

static void send_response(void *user, const char *text, size_t length) {
  ble_program_notify(text, length);
}

static const struct openblink_port_ops ops = {
    .storage_read = storage_read,
    .storage_write = storage_write,
    .storage_length = lookup_length,
    .storage_delete = storage_delete,
    .default_bytecode = default_bytecode,
    .send_response = send_response,
    .reboot = reboot,
    .console_sink = console_sink,
    .register_api = register_api,
};

enum openblink_status app_receive(const void *data, size_t length) {
  enum openblink_frame_status frame;
  const uint64_t generation = openblink_vm_generation();
  storage_enter(NULL);
  const enum openblink_status status = openblink_receive(openblink_generation(), data, length,
                                                         &frame);
  storage_leave(NULL);
  if (status == OPENBLINK_OK) {
    if (frame == OPENBLINK_FRAME_RELOAD && openblink_vm_request_reload(generation)) {
      xTaskNotifyGive(owner);
    } else if (frame == OPENBLINK_FRAME_RESET) {
      esp_restart();
    }
  }
  return status;
}

void app_disconnect(void) {
  storage_enter(NULL);
  openblink_abort(openblink_generation());
  storage_leave(NULL);
}

static void supervise(void *user) {
  for (;;) {
    openblink_vm_supervise();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void app_main(void) {
  const esp_err_t nvs_result = nvs_flash_init();
  if (nvs_result != ESP_OK) {
    ESP_LOGE(TAG, "NVS unavailable (left intact): %s", esp_err_to_name(nvs_result));
  }
  app_init();
  storage_mutex = xSemaphoreCreateMutex();
  mailbox_mutex = xSemaphoreCreateMutex();
  owner = xTaskGetCurrentTaskHandle();
  rescue = esp_reset_reason() == ESP_RST_PANIC;
  const struct openblink_config cfg = {
      .ops = &ops,
      .staging = staging,
      .staging_capacity = sizeof(staging),
      .storage_ids = {STORAGE_SLOT1, STORAGE_SLOT2},
  };
  const struct openblink_vm_config vm = {
      .heap = heap,
      .heap_size = sizeof(heap),
      .images = {images[0], images[1]},
      .image_capacity = sizeof(images[0]),
      .enter = mailbox_enter,
      .leave = mailbox_leave,
      .storage_enter = storage_enter,
      .storage_leave = storage_leave,
      .now_ms = now_ms,
      .stop_timeout_ms = 2000,
      .report_pending_reload = true,
  };
  if (!storage_mutex || !mailbox_mutex || openblink_init(&cfg) != OPENBLINK_OK ||
      openblink_vm_init(&vm) != OPENBLINK_OK ||
      xTaskCreate(supervise, "blink_supervisor", 3072, NULL, 3, NULL) != pdPASS) {
    ESP_LOGE(TAG, "OpenBlink initialization failed");
    return;
  }
  ble_init();
  for (;;) {
    const enum openblink_vm_result result = openblink_vm_run();
    const bool was_rescue = rescue;
    rescue = false;
    switch (result) {
      case OPENBLINK_VM_ERROR:
        ESP_LOGE(TAG, "VM generation failed");
        if (!was_rescue && !openblink_vm_reload_pending()) {
          rescue = true;
          break;
        }
        /* fall through */
      case OPENBLINK_VM_IDLE:
        if (result == OPENBLINK_VM_IDLE && was_rescue) {
          break;
        }
        while (!openblink_vm_reload_pending()) {
          ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        }
        break;
      case OPENBLINK_VM_RELOAD:
        break;
      case OPENBLINK_VM_REBOOTING:
        return;
    }
  }
}
