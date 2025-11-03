/*
  DIY Flipper - UI + IR + NFC + Sub-GHz (පස්වන පියවර)
  - විස්තරය: CC1101 (Sub-GHz) පණ ගැන්වීම.
    RadioLib library එක පාවිච්චි කරලා "Raw" signal (pulse timings)
    Read, Save, සහ Replay කිරීම.
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card & CC1101
#include <SD.h>               // SD Card
#include <IRremote.h>         // Infrared
#include <Adafruit_PN532.h>   // NFC
#include <RadioLib.h>         // Sub-GHz! (අලුත්ම)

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
// CC1101 Pins
#define CC1101_CS 11  // SPI Chip Select
#define CC1101_GDO0 21  // Interrupt/Data Pin
// IR
#define IR_RECV_PIN 7
#define IR_SEND_PIN 15

// --- 3. Display ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// --- 4. IR Setup ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
decode_results results; 

// --- 5. NFC Setup ---
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);
uint8_t mifareClassicKeys[][6] = {{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, {0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0}, {0xA1, 0xB1, 0xC1, 0xD1, 0xE1, 0xF1}, {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5}, {0x4D, 0x3A, 0x99, 0xC3, 0x51, 0xDD}, {0x1A, 0x98, 0x2C, 0x7E, 0x45, 0x9A}};
int numKeys = 6;

// --- 6. Sub-GHz Setup (අලුත්ම) ---
// CC1101 module එක RadioLib වලට හඳුන්වා දීම
// Module(CS, GDO0, Reset, GDO2)
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC);
// Pulse timings තියාගන්න Array එක
// volatile = මේවා Interrupt එකකින් වෙනස් වෙන නිසා
#define MAX_PULSES 1024
volatile unsigned long pulseDurations[MAX_PULSES];
volatile int pulseCount = 0;
volatile unsigned long lastTime = 0;
volatile bool capturing = false;

// --- 7. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "Infrared", "iButton", "WiFi", "Bluetooth", "GPIO", "Settings"};
int totalMenuItems = 8;
int currentMenuItem = 0;

// --- 8. SETUP ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v5 - SubGHz Power)");

  Wire.begin(OLED_SDA, OLED_SCL);
  u8g2.begin();
  u8g2.enableUTF8Print();
  drawBootScreen(); 

  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);

  // --- SPI Bus එක පටන් ගන්නවා (SD + CC1101) ---
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  // --- SD Card ---
  Serial.print("Initializing SD card...");
  if (!SD.begin(SD_CS)) {
    Serial.println(" failed!");
    u8g2.drawStr(0, 40, "SD Card Failed!"); u8g2.sendBuffer();
    while (1); 
  }
  Serial.println(" OK!");
  u8g2.drawStr(0, 40, "SD Card OK!"); u8g2.sendBuffer();

  // --- Infrared ---
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin(); 
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  
  // --- NFC ---
  nfc.begin();
  uint32_t versiondata = nfc.getFirmwareVersion();
  if (!versiondata) {
    u8g2.drawStr(0, 58, "NFC Module Failed!");
  } else {
    u8g2.drawStr(0, 58, "NFC OK!");
    nfc.SAMConfig();
  }
  u8g2.sendBuffer();
  
  // --- Sub-GHz (අලුත්) ---
  Serial.print("Initializing CC1101...");
  // 433.92 MHz, OOK (On-Off Keying) - ගොඩක් remotes වලට
  // beginOOK(frequency, bit_rate, freq_deviation, rx_bandwidth, tx_power, preamble_len)
  int state = radio.beginOOK(433.92, 0.5, 5.0, 100.0, 0, 16); 
  
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(" OK!");
    u8g2.drawStr(0, 64, "CC1101 SubGHz OK!");
  } else {
    Serial.print(" failed, code "); Serial.println(state);
    u8g2.drawStr(0, 64, "CC1101 SubGHz Failed!");
  }
  u8g2.sendBuffer();
  
  delay(1500); 
  drawMenu();
}

// --- 9. LOOP ---
void loop() {
  checkButtons();
}

// --- 10. Main Menu ---
void drawMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  for (int i = 0; i < totalMenuItems; i++) {
    if (i == currentMenuItem) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2);
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, mainMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, mainMenu[i]);
    }
    y += 14; 
  }
  u8g2.sendBuffer();
}

// --- 11. Main Menu Buttons ---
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
      case 0: runSubGhzApp(); break; // <-- අලුතෙන් add කලේ
      case 1: runNFCApp(); break;
      case 2: runInfraredApp(); break;
      default:
        drawSelectedScreen(mainMenu[currentMenuItem]);
        delay(1000); 
        break;
    }
    drawMenu();
  }
}

// --- 12. Boot Screen & Temp Screen ---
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
// -------------------- SUB-GHZ APP (අලුත්ම කොටස) -----------------
// -----------------------------------------------------------------

const char* subGhzMenu[] = {"Read Raw", "Saved Signals", "Back"};
int subGhzMenuIndex = 0;

void runSubGhzApp() {
  subGhzMenuIndex = 0;
  drawSubGhzMenu();
  
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      subGhzMenuIndex = (subGhzMenuIndex + 1) % 3;
      drawSubGhzMenu();
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      subGhzMenuIndex = (subGhzMenuIndex - 1 + 3) % 3;
      drawSubGhzMenu();
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      switch (subGhzMenuIndex) {
        case 0: readRawSubGhz(); break;
        case 1: browseSubGhzSignals(); break;
        case 2: return; // Main Menu
      }
      drawSubGhzMenu(); 
    }
  }
}

void drawSubGhzMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- Sub-GHz (433.92) ---"); y += 16;
  for (int i = 0; i < 3; i++) {
    if (i == subGhzMenuIndex) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2);
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, subGhzMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, subGhzMenu[i]);
    }
    y += 14; 
  }
  u8g2.sendBuffer();
}

// --- CC1101 Interrupt Function (ISR) ---
// මේක GDO0 pin එක වෙනස් වෙන හැම පාරකම වැඩ කරනවා
void IRAM_ATTR subGhzISR() {
  if (!capturing) return; // capture පටන් ගත්තෙ නැත්නම් මුකුත් කරන්න එපා

  unsigned long now = micros();
  unsigned long duration = now - lastTime;
  lastTime = now;

  // Array එකේ ඉඩ තියෙනවනම්, pulse duration එක save කරගන්නවා
  if (pulseCount < MAX_PULSES) {
    pulseDurations[pulseCount] = duration;
    pulseCount++;
  } else {
    capturing = false; // Array එක පිරුනා
  }
}

// --- Raw Signal අල්ලන (Read) Function එක ---
void readRawSubGhz() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 15, "Listening Raw...");
  u8g2.drawStr(0, 30, "Freq: 433.92 OOK");
  u8g2.drawStr(0, 45, "Press remote now!");
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 64, "Press Left to Stop");
  u8g2.sendBuffer();

  // Radio එක OOK (ASK) Receive mode එකට දානවා
  // Flipper එකේ වගේම 'direct' mode පාවිච්චි කරමු
  int state = radio.receiveDirect();
  if (state != RADIOLIB_ERR_NONE) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Receive failed!"); u8g2.sendBuffer();
    delay(1000); return;
  }
  
  // Interrupt එක පටන් ගන්නවා
  pulseCount = 0;
  lastTime = micros();
  capturing = true; // දැන් capture කරන්න පටන් ගන්න
  attachInterrupt(digitalPinToInterrupt(CC1101_GDO0), subGhzISR, CHANGE);

  // Capture වෙනකල් බලන් ඉන්නවා
  while(capturing) {
    if (digitalRead(BTN_LEFT) == LOW) {
      capturing = false; // නවත්තනවා
      delay(200);
      break;
    }
    
    // Screen එකේ "Receiving..." කියලා පෙන්නනවා
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 15, "Listening Raw...");
    u8g2.drawStr(0, 30, "Freq: 433.92 OOK");
    u8g2.drawStr(0, 45, ("Pulses: " + String(pulseCount)).c_str());
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 64, "Press Left to Stop");
    u8g2.sendBuffer();
  }

  // Interrupt එක නවත්තනවා
  detachInterrupt(digitalPinToInterrupt(CC1101_GDO0));

  if (pulseCount > 10) { // අඩුම තරමේ pulses 10ක් වත් තියෙන්න ඕන
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 20, "Capture Done!");
    u8g2.drawStr(0, 40, ("Pulses: " + String(pulseCount)).c_str());
    if (waitForSaveOrBack()) {
      saveSubGhzSignal();
    }
  } else {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No signal captured.");
    u8g2.sendBuffer();
    delay(1000);
  }
  
  // Radio එක ආයේ normal mode (standby) එකට
  radio.standby();
}

// --- Sub-GHz Signal එක SD Card එකේ Save කරන Function එක ---
void saveSubGhzSignal() {
  if (!SD.exists("/subghz_signals")) {
    SD.mkdir("/subghz_signals");
  }

  int fileNum = 0;
  String filename;
  do {
    fileNum++;
    filename = "/subghz_signals/RAW_" + String(fileNum) + ".sub";
  } while (SD.exists(filename));
  
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Saving as...");
  u8g2.drawStr(0, 35, filename.c_str());
  u8g2.sendBuffer();

  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    // File එකේ Header එක (Flipper වගේම)
    file.println("Filetype: Flipper SubGhz RAW");
    file.println("Version: 1");
    file.println("Frequency: 433920000"); // 433.92 MHz
    file.println("Preset: FuriSubGhzPresetOOK650Async"); // OOK
    
    // Data (pulse durations) ලියනවා
    file.print("RAW_Data: ");
    for(int i = 1; i < pulseCount; i++) { // 0 වෙනි එක අතාරිනවා (unreliable)
      file.print(pulseDurations[i]);
      file.print(" ");
    }
    file.println();
    file.close();
    
    u8g2.drawStr(0, 50, "Save Success!");
  } else {
    u8g2.drawStr(0, 50, "Save Failed!");
  }
  u8g2.sendBuffer();
  delay(1500);
}

// --- Save කරපු Sub-GHz Signals බලන/Replay කරන Function එක ---
void browseSubGhzSignals() {
  File root = SD.open("/subghz_signals");
  if (!root || !root.isDirectory()) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500);
    return;
  }

  String savedSignals[30]; int signalCount = 0;
  File file = root.openNextFile();
  while(file && signalCount < 30) {
    if (!file.isDirectory()) savedSignals[signalCount++] = file.name();
    file.close(); file = root.openNextFile();
  }
  root.close();

  if (signalCount == 0) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Signals Found!"); u8g2.sendBuffer(); delay(1500);
    return;
  }

  int currentSignal = 0;
  while(true) {
    // Menu එක අඳිනවා
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, "--- Saved Signals ---");
    for (int i = 0; i < 4; i++) {
      int fileIndex = currentSignal - (currentSignal % 4) + i;
      if (fileIndex < signalCount) {
        if (fileIndex == currentSignal) {
          u8g2.drawRBox(0, (i*12)+20, 128, 12, 2);
          u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str());
          u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 64, "OK=Replay, Left=Back");
    u8g2.sendBuffer();
    
    // Button check
    if (digitalRead(BTN_DOWN) == LOW) { currentSignal = (currentSignal + 1) % signalCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { currentSignal = (currentSignal - 1 + signalCount) % signalCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      sendSubGhzSignal("/subghz_signals/" + savedSignals[currentSignal]);
    }
  }
}

// --- Raw Signal එක Replay (Send) කරන Function එක ---
void sendSubGhzSignal(String filename) {
  File file = SD.open(filename);
  if (!file) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000);
    return;
  }

  // File එක parse කරලා RAW_Data line එක හොයනවා
  // (සරල කිරීමක්: අපි දන්නවා frequency එක 433.92 කියලා)
  String rawDataLine = "";
  while (file.available()) {
    String line = file.readStringUntil('\n');
    if (line.startsWith("RAW_Data: ")) {
      rawDataLine = line.substring(10);
      break;
    }
  }
  file.close();

  if (rawDataLine.length() == 0) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid .sub file!"); u8g2.sendBuffer(); delay(1000);
    return;
  }

  // Radio එක Transmit mode එකට දානවා
  // Flipper එකේ වගේම 'direct' mode
  int state = radio.transmitDirect();
  if (state != RADIOLIB_ERR_NONE) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Transmit failed!"); u8g2.sendBuffer();
    delay(1000); return;
  }
  
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(20, 30, "Transmitting...");
  u8g2.drawStr(0, 50, filename.c_str());
  u8g2.sendBuffer();

  // --- Transmit Loop ---
  // Data line එක space වලින් වෙන් කරලා, එක pulse duration එක ගානේ ගන්නවා
  int startIndex = 0;
  int endIndex = 0;
  bool pinState = false; // මුලින්ම off

  // Replay 3 පාරක් කරනවා
  for(int r = 0; r < 3; r++) {
    startIndex = 0;
    while(true) {
      endIndex = rawDataLine.indexOf(' ', startIndex);
      if (endIndex == -1) break; // Data ඉවරයි
  
      // Pulse duration එක (microsecond වලින්)
      unsigned long duration = rawDataLine.substring(startIndex, endIndex).toInt();
      startIndex = endIndex + 1;
  
      if (duration == 0 || duration > 50000) continue; // 0 හෝ දිග වැඩි pulses අයින් කරනවා
  
      // Pin එක on/off කරනවා
      radio.setDirectOutput(pinState);
      delayMicroseconds(duration);
      pinState = !pinState; // on -> off, off -> on
    }
    delay(100); // Replay අතර පොඩි gap එකක්
  }

  // --- Transmit ඉවරයි ---
  radio.standby(); // Radio එක normal
  u8g2.clearBuffer();
  u8g2.drawStr(20, 30, "Transmit Done!");
  u8g2.sendBuffer();
  delay(1000);
}


// -----------------------------------------------------------------
// -------------------- NFC APP (වෙනසක් නෑ) -----------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ NFC App code එක සම්පූර්ණයෙන්ම copy-paste කරන්න)
// (මම ඒක ආයෙ මෙතන දාන්නේ නැහැ file size එක ලොකු නිසා)
// (ඔයාගේ කලින් file එකේ "NFC APP (සම්පූර්ණ අලුත් කොටස)" ඉඳන්)

const char* nfcMenu[] = {"Read Card", "Saved Cards", "Emulate UID", "Back"};
int nfcMenuIndex = 0;
int totalNFCMenuItems = 4;

void runNFCApp() {
  nfcMenuIndex = 0;
  drawNFCMenu();

  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      nfcMenuIndex = (nfcMenuIndex + 1) % totalNFCMenuItems;
      drawNFCMenu();
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      nfcMenuIndex = (nfcMenuIndex - 1 + totalNFCMenuItems) % totalNFCMenuItems;
      drawNFCMenu();
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      switch (nfcMenuIndex) {
        case 0: readNFCCard(); break;
        case 1: browseNFCCards(false); break; 
        case 2: browseNFCCards(true); break;  
        case 3: return; 
      }
      drawNFCMenu(); 
    }
  }
}

void drawNFCMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- NFC (Power) ---"); y += 16;
  for (int i = 0; i < totalNFCMenuItems; i++) {
    if (i == nfcMenuIndex) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2);
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, nfcMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, nfcMenu[i]);
    }
    y += 14; 
  }
  u8g2.sendBuffer();
}

void readNFCCard() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Scanning for Card...");
  u8g2.drawStr(0, 35, "Bring card near PN532");
  u8g2.sendBuffer();

  uint8_t uid[7];
  uint8_t uidLength;
  bool cardFound = false;
  unsigned long cardFindTimeout = millis();

  while(millis() - cardFindTimeout < 10000) {
    cardFound = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 50);
    if (cardFound) break; 
    if (digitalRead(BTN_LEFT) == LOW) return; 
  }

  if (cardFound) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 12, "Card Found!");
    String uidString = "UID: ";
    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) uidString += "0";
      uidString += String(uid[i], HEX);
      uidString += " ";
    }
    u8g2.drawStr(0, 26, uidString.c_str());

    String cardType = getNFCTagType(uid, uidLength);
    u8g2.drawStr(0, 40, ("Type: " + cardType).c_str());

    if (waitForSaveOrBack()) {
      saveNFCCard(uid, uidLength, cardType);
    }
    return;
  } else {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No card found!");
    u8g2.sendBuffer();
    delay(1500);
  }
}

String getNFCTagType(uint8_t* uid, uint8_t uidLength) {
  if (uidLength == 4) {
    return "MIFARE Classic 1K";
  } else if (uidLength == 7) {
    return "MIFARE Ultralight/NTAG";
  } else {
    return "Unknown";
  }
}

bool waitForSaveOrBack() {
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 64, "Left=Back, Right=Save");
  u8g2.sendBuffer();
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); return false; }
    if (digitalRead(BTN_RIGHT) == LOW) { delay(200); return true; }
  }
}

void saveNFCCard(uint8_t* uid, uint8_t uidLength, String type) {
  if (!SD.exists("/nfc_cards")) SD.mkdir("/nfc_cards");

  int fileNum = 0;
  String filename;
  do {
    fileNum++;
    filename = "/nfc_cards/NFC_" + String(fileNum) + ".mfd";
  } while (SD.exists(filename));
  
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Saving as...");
  u8g2.drawStr(0, 35, filename.c_str());
  u8g2.sendBuffer();

  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.print("Card Type: "); file.println(type);
    file.print("UID Length: "); file.println(uidLength);
    file.print("UID: ");
    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) file.print("0");
      file.print(uid[i], HEX); file.print(" ");
    }
    file.println();
    
    if (type == "MIFARE Classic 1K") {
      u8g2.drawStr(0, 50, "Dumping Data...");
      u8g2.sendBuffer();
      dumpMifareClassic(file, uid);
    }
    
    file.close();
    Serial.println("Saved file: " + filename);
    u8g2.drawStr(0, 50, "Save Success!");
  } else {
    Serial.println("Failed to save file");
    u8g2.drawStr(0, 50, "Save Failed!");
  }
  u8g2.sendBuffer();
  delay(1500);
}

void dumpMifareClassic(File file, uint8_t* uid) {
  uint8_t blockBuffer[16];
  bool authSuccess = false;

  file.println("--- MIFARE Classic 1K Data Dump ---");

  for (int s = 0; s < 16; s++) {
    authSuccess = false;
    uint8_t keyToUse[6];

    for(int k = 0; k < numKeys; k++) {
      if (nfc.mifareclassic_AuthenticateBlock(uid, 4, (s * 4), 0, mifareClassicKeys[k])) {
        authSuccess = true;
        memcpy(keyToUse, mifareClassicKeys[k], 6);
        break;
      }
    }

    file.print("\nSector "); file.println(s);
    if (!authSuccess) {
      file.println("Auth Failed (Key A)");
      continue; 
    }

    for (int b = 0; b < 4; b++) {
      int blockNum = (s * 4) + b;
      file.print("Block "); file.print(blockNum); file.print(": ");

      if (nfc.mifareclassic_ReadDataBlock(blockNum, blockBuffer)) {
        for (uint8_t i = 0; i < 16; i++) {
          if (blockBuffer[i] < 0x10) file.print("0");
          file.print(blockBuffer[i], HEX); file.print(" ");
        }
        file.println();
      } else {
        file.println("Read Failed");
      }
    }
  }
  file.println("--- End of Dump ---");
}

void browseNFCCards(bool doEmulate) { 
  File root = SD.open("/nfc_cards");
  if (!root || !root.isDirectory()) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Cards Found!"); u8g2.sendBuffer(); delay(1500);
    return;
  }

  String savedCards[30]; int cardCount = 0;
  File file = root.openNextFile();
  while(file && cardCount < 30) {
    if (!file.isDirectory()) savedCards[cardCount++] = file.name();
    file.close(); file = root.openNextFile();
  }
  root.close();

  if (cardCount == 0) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "No Cards Found!"); u8g2.sendBuffer(); delay(1500);
    return;
  }

  int currentCard = 0;
  while(true) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, doEmulate ? "--- Select to Emulate ---" : "--- Select to View ---");
    
    for (int i = 0; i < 4; i++) {
      int fileIndex = currentCard - (currentCard % 4) + i;
      if (fileIndex < cardCount) {
        if (fileIndex == currentCard) {
          u8g2.drawRBox(0, (i*12)+20, 128, 12, 2);
          u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*12)+30, savedCards[fileIndex].c_str());
          u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*12)+30, savedCards[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 64, doEmulate ? "OK=Emulate, Left=Back" : "OK=View, Left=Back");
    u8g2.sendBuffer();
    
    if (digitalRead(BTN_DOWN) == LOW) { currentCard = (currentCard + 1) % cardCount; delay(200); }
    if (digitalRead(BTN_UP) == LOW) { currentCard = (currentCard - 1 + cardCount) % cardCount; delay(200); }
    if (digitalRead(BTN_LEFT) == LOW) { delay(200); return; }
    
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      String path = "/nfc_cards/" + savedCards[currentCard];
      if (doEmulate) {
        emulateNFCCard(path);
      } else {
        displayNFCCardData(path);
      }
      return; 
    }
  }
}

void displayNFCCardData(String filename) {
  File file = SD.open(filename);
  if (!file) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000);
    return;
  }

  String fileLines[30];
  int lineCount = 0;
  while (file.available() && lineCount < 30) {
    fileLines[lineCount] = file.readStringUntil('\n');
    fileLines[lineCount].trim();
    lineCount++;
  }
  file.close();

  int currentLine = 0;
  while(true) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont11_mf);
    
    for (int i = 0; i < 6; i++) {
      if (currentLine + i < lineCount) {
        u8g2.drawStr(0, (i*10)+10, fileLines[currentLine + i].c_str());
      }
    }
    u8g2.sendBuffer();

    if (digitalRead(BTN_DOWN) == LOW) {
      if (currentLine < lineCount - 6) currentLine++;
      delay(150);
    }
    if (digitalRead(BTN_UP) == LOW) {
      if (currentLine > 0) currentLine--;
      delay(150);
    }
    if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) {
      delay(200);
      return; 
    }
  }
}

void emulateNFCCard(String filename) {
  File file = SD.open(filename);
  if (!file) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1000);
    return;
  }

  uint8_t uid[7];
  uint8_t uidLength = 0;
  String uidString = "";
  
  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.startsWith("UID Length: ")) {
      uidLength = line.substring(12).toInt();
    }
    if (line.startsWith("UID: ")) {
      uidString = line.substring(5);
    }
    if (uidLength > 0 && uidString.length() > 0) break;
  }
  file.close();

  if (uidLength == 0 || uidString.length() == 0) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Invalid file!"); u8g2.sendBuffer(); delay(1000);
    return;
  }

  for (int i = 0; i < uidLength; i++) {
    String hexByte = uidString.substring(i*3, i*3 + 2);
    uid[i] = (uint8_t)strtol(hexByte.c_str(), NULL, 16);
  }

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 15, "Emulating UID:");
  u8g2.drawStr(0, 30, uidString.c_str());
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 50, "Hold near reader...");
  u8g2.drawStr(0, 64, "Press Left to Stop");
  u8g2.sendBuffer();

  if (!nfc.inListPassiveTarget()) {
    u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Emulation failed!"); u8g2.sendBuffer(); delay(1000);
    return;
  }
  
  Serial.println("Starting emulation...");

  while(true) {
    nfc.emulateCard(uid, uidLength);
    
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      nfc.stopEmulating(); 
      nfc.SAMConfig(); 
      Serial.println("Emulation stopped.");
      return;
    }
  }
}


// -----------------------------------------------------------------
// -------------------- INFRARED APP (වෙනසක් නෑ) -----------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ IR App code එක සම්පූර්ණයෙන්ම copy-paste කරන්න)
// (මම ඒක ආයෙ මෙතන දාන්නේ නැහැ file size එක ලොකු නිසා)
// (ඔයාගේ කලින් file එකේ "INFRARED APP (අලුත් කොටස)" ඉඳන් අන්තිම වෙනකල්)

const char* irMenu[] = {"Read Signal", "Saved Signals", "Back"};
int irMenuIndex = 0;

void runInfraredApp() {
  irMenuIndex = 0;
  drawInfraredMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      irMenuIndex = (irMenuIndex + 1) % 3;
      drawInfraredMenu();
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      irMenuIndex = (irMenuIndex - 1 + 3) % 3;
      drawInfraredMenu();
      delay(200);
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      if (irMenuIndex == 0) readIRSignal();
      else if (irMenuIndex == 1) browseIRSignals();
      else if (irMenuIndex == 2) return;
      drawInfraredMenu();
    }
  }
}

void drawInfraredMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- Infrared ---");
  y += 16;
  for (int i = 0; i < 3; i++) {
    if (i == irMenuIndex) {
      u8g2.drawRBox(0, y - 10, 128, 12, 2);
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, irMenu[i]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, irMenu[i]);
    }
    y += 14; 
  }
  u8g2.sendBuffer();
}

void readIRSignal() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 15, "Listening for IR...");
  u8g2.drawStr(0, 30, "Point remote & press");
  u8g2.sendBuffer();
  IrReceiver.resume();
  while(true) {
    if (IrReceiver.decode()) {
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
        saveIRSignal(IrReceiver.decodedIRData);
      }
      IrReceiver.resume();
      return;
    }
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      IrReceiver.resume();
      return;
    }
  }
}

void saveIRSignal(IRData data) {
  if (!SD.exists("/ir_signals")) {
    SD.mkdir("/ir_signals");
  }
  int fileNum = 0;
  String filename;
  do {
    fileNum++;
    filename = "/ir_signals/REMOTE_" + String(fileNum) + ".txt";
  } while (SD.exists(filename));
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Saving as...");
  u8g2.drawStr(0, 40, filename.c_str());
  u8g2.sendBuffer();
  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    file.println(data.protocol);
    file.println(data.address);
    file.println(data.command);
    file.println(data.numberOfBits);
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

void browseIRSignals() {
  File root = SD.open("/ir_signals");
  if (!root || !root.isDirectory()) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No Signals Found!");
    u8g2.sendBuffer();
    delay(1500);
    return;
  }
  String savedSignals[30];
  int signalCount = 0;
  File file = root.openNextFile();
  while(file && signalCount < 30) {
    if (!file.isDirectory()) savedSignals[signalCount++] = file.name();
    file.close(); file = root.openNextFile();
  }
  root.close();
  if (signalCount == 0) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No Signals Found!");
    u8g2.sendBuffer();
    delay(1500);
    return;
  }
  int currentSignal = 0;
  while(true) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, "--- Saved Signals ---");
    for (int i = 0; i < 4; i++) {
      int fileIndex = currentSignal - (currentSignal % 4) + i;
      if (fileIndex < signalCount) {
        if (fileIndex == currentSignal) {
          u8g2.drawRBox(0, (i*12)+20, 128, 12, 2);
          u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str());
          u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*12)+30, savedSignals[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0, 64, "OK=Send, Left=Back");
    u8g2.sendBuffer();
    if (digitalRead(BTN_DOWN) == LOW) {
      currentSignal = (currentSignal + 1) % signalCount;
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      currentSignal = (currentSignal - 1 + signalCount) % signalCount;
      delay(200);
    }
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      return;
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      sendIRSignal("/ir_signals/" + savedSignals[currentSignal]);
    }
  }
}

void sendIRSignal(String filename) {
  File file = SD.open(filename);
  if (!file) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "File read error!");
    u8g2.sendBuffer();
    delay(1000);
    return;
  }
  decode_type_t protocol = (decode_type_t)file.readStringUntil('\n').toInt();
  uint16_t address = file.readStringUntil('\n').toInt();
  uint16_t command = file.readStringUntil('\n').toInt();
  uint8_t bits = file.readStringUntil('\n').toInt();
  file.close();
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(20, 30, "Sending Signal...");
  u8g2.drawStr(0, 50, filename.c_str());
  u8g2.sendBuffer();
  IrReceiver.disable();
  IrSender.send(protocol, address, command, 3);
  IrReceiver.enable();
  delay(1000);
}

String getProtocolName(decode_type_t protocol) {
  switch (protocol) {
    case NEC: return "NEC";
    case SONY: return "SONY";
    case RC5: return "RC5";
    case RC6: return "RC6";
    case PANASONIC: return "PANASONIC";
    case JVC: return "JVC";
    case SAMSUNG: return "SAMSUNG";
    case WHYNTER: return "WHYNTER";
    default: return "UNKNOWN";
  }
}