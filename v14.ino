/*
  DIY Flipper - "Ultimate GOAT" v14 - Advanced iButton (Emulation)
  - විස්තරය: iButton App එක "GOAT Level" කිරීම.
    - "Emulate Key" function එක add කලා.
    - මේක timing-critical වැඩක් නිසා, අපි GPIO pin එක manual
      control කරන low-level functions (`oneWire...`) add කලා.
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card & CC1101
#include <SD.h>               // SD Card
#include <IRremote.h>         // Infrared
#include <Adafruit_PN532.h>   // NFC
#include <RadioLib.h>         // Sub-GHz
#include <OneWire.h>          // iButton (Read/Save වලට විතරයි)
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
OneWire ds(IBUTTON_PIN); // Read/Save වලට විතරයි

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
  Serial.println("\nDIY Flipper Booting (v14 - Ultimate iButton)");
  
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
  
  //pinMode(IBUTTON_PIN, INPUT_PULLUP); // `ds.begin()` එකෙන් මේක කරනවා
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
      case 3: runIButtonApp(); break; // <-- මේක දැන් "Ultimate GOAT"
      case 4: runWiFiApp(); break; 
      case 5: runBluetoothApp(); break;
      case 6: runBadUSBApp(); break; 
      case 7: runGPIOApp(); break;
      case 8: runSettingsApp(); break;
    }
    drawMenu();
  }
}

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v13 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v13 code ... */ }


// -----------------------------------------------------------------
// ----------------- IBUTTON APP (Ultimate GOAT) -------------------
// -----------------------------------------------------------------

// --- අලුත් Low-Level Emulation Functions ---
// මේවා "interrupts" disable කරලා, timing-critical විදියට වැඩ කරන්නේ

// Pin එක manual control කරන්න
void oneWireSetPinMode(uint8_t mode) {
  pinMode(IBUTTON_PIN, mode);
}
void oneWireWrite(uint8_t val) {
  digitalWrite(IBUTTON_PIN, val);
}
int oneWireRead() {
  return digitalRead(IBUTTON_PIN);
}

// Master (Reader) එකෙන් "Reset" pulse එනකල් බලන් ඉන්නවා
bool oneWireResetWait() {
  bool present = false;
  noInterrupts(); // --- CRITICAL TIMING START ---
  
  oneWireSetPinMode(INPUT_PULLUP); // Line එක release කරලා අහන් ඉන්නවා
  while(oneWireRead() == 1); // Master line LOW කරනකල් බලන් ඉන්නවා
  
  // Master line LOW කරා. ඒක "Reset" pulse එකක්ද කියලා බලනවා
  // (480us ට වඩා LOW තියෙන්න ඕන)
  unsigned long t1 = micros();
  while(oneWireRead() == 0);
  unsigned long t2 = micros();
  
  if ((t2 - t1) > 480) { // 480us
    // Reset pulse හරි!
    present = true;
  }
  
  interrupts(); // --- CRITICAL TIMING END ---
  
  // Master line එක release කරාම (HIGH) ටිකක් බලන් ඉන්නවා
  if (present) {
    delayMicroseconds(60); // 60us
  }
  
  return present;
}

// "Presence" (මම ඉන්නවා) pulse එක යවනවා
void oneWirePresence() {
  noInterrupts(); // --- CRITICAL TIMING START ---
  
  oneWireSetPinMode(OUTPUT);
  oneWireWrite(LOW); // Line LOW කරනවා
  delayMicroseconds(100); // 100us
  oneWireSetPinMode(INPUT_PULLUP); // Line release කරනවා
  
  interrupts(); // --- CRITICAL TIMING END ---
}

// Master ගෙන් bit එකක් "Read" කරනවා
bool oneWireReadBit() {
  bool bit;
  noInterrupts(); // --- CRITICAL TIMING START ---
  
  oneWireSetPinMode(OUTPUT);
  oneWireWrite(LOW); // Line LOW කරනවා
  delayMicroseconds(2); // 2us
  oneWireSetPinMode(INPUT_PULLUP); // Line release කරලා අහන් ඉන්නවා
  delayMicroseconds(8); // 8us
  bit = oneWireRead(); // Master HIGH (1) ද LOW (0) ද කියලා බලනවා
  delayMicroseconds(50); // Time slot එක (60us) ඉවර වෙනකල් බලන් ඉන්නවා
  
  interrupts(); // --- CRITICAL TIMING END ---
  return bit;
}

// Master ට bit එකක් "Write" කරනවා
void oneWireWriteBit(bool bit) {
  noInterrupts(); // --- CRITICAL TIMING START ---
  
  oneWireSetPinMode(OUTPUT);
  oneWireWrite(LOW); // Line LOW කරනවා
  
  if(bit) { // Write "1"
    delayMicroseconds(6); // 6us
    oneWireSetPinMode(INPUT_PULLUP); // Line release කරනවා
    delayMicroseconds(64); // Time slot එක ඉවර වෙනකල්
  } else { // Write "0"
    delayMicroseconds(60); // 60us
    oneWireSetPinMode(INPUT_PULLUP); // Line release කරනවා
    delayMicroseconds(10); // Recovery
  }
  
  interrupts(); // --- CRITICAL TIMING END ---
}

// Byte (bits 8) එකක් read කරනවා
uint8_t oneWireReadByte() {
  uint8_t byte = 0;
  for (uint8_t i = 0; i < 8; i++) {
    if (oneWireReadBit()) {
      byte |= (1 << i);
    }
  }
  return byte;
}

// Byte (bits 8) එකක් write කරනවා
void oneWireWriteByte(uint8_t byte) {
  for (uint8_t i = 0; i < 8; i++) {
    oneWireWriteBit(bitRead(byte, i));
  }
}

// --- iButton App Menu එක (වෙනස් කලා) ---
const char* iButtonMenu[] = {"Read Key", "Saved Keys", "Emulate Key", "Back"};
int iButtonMenuIndex = 0;
int totalIButtonMenuItems = 4; // 4ට වෙනස් කලා

void runIButtonApp() {
  iButtonMenuIndex = 0; 
  drawIButtonMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      iButtonMenuIndex = (iButtonMenuIndex + 1) % totalIButtonMenuItems;
      drawIButtonMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      iButtonMenuIndex = (iButtonMenuIndex - 1 + totalIButtonMenuItems) % totalIButtonMenuItems;
      drawIButtonMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      delay(200); 
      switch (iButtonMenuIndex) {
        case 0: readIButtonKey(); break;
        case 1: browseIButtonKeys(false); break; // false = View
        case 2: browseIButtonKeys(true);  break; // true = Emulate
        case 3: return;
      }
      drawIButtonMenu(); 
    }
  }
}

// Menu එක update කලා
void drawIButtonMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- iButton (Ultimate) ---"); y += 16;
  for (int i = 0; i < totalIButtonMenuItems; i++) { 
    if (i == iButtonMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, iButtonMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, iButtonMenu[i]); 
    } 
    y += 12; // Spacing
  }
  u8g2.sendBuffer();
}

// Read Key function (වෙනසක් නෑ)
void readIButtonKey() {
  byte addr[8];
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Searching for key..."); 
  u8g2.drawStr(0, 30, "Please touch key"); 
  u8g2.sendBuffer();
  
  if (!ds.search(addr)) {
    ds.reset_search();
    delay(250);
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No key found!"); u8g2.sendBuffer(); delay(1000);
    return;
  }
  
  if (OneWire::crc8(addr, 7) != addr[7]) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "CRC is not valid!"); u8g2.sendBuffer(); delay(1000);
    return;
  }
  
  playVibration(80);
  String keyId = "";
  for(int i = 0; i < 8; i++) {
    if (addr[i] < 0x10) keyId += "0";
    keyId += String(addr[i], HEX);
    if (i < 7) keyId += " ";
  }
  keyId.toUpperCase();
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Key Found!"); 
  u8g2.drawStr(0, 35, keyId.c_str()); 
  u8g2.sendBuffer();
  
  if (waitForSaveOrBack()) { 
    saveIButtonKey(addr); 
  }
}

// Save Key function (වෙනසක් නෑ)
void saveIButtonKey(byte* addr) {
  if (!SD.exists("/ibutton_keys")) { SD.mkdir("/ibutton_keys"); }
  int fileNum = 0; String filename; do { fileNum++; filename = "/ibutton_keys/KEY_" + String(fileNum) + ".key"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 40, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println("Filetype: Flipper iButton Key");
    file.println("Version: 1");
    file.print("ID: ");
    for(int i = 0; i < 8; i++) {
      if (addr[i] < 0x10) file.print("0");
      file.print(addr[i], HEX);
      if (i < 7) file.print(" ");
    }
    file.println();
    file.close(); 
    u8g2.drawStr(0, 60, "Save Success!");
  } else { 
    u8g2.drawStr(0, 60, "Save Failed!"); 
  }
  u8g2.sendBuffer(); delay(1500);
}

// Browse Keys (වෙනස් කලා - Emulate logic)
void browseIButtonKeys(bool doEmulate) {
  File root = SD.open("/ibutton_keys"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Keys Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedKeys[30]; int keyCount = 0; File file = root.openNextFile(); while(file && keyCount < 30) { if (!file.isDirectory()) savedKeys[keyCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (keyCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Keys Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentKey = 0;
  while(true) { 
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 12, doEmulate ? "--- Select to Emulate ---" : "--- Select to View ---"); 
    for (int i = 0; i < 4; i++) { int fileIndex = currentKey - (currentKey % 4) + i; if (fileIndex < keyCount) { if (fileIndex == currentKey) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedKeys[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedKeys[fileIndex].c_str()); } } } 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, doEmulate ? "OK=Emulate, Left=Back" : "OK=View, Left=Back"); 
    u8g2.sendBuffer();
    
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentKey = (currentKey + 1) % keyCount; delay(200); } 
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentKey = (currentKey - 1 + keyCount) % keyCount; delay(200); } 
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60); 
      delay(200); 
      String path = "/ibutton_keys/" + savedKeys[currentKey];
      if (doEmulate) {
        emulateIButtonKey(path); // අලුත්
      } else {
        displayIButtonKey(path); // පරණ
      }
      return; 
    }
  }
}

// Display Key (වෙනසක් නෑ)
void displayIButtonKey(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  String idLine = ""; while (file.available()) { String line = file.readStringUntil('\n'); line.trim(); if (line.startsWith("ID: ")) { idLine = line.substring(4); } } file.close();
  if (idLine.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .key file!"); u8g2.sendBuffer(); delay(1000); return; }
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Key ID:"); u8g2.drawStr(0, 35, idLine.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Press OK or Left to Back"); u8g2.sendBuffer();
  while(true) { if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { delay(200); return; } }
}

// --- අලුත්ම Emulation Function එක ---
void emulateIButtonKey(String filename) {
  File file = SD.open(filename); 
  if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  
  String idLine = ""; 
  while (file.available()) { String line = file.readStringUntil('\n'); line.trim(); if (line.startsWith("ID: ")) { idLine = line.substring(4); } } 
  file.close();
  
  if (idLine.length() < 23) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .key file!"); u8g2.sendBuffer(); delay(1000); return; }

  // String ("01 23...") එක byte array (rom[8]) එකක් කරනවා
  byte rom[8];
  for(int i = 0; i < 8; i++) {
    String hexByte = idLine.substring(i*3, i*3 + 2);
    rom[i] = (uint8_t)strtol(hexByte.c_str(), NULL, 16);
  }
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Emulating iButton:"); 
  u8g2.drawStr(0, 35, idLine.c_str()); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 50, "Touch probe to reader...");
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();

  // Emulation Loop
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    
    // 1. Master ගෙන් "Reset" එනකල් බලන් ඉන්නවා
    if (oneWireResetWait()) {
      playVibration(20); // Vibrate on successful reset
      
      // 2. "Presence" pulse එක යවනවා
      oneWirePresence();
      
      // 3. Master ගෙන් command එක (byte) read කරනවා
      uint8_t command = oneWireReadByte();
      
      // 4. Command එක "Read ROM" (0x33) ද?
      if (command == 0x33) {
        // 5. ඔව්! අපේ 64-bit (8 byte) ID එක යවනවා
        for (uint8_t i = 0; i < 8; i++) {
          oneWireWriteByte(rom[i]);
        }
        
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Emulating iButton:"); u8g2.drawStr(0, 35, idLine.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 50, "Emulated OK! (Sent 0x33)"); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer();
        
      } else {
        // 4. නෑ, වෙන command එකක් ("Skip ROM" 0xCC වගේ)
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Emulating iButton:"); u8g2.drawStr(0, 35, idLine.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 50, ("Cmd: 0x" + String(command, HEX)).c_str()); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer();
      }
    }
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v13 code එකේ Settings, GPIO, BadUSB,
// Bluetooth, WiFi (GOAT), Sub-GHz (GOAT), NFC (GOAT) 
// සහ Infrared (GOAT) App code ඔක්කොම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v13
//  into this space.)
// -----------------------------------------------------------------