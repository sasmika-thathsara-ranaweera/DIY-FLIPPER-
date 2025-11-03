/*
  DIY Flipper - "GOAT King" v19 - "The King's Scepter" (Smart Encoder)
  - විස්තරය: Sub-GHz App එකට "Add Manually" (Encoder) add කිරීම.
    - "transmitPrinceton()" function එක add කලා.
    - "Add Manually" menu එක add කලා (Data enter කරන්න).
    - "Saved Signals" (.sub) file format එක "smart" කලා.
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

// --- 2. Pin Map එක (වෙනසක් නෑ - ඔයාගේ standard module) ---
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
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0B1, 0C1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 8. Sub-GHz Setup (වෙනස් කලා) ---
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
String g_decodedProto = ""; // <-- Protocol එක මතක තියාගන්න

// --- 9. iButton Setup ---
OneWire ds(IBUTTON_PIN); 

// --- 10. WiFi Setup ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; 
int targetChannel = 1;  
volatile bool g_deauthDetected = false; 

// --- 11. Bluetooth Setup ---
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

// --- (Callbacks & Classes v17 එකේ වගේමයි) ---
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v17 code ... */ };
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v17 code ... */ };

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
  Serial.println("\nDIY Flipper Booting (v19 - The King's Scepter)"); // <-- Version වෙනස් කලා
  
  // (v18 එකේ setup code එකමයි, වෙනසක් නෑ)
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
  delay(1500); 
  drawMenu();
}

// --- 15. LOOP ---
void loop() {
  checkButtons();
}

// --- 16. Main Menu ---
void drawMenu() { /* ... v18 code ... */ }

// --- 17. Main Menu Buttons ---
void checkButtons() { /* ... v18 code ... */ }

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v18 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v18 code ... */ }


// -----------------------------------------------------------------
// ----------------- SUB-GHZ APP (King's Scepter) ------------------
// -----------------------------------------------------------------

// --- Menu (වෙනස් කලා) ---
const char* subGhzMenu[] = {"Read Smart", "Read Raw", "Add Manually", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 6; // 6ට වෙනස් කලා

void runSubGhzApp() {
  subGhzMenuIndex = 0; 
  drawSubGhzMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      subGhzMenuIndex = (subGhzMenuIndex + 1) % totalSubGhzMenuItems;
      drawSubGhzMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      subGhzMenuIndex = (subGhzMenuIndex - 1 + totalSubGhzMenuItems) % totalSubGhzMenuItems;
      drawSubGhzMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      delay(200); 
      switch (subGhzMenuIndex) {
        case 0: runSubGhzReadSmart(); break; 
        case 1: runSubGhzReadRaw(true); break; 
        case 2: runSubGhzAddManually(); break; // <-- අලුත්ම "Scepter"
        case 3: runSubGhzAnalyzer(); break;
        case 4: runSubGhzBrowse(); break;
        case 5: return;
      }
      drawSubGhzMenu(); 
    }
  }
}

// Menu (වෙනස් කලා)
void drawSubGhzMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  String title = "--- Sub-GHz (" + String(currentSubGhzFreq) + "MHz) ---";
  u8g2.drawStr(0, y, title.c_str()); y += 16;
  for (int i = 0; i < totalSubGhzMenuItems; i++) { 
    if (i == subGhzMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
    } 
    y += 10; // Spacing
  }
  u8g2.sendBuffer();
}

// Freq Analyzer (වෙනසක් නෑ)
void runSubGhzAnalyzer() { /* ... v18 code ... */ }
// Interrupt Handler (වෙනසක් නෑ)
void IRAM_ATTR subGhzPulseISR() { /* ... v18 code ... */ }
// Raw Read (වෙනසක් නෑ)
bool runSubGhzReadRaw(bool askSave) { /* ... v18 code ... */ }
// Wait for Save (වෙනසක් නෑ)
bool waitForSaveOrBack() { /* ... v18 code ... */ }
// Princeton Decoder (වෙනසක් නෑ)
bool decodePrinceton(unsigned long* pulses, int count) { /* ... v18 code ... */ }


// --- "King's Scepter" (අලුත්ම Code) ---

// Princeton "භාෂාව" කතා කරන (Encode/Transmit) function එක
void transmitPrinceton(unsigned long data) {
  // Radio init (OOK)
  // (Timings v18 decoder එකෙන් ගත්ත 'short' 'long' වලට සමානයි)
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1500); return;
  }
  
  // RadioLib's "Direct Transmit" mode on කරනවා
  // මේකෙන් අපිට manual (අතින්) on/off කරන්න පුළුවන්
  radio.transmitDirect();
  
  // 1. Sync pulse එක යවනවා (Short ON, Long OFF)
  radio.digitalWrite(HIGH); delayMicroseconds(350); // Short ON
  radio.digitalWrite(LOW);  delayMicroseconds(10850); // Long OFF (31 * 350)
  
  // 2. 24-bit Data එක යවනවා
  for (int i = 23; i >= 0; i--) {
    bool bit = (data >> i) & 1;
    
    if (bit) { // "1" Bit = Long ON, Short OFF
      radio.digitalWrite(HIGH); delayMicroseconds(1050); // Long ON (3 * 350)
      radio.digitalWrite(LOW);  delayMicroseconds(350);  // Short OFF
    } else { // "0" Bit = Short ON, Long OFF
      radio.digitalWrite(HIGH); delayMicroseconds(350);  // Short ON
      radio.digitalWrite(LOW);  delayMicroseconds(1050); // Long OFF (3 * 350)
    }
  }
  
  // 3. Radio off කරනවා
  radio.standby();
}

// "Add Manually" UI
void runSubGhzAddManually() {
  // දැනට Princeton විතරයි
  g_decodedProto = "Princeton"; 
  
  // 24-bit (6 hex digits)
  char hexData[7] = "000000"; 
  int cursor = 0; // 0-5

  while(true) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, ("Proto: " + g_decodedProto).c_str());
    
    // Data Entry UI
    String dataStr = "Data: 0x";
    for(int i=0; i<6; i++) { dataStr += hexData[i]; }
    u8g2.drawStr(0, 30, dataStr.c_str());
    
    // Cursor
    u8g2.drawRBox(36 + (cursor * 6), 32, 7, 2, 1);
    
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 48, "L/R=Move, U/D=Change");
    u8g2.drawStr(0, 60, "OK=Save & Transmit");
    u8g2.sendBuffer();

    // Button Check
    if (digitalRead(BTN_LEFT) == LOW) {
      playVibration(40);
      cursor = (cursor - 1 + 6) % 6;
      delay(200);
    }
    if (digitalRead(BTN_RIGHT) == LOW) {
      playVibration(40);
      cursor = (cursor + 1) % 6;
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(30);
      char c = hexData[cursor];
      if (c == '9') hexData[cursor] = 'A';
      else if (c == 'F') hexData[cursor] = '0';
      else hexData[cursor]++;
      delay(150);
    }
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(30);
      char c = hexData[cursor];
      if (c == 'A') hexData[cursor] = '9';
      else if (c == '0') hexData[cursor] = 'F';
      else hexData[cursor]--;
      delay(150);
    }
    if (digitalRead(BTN_OK) == LOW) {
      playVibration(60);
      String fullHex = "0x" + String(hexData);
      g_decodedData = strtoul(fullHex.c_str(), NULL, 16);
      
      // 1. Transmit කරනවා
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_profont12_mf);
      u8g2.drawStr(0, 20, "Transmitting...");
      u8g2.drawStr(0, 35, fullHex.c_str());
      u8g2.sendBuffer();
      transmitPrinceton(g_decodedData);
      delay(500);
      playVibration(100);
      delay(500);
      
      // 2. Save කරනවා
      saveSubGhzSmart(); // <-- අලුත් save function
      return;
    }
  }
}

// "Read Smart" (වෙනස් කලා - g_decodedProto save කරනවා)
void runSubGhzReadSmart() {
  if (!runSubGhzReadRaw(false)) { return; }
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Analyzing signal..."); 
  u8g2.sendBuffer();
  delay(500);

  if (decodePrinceton(pulseDurations, pulseCount)) {
    g_decodedProto = "Princeton"; // <-- "Brain" එකෙන් protocol එක save කරගත්තා
    playVibration(100);
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 15, ("Proto: " + g_decodedProto).c_str()); 
    u8g2.drawStr(0, 30, "(Fixed Code)"); 
    char hexData[10];
    sprintf(hexData, "0x%06lX", g_decodedData & 0xFFFFFF); 
    u8g2.drawStr(0, 45, ("Data: " + String(hexData)).c_str()); 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Right=Save Smart, Left=Back"); 
    u8g2.sendBuffer();
    
    if (waitForSaveOrBack()) { 
      saveSubGhzSmart(); // <-- අලුත් "Smart" save එක
    }
    
  } else {
    g_decodedProto = "Unknown";
    playVibration(40);
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 15, "Protocol: Unknown"); 
    u8g2.drawStr(0, 30, ("Pulses: " + String(pulseCount)).c_str()); 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Right=Save Raw, Left=Back"); 
    u8g2.sendBuffer();
    
    if (waitForSaveOrBack()) { 
      saveSubGhzRaw(); // <-- "Raw" save එක
    }
  }
}

// --- File Handling (වෙනස් කලා) ---

// "Smart" Save Function (අලුත්)
void saveSubGhzSmart() {
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  int fileNum = 0; String filename; 
  do { 
    fileNum++; 
    filename = "/subghz_signals/SIG_" + g_decodedProto + "_" + String(fileNum) + ".sub"; 
  } while (SD.exists(filename));
  
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 40, filename.c_str()); u8g2.sendBuffer();
  
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println("Filetype: Flipper SubGhz Smart (DIY)");
    file.println("Version: 1");
    file.println("Protocol: " + g_decodedProto);
    file.println("Freq: " + String(currentSubGhzFreq));
    file.println("Data: " + String(g_decodedData, HEX)); // HEX විදියට save කරනවා
    file.close(); 
    u8g2.drawStr(0, 60, "Save Success!");
  } else { 
    u8g2.drawStr(0, 60, "Save Failed!"); 
  }
  u8g2.sendBuffer(); delay(1500);
}

// "Raw" Save (වෙනස් කලා - folder වෙනස් කලා)
void saveSubGhzRaw() {
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  int fileNum = 0; String filename; 
  do { 
    fileNum++; 
    filename = "/subghz_signals/RAW_" + String(fileNum) + ".sub"; 
  } while (SD.exists(filename));
  
  // (v18 එකේ වගේමයි, folder path එක විතරයි වෙනස්)
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 40, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println("Filetype: Flipper SubGhz Raw (DIY)");
    file.println("Version: 1");
    file.println("Freq: " + String(currentSubGhzFreq));
    file.println("Pulses: " + String(pulseCount));
    for(int i=0; i<pulseCount; i++) { file.println(pulseDurations[i]); }
    file.close(); 
    u8g2.drawStr(0, 60, "Save Success!");
  } else { 
    u8g2.drawStr(0, 60, "Save Failed!"); 
  }
  u8g2.sendBuffer(); delay(1500);
}

// "Saved Signals" Browser (වෙනස් කලා - file type අඳුරගන්නවා)
void runSubGhzBrowse() {
  File root = SD.open("/subghz_signals"); 
  if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  
  String savedFiles[30]; int fileCount = 0; 
  File file = root.openNextFile(); 
  while(file && fileCount < 30) { if (!file.isDirectory()) savedFiles[fileCount++] = file.name(); file.close(); file = root.openNextFile(); } 
  root.close();
  
  if (fileCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  
  int currentFile = 0;
  while(true) { 
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 12, "--- Saved Signals ---"); 
    for (int i = 0; i < 4; i++) { int fileIndex = currentFile - (currentFile % 4) + i; if (fileIndex < fileCount) { if (fileIndex == currentFile) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedFiles[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedFiles[fileIndex].c_str()); } } } 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "OK=Transmit, Left=Back"); 
    u8g2.sendBuffer();
    
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentFile = (currentFile + 1) % fileCount; delay(200); } 
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentFile = (currentFile - 1 + fileCount) % fileCount; delay(200); } 
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60); 
      delay(200); 
      String path = "/subghz_signals/" + savedFiles[currentFile];
      
      // File type check
      File f = SD.open(path);
      if(!f) return;
      
      String line = f.readStringUntil('\n'); // Filetype line
      f.close();
      
      if (line.indexOf("Smart") != -1) {
        // "Smart" (Protocol) file
        transmitSubGhzSmart(path);
      } else {
        // "Raw" file
        replaySubGhzRaw(path);
      }
      return; 
    }
  }
}

// "Smart" Transmit (අලුත්)
void transmitSubGhzSmart(String filename) {
  File file = SD.open(filename); 
  if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  
  String proto = ""; String freq = ""; String dataHex = "";
  
  while (file.available()) { 
    String line = file.readStringUntil('\n'); line.trim(); 
    if (line.startsWith("Protocol: ")) { proto = line.substring(10); }
    if (line.startsWith("Freq: ")) { freq = line.substring(6); }
    if (line.startsWith("Data: ")) { dataHex = line.substring(6); }
  } 
  file.close();
  
  if (proto == "Princeton") {
    currentSubGhzFreq = freq.toFloat();
    unsigned long data = strtoul(dataHex.c_str(), NULL, 16);
    
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 15, "Transmitting...");
    u8g2.drawStr(0, 30, ("Proto: " + proto).c_str());
    u8g2.drawStr(0, 45, ("Data: 0x" + dataHex).c_str());
    u8g2.sendBuffer();
    
    transmitPrinceton(data); // "Scepter" එකෙන් transmit කරනවා
    delay(500);
    playVibration(100);
    delay(500);
    
  } else {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Unknown Protocol!"); u8g2.sendBuffer(); delay(1000);
  }
}

// "Raw" Replay (වෙනස් කලා - folder path)
void replaySubGhzRaw(String filename) {
  File file = SD.open(filename);
  if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  
  String line = file.readStringUntil('\n'); // Filetype
  line = file.readStringUntil('\n'); // Version
  line = file.readStringUntil('\n'); // Freq
  currentSubGhzFreq = line.substring(6).toFloat();
  line = file.readStringUntil('\n'); // Pulses
  int numPulses = line.substring(8).toInt();
  if (numPulses > MAX_PULSES) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Too many pulses!"); u8g2.sendBuffer(); delay(1000); file.close(); return; }
  
  for(int i=0; i<numPulses; i++) {
    pulseDurations[i] = file.readStringUntil('\n').toInt();
  }
  file.close();
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Transmitting RAW..."); 
  u8g2.drawStr(0, 30, ("Freq: " + String(currentSubGhzFreq)).c_str()); 
  u8g2.drawStr(0, 45, ("Pulses: " + String(numPulses)).c_str()); 
  u8g2.sendBuffer();

  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1500); return; }
  
  radio.transmitDirect();
  for(int repeat = 0; repeat < 5; repeat++) { // 5 වතාවක් යවනවා
    for(int i=0; i<numPulses; i++) {
      if(i % 2 == 0) radio.digitalWrite(HIGH); // ON
      else radio.digitalWrite(LOW); // OFF
      delayMicroseconds(pulseDurations[i]);
    }
  }
  radio.standby();
  
  playVibration(100);
  delay(1000);
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v17 code එකේ Settings, GPIO, BadUSB,
// Bluetooth (Shield), WiFi (Shield), iButton (GOAT), NFC (GOAT) 
// සහ Infrared (GOAT) App code ඔක්කොම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v17
//  into this space.)
// -----------------------------------------------------------------