/*
  Project: "Project සිංහ" (Sinha) / "S3-King"
  Version: v26 ("The Emperor's Library" Edition)
  
  Description:
  "GOAT King" 👑 v25 "SAFE" Edition එකට, "Emperor" (จักรพรรදි)
  කෙනෙක්ට ගැලපෙන "File Manager" (ගොනු ගවේෂකය) "Utility" (මෙවලම)
  එක "assemble" (එකතු) කිරීම.
  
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
// (Pins Redacted - v25 එකේ වගේමයි)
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
#define RMT_TX_PIN CC1101_GDO0
#define IR_RECV_PIN 7
#define IR_SEND_PIN 15
#define IBUTTON_PIN 6
#define VIBRA_MOTOR_PIN 16 
#define RDM6300_RX_PIN 48
#define RDM6300_TX_PIN 47

// --- (Globals, Callbacks & Classes - v25 එකේ වගේමයි) ---
// (Globals Redacted)

// --- 12. Main Menu (වෙනස් කලා) ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "File Manager", "GPIO", "Settings"};
int totalMenuItems = 10; // 10ට වෙනස් කලා
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) { /* ... v25 code ... */ }

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nProject Sinha (v26 - Emperor's Library) Booting..."); // <-- Version වෙනස් කලා
  
  // (v25 setup...)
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

  // --- "Emperor's Library" (Folders හදනවා) ---
  if (!SD.exists("/subghz_signals")) { SD.mkdir("/subghz_signals"); }
  if (!SD.exists("/nfc_cards")) { SD.mkdir("/nfc_cards"); }
  if (!SD.exists("/ir_signals")) { SD.mkdir("/ir_signals"); }
  if (!SD.exists("/ibutton_keys")) { SD.mkdir("/ibutton_keys"); }
  if (!SD.exists("/lfrfid_keys")) { SD.mkdir("/lfrfid_keys"); }
  if (!SD.exists("/wifi_probes")) { SD.mkdir("/wifi_probes"); }
  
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

// --- (Loop, Main Menu - v25 එකේ වගේමයි) ---
void loop() { checkButtons(); }
void drawMenu() { /* ... v25 code ... */ }

// --- 17. Main Menu Buttons (වෙනස් කලා) ---
void checkButtons() {
  if (millis() - lastButtonTime < buttonDebounceDelay) {
    return; 
  }
  
  if (digitalRead(BTN_DOWN) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem + 1) % totalMenuItems;
    drawMenu(); 
    lastButtonTime = millis(); 
  }
  else if (digitalRead(BTN_UP) == LOW) {
    playVibration(40);
    currentMenuItem = (currentMenuItem - 1 + totalMenuItems) % totalMenuItems;
    drawMenu(); 
    lastButtonTime = millis(); 
  }
  else if (digitalRead(BTN_OK) == LOW) {
    playVibration(60);
    lastButtonTime = millis(); 
    
    switch (currentMenuItem) {
      case 0: runSubGhzApp(); break; 
      case 1: runNFCApp(); break;
      case 2: runLFRFIDApp(); break; 
      case 3: runInfraredApp(); break;
      case 4: runIButtonApp(); break;
      case 5: runWiFiApp(); break; 
      case 6: runBluetoothApp(); break;
      case 7: runFileManagerApp("/"); break; // <-- "The Emperor's Library"
      case 8: runGPIOApp(); break; 
      case 9: runSettingsApp(); break;
    }
    
    drawMenu();
    lastButtonTime = millis(); 
  }
}

// --- (Boot, Temp Screens - v25 එකේ වගේමයි) ---
void drawBootScreen() { /* ... v25 code ... */ }
void drawSelectedScreen(const char* selectedItem) { /* ... v25 code ... */ }


// -----------------------------------------------------------------
// ----------------- "The Emperor's Library" (අලුත්ම App) ----------
// -----------------------------------------------------------------
#define MAX_FILES 30 // එක folder එකක max files

void runFileManagerApp(String currentPath) {
  String fileList[MAX_FILES];
  bool isDir[MAX_FILES];
  int fileCount = 0;
  
  File root = SD.open(currentPath); 
  if (!root || !root.isDirectory()) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "Failed to open dir!"); u8g2.sendBuffer(); delay(1500); return; }
  
  File file = root.openNextFile(); 
  while(file && fileCount < MAX_FILES) { 
    fileList[fileCount] = file.name();
    isDir[fileCount] = file.isDirectory();
    fileCount++;
    file.close(); 
    file = root.openNextFile(); 
  } 
  root.close();
  
  if (fileCount == 0) {
    u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 30, "Directory is empty!"); 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "Press Left to Back"); 
    u8g2.sendBuffer();
    while(true) {
      if (digitalRead(BTN_LEFT) == LOW) { 
        playVibration(40); lastButtonTime = millis(); return; 
      }
    }
  }
  
  int currentFile = 0;
  while(true) { 
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    // Path (Path) එක "කෙටි" (truncate) කරලා පෙන්නනවා
    String shortPath = currentPath;
    if (shortPath.length() > 20) { shortPath = "..." + shortPath.substring(shortPath.length() - 17); }
    u8g2.drawStr(0, 10, shortPath.c_str());
    
    for (int i = 0; i < 5; i++) { // එක පාරට files 5ක් පෙන්නනවා
      int fileIndex = currentFile - (currentFile % 5) + i;
      if (fileIndex < fileCount) {
        String fileName = fileList[fileIndex];
        if (isDir[fileIndex]) { fileName = "[" + fileName + "]"; } // Folder
        
        if (fileIndex == currentFile) { 
          u8g2.drawRBox(0, (i*10)+17, 128, 10, 2); 
          u8g2.setDrawColor(0); 
          u8g2.drawStr(4, (i*10)+25, fileName.c_str()); 
          u8g2.setDrawColor(1); 
        } else { 
          u8g2.drawStr(4, (i*10)+25, fileName.c_str()); 
        } 
      } 
    } 
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "OK=Select, Left=Back"); 
    u8g2.sendBuffer();
    
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); currentFile = (currentFile + 1) % fileCount; lastButtonTime = millis(); } 
    else if (digitalRead(BTN_UP) == LOW) { playVibration(40); currentFile = (currentFile - 1 + fileCount) % fileCount; lastButtonTime = millis(); } 
    else if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      lastButtonTime = millis();
      if (currentPath == "/") return; // "Library" (App) එකෙන් "Exit" (ඉවත්) වෙනවා
      
      // "Up" (උඩ) folder එකට යනවා
      currentPath.remove(currentPath.length() - 1); // අන්තිම '/' එක අයින් කරනවා
      int lastSlash = currentPath.lastIndexOf('/');
      currentPath.remove(lastSlash + 1); // Folder name එක අයින් කරනවා
      
      runFileManagerApp(currentPath); // අලුත් path එක "recursively" ( නැවත නැවතත්) call කරනවා
      return; 
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60); 
      lastButtonTime = millis(); 
      
      String selectedName = fileList[currentFile];
      String fullPath = currentPath + selectedName;
      
      if (isDir[currentFile]) {
        // Folder (ෆෝල්ඩරය): ඇතුලට යනවා
        runFileManagerApp(fullPath + "/");
        // ආපහු ආවම, "Library" (පුස්තකාලය) refresh කරනවා
        runFileManagerApp(currentPath);
        return;
      } else {
        // File (ගොනුව): "Options" (විකල්ප) menu එක පෙන්නනවා
        showFileOptions(fullPath);
        // Options වලින් ආපහු ආවම, "Library" (පුස්තකාලය) refresh කරනවා
        runFileManagerApp(currentPath);
        return;
      }
    }
  }
}

// "File Options" (ගොනු විකල්ප) Menu (අලුත්ම)
void showFileOptions(String path) {
  const char* optionsMenu[] = {"View (බලන්න)", "Delete (මකන්න)", "Back (ආපසු)"};
  int optionsMenuIndex = 0;
  
  while(true) {
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    
    // File name (ගොනු නම) "කෙටි" (truncate) කරලා පෙන්නනවා
    String fileName = path.substring(path.lastIndexOf('/') + 1);
    if (fileName.length() > 20) { fileName = "..." + fileName.substring(fileName.length() - 17); }
    u8g2.drawStr(0, 12, fileName.c_str());
    
    for (int i = 0; i < 3; i++) { 
      if (i == optionsMenuIndex) { 
        u8g2.drawRBox(0, (i*12)+20, 128, 12, 2); 
        u8g2.setDrawColor(0); 
        u8g2.drawStr(4, (i*12)+29, optionsMenu[i]); 
        u8g2.setDrawColor(1); 
      } else { 
        u8g2.drawStr(4, (i*12)+29, optionsMenu[i]); 
      } 
    }
    u8g2.sendBuffer();

    if (millis() - lastButtonTime < buttonDebounceDelay) continue;

    if (digitalRead(BTN_DOWN) == LOW) { playVibration(40); optionsMenuIndex = (optionsMenuIndex + 1) % 3; lastButtonTime = millis(); }
    else if (digitalRead(BTN_UP) == LOW) { playVibration(40); optionsMenuIndex = (optionsMenuIndex - 1 + 3) % 3; lastButtonTime = millis(); }
    else if (digitalRead(BTN_OK) == LOW) {
      playVibration(60); 
      lastButtonTime = millis();
      switch (optionsMenuIndex) {
        case 0: // View
          viewTextFile(path);
          return;
        case 1: // Delete
          if(confirmDelete(fileName)) {
            SD.remove(path);
          }
          return;
        case 2: // Back
          return;
      }
    }
  }
}

// "View Text File" (පෙළ ගොනුව බලන්න) Viewer (අලුත්ම)
void viewTextFile(String path) {
  File file = SD.open(path); 
  if (!file) { u8g2.clearBuffer(); u8g2.drawStr(0, 30, "File read error!"); u8g2.sendBuffer(); delay(1500); return; }
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont10_tf); // "Smaller" (කුඩා) font
  
  int y = 10;
  while (file.available() && y < 64) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.length() > 22) { line = line.substring(0, 21); } // Line (පේළිය) "කෙටි" (truncate) කරනවා
    u8g2.drawStr(0, y, line.c_str());
    y += 9;
  }
  file.close();
  
  u8g2.setFont(u8g2_font_profont10_mf); 
  u8g2.drawStr(0, 64, "Press OK or Left to Back"); 
  u8g2.sendBuffer();
  
  while(true) { 
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    if (digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_OK) == LOW) { 
      lastButtonTime = millis(); 
      return; 
    } 
  }
}

// "Confirm Delete" (මකා දැමීම තහවුරු) Screen (අලුත්ම)
bool confirmDelete(String fileName) {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  u8g2.drawStr(0, 15, "Delete this file?"); 
  u8g2.drawStr(0, 30, fileName.c_str()); 
  
  u8g2.drawRBox(10, 45, 40, 15, 2); u8g2.setDrawColor(0); u8g2.drawStr(20, 57, "NO"); u8g2.setDrawColor(1);
  u8g2.drawBox(78, 45, 40, 15); u8g2.drawStr(88, 57, "YES");
  
  u8g2.sendBuffer();
  
  bool confirm = false;
  
  while(true) {
    if (millis() - lastButtonTime < buttonDebounceDelay) continue;
    
    if (digitalRead(BTN_LEFT) == LOW) {
      playVibration(40); lastButtonTime = millis();
      confirm = false;
      u8g2.drawRBox(10, 45, 40, 15, 2); u8g2.setDrawColor(0); u8g2.drawStr(20, 57, "NO"); u8g2.setDrawColor(1);
      u8g2.drawBox(78, 45, 40, 15); u8g2.drawStr(88, 57, "YES");
      u8g2.sendBuffer();
    }
    else if (digitalRead(BTN_RIGHT) == LOW) {
      playVibration(40); lastButtonTime = millis();
      confirm = true;
      u8g2.drawBox(10, 45, 40, 15); u8g2.drawStr(20, 57, "NO");
      u8g2.drawRBox(78, 45, 40, 15, 2); u8g2.setDrawColor(0); u8g2.drawStr(88, 57, "YES"); u8g2.setDrawColor(1);
      u8g2.sendBuffer();
    }
    else if (digitalRead(BTN_OK) == LOW) {
      playVibration(60); lastButtonTime = millis();
      if(confirm) {
        u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont12_mf); 
        u8g2.drawStr(0, 30, "File Deleted!"); u8g2.sendBuffer(); delay(1000);
      }
      return confirm;
    }
  }
}

// -----------------------------------------------------------------
// ----------------- (අනිත් "Safe" Apps ඔක්කොම) -----------------
// -----------------------------------------------------------------

// --- (v25 එකේ තිබ්බ අනිත් functions ඔක්කොම මෙතන copy-paste කරන්න) ---
// (Code Redacted for Brevity)
