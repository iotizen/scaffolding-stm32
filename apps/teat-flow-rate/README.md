# Dokumentasi Firmware `teat-flow-rate`

## Konfigurasi Pinout
- **PB9**: Motor PWM (TIM4_CH4, 20 kHz, aktif-low).
- **PB4**: Flowmeter Pulse Counter (TIM3_CH1 partial remap, internal pull-up, JTAG-disabled).
- **PB13**: Relay (aktif-low: `0` = nyala, `1` = mati).
- **PC13**: LED Onboard (aktif-low, heartbeat).

## Logika Siklus Operasi (20s Nyala, 60s Mati)
- **Fase Nyala (20 detik)**: Motor PWM = 100%, Relay PB13 = 0 (ON).
- **Fase Mati (60 detik)**: Motor PWM = 0%, Relay PB13 = 1 (OFF).
- **Pengukuran Flowrate**: Pembacaan laju pulsa `flow_pps` tetap berjalan setiap 1 detik.

## Log Sampel Pulse (Flow Rate Real-time)
| Sampel ke- | Waktu Siklus | Status Pompa / Relay | Laju Pulsa (`flow_pps`) |
| :--- | :--- | :--- | :--- |
| 1 | Detik ke-1 | Nyala (ON) | 0 Hz |
| 2 | Detik ke-2 | Nyala (ON) | 0 Hz |
| 3 | Detik ke-3 | Nyala (ON) | 0 Hz |
