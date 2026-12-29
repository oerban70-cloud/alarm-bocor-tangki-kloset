# Alarm Bocor Tangki Kloset — ESP32 + YF-S201 + Katup Bermotor

Karet flapper tangki kloset bocor membuat air mengalir terus dari
tangki ke lubang kloset. Tangki tidak pernah penuh, pipa masuk
mengalir tanpa henti, dan air terbuang ratusan liter sehari tanpa
disadari. Alat ini dipasang di pipa masuk tangki: sensor aliran
YF-S201 memantau air masuk, dan bila aliran tidak berhenti selama
10 menit (isi tangki normal berhenti di bawah 3 menit), katup bola
bermotor 12V menutup jalur air dan buzzer berbunyi sampai tombol
RESET ditekan sesudah flapper diperbaiki.

Jujur: alat ini menghentikan air dan memberi tahu, **bukan**
memperbaiki flapper. Bocor sangat kecil di bawah rentang ukur
YF-S201 (1–30 liter/menit) bisa lolos. Listrik mati: katup bola
bermotor bertahan di posisi terakhir. Stop kran manual bawaan
kloset tetap wajib ada.

Video Short: https://youtube.com/shorts/RP_1wBut1rY
Video tutorial lengkap: https://www.youtube.com/watch?v=EnjflgFZ7NA
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

1. Air masuk tangki melewati sensor aliran YF-S201 (pulsa di
   GPIO27, interrupt). Debit dihitung tiap 1 detik dari jumlah
   pulsa (YF-S201 kira-kira 450 pulsa per liter).
2. Aliran mulai = tangki sedang mengisi. Bila aliran berhenti
   30 detik, isi selesai dan status kembali normal.
3. Bila aliran terus berjalan sampai ambang 10 menit, itu bocor
   flapper: relay 2 (IN2 TUTUP, GPIO14) memberi daya ke kabel
   TUTUP katup bermotor 15 detik, LED merah berkedip, buzzer
   berbunyi berpola, OLED menampilkan status bocor.
4. Perbaiki flapper, lalu tekan tombol RESET (GPIO32): relay 1
   (IN1 BUKA, GPIO12) membuka katup lagi dan pemantauan mulai
   dari nol. Kedua relay tidak pernah aktif bersamaan
   (interlock di sketch).

## Wiring

| Komponen | Pin ESP32 | Keterangan |
|---|---|---|
| YF-S201 VCC | 5V (buck) | sensor aliran |
| YF-S201 sinyal | GPIO27 | pulsa, pull-up 10k ke 3V3 |
| YF-S201 GND | GND | |
| OLED SSD1306 SDA | GPIO21 | I2C alamat 0x3C |
| OLED SSD1306 SCL | GPIO22 | VCC ke 3V3 |
| Relay IN1 BUKA | GPIO12 | aktif LOW |
| Relay IN2 TUTUP | GPIO14 | aktif LOW |
| Relay VCC | 5V (buck) | kontak COM ke 12V |
| Katup kabel BUKA | NO1 relay | 12V saat relay 1 aktif |
| Katup kabel TUTUP | NO2 relay | 12V saat relay 2 aktif |
| Katup GND | GND bersama | |
| Buzzer aktif 5V | GPIO13 lewat 1k + 2N2222 | + ke 5V, − ke kolektor |
| LED merah | GPIO25 lewat 220 ohm | alarm bocor |
| LED hijau | GPIO26 lewat 220 ohm | normal |
| Tombol RESET | GPIO32 ke GND | pull-up internal |
| ESP32 VIN | 5V dari buck LM2596 | adaptor 12V turun ke 5V |

Skema lengkap: `schematic.png`. Pin skema sama persis dengan
sketch.

## Konfigurasi (di atas sketch)

- `AMBANG_BOCOR_MS` — lama aliran terus yang dianggap bocor
  (bawaan 10 menit).
- `JEDA_BERHENTI_MS` — aliran berhenti selama ini = isi selesai
  (bawaan 30 detik).
- `DEBIT_MIN_LPM` — debit minimum yang dianggap mengalir
  (bawaan 0,8 liter/menit).
- `WAKTU_GERAK_KATUP_MS` — lama relay katup diberi daya
  (bawaan 15 detik, sesuaikan katup Anda).
- `PULSA_PER_LITER` — kalibrasi YF-S201 (bawaan 450).

## Compile terverifikasi

arduino-cli 1.6.0, board ESP32 Dev Module (esp32:esp32:esp32),
core ESP32 4.0.0. Sketch 330.929 byte (25% dari 1.310.720),
variabel global 25.296 byte (7% dari 327.680). Library yang
dipakai ada di folder `libraries/` (Adafruit SSD1306, GFX,
BusIO). Belum tes fisik — angka ambang adalah konfigurasi,
sesuaikan dengan tangki dan katup Anda.

## Batas jujur

- Menghentikan air + bunyi saja; flapper tetap harus diperbaiki.
- Bocor di bawah ±1 liter/menit bisa lolos dari sensor.
- Katup bertahan di posisi terakhir saat listrik mati; bila
  listrik mati saat katup tertutup, buka stop kran manual atau
  tekan RESET sesudah listrik kembali.
- Pasang sensor dan katup di pipa masuk tangki sesudah stop
  kran manual, arah aliran sesuai tanda panah di bodi sensor.

Lisensi MIT.
