/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef APP_STORAGE_H
#define APP_STORAGE_H

#include <openblink/port.h>

enum { STORAGE_SLOT1 = 1, STORAGE_SLOT2 = 2 };

enum openblink_status storage_read(void *user, uint32_t id, uint8_t *data,
                                  size_t capacity, size_t *read);
enum openblink_status storage_length(void *user, uint32_t id, size_t *length);
enum openblink_status storage_write(void *user, uint32_t id, const uint8_t *data,
                                   size_t length, size_t *written);
enum openblink_status storage_delete(void *user, uint32_t id);
enum openblink_status storage_factory_reset(void);

#endif
