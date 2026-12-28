#ifndef RFID_RFC522_EVENT_H
#define RFID_RFC522_EVENT_H

#include <stdint.h>

/* Event aplikasi (bitmask 32-bit; bit rendah diproses lebih dulu).
 *
 * Produsen event boleh ISR (mis. TIM2 saat frame Modbus lengkap) atau task
 * periodik; handler selalu dijalankan di konteks main loop lewat
 * event_dispatch(), jadi antar-handler tidak perlu lock. */
typedef enum {
  EV_MODBUS_FRAME = 0,     /* frame Modbus RTU lengkap (diposting ISR TIM2) */
  EV_RC522_REINIT_REQ,     /* permintaan re-init dari HR 10 bit0 */
  EV_RC522_ONLINE,         /* MFRC522 selesai init dan siap polling */
  EV_RC522_OFFLINE,        /* init gagal setelah semua attempt */
  EV_RC522_HEALTH_REINIT,  /* self-heal meminta re-init (VersionReg invalid) */
  EV_RC522_CARD,           /* kartu terbaca; UID di rfid_fsm_get_card() */
  EV_RC522_CARD_FAIL,      /* gagal baca UID setelah retry */
  EV_PULSE_SAMPLE,         /* periodik 1 dtk: hitung PPS PB4 */
  EV_TICK_1S,              /* periodik 1 dtk: log status */
  EV_TICK_HEARTBEAT,       /* periodik 500 ms: kedip LED saat idle */
  EV_COUNT
} event_id_t;

#define EVENT_MAX_HANDLERS 4U

typedef void (*event_handler_t)(event_id_t ev);

/* Reset seluruh slot handler, bit pending, dan tabel timer. */
void event_init(void);

/* Daftarkan handler; maksimal EVENT_MAX_HANDLERS per event (kelebihan diabaikan). */
void event_subscribe(event_id_t ev, event_handler_t handler);

/* Tandai event pending. Aman dipanggil dari ISR (PRIMASK save/restore). */
void event_post(event_id_t ev);

/* Jalankan semua handler untuk event yang pending saat pemanggilan.
 * Event yang diposting selama handler berjalan diproses di pemanggilan
 * berikutnya (tidak reentrant). */
void event_dispatch(void);

/* 1 bila masih ada event pending (untuk memutuskan WFI). */
int event_any_pending(void);

/* Timer periodik sederhana berbasis delay_millis() (SysTick 1 ms).
 * Maksimal EVENT_MAX_TASKS task; periode 0 diperlakukan sebagai 1 ms. */
void event_sched_every(event_id_t ev, uint32_t period_ms);

/* Posting event untuk task periodik yang sudah jatuh tempo. Panggil tiap
 * iterasi main loop sebelum event_dispatch(). */
void event_sched_run(void);

#endif /* RFID_RFC522_EVENT_H */
