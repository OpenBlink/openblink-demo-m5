/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef DRV_BLE_BLINK_H
#define DRV_BLE_BLINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

int ble_blink_init(void);
void ble_blink_link(uint16_t conn);
void ble_blink_subscribe(uint16_t conn, uint16_t attr, bool enabled);
void ble_program_notify(const char *text, size_t length);
void ble_console_notify(const void *data, size_t length);

#endif
