/**
 * @file ble.h
 * @brief Bluetooth Low Energy (BLE) driver interface
 *
 * Provides functions and variables for initializing and managing
 * BLE communication on the M5Stack hardware.
 */
#ifndef DRV_BLE_H
#define DRV_BLE_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Initializes the BLE subsystem
 *
 * Sets up the NimBLE stack, configures services, and starts advertising.
 */
void ble_init(void);

int ble_get_state(void);

#endif
