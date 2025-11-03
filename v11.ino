/*
  DIY Flipper - "GOAT Level" v11 - Advanced Sub-GHz (Analyzer)
  - විස්තරය: Sub-GHz App එකට "Frequency Analyzer" එකක් එකතු කිරීම.
    Common frequencies (315, 433, 868, 915) අතර hop වෙලා,
    signal එකක් එන frequency එක හොයලා, "Read" සහ "Replay"
    ඒ frequency එකට set කරනවා.
    !! අධ්‍යාපනික සහ ආරක්ෂක පරීක්ෂණ සඳහා පමණයි !!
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

// --- 3. BadUSB Setup ---
USBHIDKeyboard keyboard;

// --- 4. Display ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// --- 5. IR Setup ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
decode_results results; 

// --- 6. NFC Setup ---
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0xB1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 0x51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 7. Sub-GHz Setup (වෙනස් කලා) ---
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
#define MAX_PULSES 1024
volatile unsigned long pulseDurations[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;
float currentSubGhzFreq = 433.92; // Default Freq (අලුත්)
float frequenciesToScan[] = {315.0, 433.92, 868.0, 915.0}; // Analyzer Freqs (අලුත්)
int numFrequencies = 4;

// --- 8. iButton Setup ---
OneWire ds(IBUTTON_PIN); 

// --- 9. WiFi Setup ---
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6];
int targetChannel = 1;

// --- 10. Bluetooth Setup ---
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

// --- 11. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO"};
int totalMenuItems = 8;
int currentMenuItem = 0;

// --- 12. SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v11 - GOAT SubGHz)");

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

  // --- SD Card ---
  if (!SD.begin(SD_CS)) {
    u8g2.drawStr(0, 40, "SD Card Failed!"); u8g2.sendBuffer(); while (1); 
  }
  u8g2.drawStr(0, 40, "SD Card OK!"); u8g2.sendBuffer();

  // --- IR, NFC, SubGHz ---
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK); IrSender.begin(); 
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  // SubGHz (CC1101) එක default freq එකෙන් on කරනවා
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  
  pinMode(IBUTTON_PIN, INPUT_PULLUP); 
  WiFi.mode(WIFI_STA); WiFi.disconnect();   
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); pBLEScan->setInterval(100); pBLEScan->setWindow(99); 
  Serial.println("GOAT WiFi/BadUSB/SubGHz Ready.");
  
  delay(1500); 
  drawMenu();
}

// --- 13. LOOP ---
void loop() {
  checkButtons();
}

// --- 14. Main Menu ---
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

// --- 15. Main Menu Buttons ---
void checkButtons() {
  if (digitalRead(BTN_DOWN) == LOW) {
    currentMenuItem = (currentMenuItem + 1) % totalMenuItems;
    drawMenu(); 
    delay(200);
  }
  if (digitalRead(BTN_UP) == LOW) {
    currentMenuItem = (currentMenuItem - 1 + totalMenuItems) % totalMenuItems;
    drawMenu(); 
    delay(200);
  }
  if (digitalRead(BTN_OK) == LOW) {
    delay(200);
    switch (currentMenuItem) {
      case 0: runSubGhzApp(); break; // <-- මේක දැන් "GOAT Level"
      case 1: runNFCApp(); break;
      case 2: runInfraredApp(); break;
      case 3: runIButtonApp(); break; 
      case 4: runWiFiApp(); break; 
      case 5: runBluetoothApp(); break;
      case 6: runBadUSBApp(); break; 
      default:
        drawSelectedScreen(mainMenu[currentMenuItem]);
        delay(1000); 
        break;
    }
    drawMenu();
  }
}

// --- 16. Boot Screen & Temp Screen ---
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
// ----------------- SUB-GHZ APP (GOAT Level Update) ---------------
// -----------------------------------------------------------------
const char* subGhzMenu[] = {"Freq Analyzer", "Read Raw", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;
int totalSubGhzMenuItems = 4;

void IRAM_ATTR subGhzISR() { if (!capturing) return; unsigned long now = micros(); unsigned long duration = now - lastTime; lastTime = now; if (pulseCount < MAX_PULSES) { pulseDurations[pulseCount] = duration; pulseCount++; } else { capturing = false; } }

void runSubGhzApp() {
  subGhzMenuIndex = 0; 
  drawSubGhzMenu();
  
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { subGhzMenuIndex = (subGhzMenuIndex + 1) % totalSubGhzMenuItems; drawSubGhzMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { subGhzMenuIndex = (subGhzMenuIndex - 1 + totalSubGhzMenuItems) % totalSubGhzMenuItems; drawSubGhzMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { 
      delay(200); 
      switch (subGhzMenuIndex) { 
        case 0: runFreqAnalyzer(); break; // අලුත්
        case 1: readRawSubGhz(); break; 
        case 2: browseSubGhzSignals(); break; 
        case 3: return; // Main Menu
      } 
      drawSubGhzMenu(); 
    }
  }
}

// SubGhz Menu එක වෙනස් කලා (Frequency එක පෙන්නනවා)
void drawSubGhzMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  String title = "--- Sub-GHz (" + String(currentSubGhzFreq, 2) + "MHz) ---";
  u8g2.drawStr(0, y, title.c_str()); 
  y += 16;
  for (int i = 0; i < totalSubGhzMenuItems; i++) { 
    if (i == subGhzMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2);
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, subGhzMenu[i]);
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, subGhzMenu[i]); 
    } 
    y += 12; // Spacing
  }
  u8g2.sendBuffer();
}

// --- Frequency Analyzer (අලුත්ම GOAT Function) ---
void runFreqAnalyzer() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 15, "Frequency Analyzer");
  u8g2.drawStr(0, 30, "Hopping...");
  u8g2.drawStr(0, 45, "Press remote now!");
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 64, "Press Left to Stop");
  u8g2.sendBuffer();

  int currentFreqIndex = 0;
  float signalStrength = -150.0;
  float signalThreshold = -90.0; // -90dBm, මේක ඔයාගේ module එක අනුව වෙනස් කරන්න

  while(digitalRead(BTN_LEFT) == HIGH) {
    float freq = frequenciesToScan[currentFreqIndex];
    
    // Frequency එකට Radio එක set කරනවා (OOK mode)
    radio.beginOOK(freq, 0.5, 5.0, 100.0, 0, 16); 
    
    // Signal strength (RSSI) එක check කරනවා
    signalStrength = radio.getRSSI();

    // Screen එක update කරනවා
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 15, "Frequency Analyzer");
    u8g2.drawStr(0, 30, ("Hop: " + String(freq, 2) + " MHz").c_str());
    u8g2.drawStr(0, 45, ("RSSI: " + String(signalStrength, 2) + "dBm").c_str());
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 64, "Press Left to Stop");
    u8g2.sendBuffer();

    // Signal එකක් හම්බුනාද?
    if (signalStrength > signalThreshold) {
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_ncenB10_tr);
      u8g2.drawStr(0, 20, "Signal Found!");
      u8g2.setFont(u8g2_font_profont12_mf);
      u8g2.drawStr(0, 40, ("@ " + String(freq, 2) + " MHz").c_str());
      u8g2.drawStr(0, 55, ("RSSI: " + String(signalStrength, 2) + "dBm").c_str());
      u8g2.sendBuffer();

      currentSubGhzFreq = freq; // Global frequency එක update කලා!
      
      // User දකිනකල් පොඩ්ඩක් ඉන්නවා
      unsigned long foundTime = millis();
      while(millis() - foundTime < 3000) {
        if (digitalRead(BTN_LEFT) == LOW) { radio.standby(); return; }
        // Frequency එකේම ඉඳන් live RSSI පෙන්නනවා
        signalStrength = radio.getRSSI();
        u8g2.drawStr(0, 55, ("RSSI: " + String(signalStrength, 2) + "dBm").c_str());
        u8g2.sendBuffer();
        delay(100);
      }
      // ඊළඟට ආයෙත් hop කරන්න පටන් ගන්නවා
    }

    currentFreqIndex = (currentFreqIndex + 1) % numFrequencies; // ඊළඟ Freq
    radio.standby();
    if(digitalRead(BTN_LEFT) == HIGH) delay(50); // Hop අතර පොඩි delay
  }
  
  radio.standby();
  delay(200);
}


// --- Read Raw (වෙනස් කලා) ---
// දැන් currentSubGhzFreq එකෙන් වැඩ කරන්නේ
void readRawSubGhz() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Listening Raw..."); 
  u8g2.drawStr(0, 30, ("Freq: " + String(currentSubGhzFreq, 2) + " OOK").c_str()); 
  u8g2.drawStr(0, 45, "Press remote now!"); 
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press Left to Stop"); 
  u8g2.sendBuffer();
  
  // Radio එක අලුත් freq එකට on කරනවා
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { 
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1000); return; 
  }
  
  state = radio.receiveDirect(); 
  if (state != RADIOLIB_ERR_NONE) { 
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Receive failed!"); u8g2.sendBuffer(); delay(1000); return; 
  }
  
  pulseCount = 0; lastTime = micros(); capturing = true; attachInterrupt(digitalPinToInterrupt(CC1101_GDO0), subGhzISR, CHANGE);
  
  while(capturing) { 
    if (digitalRead(BTN_LEFT) == LOW) { capturing = false; delay(200); break; } 
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 15, "Listening Raw..."); 
    u8g2.drawStr(0, 30, ("Freq: " + String(currentSubGhzFreq, 2) + " OOK").c_str()); 
    u8g2.drawStr(0, 45, ("Pulses: " + String(pulseCount)).c_str()); 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Press Left to Stop"); 
    u8g2.sendBuffer(); 
  }
  detachInterrupt(digitalPinToInterrupt(CC1101_GDO0));
  
  if (pulseCount > 10) { 
    u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Capture Done!"); u8g2.drawStr(0, 40, ("Pulses: " + String(pulseCount)).c_str()); 
    if (waitForSaveOrBack()) { 
      saveSubGhzSignal(); 
    } 
  } else { 
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No signal captured."); u8g2.sendBuffer(); delay(1000); 
  }
  radio.standby();
}

// --- Save Signal (වෙනස් කලා) ---
// දැන් Frequency එකත් save කරනවා
void saveSubGhzSignal() {
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  int fileNum = 0; String filename; do { fileNum++; filename = "/subghz_signals/RAW_" + String(fileNum) + ".sub"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 35, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { 
    file.println("Filetype: Flipper SubGhz RAW"); 
    file.println("Version: 1"); 
    long freqHz = (long)(currentSubGhzFreq * 1000000); // 433.92 -> 433920000
    file.println("Frequency: " + String(freqHz)); // <-- අලුතෙන් save කලා
    file.println("Preset: FuriSubGhzPresetOOK650Async"); 
    file.print("RAW_Data: "); 
    for(int i = 1; i < pulseCount; i++) { file.print(pulseDurations[i]); file.print(" "); } 
    file.println(); 
    file.close(); 
    u8g2.drawStr(0, 50, "Save Success!"); 
  } else { 
    u8g2.drawStr(0, 50, "Save Failed!"); 
  }
  u8g2.sendBuffer(); delay(1500);
}

void browseSubGhzSignals() {
  File root = SD.open("/subghz_signals"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedSignals[30]; int signalCount = 0; File file = root.openNextFile(); while(file && signalCount < 30) { if (!file.isDirectory()) savedSignals[signalCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (signalCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentSignal = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Saved Signals ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentSignal - (currentSignal % 4) + i; if (fileIndex < signalCount) { if (fileIndex == currentSignal) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Replay, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentSignal = (currentSignal + 1) % signalCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentSignal = (currentSignal - 1 + signalCount) % signalCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); sendSubGhzSignal("/subghz_signals/" + savedSignals[currentSignal]); }
  }
}

// --- Send Signal (වෙනස් කලා) ---
// දැන් Frequency එක file එකෙන් read කරනවා
void sendSubGhzSignal(String filename) {
  File file = SD.open(filename); 
  if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  
  String rawDataLine = "";
  float freqToTx = 433.92; // Default
  
  while (file.available()) { 
    String line = file.readStringUntil('\n'); 
    if (line.startsWith("Frequency: ")) {
      freqToTx = line.substring(11).toFloat() / 1000000.0; // 433920000 -> 433.92
    }
    if (line.startsWith("RAW_Data: ")) { 
      rawDataLine = line.substring(10); 
    } 
  } 
  file.close();
  
  if (rawDataLine.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .sub file!"); u8g2.sendBuffer(); delay(1000); return; }
  
  // Radio එක අලුත් freq එකට on කරනවා
  int state = radio.beginOOK(freqToTx, 0.5, 5.0, 100.0, 0, 16);
  if (state != RADIOLIB_ERR_NONE) { 
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Radio init failed!"); u8g2.sendBuffer(); delay(1000); return; 
  }
  
  state = radio.transmitDirect(); 
  if (state != RADIOLIB_ERR_NONE) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Transmit failed!"); u8g2.sendBuffer(); delay(1000); return; }
  
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(20, 30, "Transmitting..."); 
  u8g2.drawStr(0, 50, ("@ " + String(freqToTx, 2) + "MHz").c_str()); u8g2.sendBuffer();
  
  int startIndex = 0; int endIndex = 0; bool pinState = false;
  for(int r = 0; r < 3; r++) { // 3 times replay
    startIndex = 0; 
    while(true) { 
      endIndex = rawDataLine.indexOf(' ', startIndex); 
      if (endIndex == -1) break; 
      unsigned long duration = rawDataLine.substring(startIndex, endIndex).toInt(); 
      startIndex = endIndex + 1; 
      if (duration == 0 || duration > 50000) continue; 
      radio.setDirectOutput(pinState); 
      delayMicroseconds(duration); 
      pinState = !pinState; 
    } 
    delay(100); 
  }
  
  radio.standby(); 
  u8g2.clearBuffer(); u8g2.drawStr(20, 30, "Transmit Done!"); u8g2.sendBuffer(); delay(1000);
}


// -----------------------------------------------------------------
// -------------------- NFC APP (වෙනසක් නෑ) -----------------------
// -----------------------------------------------------------------
const char* nfcMenu[] = {"Read Card", "Saved Cards", "Emulate UID", "Back"};
int nfcMenuIndex = 0;
int totalNFCMenuItems = 4;
void runNFCApp() {
  nfcMenuIndex = 0; drawNFCMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { nfcMenuIndex = (nfcMenuIndex + 1) % totalNFCMenuItems; drawNFCMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { nfcMenuIndex = (nfcMenuIndex - 1 + totalNFCMenuItems) % totalNFCMenuItems; drawNFCMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); switch (nfcMenuIndex) { case 0: readNFCCard(); break; case 1: browseNFCCards(false); break; case 2: browseNFCCards(true); break; case 3: return; } drawNFCMenu(); }
  }
}
void drawNFCMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- NFC (Power) ---"); y += 16;
  for (int i = 0; i < totalNFCMenuItems; i++) { if (i == nfcMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, nfcMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, nfcMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void readNFCCard() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Scanning for Card..."); u8g2.drawStr(0, 35, "Bring card near PN532"); u8g2.sendBuffer();
  uint8_t uid[7]; uint8_t uidLength; bool cardFound = false; unsigned long cardFindTimeout = millis();
  while(millis() - cardFindTimeout < 10000) { cardFound = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 50); if (cardFound) break; if (digitalRead(BTN_LEFT) == LOW) return; }
  if (cardFound) { u8g2.clearBuffer(); u8g2.drawStr(0, 12, "Card Found!"); String uidString = "UID: "; for (uint8_t i = 0; i < uidLength; i++) { if (uid[i] < 0x10) uidString += "0"; uidString += String(uid[i], HEX); uidString += " "; } u8g2.drawStr(0, 26, uidString.c_str()); String cardType = getNFCTagType(uid, uidLength); u8g2.drawStr(0, 40, ("Type: " + cardType).c_str()); if (waitForSaveOrBack()) { saveNFCCard(uid, uidLength, cardType); } return;
  } else { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No card found!"); u8g2.sendBuffer(); delay(1500); }
}
String getNFCTagType(uint8_t* uid, uint8_t uidLength) { if (uidLength == 4) { return "MIFARE Classic 1K"; } else if (uidLength == 7) { return "MIFARE Ultralight/NTAG"; } else { return "Unknown"; } }
bool waitForSaveOrBack() {
  u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "Left=Back, Right=Save"); u8g2.sendBuffer();
  while(true) { if (digitalRead(BTN_LEFT) == LOW) { delay(200); return false; } if (digitalRead(BTN_RIGHT) == LOW) { delay(200); return true; } }
}
void saveNFCCard(uint8_t* uid, uint8_t uidLength, String type) {
  if (!SD.exists("/nfc_cards")) SD.mkdir("/nfc_cards");
  int fileNum = 0; String filename; do { fileNum++; filename = "/nfc_cards/NFC_" + String(fileNum) + ".mfd"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 35, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { file.print("Card Type: "); file.println(type); file.print("UID Length: "); file.println(uidLength); file.print("UID: "); for (uint8_t i = 0; i < uidLength; i++) { if (uid[i] < 0x10) file.print("0"); file.print(uid[i], HEX); file.print(" "); } file.println(); if (type == "MIFARE Classic 1K") { u8g2.drawStr(0, 50, "Dumping Data..."); u8g2.sendBuffer(); dumpMifareClassic(file, uid); } file.close(); Serial.println("Saved file: " + filename); u8g2.drawStr(0, 50, "Save Success!");
  } else { Serial.println("Failed to save file"); u8g2.drawStr(0, 50, "Save Failed!"); }
  u8g2.sendBuffer(); delay(1500);
}
void dumpMifareClassic(File file, uint8_t* uid) {
  uint8_t blockBuffer[16]; bool authSuccess = false; file.println("--- MIFARE Classic 1K Data Dump ---");
  for (int s = 0; s < 16; s++) { authSuccess = false; uint8_t keyToUse[6]; for(int k = 0; k < numKeys; k++) { if (nfc.mifareclassic_AuthenticateBlock(uid, 4, (s * 4), 0, mifareClassicKeys[k])) { authSuccess = true; memcpy(keyToUse, mifareClassicKeys[k], 6); break; } } file.print("\nSector "); file.println(s); if (!authSuccess) { file.println("Auth Failed (Key A)"); continue; }
    for (int b = 0; b < 4; b++) { int blockNum = (s * 4) + b; file.print("Block "); file.print(blockNum); file.print(": "); if (nfc.mifareclassic_ReadDataBlock(blockNum, blockBuffer)) { for (uint8_t i = 0; i < 16; i++) { if (blockBuffer[i] < 0x10) file.print("0"); file.print(blockBuffer[i], HEX); file.print(" "); } file.println(); } else { file.println("Read Failed"); } }
  } file.println("--- End of Dump ---");
}
void browseNFCCards(bool doEmulate) { 
  File root = SD.open("/nfc_cards"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Cards Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedCards[30]; int cardCount = 0; File file = root.openNextFile(); while(file && cardCount < 30) { if (!file.isDirectory()) savedCards[cardCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (cardCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Cards Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentCard = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, doEmulate ? "--- Select to Emulate ---" : "--- Select to View ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentCard - (currentCard % 4) + i; if (fileIndex < cardCount) { if (fileIndex == currentCard) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedCards[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedCards[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, doEmulate ? "OK=Emulate, Left=Back" : "OK=View, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentCard = (currentCard + 1) % cardCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentCard = (currentCard - 1 + cardCount) % cardCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); String path = "/nfc_cards/" + savedCards[currentCard]; if (doEmulate) { emulateNFCCard(path); } else { displayNFCCardData(path); } return; }
  }
}
void displayNFCCardData(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  String fileLines[30]; int lineCount = 0; while (file.available() && lineCount < 30) { fileLines[lineCount] = file.readStringUntil('\n'); fileLines[lineCount].trim(); lineCount++; } file.close();
  int currentLine = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont11_mf); for (int i = 0; i < 6; i++) { if (currentLine + i < lineCount) { u8g2.drawStr(0, (i*10)+10, fileLines[currentLine + i].c_str()); } } u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { if (currentLine < lineCount - 6) currentLine++; delay(150); } if (digitalRead(BTN_UP) == LOW) { if (currentLine > 0) currentLine--; delay(150); } if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { delay(200); return; }
  }
}
void emulateNFCCard(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  uint8_t uid[7]; uint8_t uidLength = 0; String uidString = "";
  while (file.available()) { String line = file.readStringUntil('\n'); line.trim(); if (line.startsWith("UID Length: ")) { uidLength = line.substring(12).toInt(); } if (line.startsWith("UID: ")) { uidString = line.substring(5); } if (uidLength > 0 && uidString.length() > 0) break; } file.close();
  if (uidLength == 0 || uidString.length() == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid file!"); u8g2.sendBuffer(); delay(1000); return; }
  for (int i = 0; i < uidLength; i++) { String hexByte = uidString.substring(i*3, i*3 + 2); uid[i] = (uint8_t)strtol(hexByte.c_str(), NULL, 16); }
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Emulating UID:"); u8g2.drawStr(0, 30, uidString.c_str()); u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 50, "Hold near reader..."); u8g2.drawStr(0, 64, "Press Left to Stop"); u8g2.sendBuffer();
  nfc.setPassiveActivationRetries(0xFF);
  if (nfc.tgInitAsTarget(uid, uidLength)) {
    Serial.println("Starting emulation...");
    while(true) {
      uint8_t cmd[255]; uint8_t cmdlen = 255; nfc.tgReadData(cmd, &cmdlen);
      if (digitalRead(BTN_LEFT) == LOW) { delay(200); nfc.SAMConfig(); Serial.println("Emulation stopped."); return; }
    }
  } else {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Emulation failed!"); u8g2.sendBuffer(); delay(1000);
    nfc.SAMConfig(); // Reset
  }
}


// -----------------------------------------------------------------
// -------------------- INFRARED APP (වෙනසක් නෑ) -----------------
// -----------------------------------------------------------------
const char* irMenu[] = {"Read Signal", "Saved Signals", "Back"};
int irMenuIndex = 0;
void runInfraredApp() {
  irMenuIndex = 0; drawInfraredMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) { irMenuIndex = (irMenuIndex + 1) % 3; drawInfraredMenu(); delay(200); }
    if (digitalRead(BTN_UP) == LOW) { irMenuIndex = (irMenuIndex - 1 + 3) % 3; drawInfraredMenu(); delay(200); }
    if (digitalRead(BTN_OK) == LOW) { delay(200); if (irMenuIndex == 0) readIRSignal(); else if (irMenuIndex == 1) browseIRSignals(); else if (irMenuIndex == 2) return; drawInfraredMenu(); }
  }
}
void drawInfraredMenu() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); int y = 12; u8g2.drawStr(0, y, "--- Infrared ---"); y += 16;
  for (int i = 0; i < 3; i++) { if (i == irMenuIndex) { u8g2.drawRBox(0, y - 10, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, y, irMenu[i]); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, y, irMenu[i]); } y += 14; }
  u8g2.sendBuffer();
}
void readIRSignal() {
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 15, "Listening for IR..."); u8g2.drawStr(0, 30, "Point remote & press"); u8g2.sendBuffer();
  IrReceiver.resume();
  while(true) {
    if (IrReceiver.decode()) { u8g2.clearBuffer(); u8g2.drawStr(0, 12, "Signal Received!"); String protocol = getProtocolName(IrReceiver.decodedIRData.protocol); u8g2.drawStr(0, 26, ("Proto: " + protocol).c_str()); String addr = "Addr: 0x" + String(IrReceiver.decodedIRData.address, HEX); u8g2.drawStr(0, 40, addr.c_str()); String cmd = "Cmd: 0x" + String(IrReceiver.decodedIRData.command, HEX); u8g2.drawStr(0, 54, cmd.c_str()); u8g2.sendBuffer(); if (waitForSaveOrBack()) { saveIRSignal(IrReceiver.decodedIRData); } IrReceiver.resume(); return; }
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); IrReceiver.resume(); return; }
  }
}
void saveIRSignal(IRData data) {
  if (!SD.exists("/ir_signals")) { SD.mkdir("/ir_signals"); }
  int fileNum = 0; String filename; do { fileNum++; filename = "/ir_signals/REMOTE_" + String(fileNum) + ".txt"; } while (SD.exists(filename));
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 20, "Saving as..."); u8g2.drawStr(0, 40, filename.c_str()); u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) { file.println(data.protocol); file.println(data.address); file.println(data.command); file.println(data.numberOfBits); file.close(); Serial.println("Saved file: " + filename); u8g2.drawStr(0, 60, "Save Success!");
  } else { Serial.println("Failed to save file"); u8g2.drawStr(0, 60, "Save Failed!"); }
  u8g2.sendBuffer(); delay(1500);
}
void browseIRSignals() {
  File root = SD.open("/ir_signals"); if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  String savedSignals[30]; int signalCount = 0; File file = root.openNextFile(); while(file && signalCount < 30) { if (!file.isDirectory()) savedSignals[signalCount++] = file.name(); file.close(); file = root.openNextFile(); } root.close();
  if (signalCount == 0) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500); return; }
  int currentSignal = 0;
  while(true) { u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(0, 12, "--- Saved Signals ---"); for (int i = 0; i < 4; i++) { int fileIndex = currentSignal - (currentSignal % 4) + i; if (fileIndex < signalCount) { if (fileIndex == currentSignal) { u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); u8g2.setDrawColor(0); u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); u8g2.setDrawColor(1); } else { u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str()); } } } u8g2.setFont(u8g2_font_profont10_mf); u8g2.drawStr(0, 64, "OK=Send, Left=Back"); u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) { currentSignal = (currentSignal + 1) % signalCount; delay(200); } if (digitalRead(BTN_UP) == LOW) { currentSignal = (currentSignal - 1 + signalCount) % signalCount; delay(200); } if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    if (digitalRead(BTN_OK) == LOW) { delay(200); sendIRSignal("/ir_signals/" + savedSignals[currentSignal]); }
  }
}
void sendIRSignal(String filename) {
  File file = SD.open(filename); if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000); return; }
  decode_type_t protocol = (decode_type_t)file.readStringUntil('\n').toInt(); uint16_t address = file.readStringUntil('\n').toInt(); uint16_t command = file.readStringUntil('\n').toInt(); uint8_t bits = file.readStringUntil('\n').toInt(); file.close();
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); u8g2.drawStr(20, 30, "Sending Signal..."); u8g2.drawStr(0, 50, filename.c_str()); u8g2.sendBuffer();
  IrReceiver.disable(); IrSender.send(protocol, address, command, 3); IrReceiver.enable(); delay(1000);
}
String getProtocolName(decode_type_t protocol) {
  switch (protocol) { case NEC: return "NEC"; case SONY: return "SONY"; case RC5: return "RC5"; case RC6: return "RC6"; case PANASONIC: return "PANASONIC"; case JVC: return "JVC"; case SAMSUNG: return "SAMSUNG"; case WHYNTER: return "WHYNTER"; default: return "UNKNOWN"; }
}