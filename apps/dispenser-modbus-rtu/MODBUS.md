# Modbus RTU Protokol — `apps/dispenser-modbus-rtu`

## Register Map

| Address | Register Name | Type | Keterangan |
| --- | --- | --- | --- |
| `0` | RFID UID | Read / Write (Delete) | ID Kartu RFID / Hapus UID |
| `1` | TTP223 Touch | Read | Status sensor sentuh |
| `2` | Relay | Read / Write | Status relay (`0` = OFF, `1` = ON) |
| `3` | Motor PWM Duty | Read / Write | Duty cycle motor 0–100% |
| `4` | Flow Rate (PPS) | Read | Laju pulsa flowmeter per detik (real-time 1s) |

## Logging & Monitoring
Data laju aliran (`flow_pps`) dan `duty` dikirim setiap detik secara asinkron ke Serial 2 (`PA2` TX / `PA3` RX @ 115200 8N1) bersamaan dengan update ke register Modbus RTU. Wajib pastikan **GND** TTL-to-USB terhubung ke sistem STM32 agar referensi data stabil.
