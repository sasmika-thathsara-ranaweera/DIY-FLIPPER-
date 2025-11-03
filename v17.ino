/*
  DIY Flipper - "GOAT King" v17 - The Shield (BLE Tracker Detector)
  - විස්තරය: Bluetooth App එකට "Defensive Tools" add කිරීම.
    - "Tracker Detector" (Anti-Stalking) tool එක add කලා.
    - "Whitelist Manager" එකක් add කලා (SD Card එකේ).
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card & CC101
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
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0B1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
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

// --- 10. WiFi Setup ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; 
int targetChannel = 1;  
volatile bool g_deauthDetected = false; 

// --- 11. Bluetooth Setup (වෙනස් කලා) ---
BLEScan* pBLEScan;
BLEAdvertising* pAdvertising; 
String scannedBTDevices[30]; // General scanner list
int btDeviceCount = 0;

// -- Tracker Detector Globals (අලුත්ම) --
#define MAX_WHITELIST 20
#define MAX_SUSPECTS 30
String g_bleWhitelist[MAX_WHITELIST];
int g_whitelistCount = 0;
struct SuspectTracker {
  String id;
  int count;
};
SuspectTracker g_suspects[MAX_SUSPECTS];
int g_suspectCount = 0;
volatile bool g_trackerDetected = false;

// Tracker Detector Callback (අලුත්ම)
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
      if (!advertisedDevice.haveManufacturerData()) return;

      std::string data = advertisedDevice.getManufacturerData();
      uint8_t* rawData = (uint8_t*)data.data();
      int len = data.length();
      
      String trackerID = "";
      String trackerType = "";

      // Check Apple Find My (AirTag)
      if (len == 27 && rawData[0] == 0x4C && rawData[1] == 0x00 && rawData[2] == 0x12 && rawData[3] == 0x19) {
        trackerType = "AirTag";
        // 3rd byte of MAC address as part of ID
        trackerID = advertisedDevice.getAddress().toString().c_str();
        trackerID = trackerID.substring(9, 11); 
      }
      
      // Check Samsung SmartTag
      if (len > 8 && rawData[0] == 0x75 && rawData[1] == 0x00) {
        trackerType = "SmartTag";
        // 3rd byte of MAC address as part of ID
        trackerID = advertisedDevice.getAddress().toString().c_str();
        trackerID = trackerID.substring(9, 11);
      }

      if (trackerID == "") return; // Tracker එකක් නෙවෙයි

      // Whitelist එකේ තියෙනවද?
      bool isWhitelisted = false;
      for (int i = 0; i < g_whitelistCount; i++) {
        if (g_bleWhitelist[i].indexOf(trackerID) != -1) {
          isWhitelisted = true;
          break;
        }
      }

      if (isWhitelisted) return; // අපේ tracker එකක්, ignore.

      // Whitelist එකේ නෑ! Suspect කෙනෙක්.
      bool suspectFound = false;
      for (int i = 0; i < g_suspectCount; i++) {
        if (g_suspects[i].id == trackerID) {
          g_suspects[i].count++;
          suspectFound = true;
          // Threshold එක pass කරාද?
          if (g_suspects[i].count > 10) { // 10 වතාවකට වඩා ළඟ තිබ්බොත්
            g_trackerDetected = true; // Flag එක set කරනවා!
          }
          break;
        }
      }

      // අලුත් suspect කෙනෙක්
      if (!suspectFound && g_suspectCount < MAX_SUSPECTS) {
        g_suspects[g_suspectCount].id = trackerID;
        g_suspects[g_suspectCount].count = 1;
        g_suspectCount++;
      }
    }
};

// General Scanner Callback (පරණ එක)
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

// --- 14. SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v17 - BLE Shield)"); // <-- Version වෙනස් කලා
  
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
  
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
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
      case 4: runWiFiApp(); break; 
      case 5: runBluetoothApp(); break; // <-- මේක දැන් "Shield" එකත් එක්ක
      case 6: runBadUSBApp(); break; 
      case 7: runGPIOApp(); break;
      case 8: runSettingsApp(); break;
    }
    drawMenu();
  }
}

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v16 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v16 code ... */ }


// -----------------------------------------------------------------
// ----------------- BLUETOOTH APP (Shield Update) -----------------
// -----------------------------------------------------------------

// --- Menu (වෙනස් කලා) ---
const char* bluetoothMenu[] = {"Scan BLE Devices", "BLE Spam Attack", "Defensive Tools", "Back"};
int bluetoothMenuIndex = 0;
int totalBluetoothMenuItems = 4; // 4ට වෙනස් කලා

void runBluetoothApp() {
  bluetoothMenuIndex = 0; 
  drawBluetoothMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      bluetoothMenuIndex = (bluetoothMenuIndex + 1) % totalBluetoothMenuItems;
      drawBluetoothMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      bluetoothMenuIndex = (bluetoothMenuIndex - 1 + totalBluetoothMenuItems) % totalBluetoothMenuItems;
      drawBluetoothMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      delay(200); 
      switch (bluetoothMenuIndex) {
        case 0: scanBluetoothDevices(); break;
        case 1: runBLESpam(); break; 
        case 2: runBLEDefensiveTools(); break; // <-- අලුත්ම "Shield" menu
        case 3: 
          pBLEScan->stop();
          pAdvertising->stop();
          return;
      }
      drawBluetoothMenu(); 
    }
  }
}

// Menu (වෙනස් කලා)
void drawBluetoothMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- Bluetooth (King) ---"); y += 16;
  for (int i = 0; i < totalBluetoothMenuItems; i++) { 
    if (i == bluetoothMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, bluetoothMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, bluetoothMenu[i]); 
    } 
    y += 12; // Spacing
  }
  u8g2.sendBuffer();
}

// Scan (වෙනස් කලා - callback වෙනස් කරනවා)
void scanBluetoothDevices() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 30, "Scanning... (10s)"); 
  u8g2.sendBuffer();
  
  btDeviceCount = 0; 
  // General Scanner Callback එක set කරනවා
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->start(10, false); 
  pBLEScan->clearResults();
  
  if (btDeviceCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No devices found!"); u8g2.sendBuffer(); delay(1500); return; }
  
  int currentDevice = 0;
  while(true) {
    u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- BLE Devices ---");
    for (int i = 0; i < 4; i++) {
      int fileIndex = currentDevice - (currentDevice % 4) + i;
      if (fileIndex < btDeviceCount) {
        if (fileIndex == currentDevice) {
          u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*12)+30, scannedBTDevices[fileIndex].c_str()); u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*12)+30, scannedBTDevices[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Press Left to Back"); u8g2.sendBuffer();
    
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentDevice = (currentDevice + 1) % btDeviceCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentDevice = (currentDevice - 1 + btDeviceCount) % btDeviceCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
  }
}

// BLE Spam (වෙනසක් නෑ)
void runBLESpam() { /* ... v15 code ... */ }


// --- අලුත්ම BLE Defensive Tools Menu ---
const char* bleDefenseMenu[] = {"Tracker Detector", "Whitelist Manager", "Back"};
int bleDefenseMenuIndex = 0;
int totalBleDefenseMenuItems = 3;

void runBLEDefensiveTools() {
  bleDefenseMenuIndex = 0;
  while(true) {
    // Menu අඳිනවා
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    int y = 12; 
    u8g2.drawStr(0, y, "--- BLE Defensive ---"); y += 16;
    for (int i = 0; i < totalBleDefenseMenuItems; i++) { 
      if (i == bleDefenseMenuIndex) { 
        u8g2.drawRBox(0, y - 10, 128, 12, 2); 
        u8g2.setDrawColor(0); 
        u8g2.drawStr(4, y, bleDefenseMenu[i]); 
        u8g2.setDrawColor(1); 
      } else { 
        u8g2.drawStr(4, y, bleDefenseMenu[i]); 
      } 
      y += 12; 
    }
    u8g2.sendBuffer();
    
    // Button check
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); bleDefenseMenuIndex = (bleDefenseMenuIndex + 1) % totalBleDefenseMenuItems; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); bleDefenseMenuIndex = (bleDefenseMenuIndex - 1 + totalBleDefenseMenuItems) % totalBleDefenseMenuItems; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60); 
      delay(200); 
      switch (bleDefenseMenuIndex) {
        case 0: runBLETrackerDetector(); break;
        case 1: runBLEWhitelistManager(); break;
        case 2: return;
      }
      drawBluetoothMenu(); // Back to main BLE menu
    }
  }
}

// --- අලුත්ම Whitelist Manager Function ---
void runBLEWhitelistManager() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 30, "Scanning for Trackers..."); 
  u8g2.drawStr(0, 45, "(Bring yours close)"); 
  u8g2.sendBuffer();
  
  btDeviceCount = 0;
  // Tracker Detector Callback එක පාවිච්චි කරලා, trackers විතරක් scan කරනවා
  pBLEScan->setAdvertisedDeviceCallbacks(new TrackerDetectorCallbacks());
  pBLEScan->start(10, false); 
  pBLEScan->clearResults();
  
  // Suspects list එක trackers list එක විදියට copy කරගන්නවා
  for (int i = 0; i < g_suspectCount; i++) {
    scannedBTDevices[i] = "Tracker ID: " + g_suspects[i].id;
  }
  btDeviceCount = g_suspectCount;
  
  if (btDeviceCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No trackers found!"); u8g2.sendBuffer(); delay(1500); return; }
  
  int currentDevice = 0;
  while(true) {
    u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Whitelist a Tracker ---");
    for (int i = 0; i < 4; i++) {
      int fileIndex = currentDevice - (currentDevice % 4) + i;
      if (fileIndex < btDeviceCount) {
        if (fileIndex == currentDevice) {
          u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*12)+30, scannedBTDevices[fileIndex].c_str()); u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*12)+30, scannedBTDevices[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Whitelist, Left=Back"); u8g2.sendBuffer();
    
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentDevice = (currentDevice + 1) % btDeviceCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentDevice = (currentDevice - 1 + btDeviceCount) % btDeviceCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    
    if (digitalRead(BTN_OK) == LOW) {
      playVibration(60);
      String trackerID = scannedBTDevices[currentDevice].substring(12); // "Tracker ID: " අයින් කරනවා
      
      // SD Card එකේ save කරනවා
      File file = SD.open("/ble_whitelist.txt", FILE_APPEND);
      if (file) {
        file.println(trackerID);
        file.close();
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); 
        u8g2.drawStr(0, 30, "Whitelisted!"); 
        u8g2.drawStr(0, 45, trackerID.c_str()); 
        u8g2.sendBuffer();
      } else {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); 
        u8g2.drawStr(0, 30, "Whitelist Save Failed!"); 
        u8g2.sendBuffer();
      }
      delay(1500);
      return;
    }
  }
}

// --- අලුත්ම Tracker Detector Function එක ---
void runBLETrackerDetector() {
  g_trackerDetected = false;
  g_suspectCount = 0;
  g_whitelistCount = 0;

  // 1. Whitelist එක SD card එකෙන් load කරනවා
  File file = SD.open("/ble_whitelist.txt");
  if (file) {
    while (file.available() && g_whitelistCount < MAX_WHITELIST) {
      g_bleWhitelist[g_whitelistCount] = file.readStringUntil('\n');
      g_bleWhitelist[g_whitelistCount].trim();
      g_whitelistCount++;
    }
    file.close();
  }
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "PROTECTING..."); 
  u8g2.drawStr(0, 30, "Scanning for unknown"); 
  u8g2.drawStr(0, 45, "trackers..."); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();
  
  // 2. Tracker Detector Callback එක set කරනවා
  pBLEScan->setAdvertisedDeviceCallbacks(new TrackerDetectorCallbacks());
  pBLEScan->start(0, false); // Continuous scan (0)

  // 3. Alert එනකල් බලන් ඉන්නවා
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      pBLEScan->stop();
      delay(200); 
      return; 
    }

    if (g_trackerDetected) {
      // හප්පේ! අහුවුනා!
      g_trackerDetected = false; // Flag reset
      
      u8g2.clearBuffer(); 
      u8g2.setFont(u8g2_font_ncenB10_tr); 
      u8g2.drawStr(0, 20, "WARNING!"); 
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 45, "UNKNOWN TRACKER"); 
      u8g2.drawStr(0, 60, "DETECTED NEARBY!"); 
      u8g2.sendBuffer();
      
      playVibration(500); // ලොකු Vibe එකක්
      delay(3000); // තත්පර 3ක් warning එක පෙන්නනවා
      
      // Suspects list clear කරලා, ආයෙත් scan කරනවා
      g_suspectCount = 0;

      // ආයෙත් "Protecting" screen එකට යනවා
      u8g2.clearBuffer(); 
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 15, "PROTECTING..."); 
      u8g2.drawStr(0, 30, "Scanning for unknown"); 
      u8g2.drawStr(0, 45, "trackers..."); 
      u8g2.setFont(u8g2_font_profont10_mf); 
      u8g2.drawStr(0, 64, "Press Left to Stop"); 
      u8g2.sendBuffer();
    }
    
    delay(50); 
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v16 code එකේ Settings, GPIO, BadUSB,
// WiFi (Shield), iButton (GOAT), Sub-GHz (GOAT), NFC (GOAT) 
// සහ Infrared (GOAT) App code ඔක්කොම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v16
//  into this space.)
// -----------------------------------------------------------------