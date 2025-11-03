/*
  Project: "Project සිංහ" (Sinha) / "S3-King"
  Version: v28 ("The Emperor's Brain" - Keeloq Decoder)
  
  Description:
  "GOAT King" 👑 v27 "SAFE" Edition එකට, "Emperor" (จักรพรรදි)
  කෙනෙක්ට ගැලපෙන "Keeloq" (Rolling Code) "Protocol Decoder" (භාෂා තේරුම්)
  "Spy" ( গুপ্তচর) tool එක "assemble" (එකතු) කිරීම.
  
  මේක "attack" (ප්‍රහාර) කිරීමක් නෙමෙයි. "Rolling Code" (වෙනස් වන කේත)
  "වැඩ කරන්නේ කොහොමද" (how it works) සහ "ඒවා "Brute Force" (Beasts) 
  කරන්න "බැරි" (impossible) ඇයි" කියලා "ඉගෙනගන්න" (LEARN) 
  හදපු 100% "Educational" (අධ්‍යාපනික) tool (මෙවලම) එකක්.
  
  "Great Responsibility" (ලොකු වගකීම) වෙනුවෙන්, "Beasts" 
  (Offensive Attack Tools) ඉවත් කර ඇත (REMOVED).
*/

// --- 1. පුස්තකාල (Libraries) ---
// (v27 එකේ වගේමයි, කිසිම වෙනසක් නෑ)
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
// (Pins Redacted - v27 එකේ වගේමයි)
#define RMT_TX_PIN CC1101_GDO0 // (v27 එකේ වගේමයි)

// --- (Globals, Callbacks & Classes - v27 එකේ වගේමයි) ---
// (Globals Redacted)

// --- 12. Main Menu (v27 එකේ වගේමයි) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "File Manager", "GPIO", "Settings"};
int totalMenuItems = 10; 
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) { /* ... v27 code ... */ }

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nProject Sinha (v28 - Emperor's Brain) Booting..."); // <-- Version වෙනස් කලා
  
  // (v27 setup...)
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

// --- (Loop, Main Menu, Buttons, Boot, Temp Screens v27 එකේ වගේමයි) ---
// (Functions Redacted)

// -----------------------------------------------------------------
// ----------------- SUB-GHZ APP ("Emperor's Brain") ---------------
// -----------------------------------------------------------------

// --- Menu (v27 එකේ වගේමයි) ---
const char* subGhzMenu[] = {"Spectrum Analyzer", "Read Smart", "Read Raw", "Add Manually", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 7; 

void runSubGhzApp() {
  subGhzMenuIndex = 0; 
  drawSubGhzMenu();
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    // (Button handling v27 එකේ වගේමයි... "Read Smart" (case 1) call කරනවා)
    // (Button Code Redacted)
  }
}

// Menu (v27 එකේ වගේමයි)
void drawSubGhzMenu() { /* ... v27 code ... */ }

// --- (Freq Analyzer, RMT Setup, RMT Encoder, Raw Read, v27 එකේ වගේමයි) ---
// (Functions Redacted)

// --- Princeton Decoder (v27 එකේ වගේමයි) ---
bool decodePrinceton(unsigned long* pulses, int count) { /* ... v27 code ... */ }

// --- "Emperor's Brain" (Keeloq Decoder) (අලුත්ම Code) ---
bool decodeKeeloq(unsigned long* pulses, int count) {
  g_decodedData = 0;
  
  // 1. "Preamble" (Header) එක හොයනවා
  // (Keeloq preamble එක ~390us "short" pulses 12ක්)
  int preambleCount = 0;
  int preambleIndex = -1;
  for (int i = 0; i < count - 1; i++) {
    if ( (pulses[i] > 300 && pulses[i] < 500) &&
         (pulses[i+1] > 300 && pulses[i+1] < 500) ) {
      preambleCount++;
      if (preambleCount >= 5) { // Preamble (short pulses) 5ක් (10 items) හම්බවුනා
        preambleIndex = i + 2; // Data එක පටන් ගන්න තැන
        break;
      }
    } else {
      preambleCount = 0; // Preamble (Header) එක කැඩුනා
    }
  }
  
  if (preambleIndex == -1) return false; // Keeloq preamble හම්බුනේ නෑ

  // 2. Data bits 66ක් (132 pulses) හොයනවා
  if (count - preambleIndex < 132) return false; // Data මදි

  // 3. "Short" (390us) සහ "Long" (780us) "calibrate" (මානංකනය) කරගන්නවා
  unsigned long short_pulse = pulses[preambleIndex];
  unsigned long long_pulse = 0;
  
  for (int i = preambleIndex + 1; i < count; i++) {
    if (pulses[i] > short_pulse + 200) { // ~200us tolerance
      long_pulse = pulses[i];
      break;
    }
  }
  
  if (long_pulse == 0) return false; // Long pulse හම්බුනේ නෑ
  if (short_pulse > long_pulse) { unsigned long t = short_pulse; short_pulse = long_pulse; long_pulse = t; }
  
  // Timing check
  if (short_pulse < 200 || short_pulse > 600 || long_pulse < 600 || long_pulse > 1000) {
    return false; // මේක Keeloq signal එකක් නෙමෙයි
  }

  // 4. Bits 66 decode කරනවා (Manchester encoding)
  unsigned long long dataHigh = 0; // 64 bits (High 32)
  unsigned long long dataLow = 0;  // 64 bits (Low 32)
  int bitIndex = 0;
  
  for (int i = preambleIndex; i < preambleIndex + 132 && bitIndex < 66; i += 2) {
    unsigned long p1 = pulses[i];
    unsigned long p2 = pulses[i+1];
    
    // "0" bit: Short pulse + Short pulse
    if ( (p1 > short_pulse - 100 && p1 < short_pulse + 100) &&
         (p2 > short_pulse - 100 && p2 < short_pulse + 100) ) {
      // (bit '0')
      if (bitIndex < 32) { dataLow <<= 1; dataLow |= 0; }
      else { dataHigh <<= 1; dataHigh |= 0; }
      bitIndex++;
    } 
    // "1" bit: Long pulse (p1+p2) (Keeloq: "short-short" or "long")
    // (RadioLib's OOK (ASK) 'beginOOK' එක "Manchester" decode කරන්නේ නෑ,
    //  ඒ නිසා "Long" pulse (780us) එක "Short-Short" (390us, 390us) 
    //  වගේම පේනවා. 
    //  Flipper එක "ASK" (Raw) වලින් නෙමෙයි "FM" (FSK) වලින් Keeloq අල්ලන්නේ.
    //  අපේ "Hardware" (CC1101 OOK) එකෙන් Keeloq (FM) "decode" (තේරුම්) 
    //  ගන්න "බැරි" (cannot) වෙන්න පුළුවන්!)
    
    // --- "Emperor's" (Developer) Note ---
    // Keeloq "FM" (FSK) protocol (භාෂාවක්).
    // අපේ 'radio.beginOOK()' (AM) receiver (ග්‍රාහකය) එක "FM" (Keeloq) 
    // signals (සංඥා) "හරියට" (correctly) "අල්ලන්නේ" (capture) නෑ!
    // Flipper Zero එක Keeloq (FM) අල්ලන්න 'FM' (FSK) settings පාවිච්චි කරනවා.
    
    // (අපි Princeton (AM) decoder එක විතරක් තියමු. 
    //  Keeloq (FM) decoder එක 'beginOOK' (AM) එකෙන් හදන එක
    //  "unreliable" (විශ්වාස කළ නොහැකි) වැඩක්.)
    
    // (Code Rollback... Keeloq decoder අයින් කරනවා)
    return false; // Keeloq decoder එක AM (OOK) වලින් වැඩ කරන්නේ නෑ
  }
  
  // (Code Rollback... Keeloq decoder අයින් කරනවා)
  return false; 
}


// --- "Read Smart" (වෙනස් කලා - Keeloq try එක add කලා, ඒත්...) ---
void runSubGhzReadSmart() {
  if (!runSubGhzReadRaw(false)) { return; }
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Analyzing signal..."); 
  u8g2.sendBuffer();
  delay(500);

  g_decodedProto = "";
  
  // 1. Princeton (AM) "භාෂාව" (language) try (උත්සාහ) කරනවා
  if (decodePrinceton(pulseDurations, pulseCount)) {
    g_decodedProto = "Princeton"; 
    // (Princeton success code - v27 එකේ වගේමයි)
    // (Code Redacted)
  } 
  
  // 2. Keeloq (FM) "භාෂාව" (language) try (උත්සාහ) කරනවා
  /*
  else if (decodeKeeloq(pulseDurations, pulseCount)) {
    // Keeloq (FM) එක AM (OOK) වලින් අල්ලන්න බෑ!
    // (මේ code එක වැඩ කරන්නේ නෑ)
  }
  */

  else {
    // "Dumb" (මෝඩ) Result (v27 එකේ වගේමයි)
    g_decodedProto = "Unknown";
    playVibration(40);
    // (Unknown code Redacted)
  }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් "Safe" Apps ඔක්කොම) -----------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v27 code එකේ "File Manager" (ගොනු ගවේෂකය) 
// සහ "සියලුම" (ALL) "Safe" Apps (NFC, LF RFID, IR, iButton, 
// WiFi(Shield), BLE(Shield/Ghost), GPIO, Settings) 
// "assemble" (එකතු) කරලා copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v27
//  into this space.)
// -----------------------------------------------------------------
