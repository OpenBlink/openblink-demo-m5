/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef APP_CORE_H
#define APP_CORE_H

#include <openblink/port.h>

enum { BLINK_BYTECODE_CAPACITY = 15 * 1024 };

enum openblink_status app_receive(const void *data, size_t length);
void app_disconnect(void);

#endif
