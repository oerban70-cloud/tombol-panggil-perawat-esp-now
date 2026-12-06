/*
 * Tombol Panggil Perawat Nirkabel — ESP32 + ESP-NOW
 * ---------------------------------------------------
 * Dua papan ESP32 bicara langsung lewat ESP-NOW (radio 2,4 GHz),
 * tanpa router WiFi dan tanpa internet:
 *   - Papan KAMAR (pengirim) : tombol tekan di samping tempat tidur.
 *   - Papan MEJA PERAWAT (penerima): buzzer + LED/lampu indikator.
 * Sekali tombol ditekan, paket berisi nomor kamar dikirim; penerima
 * membunyikan buzzer 3x dan menyalakan LED sampai tombol reset ditekan.
 *
 * Cara pakai: ubah PERAN_PENGIRIM di bawah (true = papan kamar,
 * false = papan meja perawat), lalu upload sketch yang sama ini
 * ke kedua papan. Nomor kamar diatur di NOMOR_KAMAR.
 *
 * Wiring papan KAMAR:
 *   Tombol tekan : GPIO27 -> tombol -> GND (INPUT_PULLUP internal)
 *   LED indikator: GPIO26 -> resistor 220 ohm -> LED -> GND
 * Wiring papan MEJA PERAWAT:
 *   Buzzer aktif : GPIO25 -> buzzer (+) , buzzer (-) -> GND
 *   LED/lampu    : GPIO26 -> resistor 220 ohm -> LED -> GND
 *   Tombol reset : GPIO27 -> tombol -> GND (INPUT_PULLUP internal)
 * Kedua papan dicatu USB 5V.
 */
#include <WiFi.h>
#include <esp_now.h>

// ---------- Konfigurasi (ubah di sini) ----------
const bool PERAN_PENGIRIM = true;   // true = kamar pasien, false = meja perawat
const uint8_t NOMOR_KAMAR = 3;      // nomor kamar pengirim (1-250)
const uint8_t KANAL_ESPNOW = 1;     // kanal radio, harus sama di kedua papan

const int PIN_TOMBOL = 27;          // tombol panggil / tombol reset
const int PIN_BUZZER = 25;          // hanya dipakai penerima
const int PIN_LED = 26;             // LED indikator kedua papan

const uint32_t KODE_PAKET = 0x50414E47UL;  // "PANG": penanda paket kita
const unsigned long DEBOUNCE_MS = 40;       // anti pantulan kontak tombol
const unsigned long LED_KIRIM_MS = 600;     // LED kamar menyala sesaat
const int JUMLAH_BIP = 3;                   // bunyi buzzer saat panggilan masuk
const unsigned long BIP_MS = 250;           // lama satu bip
const unsigned long JEDA_BIP_MS = 150;      // jeda antar bip

// ---------- Paket yang dikirim lewat ESP-NOW ----------
typedef struct {
  uint32_t kode;        // harus sama dengan KODE_PAKET
  uint8_t nomorKamar;   // kamar yang memanggil
  uint8_t perintah;     // 1 = panggil perawat
} PaketPanggilan;

const uint8_t PERINTAH_PANGGIL = 1;
uint8_t alamatBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

volatile bool panggilanMasuk = false;
volatile uint8_t kamarPemanggil = 0;
volatile bool statusKirimBaru = false;
volatile bool kirimBerhasil = false;

bool alarmAktif = false;
unsigned long ledKirimSampai = 0;

// Callback ESP-NOW berjalan di task WiFi: hanya catat bendera,
// pekerjaan berat (buzzer, LED) dilakukan di loop().
void saatPaketDiterima(const esp_now_recv_info_t *info,
                       const uint8_t *data, int panjang) {
  (void)info;
  if (panjang != (int)sizeof(PaketPanggilan)) return;
  PaketPanggilan paket;
  memcpy(&paket, data, sizeof(paket));
  if (paket.kode != KODE_PAKET) return;
  if (paket.perintah != PERINTAH_PANGGIL) return;
  kamarPemanggil = paket.nomorKamar;
  panggilanMasuk = true;
}

void saatPaketTerkirim(const esp_now_send_info_t *info,
                       esp_now_send_status_t status) {
  (void)info;
  kirimBerhasil = (status == ESP_NOW_SEND_SUCCESS);
  statusKirimBaru = true;
}

bool mulaiEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(saatPaketDiterima);
  esp_now_register_send_cb(saatPaketTerkirim);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, alamatBroadcast, 6);
  peer.channel = KANAL_ESPNOW;
  peer.encrypt = false;
  return esp_now_add_peer(&peer) == ESP_OK;
}

void kirimPanggilan() {
  PaketPanggilan paket;
  paket.kode = KODE_PAKET;
  paket.nomorKamar = NOMOR_KAMAR;
  paket.perintah = PERINTAH_PANGGIL;
  esp_err_t hasil = esp_now_send(alamatBroadcast,
                                 (uint8_t *)&paket, sizeof(paket));
  Serial.printf("Panggilan kamar %u dikirim: %s\n", NOMOR_KAMAR,
                hasil == ESP_OK ? "antre" : "gagal antre");
  digitalWrite(PIN_LED, HIGH);
  ledKirimSampai = millis() + LED_KIRIM_MS;
}

void bunyikanAlarm() {
  for (int i = 0; i < JUMLAH_BIP; i++) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(BIP_MS);
    digitalWrite(PIN_BUZZER, LOW);
    delay(JEDA_BIP_MS);
  }
}

// Deteksi tekan tombol sekali (falling edge + debounce sederhana).
bool tombolBaruDitekan() {
  static bool keadaanTerakhir = HIGH;
  static unsigned long berubahPada = 0;
  bool keadaan = digitalRead(PIN_TOMBOL);
  if (keadaan != keadaanTerakhir) {
    keadaanTerakhir = keadaan;
    berubahPada = millis();
  }
  static bool sudahDilaporkan = false;
  if (keadaan == LOW && !sudahDilaporkan &&
      millis() - berubahPada >= DEBOUNCE_MS) {
    sudahDilaporkan = true;
    return true;
  }
  if (keadaan == HIGH) sudahDilaporkan = false;
  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  if (!mulaiEspNow()) {
    Serial.println("ESP-NOW gagal dimulai, periksa papan lalu reset.");
    while (true) delay(1000);
  }
  Serial.printf("Siap sebagai %s (kamar %u, kanal %u).\n",
                PERAN_PENGIRIM ? "PENGIRIM di kamar pasien"
                               : "PENERIMA di meja perawat",
                NOMOR_KAMAR, KANAL_ESPNOW);
}

void loop() {
  if (PERAN_PENGIRIM) {
    if (tombolBaruDitekan()) kirimPanggilan();
    if (statusKirimBaru) {
      statusKirimBaru = false;
      Serial.println(kirimBerhasil ? "Paket diterima penerima."
                                   : "Paket tidak terkonfirmasi.");
    }
    if (ledKirimSampai != 0 && millis() >= ledKirimSampai) {
      ledKirimSampai = 0;
      digitalWrite(PIN_LED, LOW);
    }
  } else {
    if (panggilanMasuk) {
      panggilanMasuk = false;
      alarmAktif = true;
      digitalWrite(PIN_LED, HIGH);
      Serial.printf("Panggilan dari kamar %u!\n", kamarPemanggil);
      bunyikanAlarm();
    }
    if (alarmAktif && tombolBaruDitekan()) {
      alarmAktif = false;
      digitalWrite(PIN_LED, LOW);
      digitalWrite(PIN_BUZZER, LOW);
      Serial.println("Alarm direset perawat.");
    }
  }
  delay(5);
}
