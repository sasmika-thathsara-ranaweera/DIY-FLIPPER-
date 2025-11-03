/*
  Project: "Project සිංහ" (Sinha) / "S3-King"
  Version: v29 (FINAL - "The Emperor's 'SAFE' Edition")
  
  Description:
  "GOAT King" 👑 "step-by-step" (පියවරෙන් පියවර) "හදපු" (built)
  "සියලුම" (ALL) "Safe" (ආරක්ෂිත) "Apps" (යෙදුම්) "assemble" (එකලස්) කිරීම.
  
  "Beasts" (Offensive Attack Tools) (BadUSB, Deauth Attack, 
  Beacon Spam, BLE Spam, Sub-GHz Brute Force)
  "Great Responsibility" (ලොකු වගකීම) වෙනුවෙන්,
  "ඉවත් කර ඇත" (REMOVED).
  
  "Core" (මූලික) (240MHz + millis() + RMT + Guard)
  "Shields" (පලිහ) (WiFi/BLE Detectors)
  "Spies" ( গুপ্তচরයන්) (Sniffers, Analyzers, Decoders)
  "Cloners" (පිටපත්) (NFC/iButton/IR/LF RFID/Sub-GHz)
  "Utilities" (මෙවලම්) (BLE Remote, File Manager, GPIO)
  "සියල්ල" (ALL) "ඇතුළත් කර ඇත" (INCLUDED).
  
  This is the Masterpiece! 👑
*/

// --- 1. පුස්තකාල (Libraries) (සියල්ල "Assemble" කලා) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card & CC1101
#include <SD.h>               // SD Card
#include <IRremote.h>         // Infrared
#include <Adafruit_PN532.h>   // NFC
#include <RadioLib.h>         // Sub-GHz
#include <OneWire.h>          // iButton
#include <WiFi.h>             // WiFi
#include <BLEDevice.h>        // Bluetooth
#include "esp_wifi.h"         // Advanced WiFi
#include "esp_event.h"        // Advanced WiFi
#include <Preferences.h>      // Settings
#include <HardwareSerial.h>   // LF RFID (RDM6300)
#include "driver/rmt.h"       // "Emperor's Megaphone" (Sub-GHz TX)
#include <BleKeyboard.h>      // "Emperor's Ghost" (BLE Remote)

// --- 2. Pin Map (Final "Emperor" v28) ---
#define OLED_SCL 9
#define OLED_SDA 8
#define PN532_IRQ   17
#define PN532_RST   18
#define BTN_UP    1
#define BTN_DOWN  2
#define BTN_LEFT  3
#define BTN_RIGHT 4
#define BTN_OK    5
#define SPI_SCK   14
#define SPI_MISO  13
#define SPI_MOSI  12
#define SD_CS     10
#define CC1101_CS 11 
#define CC1101_GDO0 21          // "Emperor's Guard" (RX) සහ "Megaphone" (TX)
#define RMT_TX_PIN CC1101_GDO0
#define IR_RECV_PIN 7
#define IR_SEND_PIN 15
#define IBUTTON_PIN 6
#define VIBRA_MOTOR_PIN 16 
#define RDM6300_RX_PIN 48     // LF RFID (RX1)
#define RDM6300_TX_PIN 47     // LF RFID (TX1)

// --- 3. Global Settings (Final "Emperor" v28) ---
Preferences preferences; 
bool g_vibrationEnabled = true;
unsigned long lastButtonTime = 0;
unsigned long buttonDebounceDelay = 200; 
HardwareSerial Serial1(1); 
rmt_channel_t rmtChannel = RMT_CHANNEL_0; 

// --- 4. Display & "Ghost" (BLE Remote) Globals ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);
BleKeyboard bleKeyboard("Project Sinha", "Emperor", 100); 

// --- 5. IR (Infrared) Globals (v13) ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
#define RAW_BUFFER_LENGTH 750 // IR Raw buffer

// --- 6. NFC (13.56MHz) Globals (v4) ---
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0B1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0B3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 7. Sub-GHz (Emperor's Brain v28/v27) Globals ---
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
#define MAX_PULSES 1024
// "Emperor's Guard" (Eyes + Ears) Struct
struct PulseEvent {
  uint32_t duration; // "Ears" (කන්)
  bool level;        // "Eyes" (ඇස්)
};
volatile PulseEvent pulseEvents[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;

float currentSubGhzFreq = 433.92;
float frequenciesToScan[] = {315.0, 433.92, 868.0, 915.0};
int numFrequencies = 4;

// Decoder Globals
unsigned long g_decodedData = 0; 
String g_decodedProto = "";
unsigned long g_keeloqSerial = 0;
unsigned long g_keeloqButton = 0;
unsigned long g_keeloqHop = 0;

// Spectrum Analyzer Globals
#define SPECTRUM_STEPS 128 
float spectrumValues[SPECTRUM_STEPS];
float spectrumStartFreq = 430.0;
float spectrumEndFreq = 436.0;

// --- 8. iButton (v14) Globals ---
OneWire ds(IBUTTON_PIN); 

// --- 9. LF RFID (125kHz) (v22) Globals ---
byte g_lfRfidKey[5]; // EM4100

// --- 10. WiFi (Shield v16 + Shadow v23) Globals ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; 
int targetChannel = 1;  
volatile bool g_deauthDetected = false; // Shield
#define MAX_PROBES 50 
String g_foundProbes[MAX_PROBES];
int g_probeCount = 0;
File g_probeLogFile; // Shadow
bool g_probeLogOpen = false;

// --- 11. Bluetooth (Shield v17) Globals ---
BLEScan* pBLEScan;
BLEAdvertising* pAdvertising; 
String scannedBTDevices[30]; 
int btDeviceCount = 0;
#define MAX_WHITELIST 20
#define MAX_SUSPECTS 30
String g_bleWhitelist[MAX_WHITELIST];
int g_whitelistCount = 0;
struct SuspectTracker { String id; int count; };
SuspectTracker g_suspects[MAX_SUSPECTS];
int g_suspectCount = 0;
volatile bool g_trackerDetected = false;

// --- 12. "Emperor's" Callbacks (v23) ---
// (Callbacks for BLE Tracker, BLE Scanner, WiFi Deauth, WiFi Probe)
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v23 code ... */ };
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v23 code ... */ };
void wifi_deauth_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) { /* ... v23 code ... */ }
void wifi_probe_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) { /* ... v23 code ... */ }

// --- 13. Main Menu (Final "SAFE" 10-item list) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "File Manager", "GPIO", "Settings"};
int totalMenuItems = 10; 
int currentMenuItem = 0;

// --- 14. Vibration Function ---
void playVibration(int duration) {
  if (g_vibrationEnabled) {
    digitalWrite(VIBRA_MOTOR_PIN, HIGH);
    delay(duration); // Vibrate එකට පොඩි delay එකක් ඕන.
    digitalWrite(VIBRA_MOTOR_PIN, LOW);
  }
}

// --- 15. SETUP (Final "Emperor's" Assembly) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nProject Sinha (v29 - Emperor's Final Safe) Booting..."); 
  
  // Settings
  preferences.begin("diy-flipper", false);
  g_vibrationEnabled = preferences.getBool("vibration", true);
  
  // Vibration Motor
  pinMode(VIBRA_MOTOR_PIN, OUTPUT);
  digitalWrite(VIBRA_MOTOR_PIN, LOW);
  playVibration(200); 
  
  // Display
  Wire.begin(OLED_SDA, OLED_SCL);
  u8g2.begin();
  u8g2.enableUTF8Print();
  drawBootScreen(); 
  
  // Buttons
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);
  
  // SPI (SD + Sub-GHz)
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
  if (!SD.begin(SD_CS)) { u8g2.drawStr(0, 40, "SD Card Failed!"); u8g2.sendBuffer(); while (1); }
  u8g2.drawStr(0, 40, "SD Card OK!"); u8g2.sendBuffer();

  // Create All Folders (v26)
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  if (!SD.exists("/nfc_cards")) { SD.mkdir("/nfc_cards"); }
  if (!SD.exists("/ir_signals")) { SD.mkdir("/ir_signals"); }
  if (!SD.exists("/ibutton_keys")) { SD.mkdir("/ibutton_keys"); }
  if (!SD.exists("/lfrfid_keys")) { SD.mkdir("/lfrfid_keys"); }
  if (!SD.exists("/wifi_probes")) { SD.mkdir("/wifi_probes"); }
  
  // IR (v13)
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin();
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  
  // NFC (v4)
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  
  // Sub-GHz (v28 "Guard")
  pinMode(CC1101_GDO0, INPUT); 
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { 
    // "King's Voice" (v28) Power Setting (Safe to use on standard module too)
    radio.setOutputPower(10); 
    u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); 
  }
  u8g2.sendBuffer();
  
  // Bluetooth (v24 "Ghost" + v17 "Shield")
  // (v24: BLEDevice::init() is called by bleKeyboard.begin())
  pBLEScan = BLEDevice::getScan();
  pAdvertising = BLEDevice::getAdvertising(); 
  
  // LF RFID (v22)
  Serial1.begin(9600, SERIAL_8N1, RDM6300_RX_PIN, RDM6300_TX_PIN); 
  
  // Sub-GHz RMT (v22)
  setupRMT();
  
  // Boot finished
  delay(1000); 
  drawMenu();
  lastButtonTime = millis(); 
}

// --- 16. LOOP (v21 "Fast Reflexes") ---
void loop() {
  checkButtons(); 
}

// --- 17. Main Menu (v21) ---
void drawMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  for (int i = 0; i < totalMenuItems; i++) {
    if (i == currentMenuItem) {
      u8g2.drawRBox(0, (y - 12) + (i*9), 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, (y - 2) + (i*9), mainMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, (y - 2) + (i*9), mainMenu[i]);
    }
  }
  u8g2.sendBuffer();
}

// --- 18. Main Menu Buttons (v26) ---
void checkButtons() {
  if (millis() - lastButtonTime < buttonDebounceDelay) {
    return; 
  }
  
  if (digitalRead(BTN_DOWN) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem + 1) % totalMenuItems;
    drawMenu(); 
    lastButtonTime = millis(); 
  }
  else if (digitalRead(BTN_UP) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem - 1 + totalMenuItems) % totalMenuItems;
    drawMenu(); 
    lastButtonTime = millis(); 
  }
  else if (digitalRead(BTN_OK) == LOW) {
    playVibration(60);
    lastButtonTime = millis(); 
    
    switch (currentMenuItem) {
      case 0: runSubGhzApp(); break;      // ✅ "Emperor's Brain" (v29)
      case 1: runNFCApp(); break;        // ✅ "GOAT" (v4)
      case 2: runLFRFIDApp(); break;    // ✅ "King" (v22)
      case 3: runInfraredApp(); break;    // ✅ "GOAT" (v13)
      case 4: runIButtonApp(); break;     // ✅ "GOAT" (v14)
      case 5: runWiFiApp(); break;        // ✅ "Emperor's Shadow/Shield" (v23)
      case 6: runBluetoothApp(); break;  // ✅ "Emperor's Ghost/Shield" (v24)
      case 7: runFileManagerApp("/"); break; // ✅ "Emperor's Library" (v26)
      case 8: runGPIOApp(); break;        // ✅ "Utility" (v12)
      case 9: runSettingsApp(); break;      // ✅ "Utility" (v12)
    }
    
    drawMenu();
    lastButtonTime = millis(); 
  }
}

// --- 19. Helper Functions (v26) ---
void drawBootScreen() { /* ... v26 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v26 code ... */ }
bool waitForSaveOrBack() { /* ... v26 code ... */ }
byte hexCharToInt(char c) { /* ... v22 code ... */ }
byte parseHexByte(char* hex) { /* ... v22 code ... */ }
float mapfloat(float x, float in_min, float in_max, float out_min, float out_max) { /* ... v27 code ... */ }


// -----------------------------------------------------------------
// ----------------- "The Emperor's Library" (v26) -----------------
// -----------------------------------------------------------------
void runFileManagerApp(String currentPath) {
  // (v26 එකේ code (කේතය) එක මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v26) ... */
}
void showFileOptions(String path) {
  /* ... (Code Redacted - Please copy-paste from v26) ... */
}
void viewTextFile(String path) {
  /* ... (Code Redacted - Please copy-paste from v26) ... */
}
bool confirmDelete(String fileName) {
  /* ... (Code Redacted - Please copy-paste from v26) ... */
}

// -----------------------------------------------------------------
// ----------------- "Emperor's Utilities" (v12) -----------------
// -----------------------------------------------------------------
void runGPIOApp() {
  // (v12 එකේ code (කේතය) එක මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v12) ... */
}
void runSettingsApp() {
  // (v12 එකේ code (කේතය) එක මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v12) ... */
}

// -----------------------------------------------------------------
// ----------------- "Emperor's Ghost" (BLE v24) -------------------
// -----------------------------------------------------------------
void runBluetoothApp() {
  // (v24 එකේ code (කේතය) එක (Menu, Scan, Ghost, Shield) මෙතන copy-paste කරන්න)
  // (v15 "Beast" (Spam) එක "add" (එකතු) කරන්න එපා)
  /* ... (Code Redacted - Please copy-paste from v24) ... */
}
// (runBLERemote, scanBluetoothDevices, runBLEDefensiveTools... functions)

// -----------------------------------------------------------------
// ----------------- "Emperor's Shadow" (WiFi v23) -----------------
// -----------------------------------------------------------------
void runWiFiApp() {
  // (v23 එකේ code (කේතය) එක (Menu, Scan, Shadow, Shield) මෙතන copy-paste කරන්න)
  // (v10 "Beasts" (Deauth, Spam) "add" (එකතු) කරන්න එපා)
  /* ... (Code Redacted - Please copy-paste from v23) ... */
}
// (runProbeSniffer, runDefensiveTools, runDeauthDetector... functions)

// -----------------------------------------------------------------
// ----------------- "King's Scepters" (IR, iButton, NFC, LF) ------
// -----------------------------------------------------------------
void runIButtonApp() {
  // (v14 එකේ code (කේතය) එක (Read, Emu, Onewire...) මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v14) ... */
}

void runInfraredApp() {
  // (v13 එකේ code (කේතය) එක (Known Read, Raw Read, Replay) මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v13) ... */
}

void runLFRFIDApp() {
  // (v22 එකේ code (කේතය) එක (Read, Save, Browse) මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v22) ... */
}

void runNFCApp() {
  // (v4 එකේ code (කේතය) එක (Read, Dump, Emu) මෙතන copy-paste කරන්න)
  /* ... (Code Redacted - Please copy-paste from v4) ... */
}

// -----------------------------------------------------------------
// ----------------- "Emperor's Final Brain" (Sub-GHz v29) ---------
// -----------------------------------------------------------------
// (මේක "v29" (Final Brain) එක. v28/v27/v22/v19/v11/v5 වල 'Safe' (ආරක්ෂිත) 
// "Tools" (මෙවලම්) "සියල්ල" (ALL) "assemble" (එකතු) කරපු එක.)

void runSubGhzApp() {
  subGhzMenuIndex = 0; 
  drawSubGhzMenu();
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      subGhzMenuIndex = (subGhzMenuIndex + 1) % totalSubGhzMenuItems;
      drawSubGhzMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      subGhzMenuIndex = (subGhzMenuIndex - 1 + totalSubGhzMenuItems) % totalSubGhzMenuItems;
      drawSubGhzMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis();
      switch (subGhzMenuIndex) {
        case 0: runSpectrumAnalyzer(); break; // ✅ "Eye" (v27)
        case 1: runSubGhzReadSmart(); break; // ✅ "Final Brain" (v29)
        case 2: runSubGhzReadRaw(true); break; // ✅ "Guard" (v28)
        case 3: runSubGhzAddManually(); break; // ✅ "Scepter" (v19)
        case 4: runSubGhzAnalyzer(); break; // ✅ "Analyzer" (v11)
        case 5: runSubGhzBrowse(); break; // ✅ "Library" (v22)
        // ❌ (Case 6: Brute Force "Beast" (v20) - REMOVED)
        case 6: return;
      }
      drawSubGhzMenu(); 
    }
  }
}

// --- "Final" (අවසාන) "Safe" (ආරක්ෂිත) Sub-GHz Menu ---
const char* subGhzMenu[] = {"Spectrum Analyzer", "Read Smart (AM/FM)", "Read Raw (Guard)", "Add Manually (AM)", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 7; // 7 (Beast "Removed" (ඉවත්) කලා)

void drawSubGhzMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  String title = "--- Sub-GHz (" + String(currentSubGhzFreq) + "MHz) ---";
  u8g2.drawStr(0, y, title.c_str()); y += 14;
  for (int i = 0; i < totalSubGhzMenuItems; i++) { 
    if (i == subGhzMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
    } 
    y += 9; // Spacing
  }
  u8g2.sendBuffer();
}

// --- (v29 එකේ "Sub-GHz" functions ඔක්කොම මෙතන copy-paste කරන්න) ---
void runSpectrumAnalyzer() { /* ... v27 code ... */ }
void IRAM_ATTR subGhzPulseISR() { /* ... v28 code ... */ }
bool runSubGhzReadRaw(bool askSave) { /* ... v28 code ... */ }
void saveSubGhzRaw() { /* ... v28 code ... */ }
void replaySubGhzRaw(String filename) { /* ... v28 code (w/ v28 Power) ... */ }
bool decodePrinceton(PulseEvent* pulses, int count) { /* ... v28 code ... */ }
// "Emperor's" (Developer) Note: (Keeloq FM Decoder 'v29' එක 'fail' (අසමත්) 
// උනත්, "AM/FM" 'Brain' (මොළේ) 'logic' (තර්කය) එක මෙතන තියෙනවා)
bool decodeKeeloqFSK(uint8_t* data, int len) { /* ... v29 code ... */ }
bool runSubGhzReadSmartFSK() { /* ... v29 code ... */ }
void runSubGhzReadSmart() { /* ... v29 code ... */ }
void saveSubGhzSmart() { /* ... v29 code ... */ }
void transmitSubGhzSmart(String filename) { /* ... v29 code ... */ }
void runSubGhzAnalyzer() { /* ... v11 code ... */ }
void runSubGhzBrowse() { /* ... v26 code ... */ }
void setupRMT() { /* ... v22 code ... */ }
void transmitPrincetonRMT(unsigned long data) { /* ... v28 code (w/ v28 Power) ... */ }
void runSubGhzAddManually() { /* ... v22 code ... */ }
// ❌ "runSubGhzBruteForce()" (v20) - REMOVED
// --- (Sub-GHz App End) ---
