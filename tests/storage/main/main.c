/* SPDX-License-Identifier: BSD-3-Clause */
#include "console_chunk.h"
#include "storage.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <openblink/openblink.h>
#include "esp_err.h"
#include "nvs_flash.h"

static const uint8_t legacy[] = "RITE0300\0\0\0\x14" "legacy!!";
static const uint8_t previous[] = "RITE0400\0\0\0\x14" "previous";
static const uint8_t factory[] = "RITE0400\0\0\0\x14" "factory!";
static const uint8_t program[] = "RITE0400\0\0\0\x14" "download";
static uint8_t staging[15 * 1024];
static const uint8_t large_legacy[15 * 1024] = "RITE0300\0\0\x3c\0";
static const uint8_t large_program[6 * 1024] = "RITE0400\0\0\x18\0";

static char response[40];

static enum openblink_status factory_image(void *user, uint8_t slot,
                                           const uint8_t **data, size_t *length) {
  *data = factory;
  *length = sizeof(factory) - 1;
  return OPENBLINK_OK;
}

static void program_response(void *user, const char *text, size_t length) {
  assert(length < sizeof(response));
  memcpy(response, text, length);
  response[length] = '\0';
}

static void put_legacy(const uint8_t *data, size_t length) {
  nvs_handle_t handle;
  ESP_ERROR_CHECK(nvs_open("openblink", NVS_READWRITE, &handle));
  ESP_ERROR_CHECK(nvs_set_blob(handle, "slot2", data, length));
  ESP_ERROR_CHECK(nvs_commit(handle));
  nvs_close(handle);
}

static void check_load(uint8_t slot, enum openblink_status expected,
                       enum openblink_status stored, const uint8_t *bytes) {
  uint8_t actual[64];
  size_t length;
  enum openblink_status status;
  assert(openblink_slot_load(slot, actual, sizeof(actual), &length, &status) == expected);
  assert(status == stored);
  assert(length == sizeof(factory) - 1);
  assert(memcmp(actual, bytes, length) == 0);
}

void app_main(void) {
  ESP_ERROR_CHECK(nvs_flash_init());
  put_legacy(legacy, sizeof(legacy) - 1);
  const struct openblink_port_ops ops = {
      .storage_read = storage_read, .storage_write = storage_write,
      .storage_length = storage_length, .storage_delete = storage_delete,
      .default_bytecode = factory_image, .send_response = program_response,
  };
  const struct openblink_config config = {
      .ops = &ops, .staging = staging, .staging_capacity = sizeof(staging),
      .storage_ids = {STORAGE_SLOT1, STORAGE_SLOT2},
  };
  assert(openblink_init(&config) == OPENBLINK_OK);
  check_load(1, OPENBLINK_FACTORY_DEFAULT, OPENBLINK_NOT_FOUND, factory);
  check_load(2, OPENBLINK_FACTORY_DEFAULT, OPENBLINK_LEGACY_BYTECODE, factory);
  uint8_t retained[sizeof(legacy)];
  size_t length = sizeof(retained);
  nvs_handle_t handle;
  ESP_ERROR_CHECK(nvs_open("openblink", NVS_READONLY, &handle));
  ESP_ERROR_CHECK(nvs_get_blob(handle, "slot2", retained, &length));
  assert(length == sizeof(legacy) - 1 && memcmp(retained, legacy, length) == 0);
  nvs_close(handle);

  put_legacy(previous, sizeof(previous) - 1);
  check_load(2, OPENBLINK_OK, OPENBLINK_OK, previous);

  /* Captured from openblink-cli 248e090661b0872a99f1419e8bc1d1a09aa8adb3.
     This checksum test vector is not executable bytecode. */
  static const uint8_t cli_d[] = "\x01\x44\x00\x00\x09\x00" "123456789";
  static const uint8_t cli_p[] = "\x01\x50\x09\x00\xde\x97\x01\x00";
  static const uint8_t cli_l[] = {1, 'L'};
  static const uint8_t cli_r[] = {1, 'R'};
  enum openblink_frame_status frame;
  uint64_t gen = openblink_generation();
  assert(openblink_receive(gen, cli_d, sizeof(cli_d) - 1, &frame) == OPENBLINK_OK);
  assert(openblink_receive(gen, cli_p, sizeof(cli_p) - 1, &frame) == OPENBLINK_SIZE_ERROR);
  assert(strcmp(response, "ERROR: Blink program error") == 0);
  assert(openblink_receive(gen, cli_l, sizeof(cli_l), &frame) == OPENBLINK_OK);
  assert(frame == OPENBLINK_FRAME_RELOAD);
  assert(openblink_receive(gen, cli_r, sizeof(cli_r), &frame) == OPENBLINK_OK);
  assert(frame == OPENBLINK_FRAME_RESET);
  assert(openblink_receive(gen, cli_d, sizeof(cli_d) - 1, &frame) == OPENBLINK_OK);
  openblink_abort(gen);
  assert(openblink_receive(gen, cli_p, sizeof(cli_p) - 1, &frame) == OPENBLINK_INVALID_FRAME);
  assert(frame == OPENBLINK_FRAME_ERR_STALE);

  gen = openblink_generation();
  uint8_t d[6 + sizeof(program) - 1] = {1, 'D', 0, 0, sizeof(program) - 1, 0};
  memcpy(d + 6, program, sizeof(program) - 1);
  const uint16_t crc = openblink_crc16(program, sizeof(program) - 1);
  uint8_t p[] = {1, 'P', sizeof(program) - 1, 0, crc & 0xff, crc >> 8, 1, 0};
  assert(openblink_receive(gen, d, sizeof(d), &frame) == OPENBLINK_OK);
  assert(openblink_receive(gen, p, sizeof(p), &frame) == OPENBLINK_READ_ONLY);
  assert(strcmp(response, "ERROR: Blink program error") == 0);
  check_load(1, OPENBLINK_FACTORY_DEFAULT, OPENBLINK_NOT_FOUND, factory);
  assert(storage_delete(NULL, STORAGE_SLOT1) == OPENBLINK_READ_ONLY);
  check_load(2, OPENBLINK_OK, OPENBLINK_OK, previous);

  p[6] = 2;
  assert(openblink_receive(gen, d, sizeof(d), &frame) == OPENBLINK_OK);
  assert(openblink_receive(gen, p, sizeof(p), &frame) == OPENBLINK_OK);
  assert(strcmp(response, "OK slot:2") == 0);
  check_load(2, OPENBLINK_OK, OPENBLINK_OK, program);

  put_legacy(large_legacy, sizeof(large_legacy));
  assert(openblink_slot_load(2, staging, sizeof(staging), &length, NULL) ==
         OPENBLINK_FACTORY_DEFAULT);
  uint8_t chunk[6 + 128] = {1, 'D'};
  for (size_t offset = 0; offset < sizeof(large_program); offset += sizeof(chunk) - 6) {
    chunk[2] = offset & 0xff;
    chunk[3] = offset >> 8;
    chunk[4] = sizeof(chunk) - 6;
    memcpy(chunk + 6, large_program + offset, sizeof(chunk) - 6);
    assert(openblink_receive(gen, chunk, sizeof(chunk), &frame) == OPENBLINK_OK);
  }
  const uint16_t large_crc = openblink_crc16(large_program, sizeof(large_program));
  const uint8_t large_p[] = {1, 'P', sizeof(large_program) & 0xff,
                            sizeof(large_program) >> 8, large_crc & 0xff, large_crc >> 8, 2, 0};
  assert(openblink_receive(gen, large_p, sizeof(large_p), &frame) == OPENBLINK_OK);
  assert(strcmp(response, "OK slot:2") == 0);
  ESP_ERROR_CHECK(nvs_open("openblink", NVS_READONLY, &handle));
  length = sizeof(staging);
  ESP_ERROR_CHECK(nvs_get_blob(handle, "slot2", staging, &length));
  assert(length == sizeof(large_program) && memcmp(staging, large_program, length) == 0);
  nvs_close(handle);

  assert(storage_factory_reset() == OPENBLINK_OK);
  ESP_ERROR_CHECK(nvs_flash_deinit());
  ESP_ERROR_CHECK(nvs_flash_init());
  check_load(1, OPENBLINK_FACTORY_DEFAULT, OPENBLINK_NOT_FOUND, factory);
  check_load(2, OPENBLINK_FACTORY_DEFAULT, OPENBLINK_NOT_FOUND, factory);
  ESP_ERROR_CHECK(nvs_open("openblink", NVS_READONLY, &handle));
  assert(nvs_get_blob(handle, "slot2", NULL, &length) == ESP_ERR_NVS_NOT_FOUND);
  nvs_close(handle);
  openblink_deinit();

  const uint8_t text[] = "abc\xe3\x81\x82" "def\xf0\x9f\x98\x80";
  assert(console_chunk_size(text, sizeof(text) - 1, 4) == 3);
  assert(console_chunk_size(text, sizeof(text) - 1, 12) == 9);
  assert(console_chunk_size(text, sizeof(text) - 1, sizeof(text) - 1) == sizeof(text) - 1);
  puts("NVS migration, Blink v1 golden frames, and UTF-8 console passed");
}
