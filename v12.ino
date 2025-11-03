/*
  DIY Flipper - "GOAT Level" v12 - FINAL VERSION
  - විස්තරය: ව්‍යාපෘතිය සම්පූර්ණ කිරීම.
    - Settings App (Vibration On/Off) සහ "Preferences" (Flash memory) එකතු කිරීම.
    - Button වලට Haptic Feedback (Vibration) එකතු කිරීම.
    - Flipper-style GPIO Tester App එකක් එකතු කිරීම.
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
#include <Preferences.h>      // Settings (අලුත්ම)

// --- 2. Pin Map එක (අන්තිම එක) ---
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
#define VIBRA_MOTOR_PIN 16 // <-- Vibration Motor

// --- 3. Global Settings (අලුත්) ---
Preferences preferences; // Flash memory
bool g_vibrationEnabled = true;

// --- 4. BadUSB Setup ---
USBHIDKeyboard keyboard;

// --- 5. Display ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// --- 6. IR Setup ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
decode_results results; 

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

// --- 11. Bluetooth Setup ---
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

// --- 12. Main Menu (අලුත්) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO", "Settings"};
int totalMenuItems = 9; // <-- 9ට වෙනස් කලා
int currentMenuItem = 0;

// --- 13. Vibration Function (අලුත්) ---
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
  Serial.println("\nDIY Flipper Booting (v12 - FINAL)");
  
  // Settings (Preferences) Load කරනවා
  preferences.begin("diy-flipper", false);
  g_vibrationEnabled = preferences.getBool("vibration", true); // Default 'true'
  
  pinMode(VIBRA_MOTOR_PIN, OUTPUT);
  digitalWrite(VIBRA_MOTOR_PIN, LOW);
  playVibration(200); // Bootup Vibration!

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

  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK); IrSender.begin(); 
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  pinMode(IBUTTON_PIN, INPUT_PULLUP); 
  WiFi.mode(WIFI_STA); WiFi.disconnect();   
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); pBLEScan->setInterval(100); pBLEScan->setWindow(99); 
  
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

// --- 17. Main Menu Buttons (වෙනස් කලා) ---
// Haptic Feedback (Vibration) add කලා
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
      case 5: runBluetoothApp(); break;
      case 6: runBadUSBApp(); break; 
      case 7: runGPIOApp(); break;     // <-- අලුතෙන් add කලේ
      case 8: runSettingsApp(); break; // <-- අලුතෙන් add කලේ
    }
    drawMenu();
  }
}

// --- 18. Boot Screen & Temp Screen ---
// (වෙනසක් නෑ)

void drawBootScreen() { /* ... (පරණ code එක) ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... (පරණ code එක) ... */ }


// -----------------------------------------------------------------
// -------------------- SETTINGS APP (අලුත්ම) --------------------
// -----------------------------------------------------------------

void runSettingsApp() {
  int settingsMenuIndex = 0;
  
  while(true) {
    // Menu අඳිනවා
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    int y = 12; 
    u8g2.drawStr(0, y, "--- Settings ---"); y += 16;
    
    // 1. Vibration Setting
    String vibraSetting = "Vibration: ";
    vibraSetting += g_vibrationEnabled ? "[ON]" : "[OFF]";
    if (settingsMenuIndex == 0) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, vibraSetting.c_str()); u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, vibraSetting.c_str());
    }
    y += 14;
    
    // 2. Back Button
    if (settingsMenuIndex == 1) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, "Back"); u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, "Back");
    }

    u8g2.sendBuffer();

    // Button check
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      settingsMenuIndex = (settingsMenuIndex + 1) % 2;
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      settingsMenuIndex = (settingsMenuIndex - 1 + 2) % 2;
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) {
      playVibration(60);
      delay(200);
      if (settingsMenuIndex == 0) { // Toggle Vibration
        g_vibrationEnabled = !g_vibrationEnabled;
        // Flash memory එකේ save කරනවා
        preferences.putBool("vibration", g_vibrationEnabled);
        if(g_vibrationEnabled) playVibration(100); // On කරා නම් test එකක්
      } else if (settingsMenuIndex == 1) {
        return; // Back
      }
    }
  }
}


// -----------------------------------------------------------------
// -------------------- GPIO APP (අලුත්ම) -----------------------
// -----------------------------------------------------------------

int gpio_selectedPin = 0;
int gpio_selectedMode = 0; // 0=IN, 1=IN_PULLUP, 2=OUT, 3=ANALOG
const char* gpio_modeNames[] = {"INPUT", "IN_PULLUP", "OUTPUT", "ANALOG"};
bool gpio_outputState = LOW;

// ESP32-S3 එකේ valid pins (අපේ pins ඇර)
// 0, 17, 18, 19, 20, 21, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48
int validGPIOs[] = {0, 19, 20, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48};
int numValidGPIOs = 17;
int gpio_pinIndex = 0;

void runGPIOApp() {
  gpio_pinIndex = 0;
  gpio_selectedPin = validGPIOs[gpio_pinIndex];
  gpio_selectedMode = 0;
  
  while(true) {
    // Pin එක set කරනවා
    gpio_selectedPin = validGPIOs[gpio_pinIndex];
    if (gpio_selectedMode == 0) pinMode(gpio_selectedPin, INPUT);
    else if (gpio_selectedMode == 1) pinMode(gpio_selectedPin, INPUT_PULLUP);
    else if (gpio_selectedMode == 2) pinMode(gpio_selectedPin, OUTPUT);
    else if (gpio_selectedMode == 3) pinMode(gpio_selectedPin, ANALOG);
    
    // Screen අඳිනවා
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    
    // 1. Pin
    String pinStr = "Pin: [GPIO " + String(gpio_selectedPin) + "]";
    u8g2.drawStr(0, 12, pinStr.c_str());
    
    // 2. Mode
    String modeStr = "Mode: [" + String(gpio_modeNames[gpio_selectedMode]) + "]";
    u8g2.drawStr(0, 26, modeStr.c_str());

    // 3. Value
    String valStr = "Value: ";
    if (gpio_selectedMode < 2) { // Digital Read
      valStr += digitalRead(gpio_selectedPin) ? "HIGH" : "LOW";
    } else if (gpio_selectedMode == 3) { // Analog Read
      valStr += String(analogRead(gpio_selectedPin));
    } else { // Output
      valStr += "N/A";
    }
    u8g2.drawStr(0, 40, valStr.c_str());

    // 4. Output State (Output mode එකේ නම්)
    if (gpio_selectedMode == 2) {
      String outStr = "Set: [";
      outStr += gpio_outputState ? "HIGH" : "LOW";
      outStr += "]";
      u8g2.drawStr(0, 54, outStr.c_str());
      digitalWrite(gpio_selectedPin, gpio_outputState);
    }
    
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 64, "U/D=Pin, L/R=Mode, OK=Write");
    u8g2.sendBuffer();

    // Button check
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      gpio_pinIndex = (gpio_pinIndex + 1) % numValidGPIOs;
      delay(150);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      gpio_pinIndex = (gpio_pinIndex - 1 + numValidGPIOs) % numValidGPIOs;
      delay(150);
    }
    if (digitalRead(BTN_RIGHT) == LOW) {
      playVibration(40);
      gpio_selectedMode = (gpio_selectedMode + 1) % 4; // 4 modes
      delay(200);
    }
    if (digitalRead(BTN_LEFT) == LOW) {
      playVibration(40);
      gpio_selectedMode = (gpio_selectedMode - 1 + 4) % 4;
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) {
      playVibration(60);
      if (gpio_selectedMode == 2) { // Output mode එකේදී විතරක් OK වැඩ
        gpio_outputState = !gpio_outputState; // Toggle
      } else {
        return; // අනිත් mode වලදී "OK" = "Back"
      }
      delay(200);
    }
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ BadUSB, Bluetooth, WiFi (GOAT), iButton, 
// Sub-GHz (GOAT), NFC (GOAT), සහ Infrared App code 
// ඔක්කොම සම්පූර්ණයෙන්ම copy-paste කරන්න)
//
// උදාහරණයක් විදියට:
//
// void runBadUSBApp() { ... (පරණ code එක) ... }
// void drawBadUSBMenu() { ... (පරණ code එක) ... }
// ... (BadUSB අනිත් functions) ...
//
// void runBluetoothApp() { ... (පරණ code එක) ... }
// ... (Bluetooth අනිත් functions) ...
//
// void runWiFiApp() { ... (පරණ code එක) ... }
// ... (WiFi (GOAT) අනිත් functions) ...
//
// void runIButtonApp() { ... (පරණ code එක) ... }
// ... (iButton අනිත් functions) ...
//
// void runSubGhzApp() { ... (පරණ code එක) ... }
// ... (SubGHz (GOAT) අනිත් functions) ...
//
// void runNFCApp() { ... (පරණ code එක) ... }
// ... (NFC (GOAT) අනිත් functions) ...
//
// void runInfraredApp() { ... (පරණ code එක) ... }
// ... (Infrared අනිත් functions) ...
//

// (මම code එක ngắn gọn (concise) වෙන්න, පරණ functions
// ටික ආයේ copy-paste කරන්නේ නැතුව ඉන්නම්,
// ඒත් ඔයා upload කරනකොට පරණ code එකේ ඒ 
// functions ඔක්කොම මේ අලුත් file එකට දාන්න ඕන!)

// -----------------------------------------------------------------
// -------------------- (පරණ functions ටික මෙතනින්) ---------------
// -----------------------------------------------------------------
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v11
//  (runSubGhzApp, runNFCApp, runInfraredApp, runIButtonApp,
//  runWiFiApp, runBluetoothApp, runBadUSBApp,
//  and all their helper functions)
//  into this space.)
// -----------------------------------------------------------------