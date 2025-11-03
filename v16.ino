/*
  DIY Flipper - "GOAT King" v16 - The Shield (Deauth Detector)
  - විස්තරය: WiFi App එකට "Defensive Tools" add කිරීම.
    - "Deauth Detector" tool එක add කලා.
    - මේක "sniffer" (promiscuous) mode එකෙන් වැඩ කරලා, deauth 
      attacks අඳුරගන්නවා.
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
#include "USB.h"              // BadUSB
#include "USBHIDKeyboard.h"   // BadUSB
#include "esp_wifi.h"         // Advanced WiFi
#include "esp_event.h"        // Advanced WiFi
#include <Preferences.h>      // Settings

// --- 2. Pin Map එක (වෙනසක් නෑ) ---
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
#define IR_RECV_PIN 7
#define IR_SEND_PIN 15
#define IBUTTON_PIN 6
#define VIBRA_MOTOR_PIN 16 

// --- 3. Global Settings ---
Preferences preferences; 
bool g_vibrationEnabled = true;

// --- 4. BadUSB Setup ---
USBHIDKeyboard keyboard;

// --- 5. Display ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// --- 6. IR Setup ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
#define RAW_BUFFER_LENGTH 750 

// --- 7. NFC Setup ---
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0xB1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 8. Sub-GHz Setup ---
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
#define MAX_PULSES 1024
volatile unsigned long pulseDurations[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;
float currentSubGhzFreq = 433.92;
float frequenciesToScan[] = {315.0, 433.92, 868.0, 915.0};
int numFrequencies = 4;

// --- 9. iButton Setup ---
OneWire ds(IBUTTON_PIN); 

// --- 10. WiFi Setup (වෙනස් කලා) ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; // Attack/Defend target
int targetChannel = 1;  // Attack/Defend channel
volatile bool g_deauthDetected = false; // <-- අලුත් "Shield" flag එක

// --- 11. Bluetooth Setup ---
BLEScan* pBLEScan;
BLEAdvertising* pAdvertising; 
String scannedBTDevices[30];
int btDeviceCount = 0;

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

// --- 12. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO", "Settings"};
int totalMenuItems = 9; 
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) {
  if (g_vibrationEnabled) {
    digitalWrite(VIBRA_MOTOR_PIN, HIGH);
    delay(duration);
    digitalWrite(VIBRA_MOTOR_PIN, LOW);
  }
}

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v16 - The Shield)"); // <-- Version වෙනස් කලා
  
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

  if (!SD.begin(SD_CS)) {
    u8g2.drawStr(0, 40, "SD Card Failed!"); u8g2.sendBuffer(); while (1); 
  }
  u8g2.drawStr(0, 40, "SD Card OK!"); u8g2.sendBuffer();

  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin();
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  // --- WiFi & BT Setup (වෙනස් කලා) ---
  // WiFi init එක App එක ඇතුලට ගෙනියනවා, මොකද "sniffer" mode එකට
  // default STA mode එක disturb.
  // WiFi.mode(WIFI_STA); WiFi.disconnect(); 
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); pBLEScan->setInterval(100); pBLEScan->setWindow(99); 
  pAdvertising = BLEDevice::getAdvertising(); 
  
  delay(1500); 
  drawMenu();
}

// --- 15. LOOP ---
void loop() {
  checkButtons();
}

// --- 16. Main Menu ---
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

// --- 17. Main Menu Buttons ---
void checkButtons() {
  if (digitalRead(BTN_DOWN) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem + 1) % totalMenuItems;
    drawMenu(); 
    delay(200);
  }
  if (digitalRead(BTN_UP) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem - 1 + totalMenuItems) % totalMenuItems;
    drawMenu(); 
    delay(200);
  }
  if (digitalRead(BTN_OK) == LOW) {
    playVibration(60);
    delay(200);
    switch (currentMenuItem) {
      case 0: runSubGhzApp(); break; 
      case 1: runNFCApp(); break;
      case 2: runInfraredApp(); break;
      case 3: runIButtonApp(); break;
      case 4: runWiFiApp(); break; // <-- මේක දැන් "Shield" එකත් එක්ක
      case 5: runBluetoothApp(); break;
      case 6: runBadUSBApp(); break; 
      case 7: runGPIOApp(); break;
      case 8: runSettingsApp(); break;
    }
    drawMenu();
  }
}

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v15 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v15 code ... */ }


// -----------------------------------------------------------------
// ----------------- WIFI APP (Shield Update) ----------------------
// -----------------------------------------------------------------

// --- WiFi Menu (වෙනස් කලා) ---
const char* wifiMenu[] = {"Scan Networks", "Beacon Spam", "Deauth Attack", "Defensive Tools", "Back"};
int wifiMenuIndex = 0;
int totalWifiMenuItems = 5; // 5ට වෙනස් කලා

void runWiFiApp() {
  // WiFi init එක මෙතන කරනවා
  WiFi.mode(WIFI_STA); 
  WiFi.disconnect(); 
  delay(100);

  wifiMenuIndex = 0; 
  drawWiFiMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      wifiMenuIndex = (wifiMenuIndex + 1) % totalWifiMenuItems;
      drawWiFiMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      wifiMenuIndex = (wifiMenuIndex - 1 + totalWifiMenuItems) % totalWifiMenuItems;
      drawWiFiMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      delay(200); 
      switch (wifiMenuIndex) {
        case 0: scanWiFiNetworks(false); break; // false = Just scanning
        case 1: runBeaconSpam(); break;
        case 2: runDeauthAttack(); break;
        case 3: runDefensiveTools(); break; // <-- අලුත්ම "Shield" menu
        case 4: 
          esp_wifi_set_promiscuous(false); // Sniffer off
          WiFi.mode(WIFI_OFF); // WiFi off කරලා යනවා
          return;
      }
      drawWiFiMenu(); 
    }
  }
}

// WiFi Menu (වෙනස් කලා)
void drawWiFiMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- WiFi (GOAT King) ---"); y += 16;
  for (int i = 0; i < totalWifiMenuItems; i++) { 
    if (i == wifiMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, wifiMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, wifiMenu[i]); 
    } 
    y += 12; // Spacing
  }
  u8g2.sendBuffer();
}

// --- අලුත්ම Defensive Tools Menu ---
const char* defenseMenu[] = {"Deauth Detector", "Back"};
int defenseMenuIndex = 0;
int totalDefenseMenuItems = 2;

void runDefensiveTools() {
  defenseMenuIndex = 0;
  while(true) {
    // Menu අඳිනවා
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    int y = 12; 
    u8g2.drawStr(0, y, "--- Defensive Tools ---"); y += 16;
    for (int i = 0; i < totalDefenseMenuItems; i++) { 
      if (i == defenseMenuIndex) { 
        u8g2.drawRBox(0, y - 10, 128, 12, 2); 
        u8g2.setDrawColor(0); 
        u8g2.drawStr(4, y, defenseMenu[i]); 
        u8g2.setDrawColor(1); 
      } else { 
        u8g2.drawStr(4, y, defenseMenu[i]); 
      } 
      y += 12; 
    }
    u8g2.sendBuffer();
    
    // Button check
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); defenseMenuIndex = (defenseMenuIndex + 1) % totalDefenseMenuItems; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); defenseMenuIndex = (defenseMenuIndex - 1 + totalDefenseMenuItems) % totalDefenseMenuItems; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60); 
      delay(200); 
      switch (defenseMenuIndex) {
        case 0: runDeauthDetector(); break;
        case 1: return;
      }
    }
  }
}

// --- 802.11 Packet Structures (Deauth Detector එකට) ---
// (v15 code එකේ තිබ්බ ඒවාමයි, global වලට ගත්තා)
typedef struct { 
  uint16_t frame_ctrl; uint16_t duration; uint8_t da[6]; uint8_t sa[6]; uint8_t bssid[6]; uint16_t seq_ctrl; 
} wifi_ieee80211_mac_hdr_t;

typedef struct {
  wifi_ieee80211_mac_hdr_t hdr;
  uint8_t payload[0];
} wifi_ieee80211_packet_t;

// --- අලුත්ම "Sniffer" Callback Function ---
// (Deauth packet එකක් ආවොත් මේක run වෙනවා)
void wifi_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return; // Management packets විතරයි

  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  wifi_ieee80211_packet_t* ipkt = (wifi_ieee80211_packet_t*)pkt->payload;
  wifi_ieee80211_mac_hdr_t* hdr = &ipkt->hdr;

  uint16_t frame_ctrl = hdr->frame_ctrl;
  uint8_t packetType = (frame_ctrl & 0b0000000000001100) >> 2;
  uint8_t packetSubtype = (frame_ctrl & 0b0000000011110000) >> 4;

  // Management (0) සහ Deauthentication (12) ද?
  if (packetType == 0 && packetSubtype == 0x0C) {
    // ඔව්! Deauth packet එකක්!
    // ඒක අපි "watch" කරන network (BSSID) එකේද?
    if (memcmp(hdr->addr3, targetBSSID, 6) == 0) {
      g_deauthDetected = true; // Flag එක set කරනවා!
    }
  }
}

// --- අලුත්ම "Deauth Detector" Function එක ---
void runDeauthDetector() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Select Network"); 
  u8g2.drawStr(0, 30, "to Protect..."); 
  u8g2.sendBuffer();
  delay(1000);

  // 1. Network එක select කරගන්න scanner එක පාවිච්චි කරනවා
  if (!scanWiFiNetworks(true)) { // true = Target Selection Mode
    return; // Scan cancel කරොත් back වෙනවා
  }

  // Target BSSID සහ Channel දැන් `targetBSSID` සහ `targetChannel` වල තියෙනවා
  g_deauthDetected = false;

  // 2. Sniffer (Promiscuous) Mode on කරනවා
  esp_wifi_set_promiscuous(false);
  esp_wifi_stop();
  delay(100);
  esp_wifi_start();
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(targetChannel, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous_rx_cb(wifi_sniffer_cb); // Callback එක register කරනවා

  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "PROTECTING..."); 
  String netStr = "Net: " + scannedNetworks[0].substring(0, 15); // (HACK: selected network)
  u8g2.drawStr(0, 30, netStr.c_str()); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 45, "Listening for Deauth...");
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();

  // 3. Deauth එනකල් loop එකේ බලන් ඉන්නවා
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      delay(200); 
      esp_wifi_set_promiscuous(false); // Sniffer off
      esp_wifi_stop();
      delay(100);
      esp_wifi_start(); // Normal mode
      return; 
    }

    if (g_deauthDetected) {
      // හප්පේ! අහුවුනා!
      g_deauthDetected = false; // Flag reset
      
      u8g2.clearBuffer(); 
      u8g2.setFont(u8g2_font_ncenB10_tr); 
      u8g2.drawStr(0, 20, "WARNING!"); 
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 45, "DEAUTH ATTACK"); 
      u8g2.drawStr(0, 60, "DETECTED!"); 
      u8g2.sendBuffer();
      
      playVibration(500); // ලොකු Vibe එකක්
      delay(3000); // තත්පර 3ක් warning එක පෙන්නනවා

      // ආයෙත් "Protecting" screen එකට යනවා
      u8g2.clearBuffer(); 
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 15, "PROTECTING..."); 
      u8g2.drawStr(0, 30, netStr.c_str()); 
      u8g2.setFont(u8g2_font_profont10_mf); 
      u8g2.drawStr(0, 45, "Listening for Deauth...");
      u8g2.drawStr(0, 64, "Press Left to Stop"); 
      u8g2.sendBuffer();
    }
    
    delay(50); // CPU එකට පොඩි rest එකක්
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v15 code එකේ Settings, GPIO, BadUSB,
// Bluetooth (GOAT), iButton (GOAT), Sub-GHz (GOAT), NFC (GOAT) 
// සහ Infrared (GOAT) App code ඔක්කොම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v15
//  into this space.)
// -----------------------------------------------------------------