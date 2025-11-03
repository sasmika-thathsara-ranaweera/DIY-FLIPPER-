/*
  Project: "Project සිංහ" (Sinha) / "S3-King"
  Version: v27 ("The Emperor's Eye" - Spectrum Analyzer)
  
  Description:
  "GOAT King" 👑 v26 "SAFE" Edition එකට, "Emperor" (จักรพรรදි)
  කෙනෙක්ට ගැලපෙන "Spectrum Analyzer" (වර්ණාවලි විශ්ලේෂක) "Spy" ( গুপ্তচর)
  tool එක "assemble" (එකතු) කිරීම.
  
  "Great Responsibility" (ලොකු වගකීම) වෙනුවෙන්, "Beasts" 
  (Offensive Attack Tools) ඉවත් කර ඇත (REMOVED).
  
  "Shields" (Defensive), "Spies" (Informational), "Cloners" 
  (Emulation), සහ "Utilities" (Helpful) tools "සියල්ල" (ALL)
  ඇතුළත් කර ඇත.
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
#include "esp_wifi.h"
#include "esp_event.h"
#include <Preferences.h>
#include <HardwareSerial.h>
#include "driver/rmt.h" 
#include <BleKeyboard.h> 

// --- 2. Pin Map (Final) ---
// (Pins Redacted - v26 එකේ වගේමයි)
#define RMT_TX_PIN CC1101_GDO0 // (v26 එකේ වගේමයි)

// --- (Globals, Callbacks & Classes - v26 එකේ වගේමයි) ---
// (Globals Redacted)

// --- 12. Main Menu (v26 එකේ වගේමයි) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "File Manager", "GPIO", "Settings"};
int totalMenuItems = 10; 
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) { /* ... v26 code ... */ }

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nProject Sinha (v27 - Emperor's Eye) Booting..."); // <-- Version වෙනස් කලා
  
  // (v26 setup...)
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
  // (Folder setup redacted)
  
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin();
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  pBLEScan = BLEDevice::getScan();
  pAdvertising = BLEDevice::getAdvertising(); 
  Serial1.begin(9600, SERIAL_8N1, RDM6300_RX_PIN, RDM6300_TX_PIN); 
  setupRMT();
  
  delay(1000); 
  drawMenu();
  lastButtonTime = millis(); 
}

// --- (Loop, Main Menu, Buttons, Boot, Temp Screens v26 එකේ වගේමයි) ---
// (Functions Redacted)

// -----------------------------------------------------------------
// ----------------- SUB-GHZ APP ("Emperor's Eye") -----------------
// -----------------------------------------------------------------

// --- Menu (වෙනස් කලා) ---
const char* subGhzMenu[] = {"Spectrum Analyzer", "Read Smart", "Read Raw", "Add Manually", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 7; // 7ට වෙනස් කලා

void runSubGhzApp() {
  subGhzMenuIndex = 0; 
  drawSubGhzMenu();
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;

    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      subGhzMenuIndex = (subGhzMenuIndex + 1) % totalSubGhzMenuItems;
      drawSubGhzMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      subGhzMenuIndex = (subGhzMenuIndex - 1 + totalSubGhzMenuItems) % totalSubGhzMenuItems;
      drawSubGhzMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis();
      switch (subGhzMenuIndex) {
        case 0: runSpectrumAnalyzer(); break; // <-- "The Emperor's Eye"
        case 1: runSubGhzReadSmart(); break; 
        case 2: runSubGhzReadRaw(true); break; 
        case 3: runSubGhzAddManually(); break; 
        case 4: runSubGhzAnalyzer(); break;
        case 5: runSubGhzBrowse(); break;
        case 6: return;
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
  u8g2.drawStr(0, y, title.c_str()); y += 14;
  for (int i = 0; i < totalSubGhzMenuItems; i++) { 
    if (i == subGhzMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
    } 
    y += 9; // Spacing
  }
  u8g2.sendBuffer();
}

// --- "The Emperor's Eye" (Spectrum Analyzer) (අලුත්ම) ---
#define SPECTRUM_STEPS 128 // Screen width (තිරයේ පළල)
float spectrumValues[SPECTRUM_STEPS];
float spectrumStartFreq = 430.0; // 430 MHz
float spectrumEndFreq = 436.0;   // 436 MHz

// "map" function එක "float" (දශම) වලට
float mapfloat(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

void runSpectrumAnalyzer() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 30, "Starting Emperor's Eye..."); 
  u8g2.sendBuffer();
  
  // Radio init (OOK)
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1500); return; }

  float stepSize = (spectrumEndFreq - spectrumStartFreq) / SPECTRUM_STEPS;
  
  while(true) {
    // 1. "Emperor" (CPU) එක "Stop" button එක check කරනවා
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      radio.standby();
      lastButtonTime = millis();
      return; // Menu එකට යනවා
    }

    // 2. "Emperor's Eye" (CC1101) එක "Scan" (පරීක්ෂා) කරනවා
    for (int i = 0; i < SPECTRUM_STEPS; i++) {
      float freq = spectrumStartFreq + (i * stepSize);
      // RadioLib එක "physical" (භෞතික) hardware එකට access කරනවා
      radio.setFrequency(freq);
      spectrumValues[i] = radio.getRSSI(false); // false = "wait" (පොරොත්තු) වෙන්න එපා
    }
    
    // 3. "Emperor" (CPU) එක "Graph" (ප්‍රස්තාරය) එක "අඳිනවා" (draws)
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont10_tf);
    
    // Graph (ප්‍රස්තාරය)
    for (int i = 0; i < SPECTRUM_STEPS; i++) {
      // RSSI (-100dBm to -30dBm) එක "Pixel" (පික්සල) (0 to 50) වලට "map" (සිතියම්) කරනවා
      int h = (int)mapfloat(spectrumValues[i], -100.0, -30.0, 0, 50);
      if (h < 0) h = 0;
      if (h > 50) h = 50;
      u8g2.drawVLine(i, 52 - h, h); // Y=52 (පහළ) ඉඳන් උඩට අඳිනවා
    }
    
    // Labels (ලේබල)
    u8g2.drawHLine(0, 53, 128);
    u8g2.drawStr(0, 64, (String(spectrumStartFreq) + "MHz").c_str());
    u8g2.drawStr(90, 64, (String(spectrumEndFreq) + "MHz").c_str());
    
    u8g2.sendBuffer();
  }
}


// --- (අනිත් "Safe" functions v26 එකේ වගේමයි) ---
// (Functions Redacted)

// -----------------------------------------------------------------
// ----------------- (අනිත් "Safe" Apps ඔක්කොම) -----------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v26 code එකේ "File Manager" (ගොනු ගවේෂකය) 
// සහ "සියලුම" (ALL) "Safe" Apps (NFC, LF RFID, IR, iButton, 
// WiFi(Shield), BLE(Shield/Ghost), GPIO, Settings) 
// "assemble" (එකතු) කරලා copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v26
//  into this space.)
// -----------------------------------------------------------------
