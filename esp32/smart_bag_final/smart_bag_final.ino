// ============ SMART BAG FINAL v4.0 – AGGRESSIVE TRANSITION LOGIC ============
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <MPU6050_light.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>

// === WiFi ===
const char* ssid = "Galaxy A51 0C24";
const char* password = "12345yoo";
const char* serverIP = "10.34.250.147"; // ← GANTI SESUAI IP KOMPUTER

// === PIN ===
#define REED_PIN        4
#define IR_A            32
#define IR_B            33
#define BUZZER_PIN      27
#define LED_RED         13
#define LED_GREEN       12
#define RFID_RST_PIN    15
#define RFID_SS_PIN     5

MPU6050 mpu(Wire);
MFRC522 mfrc522(RFID_SS_PIN, RFID_RST_PIN);
WebServer server(80);

// === UID PEMILIK ===
byte ownerUIDs[][4] = {
  {0x33, 0xCE, 0x20, 0xF5},
  {0x93, 0x2F, 0x82, 0x1A}
};
const byte numOwners = 2;

// === MODE ===
enum Mode { SETUP, AMAN, WARNING, ALARM, PEMILIK, BARANG_KURANG };
Mode currentMode = AMAN;

// === STATE ===
bool ownerVerified = false;
bool modeDitinggalAktif = false;
bool alarmManual = false;
int expectedItems = 0;
int itemNow = 0;
unsigned long graceStart = 0;
const unsigned long GRACE_TIME = 3000;
const unsigned long CONFIRM_TIME = 10000;

// === MPU6050 BASELINE ===
float baseAx = 0, baseAy = 0, baseAz = 0;
float lastAx = 0, lastAy = 0, lastAz = 0;

// === LOGIKA IR AGGRESSIVE TRANSITION ===
bool lastA = false;
bool lastB = false;
int directionLocked = 0; // 0: Idle, 1: Masuk, 2: Keluar, 3: Menunggu Bersih
unsigned long lockTimer = 0;
const unsigned long IR_TIMEOUT = 4000; // 4 detik timeout

void setup() {
  Serial.begin(115200);
  
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi: " + WiFi.localIP().toString());

  server.on("/control", HTTP_GET, handleControl);
  server.begin();

  Wire.begin(21, 22);
  mpu.begin();

  SPI.begin();
  mfrc522.PCD_Init();

  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(IR_A, INPUT);
  pinMode(IR_B, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);

  bool tasBukaAwal = digitalRead(REED_PIN);
  if (tasBukaAwal) {
    currentMode = SETUP;
    Serial.println("\n🟢 TAS TERBUKA → MODE SETUP");
  } else {
    currentMode = AMAN;
    Serial.println("\n🔐 TAS TERTUTUP → MODE AMAN");
  }
}

void handleControl() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET");

  if (server.hasArg("intent")) {
    String intent = server.arg("intent");
    if (intent == "sengaja") {
      expectedItems = itemNow;
      currentMode = AMAN;
      alarmManual = false;
      Serial.println("✅ Konfirmasi Sengaja: Expected Items di-reset ke " + String(expectedItems));
    } else {
      currentMode = ALARM;
      Serial.println("❌ Konfirmasi: Tidak Sengaja");
    }
    server.send(200, "text/plain", "OK");
    return;
  }

  if (server.hasArg("mode")) {
    String mode = server.arg("mode");
    if (mode == "ditinggal") {
      modeDitinggalAktif = true;
      mpu.update();
      baseAx = mpu.getAccX();
      baseAy = mpu.getAccY();
      baseAz = mpu.getAccZ();
      Serial.println("✅ Mode Ditinggal Aktif & Kalibrasi Selesai");
    } else if (mode == "normal") {
      modeDitinggalAktif = false;
      alarmManual = false;
      currentMode = AMAN;
      ownerVerified = false;
      Serial.println("🔄 Kembali ke Mode Normal");
    }
  }
  
  if (server.hasArg("alarm")) {
    String alarm = server.arg("alarm");
    if (alarm == "on") {
      alarmManual = true;
      Serial.println("🔔 Alarm Manual: AKTIF");
    } else if (alarm == "off") {
      alarmManual = false;
      Serial.println("🔕 Alarm Manual: MATI");
    }
  }
  server.send(200, "text/plain", "OK");
}

bool isOwner(byte *uid) {
  if (mfrc522.uid.size != 4) return false;
  for (byte i = 0; i < numOwners; i++) {
    if (uid[0] == ownerUIDs[i][0] &&
        uid[1] == ownerUIDs[i][1] &&
        uid[2] == ownerUIDs[i][2] &&
        uid[3] == ownerUIDs[i][3]) {
      return true;
    }
  }
  return false;
}

void updateLEDs() {
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  
  switch (currentMode) {
    case SETUP: 
    case PEMILIK: 
      digitalWrite(LED_GREEN, HIGH);
      break;
    case WARNING: 
      digitalWrite(LED_RED, HIGH); 
      digitalWrite(LED_GREEN, HIGH);
      break;
    case ALARM: 
    case BARANG_KURANG: 
      digitalWrite(LED_RED, HIGH);
      break;
    case AMAN: 
      digitalWrite(LED_GREEN, HIGH);
      break;
  }
}

void beep(int ms) {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(ms);
  digitalWrite(BUZZER_PIN, LOW);
}

// =============== AGGRESSIVE TRANSITION LOGIC ===============
void checkDirection() {
  bool currentA = (digitalRead(IR_A) == LOW); // Active LOW
  bool currentB = (digitalRead(IR_B) == LOW);

  // STEP 1: DETEKSI SIAPA DULUAN YANG NYALA (KUNCI ARAH)
  if (directionLocked == 0) {
    if (currentA && !currentB) {
      directionLocked = 1; // IR A duluan = MASUK
      lockTimer = millis();
      Serial.println("-> IR A terdeteksi (Bibir)");
    } else if (currentB && !currentA) {
      directionLocked = 2; // IR B duluan = KELUAR
      lockTimer = millis();
      Serial.println("-> IR B terdeteksi (Dalam)");
    }
  }

  // STEP 2: EKSEKUSI SAAT SENSOR PASANGAN NYALA
  if (directionLocked == 1 && currentB) { // MASUK: A duluan → B nyala
    itemNow++;
    Serial.println("📥 BARANG MASUK (+1)");
    beep(150); // BEEP 1X
    kirimDataKeServer();
    directionLocked = 3; // MENUNGGU BERSIH
  } 
  else if (directionLocked == 2 && currentA) { // KELUAR: B duluan → A nyala
    if (itemNow > 0) {
      itemNow--;
      Serial.println("📤 BARANG KELUAR (-1)");
      beep(100); delay(80); beep(100); // BEEP 2X
      kirimDataKeServer();
      directionLocked = 3; // MENUNGGU BERSIH
    }
  }

  // STEP 3: RESET SAAT SEMUA SENSOR BERSIH
  if (directionLocked == 3) {
    if (!currentA && !currentB) {
      directionLocked = 0;
      Serial.println("🔄 Jalur Bersih - Siap");
    }
  }

  // STEP 4: TIMEOUT JIKA SENSOR NYANGKUT
  if (directionLocked != 0 && directionLocked != 3) {
    if (millis() - lockTimer > IR_TIMEOUT) {
      directionLocked = 0;
      Serial.println("⚠️ Reset Otomatis (Timeout 4 detik)");
    }
  }
}
// =======================================================

void kirimDataKeServer() {
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  http.begin(String("http://") + String(serverIP) + "/smartbag/api/update.php");
  http.addHeader("Content-Type", "application/json");

  String modeStr = "";
  switch (currentMode) {
    case SETUP: modeStr = "SETUP"; break;
    case AMAN: modeStr = "AMAN"; break;
    case WARNING: modeStr = "WARNING"; break;
    case ALARM: modeStr = "ALARM"; break;
    case PEMILIK: modeStr = "PEMILIK"; break;
    case BARANG_KURANG: modeStr = "BARANG_KURANG"; break;
  }

  String json = "{\"ax\":" + String(lastAx, 2) + 
                ",\"ay\":" + String(lastAy, 2) + 
                ",\"az\":" + String(lastAz, 2) + 
                ",\"items\":" + String(itemNow) + 
                ",\"mode\":\"" + modeStr + "\"," +
                "\"ditinggal\":" + String(modeDitinggalAktif ? 1 : 0) + 
                ",\"alarm\":" + String(alarmManual ? 1 : 0) + "}";
  http.POST(json);
  http.end();
}

void enterPEMILIK() {
  currentMode = PEMILIK;
  ownerVerified = false;
  Serial.println("\n🔵 PEMILIK TERDETEKSI");
  beep(100);
}

void loop() {
  server.handleClient();
  bool tasBuka = digitalRead(REED_PIN);

  // === RFID ===
  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    if (isOwner(mfrc522.uid.uidByte)) {
      if (currentMode == BARANG_KURANG) {
        expectedItems = itemNow;
        currentMode = AMAN;
        alarmManual = false;
        Serial.println("✅ Konfirmasi via RFID: Sengaja");
      } else if (currentMode == AMAN && !tasBuka) {
        ownerVerified = true;
        Serial.println("🔑 RFID Valid – akses siap saat dibuka");
        beep(100);
      } else if (currentMode == WARNING) {
        currentMode = PEMILIK;
        Serial.println("\n🔵 Akses langsung – PEMILIK TERDETEKSI");
        beep(100);
      } else {
        enterPEMILIK();
      }
    }
    mfrc522.PICC_HaltA();
  }

  // === TRANSISI MODE ===
  if (currentMode == SETUP && !tasBuka) {
    expectedItems = itemNow;
    currentMode = AMAN;
    kirimDataKeServer();
  }

  if (currentMode == AMAN && tasBuka) {
    if (ownerVerified) {
      ownerVerified = false;
      currentMode = PEMILIK;
      Serial.println("\n🔵 Akses langsung – PEMILIK TERDETEKSI");
    } else {
      currentMode = WARNING;
      graceStart = millis();
      Serial.println("\n⚠️ TAS DIBUKA! 3 detik grace period...");
      beep(100);
    }
    kirimDataKeServer();
  }

  if (currentMode == WARNING && (millis() - graceStart > GRACE_TIME)) {
    currentMode = ALARM;
    Serial.println("\n🚨 ALARM! Tidak verifikasi dalam 3 detik");
    kirimDataKeServer();
  }

  if (currentMode == PEMILIK && !tasBuka) {
    if (itemNow > expectedItems) {
      expectedItems = itemNow;
      Serial.println("🟢 Barang bertambah – data diperbarui");
    } else if (itemNow < expectedItems) {
      currentMode = BARANG_KURANG;
      graceStart = millis();
      Serial.println("⚠️ Barang berkurang! [Sengaja?] [Tidak Sengaja?]");
    } else {
      currentMode = AMAN;
      Serial.println("✅ Jumlah barang sesuai – kembali ke AMAN");
    }
    kirimDataKeServer();
  }

  if (currentMode == BARANG_KURANG && (millis() - graceStart > CONFIRM_TIME)) {
    currentMode = ALARM;
    kirimDataKeServer();
  }

  // === MPU6050 – ALARM LATCH ===
  if (modeDitinggalAktif) {
    mpu.update();
    lastAx = mpu.getAccX();
    lastAy = mpu.getAccY();
    lastAz = mpu.getAccZ();

    float diff = sqrt(pow(lastAx - baseAx, 2) + 
                      pow(lastAy - baseAy, 2) + 
                      pow(lastAz - baseAz, 2));

    if (diff > 0.7) { 
      alarmManual = true; 
      Serial.println("🚨 PENCURIAN TERDETEKSI! Alarm Terkunci.");
      kirimDataKeServer();
    }
  }

  // === DETEKSI BARANG ===
  if ((currentMode == SETUP || currentMode == PEMILIK) && tasBuka) {
    checkDirection();
  }

  // === OUTPUT ===
  if (alarmManual || currentMode == ALARM) {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
  } else if (currentMode == WARNING && (millis() % 3000) < 100) {
    beep(100);
  } else if (currentMode == BARANG_KURANG && (millis() % 3000) < 100) {
    beep(100);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    updateLEDs();
  }

  static unsigned long lastSend = 0;
  if (millis() - lastSend > 5000) {
    kirimDataKeServer();
    lastSend = millis();
  }

  delay(50);
}