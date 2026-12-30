# pulsein — PPS PB4 dengan smoothing EMA

Aplikasi STM32F103C8T6 (Blue Pill) menghitung **pulse per detik (PPS)** dari pin
**PB4** lalu menghaluskannya dengan **Exponential Moving Average (EMA)**.

## Cara kerja

- `packages/drivers/src/pulse_counter.c` mengonfigurasi PB4 sebagai
  `TIM3_CH1` (partial remap, `TI1FP1`, External Clock Mode 1). Setiap **rising
  edge** menaikkan `TIM3->CNT` di hardware tanpa interrupt per pulse.
  Filter input `IC1F = 1111` (8 sampel @ fCK_INT/32 ≈ 3,6 µs pada TIM3 72 MHz)
  menolak bounce/glitch dari sensor open-collector/NPN.
- `pulse_counter_get_total()` membaca total counter 32-bit (termasuk overflow),
  dan `pulse_counter_get_pps()` menghitung PPS mentah dari selisih counter tiap
  jendela ≥ 1000 ms memakai `delay_millis()`.
- Smoothing di `src/pulsein.c`:
  `y[n] = y[n-1] + alpha * (x[n] - y[n-1])` dengan **alpha = 1/4**
  (fixed-point Q8, tanpa float). Sampel pertama langsung dipakai sebagai seed.
- Loop utama non-blocking: `pulse_counter_poll()` tiap 10 ms untuk menjaga
  overflow 16-bit TIM3, laporan serial tiap ~1010 ms, LED PC13 toggle tiap
  500 ms sebagai heartbeat.

## Pin

| Fungsi | Pin | Keterangan |
| --- | --- | --- |
| Input pulse | **PB4** (TIM3_CH1) | Pull-up internal, rising edge; JTAG-DP dimatikan sehingga SWD (PA13/PA14) tetap bisa debug/flash |
| Serial TX | PA9 | USART1, 115200 8N1 |
| Serial RX | PA10 | USART1 |
| Heartbeat | PC13 | LED onboard, aktif-low |

PB4 memakai pull-up internal (~30–50 kΩ ke 3,3 V): tegangan input wajib
**≤ VDD + 0,3 V (~3,6 V)**, ground bersama dengan STM32. Jangan sambungkan
5 V langsung. Untuk sensor open-collector/NPN dengan kabel panjang atau sinyal
berbounce, tambahkan **pull-up eksternal 4,7 kΩ ke 3,3 V** (bila masih bergetar,
RC 4,7 kΩ + 10 nF lalu Schmitt trigger 74HC14).

## Output serial

`PB4` = level pin saat laporan, `total` = counter kumulatif, `delta` = jumlah
tepi sejak laporan sebelumnya (tanpa dibagi waktu), `raw` = PPS mentah,
`ema` = PPS setelah smoothing.

```
pulsein: PPS PB4 (TIM3_CH1) + EMA alpha=1/4 @115200
clock=72000000 Hz; input PB4 <= 3,6 V (pull-up internal)
PB4=H total=0 delta=0 | PPS raw=0 Hz ema=0 Hz
PB4=H total=100 delta=100 | PPS raw=100 Hz ema=100 Hz
PB4=H total=220 delta=120 | PPS raw=120 Hz ema=105 Hz
...
```

## Build & flash

```powershell
pnpm --filter @stm32-app/pulsein build
pnpm --filter @stm32-app/pulsein flash
```

Script `flash` menyetel `CPUTAPID 0x2ba01477` (Cortex-M3 r2p1, IDCODE pada
board/clone yang dipakai); untuk chip STM32 asli dengan IDCODE `0x1ba01477`,
hapus opsi `-c "set CPUTAPID 0x2ba01477"` tersebut.
