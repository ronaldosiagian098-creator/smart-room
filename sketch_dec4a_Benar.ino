#define BLYNK_TEMPLATE_ID "TMPL6m9D0m281"
#define BLYNK_TEMPLATE_NAME "kelompok 1 security"
#define BLYNK_AUTH_TOKEN "oym06l0VvddEDWmrYGndFE0RPXrp2GVq"

// --- TAMBAHAN LIBRARY WIFI, BLYNK, & MQTTX ---
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <PubSubClient.h>
// --------------------------------------------

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- TAMBAHAN KONFIGURASI WIFI & MQTTX ---
char ssid[] = "2";
char pass[] = "ronaldosii";

const char* mqtt_server = "broker.emqx.io";
const int mqtt_port = 1883;
const char* mqtt_topic = "kelompok1/security/status";

WiFiClient espClient;
PubSubClient mqttClient(espClient);
unsigned long lastKirimCloud = 0;
String statusSebelumnya = "";
// -----------------------------------------

// ============================================================================
// 1. DEFINISI PIN ESP32 (Sensor PIR & Flame tidak diubah)
// ============================================================================
const int PIN_PIR    = 15; // Kabel OUT Sensor PIR -> D15
const int PIN_FLAME  = 2;  // Kabel D0 Sensor Api  -> D2
const int PIN_LED_R  = 21; // LED Merah (BAHAYA / GERAKAN PIR) -> D21
const int PIN_LED_Y  = 19; // LED Kuning (WASPADA) -> D19
const int PIN_LED_G  = 18; // LED Hijau (AMAN)     -> D18
const int PIN_BUZZER = 4;  // Buzzer (+ / I/O)     -> D4

// Pin Khusus Jalur LCD I2C
const int PIN_LCD_SDA = 22; // Kabel SDA LCD -> D25
const int PIN_LCD_SCL = 23; // Kabel SCL LCD -> D26

// Ubah ke false jika buzzer berbunyi terus saat kondisi AMAN
const bool BUZZER_ACTIVE_HIGH = true;

// Alamat I2C LCD (0x27 atau 0x3F)
LiquidCrystal_I2C lcd(0x27, 16, 2);

String barisAtas = "";
String barisBawah = "";

// ============================================================================
// 2. FUNGSI KENDALI BUZZER & LCD
// ============================================================================
void setBuzzer(bool nyala) {
  if (BUZZER_ACTIVE_HIGH) {
    digitalWrite(PIN_BUZZER, nyala ? HIGH : LOW);
  } else {
    digitalWrite(PIN_BUZZER, nyala ? LOW : HIGH);
  }
}

// Merapikan teks menjadi tepat 16 karakter agar tidak ada sisa huruf lama
String formatBaris16(String teks) {
  if (teks.length() > 16) {
    teks = teks.substring(0, 16);
  }
  while (teks.length() < 16) {
    teks += ' ';
  }
  return teks;
}

void tulisKeLCD(String line1, String line2) {
  String f1 = formatBaris16(line1);
  String f2 = formatBaris16(line2);

  lcd.setCursor(0, 0);
  lcd.print(f1);
  lcd.setCursor(0, 1);
  lcd.print(f2);
}

void updateLCD(String line1, String line2) {
  static String lastLine1 = "";
  static String lastLine2 = "";
  static unsigned long lastRefresh = 0;

  bool berubah = (line1 != lastLine1 || line2 != lastLine2);
  // Refresh berkala tiap 1500 ms untuk jaga-jaga jika layar sempat glitch
  bool waktunyaRefresh = (millis() - lastRefresh >= 1500);

  if (berubah || waktunyaRefresh) {
    tulisKeLCD(line1, line2);
    lastLine1 = line1;
    lastLine2 = line2;
    lastRefresh = millis();
  }
}

// --- TAMBAHAN FUNGSI KONEKSI ULANG MQTTX ---
void reconnectMQTT() {
  if (!mqttClient.connected()) {
    String clientId = "ESP32-Kelompok1-" + String(random(0xffff), HEX);
    mqttClient.connect(clientId.c_str());
  }
}
// -------------------------------------------

// ============================================================================
// 3. SETUP (DIJALANKAN SEKALI SAAT ALAT MENYALA)
// ============================================================================
void setup() {
  Serial.begin(115200);

  // Pengaturan Mode Pin Sensor & Output (TIDAK DIUBAH)
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_FLAME, INPUT_PULLUP);

  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_Y, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  // Tes singkat semua LED & Buzzer saat awal menyala
  digitalWrite(PIN_LED_R, HIGH);
  digitalWrite(PIN_LED_Y, HIGH);
  digitalWrite(PIN_LED_G, HIGH);
  setBuzzer(true);
  delay(300);
  setBuzzer(false);

  // Inisialisasi LCD I2C dengan clock standar 100kHz agar lebih stabil
  Wire.begin(PIN_LCD_SDA, PIN_LCD_SCL);
  Wire.setClock(100000);
  lcd.init();
  lcd.backlight();
  tulisKeLCD("Sistem Security", "Kalibrasi Sensor");

  // --- TAMBAHAN KONEKSI BLYNK & MQTTX ---
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
  mqttClient.setServer(mqtt_server, mqtt_port);
  // --------------------------------------

  // Jeda 3 detik untuk kalibrasi awal sensor PIR
  delay(3000);

  // Matikan semua LED sebelum masuk ke pembacaan utama
  digitalWrite(PIN_LED_R, LOW);
  digitalWrite(PIN_LED_Y, LOW);
  digitalWrite(PIN_LED_G, LOW);
}

// ============================================================================
// 4. LOOP UTAMA (PEMBACAAN SENSOR & EKSEKUSI LOGIKA - TIDAK DIUBAH)
// ============================================================================
void loop() {
  // --- TAMBAHAN JALANKAN BLYNK & MQTTX ---
  Blynk.run();
  if (!mqttClient.connected()) {
    reconnectMQTT();
  }
  mqttClient.loop();
  // ---------------------------------------

  int pirState   = digitalRead(PIN_PIR);   // HIGH (1) = Ada Gerakan Orang
  int flameState = digitalRead(PIN_FLAME); // LOW  (0) = Ada Api

  // Pantau status sensor secara real-time di Serial Monitor (Baud 115200)
  Serial.print("PIR (Orang): "); Serial.print(pirState);
  Serial.print(" | Flame (Api): "); Serial.println(flameState);

  // --------------------------------------------------------------------------
  // KONDISI 1: BAHAYA KEBAKARAN (Prioritas Utama - Sensor Api Aktif)
  // --------------------------------------------------------------------------
  if (flameState == LOW) {
    barisAtas  = "WASPADA ADA";
    barisBawah = "APIII";

    digitalWrite(PIN_LED_R, HIGH); // LED Merah NYALA
    digitalWrite(PIN_LED_Y, LOW);  // LED Kuning MATI
    digitalWrite(PIN_LED_G, LOW);  // LED Hijau MATI
    setBuzzer(true);               // Buzzer BUNYI TERUS
  }
  // --------------------------------------------------------------------------
  // KONDISI 2: WASPADA MALING (Prioritas Kedua - Sensor PIR Aktif)
  // --------------------------------------------------------------------------
  else if (pirState == HIGH) {
    barisAtas  = "STATUS: WASPADA";
    barisBawah = "ORANG MENCURIGAKAN";

    digitalWrite(PIN_LED_R, HIGH); // LED Merah NYALA saat PIR mendeteksi gerakan
    digitalWrite(PIN_LED_Y, LOW);  // LED Kuning MATI
    digitalWrite(PIN_LED_G, LOW);  // LED Hijau MATI
    setBuzzer(true);               // Buzzer BUNYI (ubah ke false jika ingin diam)
  }
  // --------------------------------------------------------------------------
  // KONDISI 3: AMAN (Tidak Ada Api & Tidak Ada Gerakan Orang)
  // --------------------------------------------------------------------------
  else {
    barisAtas  = "STATUS: AMAN";
    barisBawah = "TIDAK ADA BAHAYA";

    digitalWrite(PIN_LED_R, LOW);  // LED Merah MATI
    digitalWrite(PIN_LED_Y, LOW);  // LED Kuning MATI
    digitalWrite(PIN_LED_G, HIGH); // LED Hijau MATI
    setBuzzer(false);              // Buzzer MATI
  }

  // Perbarui tampilan teks pada layar LCD
  updateLCD(barisAtas, barisBawah);

  // --- TAMBAHAN KIRIM DATA KE BLYNK & MQTTX ---
  String statusSekarang = barisAtas + " | " + barisBawah;
  if (statusSekarang != statusSebelumnya || (millis() - lastKirimCloud >= 2000)) {
    // Kirim ke Blynk (V0: Teks Status, V1: PIR, V2: Flame)
    Blynk.virtualWrite(V0, statusSekarang);
    Blynk.virtualWrite(V1, pirState);
    Blynk.virtualWrite(V2, flameState == LOW ? 1 : 0);

    // Kirim ke MQTTX
    String payloadMQTT = "{\"status\":\"" + barisAtas + "\",\"keterangan\":\"" + barisBawah + "\",\"pir\":" + String(pirState) + ",\"api\":" + String(flameState == LOW ? 1 : 0) + "}";
    mqttClient.publish(mqtt_topic, payloadMQTT.c_str());

    statusSebelumnya = statusSekarang;
    lastKirimCloud = millis();
  }
  // --------------------------------------------

  delay(100);
}