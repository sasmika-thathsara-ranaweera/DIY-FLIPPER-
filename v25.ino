/*
  DIY Flipper - "GOAT King" v24 - "The Emperor's Ghost" (BLE Remote)
  - විස්තරය: "God-tier" (දෙවි) "useful" (ප්‍රයෝජනවත්) tool එකක්.
    - "Bluetooth App" එකට "BLE Remote" (HID Media Remote)
      function එක add කලා.
    - "BleKeyboard" library (by T-vK) එක පාවිච්චි කරනවා.
    - Phone/Laptop එකක Media (YouTube, Spotify) control කරන්න!
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>
#include <U8g2lib.h>
#include <SPI.h>
#include <SD.h>
#include <IRremote.h>
#include <Adafruit_PN532.h>
#include <RadioLib.h>
#include <OneWire.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include <Preferences.h>
#include <HardwareSerial.h>
#include "driver/rmt.h" 
#include <BleKeyboard.h> // <-- "The Emperor's Ghost" (අලුත්ම)

// --- 2. Pin Map එක (වෙනසක් නෑ) ---
// (Pins Redacted)
#define RMT_TX_PIN CC1101_GDO0 // (v23 එකේ වගේමයි)

// --- 3. Global Settings (වෙනස් කලා) ---
Preferences preferences; 
bool g_vibrationEnabled = true;
unsigned long lastButtonTime = 0;
unsigned long buttonDebounceDelay = 200; 
HardwareSerial Serial1(1); 
rmt_channel_t rmtChannel = RMT_CHANNEL_0; 
BleKeyboard bleKeyboard("DIY Flipper", "Project Sinha", 100); // <-- "Ghost"

// --- (අනිත් Globals ඔක්කොම v23 එකේ වගේමයි) ---
// (Globals Redacted)

// --- (Callbacks & Classes v23 එකේ වගේමයි) ---
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v23 code ... */ };
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v23 code ... */ };

// --- 12. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO", "Settings"};
int totalMenuItems = 10; 
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) { /* ... v23 code ... */ }

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v24 - The Emperor's Ghost)"); // <-- Version වෙනස් කලා
  
  // (v23 setup...)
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
  if (!SD.exists("/wifi_probes")) { SD.mkdir("/wifi_probes"); }
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin();
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  // --- Bluetooth (BLE) Setup ---
  // (v23 එකේ BLEDevice::init() එක "Ghost" (BleKeyboard) library එක
  // ඇතුලෙන්ම call වෙනවා, ඒ නිසා මෙතනින් අයින් කරනවා)
  // BLEDevice::init("DIY Flipper"); // <-- අයින් කලා
  pBLEScan = BLEDevice::getScan();
  pAdvertising = BLEDevice::getAdvertising(); 
  
  Serial1.begin(9600, SERIAL_8N1, RDM6300_RX_PIN, RDM6300_TX_PIN); 
  setupRMT();
  
  delay(1000); 
  drawMenu();
  lastButtonTime = millis(); 
}

// --- (Loop, Main Menu, Buttons, Boot, Temp Screens v23 එකේ වගේමයි) ---
// (Functions Redacted)

// -----------------------------------------------------------------
// ----------------- BLUETOOTH APP ("The Ghost" Update) ------------
// -----------------------------------------------------------------

// --- Menu (වෙනස් කලා) ---
const char* bluetoothMenu[] = {"Scan BLE Devices", "BLE Remote (Ghost)", "BLE Spam Attack", "Defensive Tools", "Back"};
int bluetoothMenuIndex = 0;
int totalBluetoothMenuItems = 5; // 5ට වෙනස් කලා

void runBluetoothApp() {
  bluetoothMenuIndex = 0; 
  drawBluetoothMenu();
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      bluetoothMenuIndex = (bluetoothMenuIndex + 1) % totalBluetoothMenuItems;
      drawBluetoothMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      bluetoothMenuIndex = (bluetoothMenuIndex - 1 + totalBluetoothMenuItems) % totalBluetoothMenuItems;
      drawBluetoothMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis();
      switch (bluetoothMenuIndex) {
        case 0: scanBluetoothDevices(); break;
        case 1: runBLERemote(); break; // <-- "The Emperor's Ghost"
        case 2: runBLESpam(); break; 
        case 3: runBLEDefensiveTools(); break; 
        case 4: 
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
  u8g2.drawStr(0, y, "--- Bluetooth (Emperor) ---"); y += 14;
  for (int i = 0; i < totalBluetoothMenuItems; i++) { 
    if (i == bluetoothMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, bluetoothMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, bluetoothMenu[i]); 
    } 
    y += 9; // Spacing
  }
  u8g2.sendBuffer();
}

// --- "The Emperor's Ghost" (BLE Remote) Main Function (අලුත්ම) ---
void runBLERemote() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "BLE Remote (Ghost)"); 
  u8g2.drawStr(0, 30, "Starting..."); 
  u8g2.sendBuffer();
  
  bleKeyboard.begin(); // "Ghost" (BLE HID) එක on කරනවා
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "BLE Remote (Ghost)"); 
  u8g2.drawStr(0, 30, "Pair your Phone now!"); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 45, "Name: 'DIY Flipper'"); 
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();

  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;

    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      bleKeyboard.end(); // "Ghost" (BLE HID) එක off කරනවා
      lastButtonTime = millis();
      return; 
    }

    // Phone/Laptop එක connect වෙනකල් බලන් ඉන්නවා
    if (bleKeyboard.isConnected()) {
      u8g2.clearBuffer(); 
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 15, "BLE Remote: Paired!"); 
      u8g2.setFont(u8g2_font_profont10_mf); 
      u8g2.drawStr(0, 30, "Up/Down: Volume"); 
      u8g2.drawStr(0, 42, "L/R: Track"); 
      u8g2.drawStr(0, 54, "OK: Play/Pause"); 
      u8g2.drawStr(0, 64, "Press Left to Stop"); 
      u8g2.sendBuffer();
      break; // Connected! Loop එකෙන් එළියට යනවා
    }
  }

  // --- "Ghost" (Remote Control) Loop ---
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    // "Stop" button එක check කරනවා
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      bleKeyboard.end(); // "Ghost" (BLE HID) එක off කරනවා
      lastButtonTime = millis();
      return; 
    }
    
    // "King's" Buttons (Media Keys)
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      u8g2.drawStr(100, 30, "V+"); u8g2.sendBuffer(); // Screen feedback
      bleKeyboard.write(KEY_MEDIA_VOLUME_UP);
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      u8g2.drawStr(100, 30, "V-"); u8g2.sendBuffer();
      bleKeyboard.write(KEY_MEDIA_VOLUME_DOWN);
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_RIGHT) == LOW) {
      playVibration(40);
      u8g2.drawStr(100, 30, ">>"); u8g2.sendBuffer();
      bleKeyboard.write(KEY_MEDIA_NEXT_TRACK);
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_LEFT) == LOW) {
      // (Stop button එකත් Left නිසා, මේක overwrite වෙනවා. 
      //  අපි Left = Stop විතරක් තියමු.
      //  Prev Track එකට "Double OK" වගේ දාන්න පුළුවන්...
      //  ...ඒත්, දැනට, Left = Stop.)
    }
    else if (digitalRead(BTN_OK) == LOW) {
      playVibration(40);
      u8g2.drawStr(100, 30, "P/P"); u8g2.sendBuffer();
      bleKeyboard.write(KEY_MEDIA_PLAY_PAUSE);
      lastButtonTime = millis();
    }
  }
}


// --- (Scan, Spam, Defensive Tools v23 එකේ වගේමයි) ---
void scanBluetoothDevices() { /* ... v23 code ... */ }
void runBLESpam() { /* ... v23 code ... */ }
void runBLEDefensiveTools() { /* ... v23 code ... */ }
void runBLEWhitelistManager() { /* ... v23 code ... */ }
void runBLETrackerDetector() { /* ... v23 code ... */ }


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v23 code එකේ Settings, GPIO, BadUSB,
// WiFi (Shadow), iButton (GOAT), NFC (GOAT), SubGHz (RMT Beast), 
// Infrared (GOAT), සහ LF RFID App code ඔක්කොම 
// copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v23
//  into this space.)
// -----------------------------------------------------------------