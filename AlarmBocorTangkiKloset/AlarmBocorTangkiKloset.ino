/*
 * Alarm Bocor Tangki Kloset — ESP32 + sensor aliran YF-S201
 * + katup bola bermotor 12V + buzzer + OLED.
 *
 * Masalah: karet flapper tangki kloset bocor, air mengalir
 * terus dari tangki ke lubang kloset, tangki tidak pernah
 * penuh, air terbuang ratusan liter sehari tanpa disadari.
 * Alat ini dipasang di pipa masuk tangki: isi tangki normal
 * berhenti di bawah 3 menit, sedangkan bocor membuat aliran
 * masuk tidak pernah berhenti. Bila aliran terdeteksi terus
 * selama AMBANG_BOCOR_MENIT, katup bermotor menutup jalur
 * air dan buzzer berbunyi sampai tombol RESET ditekan
 * (sesudah flapper diperbaiki).
 *
 * Jujur: alat ini menghentikan air dan memberi tahu, BUKAN
 * memperbaiki flapper. Bocor sangat kecil di bawah rentang
 * ukur YF-S201 (1-30 liter/menit) bisa lolos. Listrik mati:
 * katup bola bermotor bertahan di posisi terakhir (tidak
 * menutup sendiri, tidak membuka sendiri). Stop kran manual
 * bawaan kloset tetap wajib ada.
 *
 * Video YouTube (Short): https://youtube.com/shorts/RP_1wBut1rY
 * Video tutorial lengkap: https://www.youtube.com/watch?v=EnjflgFZ7NA
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ===================== KONFIGURASI =====================
// Pin (harus sama persis dengan skema)
const uint8_t PIN_SENSOR_ALIRAN = 27;  // pulsa YF-S201, interrupt
const uint8_t PIN_RELAY_BUKA    = 12;  // relay 1: katup membuka
const uint8_t PIN_RELAY_TUTUP   = 14;  // relay 2: katup menutup
const uint8_t PIN_BUZZER        = 13;  // lewat NPN 2N2222
const uint8_t PIN_LED_MERAH     = 25;  // alarm bocor / katup tertutup
const uint8_t PIN_LED_HIJAU     = 26;  // normal / siap
const uint8_t PIN_TOMBOL_RESET  = 32;  // ke GND, pull-up internal
const uint8_t PIN_OLED_SDA      = 21;
const uint8_t PIN_OLED_SCL      = 22;

// Modul relay 2 channel umumnya aktif LOW
const uint8_t RELAY_AKTIF = LOW;

// Sensor aliran YF-S201: frekuensi pulsa F = 7,5 x Q,
// Q dalam liter/menit, kira-kira 450 pulsa per liter.
const float PULSA_PER_LITER = 450.0f;

// Ambang keputusan (sesuaikan dengan tangki Anda)
const uint32_t AMBANG_BOCOR_MS   = 10UL * 60UL * 1000UL; // aliran terus 10 menit = bocor
const uint32_t JEDA_BERHENTI_MS  = 30UL * 1000UL;        // aliran berhenti 30 detik = isi selesai
const float    DEBIT_MIN_LPM     = 0.8f;                 // di bawah ini dianggap tidak mengalir
const uint32_t WAKTU_GERAK_KATUP_MS = 15UL * 1000UL;     // lama relay katup diberi daya
const uint32_t INTERVAL_UKUR_MS  = 1000;                 // hitung debit tiap 1 detik

// ===================== KEADAAN =====================
enum Keadaan { NORMAL, MENGISI, BOCOR_KATUP_TERTUTUP };
Keadaan keadaan = NORMAL;

volatile uint32_t hitungPulsa = 0;
float debitLpm = 0.0f;              // debit terakhir, liter/menit
uint32_t aliranMulaiMs = 0;         // kapan aliran terus ini mulai
uint32_t aliranBerhentiMs = 0;      // kapan debit terakhir di atas ambang
uint32_t ukurTerakhirMs = 0;
bool katupSedangBergerak = false;
uint32_t katupGerakMulaiMs = 0;

Adafruit_SSD1306 oled(128, 64, &Wire, -1);

void IRAM_ATTR pulsaMasuk() {
  hitungPulsa++;
}

// ===================== KATUP =====================
// Katup bola bermotor 3 kabel: satu kabel buka, satu kabel
// tutup, satu GND bersama. Diberi daya sebentar untuk bergerak,
// sesudah itu posisinya bertahan tanpa daya.
void gerakkanKatup(bool membuka) {
  // Interlock: jangan pernah kedua relay aktif bersamaan
  digitalWrite(PIN_RELAY_BUKA, !RELAY_AKTIF);
  digitalWrite(PIN_RELAY_TUTUP, !RELAY_AKTIF);
  delay(200);
  digitalWrite(membuka ? PIN_RELAY_BUKA : PIN_RELAY_TUTUP, RELAY_AKTIF);
  katupSedangBergerak = true;
  katupGerakMulaiMs = millis();
}

void perbaruiKatup() {
  if (katupSedangBergerak &&
      millis() - katupGerakMulaiMs >= WAKTU_GERAK_KATUP_MS) {
    digitalWrite(PIN_RELAY_BUKA, !RELAY_AKTIF);
    digitalWrite(PIN_RELAY_TUTUP, !RELAY_AKTIF);
    katupSedangBergerak = false;
  }
}

// ===================== TAMPILAN =====================
void tampilkan() {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.println("ALARM BOCOR KLOSET");
  oled.setTextSize(2);
  oled.setCursor(0, 16);
  oled.print(debitLpm, 1);
  oled.println(" L/mnt");
  oled.setTextSize(1);
  oled.setCursor(0, 44);
  if (keadaan == NORMAL) {
    oled.println("Status: NORMAL");
  } else if (keadaan == MENGISI) {
    oled.print("Status: MENGISI ");
    oled.print((millis() - aliranMulaiMs) / 1000);
    oled.println(" dtk");
  } else {
    oled.println("BOCOR! KATUP TERTUTUP");
    oled.println("Perbaiki flapper, RESET");
  }
  oled.display();
}

// ===================== SETUP =====================
void setup() {
  Serial.begin(115200);

  pinMode(PIN_RELAY_BUKA, OUTPUT);
  pinMode(PIN_RELAY_TUTUP, OUTPUT);
  digitalWrite(PIN_RELAY_BUKA, !RELAY_AKTIF);
  digitalWrite(PIN_RELAY_TUTUP, !RELAY_AKTIF);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_TOMBOL_RESET, INPUT_PULLUP);

  // YF-S201 keluaran open-collector: wajib pull-up.
  // Resistor eksternal 10k ke 3V3 di skema; pull-up internal
  // diaktifkan juga sebagai cadangan.
  pinMode(PIN_SENSOR_ALIRAN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR_ALIRAN),
                  pulsaMasuk, FALLING);

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED tidak ditemukan, lanjut tanpa layar");
  }
  tampilkan();
  Serial.println("Alarm bocor tangki kloset siap");
}

// ===================== LOOP =====================
void loop() {
  uint32_t sekarang = millis();
  perbaruiKatup();

  // Hitung debit tiap 1 detik dari pulsa yang masuk
  if (sekarang - ukurTerakhirMs >= INTERVAL_UKUR_MS) {
    noInterrupts();
    uint32_t pulsa = hitungPulsa;
    hitungPulsa = 0;
    interrupts();
    float literPerDetik = pulsa / PULSA_PER_LITER;
    debitLpm = literPerDetik * 60.0f;
    ukurTerakhirMs = sekarang;

    bool mengalir = debitLpm >= DEBIT_MIN_LPM;

    if (keadaan != BOCOR_KATUP_TERTUTUP) {
      if (mengalir) {
        if (keadaan == NORMAL) {
          keadaan = MENGISI;
          aliranMulaiMs = sekarang;
          Serial.println("Aliran masuk mulai (isi tangki)");
        }
        aliranBerhentiMs = sekarang;
        // Inti keputusan: isi normal berhenti di bawah
        // 3 menit; aliran yang tidak berhenti sampai
        // ambang = bocor flapper.
        if (sekarang - aliranMulaiMs >= AMBANG_BOCOR_MS) {
          keadaan = BOCOR_KATUP_TERTUTUP;
          gerakkanKatup(false);  // tutup jalur air
          Serial.println("BOCOR: katup ditutup, buzzer bunyi");
        }
      } else if (keadaan == MENGISI &&
                 sekarang - aliranBerhentiMs >= JEDA_BERHENTI_MS) {
        keadaan = NORMAL;
        Serial.println("Isi tangki selesai, normal");
      }
    }
    tampilkan();
  }

  // Indikator + buzzer
  if (keadaan == BOCOR_KATUP_TERTUTUP) {
    digitalWrite(PIN_LED_HIJAU, LOW);
    // LED merah + buzzer berkedip berpola sampai RESET
    bool fase = (sekarang / 400) % 2 == 0;
    digitalWrite(PIN_LED_MERAH, fase ? HIGH : LOW);
    digitalWrite(PIN_BUZZER, fase ? HIGH : LOW);
  } else {
    digitalWrite(PIN_LED_MERAH, LOW);
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_LED_HIJAU, HIGH);
  }

  // Tombol RESET: hanya sesudah flapper diperbaiki.
  // Katup dibuka lagi, pemantauan mulai dari nol.
  if (keadaan == BOCOR_KATUP_TERTUTUP &&
      digitalRead(PIN_TOMBOL_RESET) == LOW) {
    delay(50);  // debounce sederhana
    if (digitalRead(PIN_TOMBOL_RESET) == LOW) {
      gerakkanKatup(true);  // buka kembali
      keadaan = NORMAL;
      aliranMulaiMs = sekarang;
      Serial.println("RESET: katup dibuka, pantau lagi");
      tampilkan();
      while (digitalRead(PIN_TOMBOL_RESET) == LOW) delay(10);
    }
  }

  delay(10);
}
