/* SPDX-License-Identifier: BSD-3-Clause */
#include "storage.h"

#include "nvs.h"

static const char namespace[] = "openblink";
static const char legacy_slot2[] = "slot2";
static const char reset_key[] = "reset_v4";

static const char *slot_key(uint32_t id) {
  switch (id) {
    case STORAGE_SLOT1: return "slot1_v4";
    case STORAGE_SLOT2: return "slot2_v4";
    default: return NULL;
  }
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
    return OPENBLINK_INVALID_ARGUMENT;
  }
  nvs_handle_t handle;
  esp_err_t err = nvs_open(namespace, NVS_READONLY, &handle);
  if (err != ESP_OK) {
    return status(err);
  }
  err = nvs_get_blob(handle, key, data, size);
  if (err == ESP_ERR_NVS_NOT_FOUND && id == STORAGE_SLOT2) {
    uint8_t reset;
    err = nvs_get_u8(handle, reset_key, &reset);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
      err = nvs_get_blob(handle, legacy_slot2, data, size);
    } else if (err == ESP_OK) {
      err = ESP_ERR_NVS_NOT_FOUND;
    }
  }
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
  nvs_handle_t handle;
  esp_err_t err = nvs_open(namespace, NVS_READWRITE, &handle);
  if (err != ESP_OK) {
    return status(err);
  }
  err = nvs_set_u8(handle, reset_key, 1);
  if (err == ESP_OK) {
    const esp_err_t slot1 = erase_slot(handle, STORAGE_SLOT1);
    const esp_err_t slot2 = erase_slot(handle, STORAGE_SLOT2);
    err = nvs_commit(handle);
    if (err == ESP_OK) {
      err = slot1 == ESP_OK ? slot2 : slot1;
    }
  }
  nvs_close(handle);
  return status(err);
}
