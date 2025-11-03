/*
  DIY Flipper - "Ultimate GOAT" v13 - Advanced Infrared (Raw)
  - විස්තරය: Infrared App එක "GOAT Level" කිරීම.
    - "Read (Known)" (TV වගේ) සහ "Read Raw (Unknown)" (AC, Fan වගේ)
      කියලා options දෙකක් add කලා.
    - Raw signals (.ir file) save කරන්නත්, Replay කරන්නත්
      functionality එක add කලා.
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card & CC1101
#include <SD.h>               // SD Card
#include <IRremote.h>         // Infrared (v3.x or v4.x)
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

// --- 6. IR Setup (වෙනස් කලා) ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
//decode_results results; // This is now part of IrReceiver.decodedIRData in v3+
#define RAW_BUFFER_LENGTH 750 // Raw IR signal වලට ලොකු buffer එකක් ඕන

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

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v13 - Ultimate IR)");
  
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

  // --- IR, NFC, SubGHz ---
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK); // v3+
  IrSender.begin(); // v3+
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
      case 2: runInfraredApp(); break; // <-- මේක දැන් "Ultimate GOAT"
      case 3: runIButtonApp(); break; 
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
void drawBootScreen() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr);
  u8g2.drawStr(15, 20, "DIY Flipper");
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 40, "Booting...");
  u8g2.sendBuffer();
}
void drawSelectedScreen(const char* selectedItem) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr); 
  u8g2.drawStr(20, 30, "Selected:");
  u8g2.drawStr(20, 50, selectedItem);
  u8g2.sendBuffer();
}

// -----------------------------------------------------------------
// ----------------- INFRARED APP (Ultimate GOAT) ------------------
// -----------------------------------------------------------------

const char* irMenu[] = {"Read (Known)", "Read Raw (Unknown)", "Saved Signals", "Back"};
int irMenuIndex = 0;
int totalIrMenuItems = 4; // 4ට වෙනස් කලා

void runInfraredApp() {
  irMenuIndex = 0; 
  drawInfraredMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      irMenuIndex = (irMenuIndex + 1) % totalIrMenuItems;
      drawInfraredMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      irMenuIndex = (irMenuIndex - 1 + totalIrMenuItems) % totalIrMenuItems;
      drawInfraredMenu(); 
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      delay(200); 
      switch (irMenuIndex) {
        case 0: readKnownIRSignal(); break; // පරණ function එක
        case 1: readRawIRSignal(); break;   // අලුත් function එක
        case 2: browseIRSignals(); break; 
        case 3: return;
      }
      drawInfraredMenu(); 
    }
  }
}

// Menu එක update කලා
void drawInfraredMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- Infrared (Ultimate) ---"); y += 16;
  for (int i = 0; i < totalIrMenuItems; i++) { 
    if (i == irMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, irMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, irMenu[i]); 
    } 
    y += 12; // Spacing
  }
  u8g2.sendBuffer();
}

// මේක v12 එකේ තිබ්බ `readIRSignal` function එකමයි, නම විතරක් වෙනස් කලා
void readKnownIRSignal() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Listening (Known)..."); 
  u8g2.drawStr(0, 30, "Point remote & press"); 
  u8g2.sendBuffer();
  
  IrReceiver.resume(); // Receive next value
  
  while(true) {
    if (IrReceiver.decode()) {
      // Decode (තේරුම්) ගන්න පුළුවන් protocol එකක් විතරක් පෙන්නනවා
      if (IrReceiver.decodedIRData.protocol != UNKNOWN) {
        playVibration(80);
        u8g2.clearBuffer(); 
        u8g2.drawStr(0, 12, "Signal Received!"); 
        String protocol = getProtocolName(IrReceiver.decodedIRData.protocol); 
        u8g2.drawStr(0, 26, ("Proto: " + protocol).c_str()); 
        String addr = "Addr: 0x" + String(IrReceiver.decodedIRData.address, HEX); 
        u8g2.drawStr(0, 40, addr.c_str()); 
        String cmd = "Cmd: 0x" + String(IrReceiver.decodedIRData.command, HEX); 
        u8g2.drawStr(0, 54, cmd.c_str()); 
        u8g2.sendBuffer(); 
        
        if (waitForSaveOrBack()) { 
          saveIRSignal(false); // false = "Known" signal
        }
      }
      IrReceiver.resume(); 
      return; 
    }
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); IrReceiver.resume(); return; }
  }
}

// --- අලුත්ම "Raw" IR Function එක ---
void readRawIRSignal() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Listening (RAW)..."); 
  u8g2.drawStr(0, 30, "Point AC/Fan remote");
  u8g2.drawStr(0, 45, "and press a button");
  u8g2.sendBuffer();

  IrReceiver.resume();
  
  while(true) {
    if (IrReceiver.decode()) {
      playVibration(80);
      u8g2.clearBuffer(); 
      u8g2.drawStr(0, 12, "RAW Signal Caught!"); 
      
      String proto = "Proto: ";
      if (IrReceiver.decodedIRData.protocol == UNKNOWN) {
        proto += "UNKNOWN";
      } else {
        proto += getProtocolName(IrReceiver.decodedIRData.protocol);
      }
      u8g2.drawStr(0, 26, proto.c_str()); 
      
      String len = "Pulses: " + String(IrReceiver.decodedIRData.rawlen);
      u8g2.drawStr(0, 40, len.c_str()); 
      u8g2.sendBuffer(); 
      
      if (waitForSaveOrBack()) { 
        saveIRSignal(true); // true = "Raw" signal
      }
      IrReceiver.resume(); 
      return; 
    }
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); IrReceiver.resume(); return; }
  }
}

// --- Save Function එක Upgrade කලා ---
void saveIRSignal(bool isRaw) {
  if (!SD.exists("/ir_signals")) { SD.mkdir("/ir_signals"); }
  
  int fileNum = 0; 
  String filename;
  
  if (isRaw) {
    do { fileNum++; filename = "/ir_signals/RAW_" + String(fileNum) + ".ir"; } while (SD.exists(filename));
  } else {
    do { fileNum++; filename = "/ir_signals/KNOWN_" + String(fileNum) + ".txt"; } while (SD.exists(filename));
  }

  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 20, "Saving as..."); 
  u8g2.drawStr(0, 40, filename.c_str()); 
  u8g2.sendBuffer();
  
  File file = SD.open(filename, FILE_WRITE);
  
  if (file) {
    if (isRaw) {
      // --- අලුත් "Raw" file format එක ---
      file.println("Filetype: Flipper IR Raw");
      file.println("Version: 1");
      file.println("Protocol: RAW");
      file.println("Frequency: 38"); // (Most are 38kHz)
      file.print("RAW_Data: ");
      // `decodedIRData.rawbuf` එකේ තියෙන timings ටික save කරනවා
      // (array[0] is start gap, skip it)
      for (int i = 1; i < IrReceiver.decodedIRData.rawlen; i++) {
        file.print(IrReceiver.decodedIRData.rawbuf[i] * MICROS_PER_TICK);
        file.print(" ");
      }
      file.println();
    } else {
      // --- පරණ "Known" file format එක ---
      file.println("Filetype: Flipper IR Known");
      file.println("Version: 1");
      file.println(IrReceiver.decodedIRData.protocol);
      file.println(IrReceiver.decodedIRData.address);
      file.println(IrReceiver.decodedIRData.command);
      file.println(IrReceiver.decodedIRData.numberOfBits);
    }
    file.close(); 
    Serial.println("Saved file: " + filename); 
    u8g2.drawStr(0, 60, "Save Success!");
  } else { 
    Serial.println("Failed to save file"); 
    u8g2.drawStr(0, 60, "Save Failed!"); 
  }
  u8g2.sendBuffer(); 
  delay(1500);
}

// Browse function එකේ වෙනසක් නෑ
void browseIRSignals() {
  File root = SD.open("/ir_signals"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedSignals[30]; int signalCount = 0; File file = root.openNextFile(); while(file && signalCount < 30) { if (!file.isDirectory()) savedSignals[signalCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (signalCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentSignal = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Saved Signals ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentSignal - (currentSignal % 4) + i; if (fileIndex < signalCount) { if (fileIndex == currentSignal) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Send, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentSignal = (currentSignal + 1) % signalCount; delay(200); } 
    if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentSignal = (currentSignal - 1 + signalCount) % signalCount; delay(200); } 
    if (digitalRead(BTN_LEFT) == LOW) { playVibration(40); delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { playVibration(60); delay(200); sendIRSignal("/ir_signals/" + savedSignals[currentSignal]); }
  }
}

// --- Send Function එක Upgrade කලා ---
void sendIRSignal(String filename) {
  File file = SD.open(filename); 
  if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  
  // File type එක check කරනවා
  String filetype = file.readStringUntil('\n'); filetype.trim();
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(20, 30, "Sending Signal..."); 
  u8g2.drawStr(0, 50, filename.c_str()); 
  u8g2.sendBuffer();
  
  IrReceiver.disable(); // Sending
  
  if (filetype == "Filetype: Flipper IR Raw") {
    // --- "Raw" .ir file එකක් Replay කරනවා ---
    String rawDataLine = "";
    int freq = 38; // default
    while (file.available()) {
      String line = file.readStringUntil('\n'); line.trim();
      if (line.startsWith("Frequency: ")) { freq = line.substring(11).toInt(); }
      if (line.startsWith("RAW_Data: ")) { rawDataLine = line.substring(10); }
    }
    file.close();

    if (rawDataLine.length() > 0) {
      // Data line එක parse කරලා array එකක් හදනවා
      int rawLen = 0;
      uint16_t rawData[RAW_BUFFER_LENGTH];
      int startIndex = 0; int endIndex = 0;
      
      while (rawLen < RAW_BUFFER_LENGTH) {
        endIndex = rawDataLine.indexOf(' ', startIndex);
        if (endIndex == -1) break; 
        unsigned long duration = rawDataLine.substring(startIndex, endIndex).toInt();
        if (duration > 65000) duration = 65000; // overflow
        rawData[rawLen++] = (uint16_t)duration;
        startIndex = endIndex + 1;
      }
      
      // Raw signal එක send කරනවා
      IrSender.sendRaw(rawData, rawLen, freq);
    }
    
  } else if (filetype == "Filetype: Flipper IR Known" || filetype.toInt() > 0) {
    // --- "Known" .txt file එකක් Replay කරනවා (පරණ විදිය) ---
    decode_type_t protocol;
    uint16_t address;
    uint16_t command;
    uint8_t bits;

    if(filetype.toInt() > 0) { // v12 එකේ පරණම files
      file.close();
      file = SD.open(filename); // ආයෙ open කරනවා
      protocol = (decode_type_t)file.readStringUntil('\n').toInt(); 
      address = file.readStringUntil('\n').toInt(); 
      command = file.readStringUntil('\n').toInt(); 
      bits = file.readStringUntil('\n').toInt();
    } else { // v13 "Known" file
      file.readStringUntil('\n'); // Version line
      protocol = (decode_type_t)file.readStringUntil('\n').toInt();
      address = file.readStringUntil('\n').toInt();
      command = file.readStringUntil('\n').toInt();
      bits = file.readStringUntil('\n').toInt();
    }
    file.close();
    
    // Known signal එක send කරනවා
    IrSender.send(protocol, address, command, 3); // 3 repeats
  }

  IrReceiver.enable(); // Back to receiving
  delay(1000);
}


String getProtocolName(decode_type_t protocol) {
  switch (protocol) { case NEC: return "NEC"; case SONY: return "SONY"; case RC5: return "RC5"; case RC6: return "RC6"; case PANASONIC: return "PANASONIC"; case JVC: return "JVC"; case SAMSUNG: return "SAMSUNG"; case WHYNTER: return "WHYNTER"; default: return "UNKNOWN"; }
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v12 code එකේ Settings, GPIO, BadUSB,
// Bluetooth, WiFi (GOAT), iButton, Sub-GHz (GOAT), 
// සහ NFC (GOAT) App code ඔක්කොම සම්පූර්ණයෙන්ම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v12
//  (runSettingsApp, runGPIOApp, runBadUSBApp, 
//  runBluetoothApp, runWiFiApp, runIButtonApp,
//  runSubGhzApp, runNFCApp
//  and all their helper functions)
//  into this space.)
// -----------------------------------------------------------------


// (පරණ v12 functions ටික copy-paste කලා කියලා හිතමු)
void runSubGhzApp() { /* ... v12 code ... */ }
void IRAM_ATTR subGhzISR() { /* ... v12 code ... */ }
void drawSubGhzMenu() { /* ... v12 code ... */ }
void runFreqAnalyzer() { /* ... v12 code ... */ }
void readRawSubGhz() { /* ... v12 code ... */ }
void saveSubGhzSignal() { /* ... v12 code ... */ }
void browseSubGhzSignals() { /* ... v12 code ... */ }
void sendSubGhzSignal(String filename) { /* ... v12 code ... */ }

void runNFCApp() { /* ... v12 code ... */ }
void drawNFCMenu() { /* ... v12 code ... */ }
void readNFCCard() { /* ... v12 code ... */ }
String getNFCTagType(uint8_t* uid, uint8_t uidLength) { /* ... v12 code ... */ }
bool waitForSaveOrBack() { /* ... v12 code ... */ }
void saveNFCCard(uint8_t* uid, uint8_t uidLength, String type) { /* ... v12 code ... */ }
void dumpMifareClassic(File file, uint8_t* uid) { /* ... v12 code ... */ }
void browseNFCCards(bool doEmulate) { /* ... v12 code ... */ }
void displayNFCCardData(String filename) { /* ... v12 code ... */ }
void emulateNFCCard(String filename) { /* ... v12 code ... */ }

void runIButtonApp() { /* ... v12 code ... */ }
void drawIButtonMenu() { /* ... v12 code ... */ }
void readIButtonKey() { /* ... v12 code ... */ }
void saveIButtonKey(byte* addr) { /* ... v12 code ... */ }
void browseIButtonKeys() { /* ... v12 code ... */ }
void displayIButtonKey(String filename) { /* ... v12 code ... */ }

void runWiFiApp() { /* ... v12 code ... */ }
void drawWiFiMenu() { /* ... v12 code ... */ }
typedef struct { uint16_t frame_ctrl; uint16_t duration; uint8_t da[6]; uint8_t sa[6]; uint8_t bssid[6]; uint16_t seq_ctrl; uint8_t timestamp[8]; uint16_t beacon_int; uint16_t cap_info; uint8_t tag_num; uint8_t tag_len; char ssid[32]; uint8_t rates[8]; } beacon_frame_t;
typedef struct { uint16_t frame_ctrl; uint16_t duration; uint8_t da[6]; uint8_t sa[6]; uint8_t bssid[6]; uint16_t seq_ctrl; uint16_t reason_code; } deauth_frame_t;
const char* spamSSIDs[] = { "Free Public WiFi", "Starbucks_Free", "Police Van #3", "NSA Surveillance Van", "FBI_SURVEILLANCE", "Virus Detected!", "Click for Free BTC", "Honeypot_Free_WiFi", "Resetting Router...", "Network Error", "Your WiFi is insecure", "Flipper Zero Was Here", "ESP32-S3 Marauder", "Do Not Connect", "CCTV_Network_01", "This is a Test" };
int numSpamSSIDs = 16;
bool scanWiFiNetworks(bool isTargetSelectionMode) { /* ... v12 code ... */ }
void runBeaconSpam() { /* ... v12 code ... */ }
void runDeauthAttack() { /* ... v12 code ... */ }

void runBluetoothApp() { /* ... v12 code ... */ }
void drawBluetoothMenu() { /* ... v12 code ... */ }
void scanBluetoothDevices() { /* ... v12 code ... */ }

void runBadUSBApp() { /* ... v12 code ... */ }
void drawBadUSBMenu() { /* ... v12 code ... */ }
void browseBadUSBPayloads() { /* ... v12 code ... */ }
void executeBadUSBPayload(String filename) { /* ... v12 code ... */ }
void parseDuckyLine(String line) { /* ... v12 code ... */ }

void runGPIOApp() { /* ... v12 code ... */ }
int gpio_selectedPin = 0;
int gpio_selectedMode = 0;
const char* gpio_modeNames[] = {"INPUT", "IN_PULLUP", "OUTPUT", "ANALOG"};
bool gpio_outputState = LOW;
int validGPIOs[] = {0, 19, 20, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48};
int numValidGPIOs = 17;
int gpio_pinIndex = 0;

void runSettingsApp() { /* ... v12 code ... */ }