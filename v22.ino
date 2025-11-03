/*
  DIY Flipper - "GOAT King" v22 - The FINAL Scepter (125kHz LF RFID)
  - විස්තරය: "Missing Piece" (125kHz) එක add කිරීම.
    - "LF RFID" App එක add කලා.
    - RDM6300 (UART / Serial1) module එකෙන් EM4100 cards
      කියවන්න (Read) සහ Save කරන්න code කලා.
  - "GOAT KING" PROJECT IS COMPLETE!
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
#include <HardwareSerial.h>   // <-- අලුත්ම: RDM6300 (UART)

// --- 2. Pin Map එක (වෙනස් කලා) ---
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
#define RDM6300_RX_PIN 48 // <-- අලුත්ම: UART1 RX
#define RDM6300_TX_PIN 47 // <-- අලුත්ම: UART1 TX

// --- 3. Global Settings ---
Preferences preferences; 
bool g_vibrationEnabled = true;
unsigned long lastButtonTime = 0;
unsigned long buttonDebounceDelay = 200; 
HardwareSerial Serial1(1); // <-- අලුත්ම: RDM6300 (UART1)

// --- (අනිත් Globals ඔක්කොම v21 එකේ වගේමයි) ---
USBHIDKeyboard keyboard;
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);
IRrecv IrReceiver(IR_RECV_PIN); IRsend IrSender(IR_SEND_PIN);
#define RAW_BUFFER_LENGTH 750 
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0D0, 0xE0, 0xF0}, {0xA1, 0B1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0B1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;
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
OneWire ds(IBUTTON_PIN); 
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; 
int targetChannel = 1;  
volatile bool g_deauthDetected = false; 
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

// --- (Callbacks & Classes v21 එකේ වගේමයි) ---
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v21 code ... */ };
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v21 code ... */ };

// --- 12. Main Menu (වෙනස් කලා) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO", "Settings"};
int totalMenuItems = 10; // 10ට වෙනස් කලා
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
  Serial.println("\nDIY Flipper Booting (v22 - GOAT KING COMPLETE)"); // <-- Version වෙනස් කලා
  
  // (v21 setup...)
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

  // --- අලුත්ම Setup Code ---
  // RDM6300 (UART1) on කරනවා (Baud 9600, RX on 48, TX on 47)
  Serial1.begin(9600, SERIAL_8N1, RDM6300_RX_PIN, RDM6300_TX_PIN); 
  
  delay(1000); 
  drawMenu();
  lastButtonTime = millis(); 
}

// --- 15. LOOP ---
void loop() {
  checkButtons(); 
  // අලුත්: RDM6300 එකෙන් data එනකල් බලන් ඉන්නවා
  // (මේක menu එකේදී run වෙන්නේ නෑ, app එක ඇතුලේ විතරයි)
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

// --- 17. Main Menu Buttons (වෙනස් කලා) ---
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
      case 2: runLFRFIDApp(); break; // <-- අලුත්ම "Scepter"
      case 3: runInfraredApp(); break;
      case 4: runIButtonApp(); break;
      case 5: runWiFiApp(); break; 
      case 6: runBluetoothApp(); break;
      case 7: runBadUSBApp(); break; 
      case 8: runGPIOApp(); break;
      case 9: runSettingsApp(); break;
    }
    
    drawMenu();
    lastButtonTime = millis(); 
  }
}

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v21 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v21 code ... */ }


// -----------------------------------------------------------------
// ----------------- LF RFID (125kHz) APP (අලුත්ම) ---------------
// -----------------------------------------------------------------

const char* lfrfidMenu[] = {"Read Key", "Saved Keys", "Back"};
int lfrfidMenuIndex = 0;
int totalLfrfidMenuItems = 3;
byte g_lfRfidKey[5]; // 5-byte ID (EM4100)

// Helper function: ASCII Hex char ('A', '3') එකක් int එකක් කරනවා
byte hexCharToInt(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return 0;
}

// Helper function: ASCII Hex pair ("1A") එකක් byte (0x1A) එකක් කරනවා
byte parseHexByte(char* hex) {
  return (hexCharToInt(hex[0]) * 16) + hexCharToInt(hex[1]);
}

void runLFRFIDApp() {
  lfrfidMenuIndex = 0; 
  drawLFRFIDMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      lfrfidMenuIndex = (lfrfidMenuIndex + 1) % totalLfrfidMenuItems;
      drawLFRFIDMenu(); 
      lastButtonTime = millis(); 
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      lfrfidMenuIndex = (lfrfidMenuIndex - 1 + totalLfrfidMenuItems) % totalLfrfidMenuItems;
      drawLFRFIDMenu(); 
      lastButtonTime = millis(); 
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis(); 
      switch (lfrfidMenuIndex) {
        case 0: readLFRFIDKey(); break;
        case 1: browseLFRFIDKeys(); break;
        case 2: return;
      }
      drawLFRFIDMenu(); 
    }
  }
}

void drawLFRFIDMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- LF RFID (125kHz) ---"); y += 16;
  for (int i = 0; i < totalLfrfidMenuItems; i++) { 
    if (i == lfrfidMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, lfrfidMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, lfrfidMenu[i]); 
    } 
    y += 12; 
  }
  u8g2.sendBuffer();
}

void readLFRFIDKey() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Reading 125kHz..."); 
  u8g2.drawStr(0, 30, "Please touch key"); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press Left to Stop");
  u8g2.sendBuffer();

  byte packet[14];
  int packetIndex = 0;
  bool packetStarted = false;

  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      lastButtonTime = millis(); 
      return; 
    }

    if (Serial1.available()) {
      byte b = Serial1.read();

      // RDM6300 packet format:
      // 0x02 (STX) + 10 bytes ASCII ID + 2 bytes ASCII Checksum + 0x03 (ETX)
      
      if (b == 0x02 && !packetStarted) { // Packet එක පටන් ගත්තා
        packetIndex = 0;
        packetStarted = true;
      } 
      else if (packetStarted) {
        packet[packetIndex] = b;
        packetIndex++;

        if (packetIndex == 13) { // 10 (ID) + 2 (Checksum) + 1 (ETX)
          packetStarted = false;
          
          if (packet[12] != 0x03) { // ETX හරිද?
            u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Read Error: Bad Packet!"); u8g2.sendBuffer(); delay(1000);
            drawLFRFIDMenu(); return;
          }

          // Packet හරි!
          // 1. Checksum එක check කරනවා
          byte checksum = 0;
          for (int i = 0; i < 10; i += 2) { // 10 ASCII bytes = 5 hex bytes
            byte hexByte = parseHexByte((char*)&packet[i]);
            g_lfRfidKey[i/2] = hexByte; // Global එකේ save කරනවා
            checksum ^= hexByte;
          }
          
          byte packetChecksum = parseHexByte((char*)&packet[10]);

          if (checksum != packetChecksum) {
            u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Read Error: Bad Checksum!"); u8g2.sendBuffer(); delay(1000);
            drawLFRFIDMenu(); return;
          }

          // Checksum හරි! ID එක පෙන්නනවා
          playVibration(80);
          String keyId = "";
          for(int i = 0; i < 5; i++) {
            if (g_lfRfidKey[i] < 0x10) keyId += "0";
            keyId += String(g_lfRfidKey[i], HEX);
            if (i < 4) keyId += ":";
          }
          keyId.toUpperCase();
          
          u8g2.clearBuffer(); 
          u8g2.setFont(u8g2_font_profont12_mf); 
          u8g2.drawStr(0, 15, "EM4100 Key Found!"); 
          u8g2.drawStr(0, 35, keyId.c_str()); 
          u8g2.setFont(u8g2_font_profont10_mf); 
          u8g2.drawStr(0, 64, "Right=Save, Left=Back"); 
          u8g2.sendBuffer();
          
          if (waitForSaveOrBack()) { 
            saveLFRFIDKey(g_lfRfidKey); 
          }
          return; // Read ඉවරයි
        }
      }
    }
  }
}

void saveLFRFIDKey(byte* key) {
  if (!SD.exists("/lfrfid_keys")) { SD.mkdir("/lfrfid_keys"); }
  int fileNum = 0; String filename; 
  do { 
    fileNum++; 
    filename = "/lfrfid_keys/KEY_" + String(fileNum) + ".lf"; 
  } while (SD.exists(filename));
  
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 40, filename.c_str()); u8g2.sendBuffer();
  
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println("Filetype: Flipper LF RFID Key (DIY)");
    file.println("Version: 1");
    file.println("Protocol: EM4100");
    file.print("ID: ");
    for(int i = 0; i < 5; i++) {
      if (key[i] < 0x10) file.print("0");
      file.print(key[i], HEX);
      if (i < 4) file.print(":");
    }
    file.println();
    file.close(); 
    u8g2.drawStr(0, 60, "Save Success!");
  } else { 
    u8g2.drawStr(0, 60, "Save Failed!"); 
  }
  u8g2.sendBuffer(); delay(1500);
}

void browseLFRFIDKeys() {
  File root = SD.open("/lfrfid_keys"); 
  if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Keys Found!"); u8g2.sendBuffer(); delay(1500); return; }
  
  String savedKeys[30]; int keyCount = 0; 
  File file = root.openNextFile(); 
  while(file && keyCount < 30) { if (!file.isDirectory()) savedKeys[keyCount++] = file.name(); file.close(); file = root.openNextFile(); } 
  root.close();
  
  if (keyCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Keys Found!"); u8g2.sendBuffer(); delay(1500); return; }
  
  int currentKey = 0;
  while(true) { 
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 12, "--- Saved LF RFID Keys ---"); 
    for (int i = 0; i < 4; i++) { int fileIndex = currentKey - (currentKey % 4) + i; if (fileIndex < keyCount) { if (fileIndex == currentKey) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedKeys[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedKeys[fileIndex].c_str()); } } } 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "OK=View, Left=Back"); 
    u8g2.sendBuffer();
    
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentKey = (currentKey + 1) % keyCount; lastButtonTime = millis(); } 
    else if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentKey = (currentKey - 1 + keyCount) % keyCount; lastButtonTime = millis(); } 
    else if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); lastButtonTime = millis(); return; }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60); 
      lastButtonTime = millis(); 
      String path = "/lfrfid_keys/" + savedKeys[currentKey];
      displayLFRFIDKey(path);
      drawLFRFIDMenu(); // View කරලා ආපහු ආවම menu එක refresh කරනවා
    }
  }
}

void displayLFRFIDKey(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  String idLine = ""; String protoLine = "";
  while (file.available()) { 
    String line = file.readStringUntil('\n'); line.trim(); 
    if (line.startsWith("ID: ")) { idLine = line.substring(4); }
    if (line.startsWith("Protocol: ")) { protoLine = line.substring(10); }
  } 
  file.close();
  
  if (idLine.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .lf file!"); u8g2.sendBuffer(); delay(1000); return; }
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, ("Proto: " + protoLine).c_str()); 
  u8g2.drawStr(0, 35, ("ID: " + idLine).c_str()); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press OK or Left to Back"); 
  u8g2.sendBuffer();
  
  while(true) { 
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { 
      lastButtonTime = millis(); 
      return; 
    } 
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v21 code එකේ Settings, GPIO, BadUSB,
// Bluetooth (Shield), WiFi (Shield), iButton (GOAT), NFC (GOAT) 
//, SubGHz (Beast) සහ Infrared (GOAT) App code ඔක්කොම 
// copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v21
//  into this space.)
// -----------------------------------------------------------------