/* SPDX-License-Identifier: BSD-3-Clause */
#include "storage.h"

#include "nvs.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static const char namespace[] = "openblink";
static const char program_key[] = "slot2";

static const char *slot_key(uint32_t id) {
  return id == STORAGE_SLOT2 ? program_key : NULL;
}

static enum openblink_status status(esp_err_t err) {
  switch (err) {
    case ESP_OK: return OPENBLINK_OK;
    case ESP_ERR_NVS_NOT_FOUND: return OPENBLINK_NOT_FOUND;
    case ESP_ERR_NVS_INVALID_LENGTH: return OPENBLINK_SIZE_ERROR;
    default: return OPENBLINK_IO_ERROR;
  }
}

static enum openblink_status read_blob(uint32_t id, uint8_t *data, size_t *size) {
  const char *key = slot_key(id);
  if (!key) {
    return id == STORAGE_SLOT1 ? OPENBLINK_NOT_FOUND : OPENBLINK_INVALID_ARGUMENT;
  }
  nvs_handle_t handle;
  esp_err_t err = nvs_open(namespace, NVS_READONLY, &handle);
  if (err != ESP_OK) {
    return status(err);
  }
  err = nvs_get_blob(handle, key, data, size);
  nvs_close(handle);
  return status(err);
}

enum openblink_status storage_read(void *user, uint32_t id, uint8_t *data,
                                  size_t capacity, size_t *read) {
  const enum openblink_status result = read_blob(id, data, &capacity);
  if (result == OPENBLINK_OK) {
    *read = capacity;
  }
  return result;
}

enum openblink_status storage_length(void *user, uint32_t id, size_t *length) {
  return read_blob(id, NULL, length);
}

static bool stored_program_is_rite0300(nvs_handle_t handle, const char *key) {
  size_t size;
  if (nvs_get_blob(handle, key, NULL, &size) != ESP_OK || size < 8) {
    return false;
  }
  uint8_t *data = malloc(size);
  if (!data) {
    return false;
  }
  const bool legacy = nvs_get_blob(handle, key, data, &size) == ESP_OK &&
                      size >= 8 && memcmp(data, "RITE0300", 8) == 0;
  free(data);
  return legacy;
}

enum openblink_status storage_write(void *user, uint32_t id, const uint8_t *data,
                                   size_t length, size_t *written) {
  const char *key = slot_key(id);
  if (!key) {
    return OPENBLINK_READ_ONLY;
  }
  nvs_handle_t handle;
  esp_err_t err = nvs_open(namespace, NVS_READWRITE, &handle);
  if (err != ESP_OK) {
    return status(err);
  }
  err = nvs_set_blob(handle, key, data, length);
  // NVS allocates the replacement before releasing the old blob.
  if (err == ESP_ERR_NVS_NOT_ENOUGH_SPACE && stored_program_is_rite0300(handle, key)) {
    err = nvs_erase_key(handle, key);
    if (err == ESP_OK) {
      err = nvs_set_blob(handle, key, data, length);
    }
  }
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }
  nvs_close(handle);
  if (err == ESP_OK) {
    *written = length;
  }
  return status(err);
}

static esp_err_t erase_slot(nvs_handle_t handle, uint32_t id) {
  const esp_err_t err = nvs_erase_key(handle, slot_key(id));
  return err == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : err;
}

enum openblink_status storage_delete(void *user, uint32_t id) {
  if (!slot_key(id)) {
    return OPENBLINK_READ_ONLY;
  }
  nvs_handle_t handle;
  esp_err_t err = nvs_open(namespace, NVS_READWRITE, &handle);
  if (err != ESP_OK) {
    return status(err);
  }
  err = erase_slot(handle, id);
  if (err == ESP_OK) {
    err = nvs_commit(handle);
  }
  nvs_close(handle);
  return status(err);
}

enum openblink_status storage_factory_reset(void) {
  return storage_delete(NULL, STORAGE_SLOT2);
}
