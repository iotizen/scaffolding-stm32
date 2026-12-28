#ifndef STM32_DRIVERS_MODBUS_RTU_H
#define STM32_DRIVERS_MODBUS_RTU_H

#include <stdint.h>

#define MODBUS_MAX_FRAME 256U

/* Callback akses holding register. Return 1 bila alamat/count valid,
 * 0 bila tidak valid (dibalas exception 0x02 Illegal Data Address). */
typedef int (*modbus_read_regs_cb)(uint16_t start, uint16_t qty, uint16_t *out);
typedef int (*modbus_write_regs_cb)(uint16_t start, uint16_t qty, const uint16_t *in);

/* Inisialisasi slave Modbus RTU di atas USART3 (PB10/PB11) + RS485.
 * Pemanggil harus sudah memanggil usart3_init() dan rs485_init().
 * Fungsi ini mengaktifkan USART3 RX IRQ dan TIM2 untuk deteksi idle
 * 3,5 karakter sesuai spesifikasi Modbus RTU. */
void modbus_rtu_init(uint8_t address, uint32_t baudrate,
                     modbus_read_regs_cb read_cb,
                     modbus_write_regs_cb write_cb);

/* Callback dipanggil dari ISR TIM2 saat frame lengkap siap diproses
 * (pengganti polling di loop utama). Di dalam callback cukup posting event;
 * pemrosesan frame tetap lewat modbus_rtu_poll() di konteks main loop. */
typedef void (*modbus_frame_ready_cb)(void);

void modbus_rtu_set_frame_callback(modbus_frame_ready_cb cb);

/* Proses frame yang sudah diterima lengkap; panggil di loop utama. */
void modbus_rtu_poll(void);

void modbus_rtu_set_address(uint8_t address);
uint8_t modbus_rtu_get_address(void);

/* CRC-16 Modbus (polinom 0xA001, init 0xFFFF), dikirim low byte dulu. */
uint16_t modbus_crc16(const uint8_t *data, uint32_t len);

#endif /* STM32_DRIVERS_MODBUS_RTU_H */
