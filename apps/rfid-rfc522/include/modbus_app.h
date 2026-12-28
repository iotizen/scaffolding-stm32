#ifndef RFID_RFC522_MODBUS_APP_H
#define RFID_RFC522_MODBUS_APP_H

#include <stdint.h>

#include "rc522.h"

/* Inisialisasi RS485 modul auto-direction (tanpa pin DE), USART3
 * PB10/PB11 @115200, dan stack Modbus RTU slave (address default 1).
 * Debug tetap di USART1 (PA9/PA10). Panggil setelah clock, delay_init(),
 * dan event_init(). */
void modbus_app_init(void);

/* Simpan UID kartu yang baru terbaca ke holding register dan naikkan
 * event counter. Dipanggil handler EV_RC522_CARD di main loop. */
void modbus_app_on_card(const rc522_card_t *card);

/* Perbarui snapshot yang dibaca holding register (tanpa akses SPI):
 * version dari FSM RFID, PPS dari task periodik. */
void modbus_app_set_version(uint8_t version);
void modbus_app_set_pps(uint16_t pps);

/* Proses frame Modbus yang sudah lengkap; dipanggil handler EV_MODBUS_FRAME. */
void modbus_app_poll(void);

/* Peta holding register (0-based, sesuai modbus_rtu):
 *  0      : status (0 = idle, 1 = kartu terbaca)
 *  1..5   : UID (4/7/10 byte, pasangan big-endian per register)
 *  6      : panjang UID (4/7/10)
 *  7      : SAK
 *  8      : event counter (naik tiap kartu baru; tulis 0 untuk clear)
 *  9      : VersionReg MFRC522 (snapshot FSM, bukan SPI langsung)
 *  10     : control (bit0 = minta re-init modul secara async, bit1 = clear UID/status)
 *  11     : slave address (1..247)
 *  12     : pulse per detik / PPS (snapshot task periodik 1 dtk, maks 65535)
 *  13     : PWM duty PB9 dalam persen (0..100, R/W; tulis >100 diabaikan) */
#define MODBUS_APP_REG_COUNT 14U

#endif /* RFID_RFC522_MODBUS_APP_H */
