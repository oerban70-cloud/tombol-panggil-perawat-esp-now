# Tombol Panggil Perawat Nirkabel — ESP32 + ESP-NOW

Pasien menekan satu tombol di kamar, buzzer dan lampu di meja perawat
langsung menyala. Dua papan ESP32 bicara langsung lewat ESP-NOW
(radio 2,4 GHz), tanpa router WiFi dan tanpa internet. Paketnya berisi
nomor kamar, jadi perawat tahu persis siapa yang memanggil. Lampu tetap
menyala sampai perawat menekan tombol reset.

Video: https://youtube.com/shorts/EwyrE5sKYQM

![Skema](schematic.png)

## Cara kerja

1. Papan kamar (pengirim) membaca tombol di GPIO27 dengan
   `INPUT_PULLUP` dan debounce 40 ms.
2. Sekali ditekan, paket berisi kode penanda, nomor kamar, dan perintah
   "panggil" dikirim broadcast lewat ESP-NOW kanal 1.
3. Papan meja perawat (penerima) memeriksa kode paket, membunyikan
   buzzer aktif 3 kali, dan menyalakan LED/lampu indikator.
4. LED tetap menyala sampai tombol reset di meja perawat ditekan,
   jadi panggilan tidak hilang begitu saja.

Satu sketch untuk dua peran: ubah `PERAN_PENGIRIM` di bagian
konfigurasi (`true` = papan kamar, `false` = papan meja perawat),
atur `NOMOR_KAMAR`, lalu upload sketch yang sama ke kedua papan.

## Wiring

Papan kamar pasien:

| Komponen | Pin ESP32 | Catatan |
|---|---|---|
| Tombol panggil | GPIO27 | kaki lain ke GND, `INPUT_PULLUP` internal |
| LED indikator | GPIO26 | seri resistor 220 ohm ke LED, katoda ke GND |

Papan meja perawat:

| Komponen | Pin ESP32 | Catatan |
|---|---|---|
| Buzzer aktif (+) | GPIO25 | buzzer (-) ke GND |
| LED/lampu indikator | GPIO26 | seri resistor 220 ohm ke LED, katoda ke GND |
| Tombol reset | GPIO27 | kaki lain ke GND, `INPUT_PULLUP` internal |

Kedua papan dicatu USB 5V. Tidak perlu library tambahan: `WiFi.h` dan
`esp_now.h` sudah termasuk ESP32 Arduino core.

## Konfigurasi

Di bagian atas sketch `TombolPanggilPerawat/TombolPanggilPerawat.ino`:

- `PERAN_PENGIRIM` — peran papan ini.
- `NOMOR_KAMAR` — nomor kamar pengirim (1-250).
- `KANAL_ESPNOW` — kanal radio, harus sama di kedua papan.
- `JUMLAH_BIP`, `BIP_MS`, `JEDA_BIP_MS` — pola bunyi buzzer.

## Verifikasi compile

Tercompile dengan arduino-cli 1.6.0, ESP32 core 4.0.0, board
`esp32:esp32:esp32`: sketch 955.717 byte (72% flash), variabel global
48.728 byte (14% RAM).

## Lisensi

MIT — lihat [LICENSE](LICENSE).
