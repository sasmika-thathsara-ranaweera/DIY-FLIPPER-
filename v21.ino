/*
  DIY Flipper - "GOAT King" v21 - "The King's Reflexes" (Fast UI)
  - විස්තරය: Device එක "speed up" (වේගවත්) කිරීම.
    - "delay()" (blocking) calls අයින් කරලා,
    - "millis()" (non-blocking) timer system එකක් add කලා.
    - මේකෙන් UI (මෙනු) එක "instantly responsive" (ක්ෂණික) වෙනවා.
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

// --- 3. Global Settings (වෙනස් කලා) ---
Preferences preferences; 
bool g_vibrationEnabled = true;
// "King's Reflexes" Timer (අලුත්ම)
unsigned long lastButtonTime = 0;
unsigned long buttonDebounceDelay = 200; // ms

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
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0B1, 0C1, 0xD1, 0xE1, 0xF1}, {0xB0, 0B1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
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
unsigned long g_decodedData = 0; 
String g_decodedProto = "";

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

// --- (Callbacks & Classes v20 එකේ වගේමයි) ---
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v20 code ... */ };
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v20 code ... */ };

// --- 12. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO", "Settings"};
int totalMenuItems = 9; 
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) {
  if (g_vibrationEnabled) {
    digitalWrite(VIBRA_MOTOR_PIN, HIGH);
    delay(duration); // Vibrate එකට පොඩි delay එකක් ඕන. ඒක අවුලක් නෑ.
    digitalWrite(VIBRA_MOTOR_PIN, LOW);
  }
}

// --- 14. SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v21 - Fast Reflexes)"); // <-- Version වෙනස් කලා
  
  // (v20 එකේ setup code එකමයි, ඒත් අන්තිම delay එක අයින් කලා)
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
  
  delay(1000); // <-- Boot screen එකට පොඩි delay එකක් විතරක් තිබ්බා
  drawMenu();
  lastButtonTime = millis(); // Timer එක start කරනවා
}

// --- 15. LOOP (වෙනස් කලා) ---
void loop() {
  // "King" (CPU) එක "නිදාගන්නේ" නෑ.
  // ඒක මේ loop එක තත්පරේට දහස් වතාවක් run කරනවා!
  checkButtons(); 
  
  // (අනාගතයේදී, background (පසුබිම්) tasks මෙතන දාන්න පුළුවන්)
}

// --- 16. Main Menu ---
void drawMenu() { /* ... v20 code ... */ }

// --- 17. Main Menu Buttons (සම්පූර්ණයෙන්ම වෙනස් කලා!) ---
void checkButtons() {
  // 1. "Stopwatch" එක බලනවා.
  // button එකක් ඔබලා, debounce delay (ms 200) එක පහු වෙනකල් 
  // අලුත් press එකක් "පිළිගන්නේ" නෑ.
  if (millis() - lastButtonTime < buttonDebounceDelay) {
    return; // තාම 200ms පහු වෙලා නෑ. "King" (CPU) එක "busy".
  }

  // 2. 200ms පහු වෙලා. "King" (CPU) එක "ready". 
  // අලුත් button press එකක් check කරනවා.

  if (digitalRead(BTN_DOWN) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem + 1) % totalMenuItems;
    drawMenu(); 
    lastButtonTime = millis(); // "Stopwatch" එක reset කරනවා
  }
  else if (digitalRead(BTN_UP) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem - 1 + totalMenuItems) % totalMenuItems;
    drawMenu(); 
    lastButtonTime = millis(); // "Stopwatch" එක reset කරනවා
  }
  else if (digitalRead(BTN_OK) == LOW) {
    playVBibration(60);
    // delay(200) එක අයින් කලා!
    lastButtonTime = millis(); // "Stopwatch" එක reset කරනවා
    
    // (App එක run කරනකොට, "King" (CPU) එක ඒ app එකට යනවා)
    switch (currentMenuItem) {
      case 0: runSubGhzApp(); break; 
      case 1: runNFCApp(); break;
      case 2: runInfraredApp(); break;
      case 3: runIButtonApp(); break;
      case 4: runWiFiApp(); break; 
      case 5: runBluetoothApp(); break;
      case 6: runBadUSBApp(); break; 
      case 7: runGPIOApp(); break;
      case 8: runSettingsApp(); break;
    }
    
    // App එක ඉවර වෙලා ආපහු ආවම, Menu එක අඳිනවා
    drawMenu();
    lastButtonTime = millis(); // "Stopwatch" එක reset කරනවා
  }
}

// --- 18. Boot Screen & Temp Screen ---
void drawBootScreen() { /* ... v20 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v20 code ... */ }


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v20 code එකේ Settings, GPIO, BadUSB,
// Bluetooth (Shield), WiFi (Shield), iButton (GOAT), NFC (GOAT) 
// සහ SubGHz (Beast) App code ඔක්කොම copy-paste කරන්න)
//
// (මම ඒ app වල ඇතුලේ තියෙන 'delay()' වෙනස් කරේ නෑ, 
// මොකද ඒවා Menu එකේ speed එකට බලපාන්නේ නෑ. 
// උදා: Brute Force එකේ 'delay(50)' එක අත්‍යවශ්‍යයි)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v20
//  into this space.)
// -----------------------------------------------------------------