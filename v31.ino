/*
  Project: "Project සිංහ" (Sinha) / "S3-King"
  Version: v28 ("The Emperor's Guard" - Eyes + Ears)
  
  Description:
  "GOAT King" 👑 v27 "SAFE" Edition එක, "Emperor" (จักรพรรදි)
  කෙනෙක්ට ගැලපෙන, "Core" (මූලික) "Sub-GHz Sniffer" (අහගෙන ඉන්න) එක
  "re-write" (අලුතෙන් ලියන) කිරීම.
  
  "Blind Guard" (අන්ධ මුරකරුවා) (v27 - duration only) 
  "fire" (අයින්) කරලා, "Emperor's Guard" (v28 - duration + level) 
  "hire" (බඳවා) ගත්තා.
  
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

// --- 8. Sub-GHz Setup (සම්පූර්ණයෙන්ම වෙනස් කලා) ---
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
#define MAX_PULSES 1024

// --- "The Emperor's Guard" (Eyes + Ears) Struct ---
struct PulseEvent {
  uint32_t duration; // "Ears" (කන්) - කොච්චර වෙලාද?
  bool level;        // "Eyes" (ඇස්) - HIGH (1) ද LOW (0) ද?
};
volatile PulseEvent pulseEvents[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;

float currentSubGhzFreq = 433.92;
float frequenciesToScan[] = {315.0, 433.92, 868.0, 915.0};
int numFrequencies = 4;

// --- Decoder Globals ---
unsigned long g_decodedData = 0; 
String g_decodedProto = "";
// Keeloq Globals (අලුත්)
unsigned long g_keeloqSerial = 0;
unsigned long g_keeloqButton = 0;
unsigned long g_keeloqHop = 0;

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nProject Sinha (v28 - Emperor's Guard) Booting..."); // <-- Version වෙනස් කලා
  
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

  // --- "Emperor's Guard" (Sub-GHz) Setup ---
  pinMode(CC1101_GDO0, INPUT); // GDO0 (RX) pin එක "Input" (ඇතුල්) කරනවා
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
// ----------------- SUB-GHZ APP ("Emperor's Guard") ---------------
// -----------------------------------------------------------------

// --- Menu (v27 එකේ වගේමයි) ---
const char* subGhzMenu[] = {"Spectrum Analyzer", "Read Smart", "Read Raw", "Add Manually", "Freq Analyzer", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 7; 

// --- (runSubGhzApp, drawSubGhzMenu v27 එකේ වගේමයි) ---
// (Functions Redacted)

// --- "Emperor's Guard" (ISR) (සම්පූර්ණයෙන්ම අලුත්) ---
// (v27 'subGhzPulseISR' එක replace කරනවා)
void IRAM_ATTR subGhzPulseISR() {
  // "Stopwatch" (කාල ගණකය)
  unsigned long now = micros();
  unsigned long duration = now - lastTime;
  lastTime = now;

  if (!capturing || pulseCount >= MAX_PULSES) return;

  // "Eyes" (ඇස්) 👁️
  // "ISR" (බාධා) එක "CHANGE" (වෙනස්) උනා. 
  // "දැන්" (now) "level" (මට්ටම) එක `digitalRead` කරාම, 
  // ඒ "අලුත්" (new) level (මට්ටම) එක.
  bool currentLevel = digitalRead(CC1101_GDO0);
  
  // "Ears" (කන්) 👂
  // "duration" (කාලය) එක, "අවසන්" (finished) උන pulse (ස්පන්දන) එකේ.
  // ඒ කියන්නේ "පරණ" (previous) "level" (මට්ටම) එකේ.
  bool previousLevel = !currentLevel;

  // "Guard" (මුරකරුවා) "වාර්තා" (reports) කරනවා:
  // "Emperor (จักรพรรදි)! 'level' (මට්ටම) `previousLevel` එක, 
  // `duration` (කාලය) 'මෙච්චර' (this much) වෙලා "තිබ්බා" (was)!"
  pulseEvents[pulseCount].duration = duration;
  pulseEvents[pulseCount].level = previousLevel; 
  pulseCount++;
}

// --- "Raw Read" (වෙනස් කලා) ---
// (v27 'runSubGhzReadRaw' එක replace කරනවා)
bool runSubGhzReadRaw(bool askSave) {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Reading Raw Signal..."); 
  u8g2.drawStr(0, 30, ("Freq: " + String(currentSubGhzFreq) + "MHz").c_str()); 
  u8g2.drawStr(0, 45, "Waiting for signal..."); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();
  
  // "AM" (OOK) "Receiver" (ග්‍රාහකය) එක "on" (ක්‍රියාත්මක) කරනවා
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1500); return false; }
  
  pulseCount = 0;
  capturing = true;
  lastTime = micros(); // "Stopwatch" (කාල ගණකය) "Start" (ආරම්භ) කරනවා
  attachInterrupt(digitalPinToInterrupt(CC1101_GDO0), subGhzPulseISR, CHANGE);
  
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      lastButtonTime = millis();
      capturing = false; 
      detachInterrupt(digitalPinToInterrupt(CC1101_GDO0)); 
      break; 
    }
    if (pulseCount > 0) {
      u8g2.setFont(u8g2_font_profont12_mf); 
      u8g2.drawStr(0, 45, ("Pulses: " + String(pulseCount)).c_str()); 
      u8g2.sendBuffer();
    }
  }
  
  capturing = false;
  detachInterrupt(digitalPinToInterrupt(CC1101_GDO0));
  
  // "Guard" (මුරකරුවා) "වාර්තා" (reports) කරපු "පළවෙනි" (first) pulse (ස්පන්දන)
  // එක "noise" (ඝෝෂාව) (time since start) නිසා, "අයින්" (ignore) කරනවා.
  if (pulseCount < 10) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Signal too short!"); u8g2.sendBuffer(); delay(1500); return false; }
  
  playVibration(80);
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Raw Signal Caught!"); 
  u8g2.drawStr(0, 30, ("Pulses: " + String(pulseCount-1)).c_str()); // -1 (first pulse)
  u8g2.setFont(u8g2_font_profont10_mf); 
  if(askSave) { u8g2.drawStr(0, 64, "Right=Save, Left=Back"); }
  u8g2.sendBuffer();
  
  if(askSave) {
    if (waitForSaveOrBack()) { 
      saveSubGhzRaw(); // "Raw" (Eyes+Ears) data එක save කරනවා
    }
  }
  return true; // Read OK
}

// --- "Raw Save" (වෙනස් කලා) ---
// (v27 'saveSubGhzRaw' එක replace කරනවා)
void saveSubGhzRaw() {
  // (File name logic v27 එකේ වගේමයි)
  
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println("Filetype: Flipper SubGhz Raw (DIY Emperor's Guard)");
    file.println("Version: 2"); // <-- Version 2 (Eyes+Ears)
    file.println("Freq: " + String(currentSubGhzFreq));
    file.println("Pulses: " + String(pulseCount-1)); // -1 (first pulse)
    
    // "Emperor's Guard" (Eyes+Ears) data එක "save" (සුරකින්න) කරනවා
    for(int i=1; i<pulseCount; i++) { // 1න් පටන් ගන්නවා
      String line = "Level: " + String(pulseEvents[i].level);
      line += ", Duration: " + String(pulseEvents[i].duration);
      file.println(line);
    }
    file.close(); 
    // (Save success/fail message - redacted)
  } else { 
    // (Save fail message - redacted)
  }
  u8g2.sendBuffer(); delay(1500);
}

// --- "Raw Replay" (වෙනස් කලා) ---
// (v27 'replaySubGhzRaw' එක replace කරනවා)
void replaySubGhzRaw(String filename) {
  File file = SD.open(filename);
  if (!file) { /* ... error handling ... */ return; }
  
  // "Version" (සංස්කරණය) check (පරීක්ෂා) කරනවා
  String line = file.readStringUntil('\n'); // Filetype
  bool isV2 = (line.indexOf("Emperor's Guard") != -1);
  
  line = file.readStringUntil('\n'); // Version
  line = file.readStringUntil('\n'); // Freq
  currentSubGhzFreq = line.substring(6).toFloat();
  line = file.readStringUntil('\n'); // Pulses
  int numPulses = line.substring(8).toInt();
  if (numPulses > MAX_PULSES) { /* ... error handling ... */ file.close(); return; }
  
  // (UI Code redacted)

  // Radio init
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { /* ... error handling ... */ return; }
  
  // --- "Emperor's" Power Setting! ---
  radio.setOutputPower(10); // 10dBm (PA On!)
  
  radio.transmitDirect();
  
  for(int repeat = 0; repeat < 5; repeat++) { // 5 වතාවක් යවනවා
    for(int i=0; i<numPulses; i++) {
      if(isV2) {
        // "Emperor's Guard" (v2) File: "Eyes" (ඇස්) (Level) එක "respect" (ගරු) කරනවා
        String line = file.readStringUntil('\n');
        bool level = (line.substring(7, 8) == "1");
        int duration = line.substring(21).toInt();
        radio.digitalWrite(level);
        delayMicroseconds(duration);
      } else {
        // "Blind Guard" (v1) File: (v27 එකේ වගේමයි)
        unsigned long duration = file.readStringUntil('\n').toInt();
        if(i % 2 == 0) radio.digitalWrite(HIGH); // ON
        else radio.digitalWrite(LOW); // OFF
        delayMicroseconds(duration);
      }
    }
    if(isV2) file.seek(0); // "v2" file (ගොනුව) එක "rewind" (ආපසු) කරනවා
  }
  radio.standby();
  file.close();
  
  playVibration(100);
  delay(1000);
}


// --- "Princeton" Decoder (වෙනස් කලා) ---
// (v27 'decodePrinceton' එක replace කරනවා)
// "Emperor's Guard" (Eyes+Ears) data එක "භාවිතා" (uses) කරනවා
bool decodePrinceton(PulseEvent* pulses, int count) {
  g_decodedData = 0;
  
  // 1. "Sync" (Long LOW) pulse එක හොයනවා
  int syncIndex = -1;
  for (int i = 1; i < count; i++) { // 1න් පටන් ගන්නවා
    if ( pulses[i].level == LOW && 
         (pulses[i].duration > 3000 && pulses[i].duration < 15000) ) {
      syncIndex = i;
      break;
    }
  }
  if (syncIndex == -1 || (count - (syncIndex+1) < 48)) return false; // Sync නෑ, or Data මදි

  // 2. "Short" (HIGH) "calibrate" (මානංකනය) කරගන්නවා
  unsigned long short_pulse = pulses[syncIndex + 1].duration;
  if (short_pulse < 150 || short_pulse > 600) return false;

  // 3. Bits 24 decode කරනවා
  unsigned long data = 0;
  int bitIndex = 0;
  
  for (int i = syncIndex + 1; i < syncIndex + 49 && bitIndex < 24; i += 2) {
    PulseEvent p1 = pulses[i];   // 1st pulse (HIGH)
    PulseEvent p2 = pulses[i+1]; // 2nd pulse (LOW)
    
    // "0" bit: Short HIGH, Long LOW
    if ( (p1.level == HIGH && (p1.duration > short_pulse-100 && p1.duration < short_pulse+100)) &&
         (p2.level == LOW  && (p2.duration > (short_pulse*3)-200 && p2.duration < (short_pulse*3)+200)) ) {
      data <<= 1;
      data |= 0;
    } 
    // "1" bit: Long HIGH, Short LOW
    else if ( (p1.level == HIGH && (p1.duration > (short_pulse*3)-200 && p1.duration < (short_pulse*3)+200)) &&
              (p2.level == LOW  && (p2.duration > short_pulse-100 && p2.duration < short_pulse+100)) ) {
      data <<= 1;
      data |= 1;
    } 
    // "F" (Float) bit (සමහර remote වල): Short HIGH, Short LOW
    else if ( (p1.level == HIGH && (p1.duration > short_pulse-100 && p1.duration < short_pulse+100)) &&
              (p2.level == LOW  && (p2.duration > short_pulse-100 && p2.duration < short_pulse+100)) ) {
      data <<= 1;
      data |= 0; // "F" එක "0" එකක් විදියට ගමු
    } 
    else {
      return false; // Pattern එක කැඩුනා, Princeton නෙවෙයි
    }
    bitIndex++;
  }
  
  g_decodedData = data;
  return true; // හුරේ! Decode උනා!
}

// --- "Keeloq" Decoder ("Emperor's Brain") (අලුත්ම) ---
bool decodeKeeloq(PulseEvent* pulses, int count) {
  g_decodedData = 0;
  
  // 1. "Preamble" (Header) එක හොයනවා
  // (Keeloq preamble එක ~390us "short" pulses 12ක්, HIGH/LOW මාරු වෙන)
  int preambleCount = 0;
  int preambleIndex = -1;
  unsigned long short_pulse = 0;
  
  for (int i = 1; i < count - 1; i++) { // 1න් පටන් ගන්නවා
    // "Short" (කෙටි) (200-600us) pulse එකක්ද?
    if (pulses[i].duration > 200 && pulses[i].duration < 600) {
      // "Level" (මට්ටම) එක "මාරු" (alternate) වෙනවද?
      if (pulses[i].level != pulses[i+1].level) {
        preambleCount++;
        short_pulse = pulses[i].duration; // "Short" (කෙටි) pulse එක "calibrate" (මානංකනය) කරගන්නවා
        if (preambleCount >= 10) { // Preamble (Header) 10ක් (short pulses) හම්බවුනා
          preambleIndex = i + 1; // Data (තොරතුරු) පටන් ගන්න තැන
          break;
        }
      } else {
        preambleCount = 0; // Preamble (Header) එක කැඩුනා
      }
    } else {
      preambleCount = 0; // Preamble (Header) එක කැඩුනා
    }
  }
  
  if (preambleIndex == -1) return false; // Keeloq preamble (ශීර්ෂකය) හම්බුනේ නෑ

  // 2. Data bits 66ක් හොයනවා (Manchester encoding)
  if (count - preambleIndex < 66) return false; // Data (තොරතුරු) මදි

  // 3. Decode 66 bits (Manchester Encoding)
  // "Emperor's Guard" (Eyes+Ears) "භාවිතා" (uses) කරනවා!
  // '1' = HIGH-to-LOW (Falling edge) (HIGH pulse එකක් ඉවර වුනා)
  // '0' = LOW-to-HIGH (Rising edge) (LOW pulse එකක් ඉවර වුනා)
  
  unsigned long long data = 0; // 64 bits (Keeloq 66 bits)
  
  for (int i = preambleIndex; i < preambleIndex + 66; i++) {
    PulseEvent p = pulses[i];
    
    // Check (පරීක්ෂා) if pulse (ස්පන්දනය) is "short" (කෙටි)
    if (p.duration < short_pulse - 150 || p.duration > short_pulse + 150) {
      return false; // Bad timing, Manchester නෙමෙයි
    }

    data <<= 1;
    if (p.level == HIGH) { // A 'HIGH' pulse just finished...
      data |= 1; // ...so it must have been a '1' (HIGH-to-LOW)
    } else { // A 'LOW' pulse just finished...
      data |= 0; // ...so it must have been a '0' (LOW-to-HIGH)
    }
  }
  
  // 4. "Emperor" (จักรพรรදි) "තේරුම්" (understands) ගත්තා!
  // (Data එක 66-bit නිසා, 'unsigned long long' එකෙන් "extract" (උපුටා) කරනවා)
  // (අපි අන්තිම 64 bits ගමු)
  unsigned long dataHigh = (data >> 32) & 0xFFFFFFFF;
  unsigned long dataLow = data & 0xFFFFFFFF;

  // Keeloq structure (64 bits)
  g_keeloqSerial = (dataHigh >> 4) & 0xFFFFFFF; // 28-bit Serial
  g_keeloqButton = dataHigh & 0xF;            // 4-bit Button
  unsigned long hopHigh = dataLow >> 16;
  unsigned long hopLow = dataLow & 0xFFFF;
  g_keeloqHop = (hopHigh << 16) | hopLow; // 32-bit Hop (Rolling Code + VLOW)
  
  g_decodedProto = "Keeloq (Rolling)";
  return true; // Success!
}


// --- "Read Smart" (වෙනස් කලා - Keeloq "try" (උත්සාහ) කරනවා) ---
void runSubGhzReadSmart() {
  if (!runSubGhzReadRaw(false)) { return; } // "Emperor's Guard" (v28) එකෙන් data අල්ලගන්නවා
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Analyzing signal..."); 
  u8g2.sendBuffer();
  delay(500);

  g_decodedProto = "";
  
  // 1. "Guard's Language" (Princeton) "try" (උත්සාහ) කරනවා
  if (decodePrinceton(pulseEvents, pulseCount)) {
    g_decodedProto = "Princeton"; 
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
      saveSubGhzSmart(); 
    }
  } 
  
  // 2. "King's Language" (Keeloq) "try" (උත්සාහ) කරනවා
  else if (decodeKeeloq(pulseEvents, pulseCount)) {
    g_decodedProto = "Keeloq (Rolling)";
    playVibration(100);
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 12, ("Proto: " + g_decodedProto).c_str()); 
    char hexData[10];
    sprintf(hexData, "S/N: 0x%lX", g_keeloqSerial); 
    u8g2.drawStr(0, 26, hexData); 
    sprintf(hexData, "Btn: 0x%lX", g_keeloqButton); 
    u8g2.drawStr(0, 40, hexData); 
    sprintf(hexData, "Hop: 0x%lX", g_keeloqHop); 
    u8g2.drawStr(0, 54, hexData); 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Right=Save Smart, Left=Back"); 
    u8g2.sendBuffer();
    
    // (Keeloq data එක save කරනවා)
    g_decodedData = g_keeloqSerial; // Serial එක save කරමු
    if (waitForSaveOrBack()) { 
      saveSubGhzSmart(); 
    }
  }

  else {
    // "Dumb" (මෝඩ) Result (v27 එකේ වගේමයි)
    g_decodedProto = "Unknown";
    playVibration(40);
    // (Unknown code Redacted)
  }
}

// --- "Smart" Save (වෙනස් කලා) ---
void saveSubGhzSmart() {
  // (File name logic v27 එකේ වගේමයි)
  
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println("Filetype: Flipper SubGhz Smart (DIY Emperor's Guard)");
    file.println("Version: 2");
    file.println("Protocol: " + g_decodedProto);
    file.println("Freq: " + String(currentSubGhzFreq));
    if (g_decodedProto == "Princeton") {
      file.println("Data: " + String(g_decodedData, HEX)); 
    } else if (g_decodedProto == "Keeloq (Rolling)") {
      file.println("Serial: " + String(g_keeloqSerial, HEX));
      file.println("Button: " + String(g_keeloqButton, HEX));
      file.println("Hop: " + String(g_keeloqHop, HEX));
    }
    file.close(); 
    // (Save success/fail message - redacted)
  } else { 
    // (Save fail message - redacted)
  }
  u8g2.sendBuffer(); delay(1500);
}


// --- (අනිත් "Safe" functions v27 එකේ වගේමයි) ---
// (Functions Redacted)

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
