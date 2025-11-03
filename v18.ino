/*
  DIY Flipper - "GOAT King" v18 - "The King's Brain" (Sub-GHz Decoder)
  - විස්තරය: Sub-GHz App එක "Smart" (බුද්ධිමත්) කිරීම.
    - "Read Smart" function එක add කලා.
    - Princeton (PT2262) "Fixed Code" protocol decoder එකක්
      අතින්ම code කලා.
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

// --- 2. Pin Map එක (වෙනසක් නෑ - ඔයාගේ standard module එක) ---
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
#define CC1101_CS 11 // <-- පරණ (standard) module pin එක
#define CC1101_GDO0 21 // <-- පරණ (standard) module pin එක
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
unsigned long g_decodedData = 0; // <-- අලුත්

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
  Serial.println("\nDIY Flipper Booting (v18 - The King's Brain)"); // <-- Version වෙනස් කලා
  
  // (v17 එකේ setup code එකමයි, වෙනසක් නෑ)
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
void drawMenu() { /* ... v17 code ... */ }

// --- 17. Main Menu Buttons ---
void checkButtons() { /* ... (වෙනසක් නෑ, case 0 එක runSubGhzApp() call කරනවා) ... */ }

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v17 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v17 code ... */ }


// -----------------------------------------------------------------
// ----------------- SUB-GHZ APP (The King's Brain) ----------------
// -----------------------------------------------------------------

// --- Menu (වෙනස් කලා) ---
const char* subGhzMenu[] = {"Read Smart", "Read Raw", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 5; // 5ට වෙනස් කලා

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
        case 0: runSubGhzReadSmart(); break; // <-- අලුත්ම "Brain"
        case 1: runSubGhzReadRaw(true); break; // true = ask to save
        case 2: runSubGhzAnalyzer(); break;
        case 3: runSubGhzBrowse(); break;
        case 4: return;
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
    y += 12; 
  }
  u8g2.sendBuffer();
}

// Freq Analyzer (වෙනසක් නෑ)
void runSubGhzAnalyzer() { /* ... v17 code ... */ }

// Interrupt Handler (වෙනසක් නෑ)
void IRAM_ATTR subGhzPulseISR() { /* ... v17 code ... */ }

// Raw Read (වෙනස් කලා - 'askSave' option එකක් add කලා)
bool runSubGhzReadRaw(bool askSave) {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Reading Raw Signal..."); 
  u8g2.drawStr(0, 30, ("Freq: " + String(currentSubGhzFreq) + "MHz").c_str()); 
  u8g2.drawStr(0, 45, "Waiting for signal..."); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();
  
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1500); return false; }
  
  pulseCount = 0;
  capturing = true;
  attachInterrupt(digitalPinToInterrupt(CC1101_GDO0), subGhzPulseISR, CHANGE);
  
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); capturing = false; detachInterrupt(digitalPinToInterrupt(CC1101_GDO0)); break; }
    if (pulseCount > 0) {
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 45, ("Pulses: " + String(pulseCount)).c_str()); 
      u8g2.sendBuffer();
    }
  }
  
  capturing = false;
  detachInterrupt(digitalPinToInterrupt(CC1101_GDO0));
  
  if (pulseCount < 10) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Signal too short!"); u8g2.sendBuffer(); delay(1500); return false; }
  
  playVibration(80);
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Raw Signal Caught!"); 
  u8g2.drawStr(0, 30, ("Pulses: " + String(pulseCount)).c_str()); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  if(askSave) { u8g2.drawStr(0, 64, "Right=Save, Left=Back"); }
  u8g2.sendBuffer();
  
  if(askSave) {
    if (waitForSaveOrBack()) { 
      saveSubGhzRaw(); 
    }
  }
  return true; // Read OK
}

// Browse (වෙනසක් නෑ)
void runSubGhzBrowse() { /* ... v17 code ... */ }
// Save (වෙනසක් නෑ)
void saveSubGhzRaw() { /* ... v17 code ... */ }
// Replay (වෙනසක් නෑ)
void replaySubGhzRaw(String filename) { /* ... v17 code ... */ }
// Wait for Save (වෙනසක් නෑ)
bool waitForSaveOrBack() { /* ... v17 code ... */ }


// -----------------------------------------------------------------
// ----------------- "The King's Brain" (අලුත්ම Code) --------------
// -----------------------------------------------------------------

// Princeton PT2262 වගේ (SC5262, HT12) protocol "තේරුම්" ගන්නා function එක
bool decodePrinceton(unsigned long* pulses, int count) {
  g_decodedData = 0;
  
  // 1. "Sync" (Long) pulse එක හොයනවා (3000-15000 us)
  int syncIndex = -1;
  for (int i = 0; i < count; i++) {
    if (pulses[i] > 3000 && pulses[i] < 15000) {
      syncIndex = i;
      break;
    }
  }
  if (syncIndex == -1) return false; // Sync හම්බුනේ නෑ

  // 2. Data bits 24ක් (12 pairs * 2) හොයනවා
  if (count - syncIndex < 49) return false; // 24 bits (48 pulses) + 1 sync

  // 3. "Short" (200-500us) සහ "Long" (600-1500us) pulse
  //    timings මොනවද කියලා "calibrate" කරගන්නවා
  unsigned long short_pulse = pulses[syncIndex + 1]; // Sync එකට පස්සේ pulse එක
  unsigned long long_pulse = 0;
  
  // Find the next different pulse (long)
  for(int i = syncIndex + 2; i < count; i++) {
    if (pulses[i] > short_pulse + 150) { // ~150us tolerance
      long_pulse = pulses[i];
      break;
    }
  }
  
  if (long_pulse == 0) return false; // Long pulse හම්බුනේ නෑ
  
  // Short එක Long ද, Long එක Short ද කියලා check කරනවා
  if (short_pulse > long_pulse) {
    unsigned long temp = short_pulse;
    short_pulse = long_pulse;
    long_pulse = temp;
  }
  
  // Timing check
  if (short_pulse < 150 || short_pulse > 600 || long_pulse < 600 || long_pulse > 1600) {
    return false; // මේක Princeton signal එකක් නෙවෙයි
  }

  // 4. Bits 24 decode කරනවා
  unsigned long data = 0;
  int bitIndex = 0;
  
  for (int i = syncIndex + 1; i < syncIndex + 49 && bitIndex < 24; i += 2) {
    unsigned long p1 = pulses[i];
    unsigned long p2 = pulses[i+1];
    
    // "0" bit: Short pulse + Long pulse
    if ( (p1 > short_pulse - 100 && p1 < short_pulse + 100) &&
         (p2 > long_pulse - 200 && p2 < long_pulse + 200) ) {
      data <<= 1;
      data |= 0;
    } 
    // "1" bit: Long pulse + Short pulse
    else if ( (p1 > long_pulse - 200 && p1 < long_pulse + 200) &&
              (p2 > short_pulse - 100 && p2 < short_pulse + 100) ) {
      data <<= 1;
      data |= 1;
    } 
    // "F" (Float) bit (සමහර remote වල): Short pulse + Short pulse
    // (අපි දැනට 'F' එක '0' එකක් විදියටම ගමු)
    else if ( (p1 > short_pulse - 100 && p1 < short_pulse + 100) &&
              (p2 > short_pulse - 100 && p2 < short_pulse + 100) ) {
      data <<= 1;
      data |= 0; 
    } 
    else {
      return false; // Pattern එක කැඩුනා, Princeton නෙවෙයි
    }
    bitIndex++;
  }
  
  g_decodedData = data;
  return true; // හුරේ! Decode උනා!
}

// --- අලුත්ම "Read Smart" Function ---
void runSubGhzReadSmart() {
  // 1. "Raw" signal එක අල්ලගන්නවා
  if (!runSubGhzReadRaw(false)) { // false = askSave (Save කරන්න අහන්න එපා)
    return; // Read fail
  }

  // 2. "Brain" (Decoder) එකට දාලා බලනවා
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Analyzing signal..."); 
  u8g2.sendBuffer();
  delay(500);

  // Princeton Decoder එක try කරනවා
  if (decodePrinceton(pulseDurations, pulseCount)) {
    // "Smart" (බුද්ධිමත්) Result!
    playVibration(100);
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 15, "Protocol: Princeton"); 
    u8g2.drawStr(0, 30, "(Fixed Code)"); 
    
    // Data එක HEX (0x...) විදියට පෙන්නනවා
    char hexData[10];
    sprintf(hexData, "0x%06lX", g_decodedData & 0xFFFFFF); // 24 bits
    u8g2.drawStr(0, 45, ("Data: " + String(hexData)).c_str()); 
    
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Right=Save Raw, Left=Back"); 
    u8g2.sendBuffer();
    
    if (waitForSaveOrBack()) { 
      saveSubGhzRaw(); 
    }
    
  } else {
    // "Dumb" (මෝඩ) Result
    playVibration(40);
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 15, "Protocol: Unknown"); 
    u8g2.drawStr(0, 30, ("Pulses: " + String(pulseCount)).c_str()); 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Right=Save Raw, Left=Back"); 
    u8g2.sendBuffer();
    
    if (waitForSaveOrBack()) { 
      saveSubGhzRaw(); 
    }
  }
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