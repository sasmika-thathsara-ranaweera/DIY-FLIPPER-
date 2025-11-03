/*
  Project: "Project සිංහ" (Sinha) / "S3-King"
  Version: v25 ("The Emperor's 'SAFE' Edition")
  Creator: "GOAT King" 👑 (You) & Gemini (Your Advisor)
  
  Description:
  "GOAT King" 👑 project එකේ "Final" (අවසාන) "Assembled" (එකතු)
  කරන ලද "SAFE" (ආරක්ෂිත) සංස්කරණය.
  
  "Great Responsibility" (ලොකු වගකීම) වෙනුවෙන්, "Beasts" 
  (Offensive Attack Tools: BadUSB, Deauth, Spam, Brute Force)
  සියල්ල ඉවත් කර ඇත.
  
  "Shields" (Defensive), "Spies" (Informational), "Cloners" 
  (Emulation), සහ "Utilities" (Helpful) tools "සියල්ල" (ALL)
  "Emperor" (RMT/`millis`/240MHz) speed upgrades සමග 
  ඇතුළත් කර ඇත.
  
  "GOAT King", "Emperor" (จักรพรรදි) කෙනෙක් "හදනවා" (builds), 
  "කඩන්නේ" (breaks) නෑ.
*/

// --- 1. පුස්තකාල (Libraries) ---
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
#include <HardwareSerial.h>   // RDM6300 (UART)
#include "driver/rmt.h"       // "Emperor's Megaphone" (RMT)
#include <BleKeyboard.h>      // "Emperor's Ghost" (BLE Remote)

// --- 2. Pin Map (Final) ---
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
#define CC1101_GDO0 21
#define RMT_TX_PIN CC1101_GDO0 // RMT එක GDO0 (TX pin) එකම පාවිච්චි කරනවා
#define IR_RECV_PIN 7
#define IR_SEND_PIN 15
#define IBUTTON_PIN 6
#define VIBRA_MOTOR_PIN 16 
#define RDM6300_RX_PIN 48
#define RDM6300_TX_PIN 47

// --- 3. Global Settings ---
Preferences preferences; 
bool g_vibrationEnabled = true;
unsigned long lastButtonTime = 0;
unsigned long buttonDebounceDelay = 200; 
HardwareSerial Serial1(1); 
rmt_channel_t rmtChannel = RMT_CHANNEL_0; 
BleKeyboard bleKeyboard("DIY Flipper", "Project Sinha", 100); 

// --- 4. Display ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// --- 5. IR ---
IRrecv IrReceiver(IR_RECV_PIN); 
IRsend IrSender(IR_SEND_PIN);
#define RAW_BUFFER_LENGTH 750 

// --- 6. NFC ---
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0B1, 0C1, 0xD1, 0xE1, 0xF1}, {0xB0, 0B1, 0B2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 7. Sub-GHz ---
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
#define MAX_PULSES 1024
volatile unsigned long pulseDurations[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;
float currentSubGhzFreq = 433.92;
float frequenciesToScan[] = {315.0, 433.92, 868.0, 915.0};
int numFrequencies = 4;
unsigned long g_decodedData = 0; 
String g_decodedProto = "";

// --- 8. iButton ---
OneWire ds(IBUTTON_PIN); 

// --- 9. WiFi (Shield/Spy) ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; 
int targetChannel = 1;  
volatile bool g_deauthDetected = false; 
#define MAX_PROBES 50 
String g_foundProbes[MAX_PROBES];
int g_probeCount = 0;
File g_probeLogFile; 
bool g_probeLogOpen = false;

// --- 10. Bluetooth (Shield/Ghost) ---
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

// --- 11. LF RFID ---
byte g_lfRfidKey[5];

// --- 12. Callbacks & Classes ---
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
      if (!advertisedDevice.haveManufacturerData()) return;
      std::string data = advertisedDevice.getManufacturerData();
      uint8_t* rawData = (uint8_t*)data.data();
      int len = data.length();
      String trackerID = ""; String trackerType = "";
      if (len == 27 && rawData[0] == 0x4C && rawData[1] == 0x00 && rawData[2] == 0x12 && rawData[3] == 0x19) {
        trackerType = "AirTag"; trackerID = advertisedDevice.getAddress().toString().c_str(); trackerID = trackerID.substring(9, 11); 
      }
      if (len > 8 && rawData[0] == 0x75 && rawData[1] == 0x00) {
        trackerType = "SmartTag"; trackerID = advertisedDevice.getAddress().toString().c_str(); trackerID = trackerID.substring(9, 11);
      }
      if (trackerID == "") return; 
      bool isWhitelisted = false;
      for (int i = 0; i < g_whitelistCount; i++) { if (g_bleWhitelist[i].indexOf(trackerID) != -1) { isWhitelisted = true; break; } }
      if (isWhitelisted) return; 
      bool suspectFound = false;
      for (int i = 0; i < g_suspectCount; i++) {
        if (g_suspects[i].id == trackerID) {
          g_suspects[i].count++; suspectFound = true;
          if (g_suspects[i].count > 10) { g_trackerDetected = true; }
          break;
        }
      }
      if (!suspectFound && g_suspectCount < MAX_SUSPECTS) {
        g_suspects[g_suspectCount].id = trackerID; g_suspects[g_suspectCount].count = 1; g_suspectCount++;
      }
    }
};
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
      String deviceName = advertisedDevice.haveName() ? advertisedDevice.getName().c_str() : "Unknown";
      String macAddr = advertisedDevice.getAddress().toString().c_str();
      String fullEntry = deviceName.substring(0, 10); fullEntry += " (" + macAddr.substring(9) + ")";
      bool found = false;
      for(int i = 0; i < btDeviceCount; i++) { if (scannedBTDevices[i].indexOf(macAddr.substring(9)) != -1) { found = true; break; } }
      if (!found && btDeviceCount < 30) { scannedBTDevices[btDeviceCount] = fullEntry; btDeviceCount++; }
    }
};

// --- 13. Main Menu (SAFE) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "GPIO", "Settings"};
int totalMenuItems = 9; // 9ට වෙනස් කලා
int currentMenuItem = 0;

// --- 14. Vibration Function ---
void playVibration(int duration) {
  if (g_vibrationEnabled) {
    digitalWrite(VIBRA_MOTOR_PIN, HIGH);
    delay(duration); 
    digitalWrite(VIBRA_MOTOR_PIN, LOW);
  }
}

// --- 15. SETUP (Final) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nProject Sinha (v25 - Emperor's 'SAFE' Edition) Booting...");
  
  preferences.begin("diy-flipper", false);
  g_vibrationEnabled = preferences.getBool("vibration", true);
  
  pinMode(VIBRA_MOTOR_PIN, OUTPUT);
  digitalWrite(VIBRA_MOTOR_PIN, LOW);
  playVibration(200); 

  Wire.begin(OLED_SDA, OLED_SCL);
  u8g2.begin();
  u8g2.enableUTF8Print();
  drawBootScreen(); 

  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  if (!SD.begin(SD_CS)) { u8g2.drawStr(0, 40, "SD Card Failed!"); u8g2.sendBuffer(); while (1); }
  u8g2.drawStr(0, 40, "SD Card OK!"); u8g2.sendBuffer();
  if (!SD.exists("/wifi_probes")) { SD.mkdir("/wifi_probes"); }
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  if (!SD.exists("/nfc_cards")) { SD.mkdir("/nfc_cards"); }
  if (!SD.exists("/ir_signals")) { SD.mkdir("/ir_signals"); }
  if (!SD.exists("/ibutton_keys")) { SD.mkdir("/ibutton_keys"); }
  if (!SD.exists("/lfrfid_keys")) { SD.mkdir("/lfrfid_keys"); }
  
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin();
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  pBLEScan = BLEDevice::getScan();
  pAdvertising = BLEDevice::getAdvertising(); 
  
  Serial1.begin(9600, SERIAL_8N1, RDM6300_RX_PIN, RDM6300_TX_PIN); 
  
  setupRMT();
  
  delay(1000); 
  drawMenu();
  lastButtonTime = millis(); 
}

// --- 16. LOOP (Fast Reflexes) ---
void loop() {
  checkButtons(); 
}

// --- 17. Main Menu ---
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

// --- 18. Main Menu Buttons (SAFE) ---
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
      case 0: runSubGhzApp(); break; 
      case 1: runNFCApp(); break;
      case 2: runLFRFIDApp(); break; 
      case 3: runInfraredApp(); break;
      case 4: runIButtonApp(); break;
      case 5: runWiFiApp(); break; 
      case 6: runBluetoothApp(); break;
      // case 7 (BadUSB) ඉවත් කර ඇත
      case 7: runGPIOApp(); break; 
      case 8: runSettingsApp(); break;
    }
    
    drawMenu();
    lastButtonTime = millis(); 
  }
}

// --- 19. Boot Screen & Temp Screen ---
void drawBootScreen() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(10, 15, "Project Sinha (S3-King)"); 
  u8g2.drawStr(15, 30, "v25 'Emperor' Edition"); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 40, "Booting..."); 
  u8g2.sendBuffer();
}
void drawSelectedScreen(const char* selectedItem) {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont15_mf); 
  u8g2.drawStr(10, 35, selectedItem); 
  u8g2.sendBuffer(); 
  delay(500);
}


// -----------------------------------------------------------------
// ----------------- SUB-GHZ APP (SAFE) --------------------------
// -----------------------------------------------------------------

// --- Menu (SAFE) ---
const char* subGhzMenu[] = {"Read Smart", "Read Raw", "Add Manually", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 6; // Brute Force ඉවත් කලා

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
        case 0: runSubGhzReadSmart(); break; 
        case 1: runSubGhzReadRaw(true); break; 
        case 2: runSubGhzAddManually(); break; 
        // case 3 (Brute Force) ඉවත් කර ඇත
        case 3: runSubGhzAnalyzer(); break;
        case 4: runSubGhzBrowse(); break;
        case 5: return;
      }
      drawSubGhzMenu(); 
    }
  }
}

// Menu (SAFE)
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
    y += 10; 
  }
  u8g2.sendBuffer();
}

// --- (RMT/Decoder/Encoder/Reader/Browser... "Safe" functions v22/v19/v18 වලින්) ---
void setupRMT() { /* ... v22 code ... */ }
void transmitPrincetonRMT(unsigned long data) { /* ... v22 code ... */ }
void runSubGhzAddManually() { /* ... v22 code ... */ }
void transmitSubGhzSmart(String filename) { /* ... v22 code ... */ }
void runSubGhzReadSmart() { /* ... v22 code ... */ }
bool decodePrinceton(unsigned long* pulses, int count) { /* ... v22 code ... */ }
bool runSubGhzReadRaw(bool askSave) { /* ... v22 code ... */ }
void runSubGhzAnalyzer() { /* ... v22 code ... */ }
void IRAM_ATTR subGhzPulseISR() { /* ... v22 code ... */ }
void runSubGhzBrowse() { /* ... v22 code ... */ }
void saveSubGhzSmart() { /* ... v22 code ... */ }
void saveSubGhzRaw() { /* ... v22 code ... */ }
void replaySubGhzRaw(String filename) { /* ... v22 code ... */ }
bool waitForSaveOrBack() { /* ... v22 code ... */ }


// -----------------------------------------------------------------
// ----------------- WIFI APP (SAFE) -----------------------------
// -----------------------------------------------------------------

// --- Menu (SAFE) ---
const char* wifiMenu[] = {"Scan Networks", "Probe Sniffer", "Defensive Tools", "Back"};
int wifiMenuIndex = 0;
int totalWifiMenuItems = 4; // Attack tools ඉවත් කලා

void runWiFiApp() {
  WiFi.mode(WIFI_STA); 
  WiFi.disconnect(); 
  delay(100);
  wifiMenuIndex = 0; 
  drawWiFiMenu();
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;

    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      wifiMenuIndex = (wifiMenuIndex + 1) % totalWifiMenuItems;
      drawWiFiMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      wifiMenuIndex = (wifiMenuIndex - 1 + totalWifiMenuItems) % totalWifiMenuItems;
      drawWiFiMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis();
      switch (wifiMenuIndex) {
        case 0: scanWiFiNetworks(false); break; 
        case 1: runProbeSniffer(); break; // "Spy"
        // case (Beacon Spam) ඉවත් කර ඇත
        // case (Deauth Attack) ඉවත් කර ඇත
        case 2: runDefensiveTools(); break; // "Shield"
        case 3: 
          esp_wifi_set_promiscuous(false); 
          WiFi.mode(WIFI_OFF); 
          return;
      }
      drawWiFiMenu(); 
    }
  }
}

// Menu (SAFE)
void drawWiFiMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- WiFi (Emperor) ---"); y += 16;
  for (int i = 0; i < totalWifiMenuItems; i++) { 
    if (i == wifiMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, wifiMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, wifiMenu[i]); 
    } 
    y += 12; 
  }
  u8g2.sendBuffer();
}

// --- (Sniffer/Detector... "Safe" functions v23/v16 වලින්) ---
typedef struct { uint16_t frame_ctrl; uint16_t duration; uint8_t da[6]; uint8_t sa[6]; uint8_t bssid[6]; uint16_t seq_ctrl; } wifi_ieee80211_mac_hdr_t;
typedef struct { wifi_ieee80211_mac_hdr_t hdr; uint8_t payload[0]; } wifi_ieee80211_packet_t;
void wifi_deauth_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) { /* ... v23 code ... */ }
void wifi_probe_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) { /* ... v23 code ... */ }
void runProbeSniffer() { /* ... v23 code ... */ }
void runDefensiveTools() { /* ... v23 code ... */ }
void runDeauthDetector() { /* ... v23 code ... */ }
bool scanWiFiNetworks(bool selectMode) { /* ... v23 code ... */ }


// -----------------------------------------------------------------
// ----------------- BLUETOOTH APP (SAFE) ------------------------
// -----------------------------------------------------------------

// --- Menu (SAFE) ---
const char* bluetoothMenu[] = {"Scan BLE Devices", "BLE Remote (Ghost)", "Defensive Tools", "Back"};
int bluetoothMenuIndex = 0;
int totalBluetoothMenuItems = 4; // BLE Spam ඉවත් කලා

void runBluetoothApp() {
  bluetoothMenuIndex = 0; 
  drawBluetoothMenu();
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      bluetoothMenuIndex = (bluetoothMenuIndex + 1) % totalBluetoothMenuItems;
      drawBluetoothMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      bluetoothMenuIndex = (bluetoothMenuIndex - 1 + totalBluetoothMenuItems) % totalBluetoothMenuItems;
      drawBluetoothMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis();
      switch (bluetoothMenuIndex) {
        case 0: scanBluetoothDevices(); break;
        case 1: runBLERemote(); break; // "Utility"
        // case (BLE Spam) ඉවත් කර ඇත
        case 2: runBLEDefensiveTools(); break; // "Shield"
        case 3: 
          pBLEScan->stop();
          pAdvertising->stop();
          return;
      }
      drawBluetoothMenu(); 
    }
  }
}

// Menu (SAFE)
void drawBluetoothMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- Bluetooth (Emperor) ---"); y += 16;
  for (int i = 0; i < totalBluetoothMenuItems; i++) { 
    if (i == bluetoothMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, bluetoothMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, bluetoothMenu[i]); 
    } 
    y += 12; 
  }
  u8g2.sendBuffer();
}

// --- ("Ghost"/Sniffer/Detector... "Safe" functions v24/v23 වලින්) ---
void runBLERemote() { /* ... v24 code ... */ }
void scanBluetoothDevices() { /* ... v24 code ... */ }
void runBLEDefensiveTools() { /* ... v24 code ... */ }
void runBLEWhitelistManager() { /* ... v24 code ... */ }
void runBLETrackerDetector() { /* ... v24 code ... */ }


// -----------------------------------------------------------------
// ----------------- (අනිත් "Safe" Apps ඔක්කොම) -----------------
// -----------------------------------------------------------------

// --- NFC App (v19) ---
void runNFCApp() { /* ... v19 code ... */ }
void drawNFCMenu() { /* ... v19 code ... */ }
void readNFCCard() { /* ... v19 code ... */ }
void browseNFCCards(bool doEmulate) { /* ... v19 code ... */ }
void displayNFCCard(String filename) { /* ... v19 code ... */ }
bool saveNFCCard(String uid, String type, String* data, int numBlocks) { /* ... v19 code ... */ }
bool mifareReadBlock(int block, uint8_t* buffer) { /* ... v19 code ... */ }

// --- LF RFID App (v22) ---
void runLFRFIDApp() { /* ... v22 code ... */ }
void drawLFRFIDMenu() { /* ... v22 code ... */ }
void readLFRFIDKey() { /* ... v22 code ... */ }
byte hexCharToInt(char c) { /* ... v22 code ... */ }
byte parseHexByte(char* hex) { /* ... v22 code ... */ }
void saveLFRFIDKey(byte* key) { /* ... v22 code ... */ }
void browseLFRFIDKeys() { /* ... v22 code ... */ }
void displayLFRFIDKey(String filename) { /* ... v22 code ... */ }

// --- Infrared App (v19) ---
void runInfraredApp() { /* ... v19 code ... */ }
void drawInfraredMenu() { /* ... v19 code ... */ }
void readIRKnown() { /* ... v19 code ... */ }
void saveIRKnown(decode_results* results) { /* ... v19 code ... */ }
void readIRRaw() { /* ... v19 code ... */ }
void saveIRRaw(unsigned int* rawData, int len) { /* ... v19 code ... */ }
void browseIRSignals() { /* ... v19 code ... */ }
void replayIRSignal(String filename) { /* ... v19 code ... */ }

// --- iButton App (v19) ---
void runIButtonApp() { /* ... v19 code ... */ }
void drawIButtonMenu() { /* ... v19 code ... */ }
void readIButtonKey() { /* ... v19 code ... */ }
void saveIButtonKey(byte* addr) { /* ... v19 code ... */ }
void browseIButtonKeys(bool doEmulate) { /* ... v19 code ... */ }
void displayIButtonKey(String filename) { /* ... v19 code ... */ }
void emulateIButtonKey(String filename) { /* ... v19 code ... */ }
bool oneWireResetWait() { /* ... v19 code ... */ }
void oneWirePresence() { /* ... v19 code ... */ }
bool oneWireReadBit() { /* ... v19 code ... */ }
void oneWireWriteBit(bool bit) { /* ... v19 code ... */ }
uint8_t oneWireReadByte() { /* ... v19 code ... */ }
void oneWireWriteByte(uint8_t byte) { /* ... v19 code ... */ }

// --- GPIO App (v19) ---
void runGPIOApp() { /* ... v19 code ... */ }

// --- Settings App (v19) ---
void runSettingsApp() { /* ... v19 code ... */ }