#ifndef _APP_BLE_H
#define _APP_BLE_H

#include <stdint.h>

#include "gap_api.h"

void app_ble_init(void);

void app_ble_adv_start(void);
void app_ble_adv_stop(void);

void app_ble_scan_start(void);
void app_ble_scan_stop(void);

void app_ble_connect_start(uint8_t addr_type, uint8_t *addr);
void app_ble_connect_stop(void);
void app_ble_disconnect(void);

void app_ble_l2cap_coc_connect(uint8_t nb_ch, uint8_t spsm, uint16_t mtu);
void app_ble_l2cap_coc_disconnect(uint8_t channel_lid);
void app_ble_l2cap_coc_send_data(uint8_t channel_lid, uint16_t length, uint8_t *data);

#endif  // _APP_BLE_H
