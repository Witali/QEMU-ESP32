/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TEST_UART2_HCI_H
#define TEST_UART2_HCI_H
#include "esp_err.h"
#include "esp_bluedroid_hci.h"

/* Diagnostic guest only. Never selected by a physical firmware build. */
esp_err_t test_uart2_start(void);
esp_err_t test_uart2_stop(void);
const esp_bluedroid_hci_driver_operations_t *test_uart2_driver(void);
void test_uart2_counts(unsigned *sent, unsigned *received, unsigned *errors);
#endif
