/*
  DIY Flipper - UI + IR + NFC (තුන්වන පියවර)
  - විස්තරය: Main UI, IR App, සහ NFC (PN532) App.
    NFC කාඩ් කියවලා SD එකේ save කරනවා.
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card
#include <SD.h>               // SD Card
#include <IRremote.h>         // Infrared
#include <Adafruit_PN532.h>   // NFC! (අලුත්)

// --- 2. Pin Map එක (අපි plan කරපු විදියට) ---
// I2C (OLED & NFC)
#define OLED_SCL 9
#define OLED_SDA 8

// NFC (අලුත් I2C pins)
#define PN532_IRQ   17  // අලුත් වයර් එක
#define PN532_RST   18  // අලුත් වයර් එක

// Buttons
#define BTN_UP    1
#define BTN_DOWN  2
#define BTN_LEFT  3
#define BTN_RIGHT 4
#define BTN_OK    5

// SPI (SD Card & CC1101)
#define SPI_SCK   14
#define SPI_MISO  13
#define SPI_MOSI  12
#define SD_CS     10  // MicroSD Card CS pin
#define CC1101_CS 11

// Infrared
#define IR_RECV_PIN 7
#define IR_SEND_PIN 15

// --- 3. Display එක Setup කිරීම ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* scl=*/ OLED_SCL, /* sda=*/ OLED_SDA);

// --- 4. IR (Infrared) Setup ---
IRrecv IrReceiver(IR_RECV_PIN);
IRsend IrSender(IR_SEND_PIN);
decode_results results; 

// --- 5. NFC Setup (අලුත්) ---
// I2C වලින් PN532 එක setup කරනවා
Adafruit_PN532 nfc(PN532_IRQ, PN532_RST);

// --- 6. Main Menu එක ---
const char* mainMenu[] = {
  "Sub-GHz",
  "NFC", // මේකට තමයි අලුත් වැඩේ
  "Infrared", 
  "iButton",
  "WiFi",
  "Bluetooth",
  "GPIO",
  "Settings"
};
int totalMenuItems = 8;
int currentMenuItem = 0;

// --- 7. SETUP (Device එක on උනාම එක පාරක් වෙන දේවල්) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting...");

  // --- Display ---
  Wire.begin(OLED_SDA, OLED_SCL); // I2C pins
  u8g2.begin();
  u8g2.enableUTF8Print();
  drawBootScreen(); // ලස්සන boot screen එකක්

  // --- Buttons ---
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);

  // --- SD Card ---
  Serial.print("Initializing SD card...");
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI); // SPI bus
  if (!SD.begin(SD_CS)) {
    Serial.println(" failed!");
    u8g2.drawStr(0, 40, "SD Card Failed!");
    u8g2.sendBuffer();
    while (1); 
  }
  Serial.println(" OK!");
  u8g2.drawStr(0, 40, "SD Card OK!");
  u8g2.sendBuffer();

  // --- Infrared ---
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin(); 
  u8g2.drawStr(0, 55, "IR System OK!");
  u8g2.sendBuffer();
  
  // --- NFC (අලුත්) ---
  Serial.print("Initializing NFC module...");
  nfc.begin();
  uint32_t versiondata = nfc.getFirmwareVersion();
  if (!versiondata) {
    Serial.println(" failed!");
    u8g2.drawStr(0, 64, "NFC Module Failed!");
    u8g2.sendBuffer();
    while (1); // NFC නැතුව නවත්තනවා
  }
  Serial.println(" OK!");
  u8g2.drawStr(0, 64, "NFC OK!");
  u8g2.sendBuffer();
  nfc.SAMConfig(); // NFC module එක configure කරනවා
  
  delay(1500); // Boot screen එක බලන්න පොඩි වෙලාවක්

  // --- Main Menu එක අඳිමු ---
  drawMenu();
}

// --- 8. LOOP (නිතරම check වෙන දේවල්) ---
void loop() {
  checkButtons();
}

// --- 9. Main Menu එක අඳින Function එක ---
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

// --- 10. Main Menu Buttons බලන Function එක ---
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
    
    // අදාල App එකට යොමු කිරීම
    switch (currentMenuItem) {
      case 1: // "NFC"
        runNFCApp();
        break;
      case 2: // "Infrared"
        runInfraredApp();
        break;
      default:
        // අනිත් menu items වලට දැනට මේක
        drawSelectedScreen(mainMenu[currentMenuItem]);
        delay(1000); 
        break;
    }
    // App එකෙන් back ආවට පස්සේ, Main Menu එක ආයේ අඳිනවා
    drawMenu();
  }
}

// --- 11. Boot Screen එක ---
void drawBootScreen() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr);
  u8g2.drawStr(15, 20, "DIY Flipper");
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 40, "Booting...");
  u8g2.sendBuffer();
}

// --- 12. "Selected" Screen එක (තාවකාලික) ---
void drawSelectedScreen(const char* selectedItem) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr); 
  u8g2.drawStr(20, 30, "Selected:");
  u8g2.drawStr(20, 50, selectedItem);
  u8g2.sendBuffer();
}


// -----------------------------------------------------------------
// -------------------- NFC APP (අලුත් කොටස) ----------------------
// -----------------------------------------------------------------

const char* nfcMenu[] = {"Read Card", "Saved Cards", "Back"};
int nfcMenuIndex = 0;

// --- NFC App එකේ Main Function එක ---
void runNFCApp() {
  nfcMenuIndex = 0;
  drawNFCMenu(); // NFC menu එක අඳිනවා

  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      nfcMenuIndex = (nfcMenuIndex + 1) % 3;
      drawNFCMenu();
      delay(200);
    }
    
    if (digitalRead(BTN_UP) == LOW) {
      nfcMenuIndex = (nfcMenuIndex - 1 + 3) % 3;
      drawNFCMenu();
      delay(200);
    }
    
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      if (nfcMenuIndex == 0) { // "Read Card"
        readNFCCard();
      } else if (nfcMenuIndex == 1) { // "Saved Cards"
        browseNFCCards();
      } else if (nfcMenuIndex == 2) { // "Back"
        return; // Main Menu එකට
      }
      drawNFCMenu(); // වැඩේ ඉවර උනාම NFC menu එක ආයේ අඳිනවා
    }
  }
}

// --- NFC App එකේ Menu එක අඳිනවා ---
void drawNFCMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 

  u8g2.drawStr(0, y, "--- NFC ---");
  y += 16;
  
  for (int i = 0; i < 3; i++) {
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

// --- NFC Card එකක් Read කරන Function එක ---
void readNFCCard() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Scanning for Card...");
  u8g2.drawStr(0, 35, "Bring card near PN532");
  u8g2.sendBuffer();

  uint8_t uid[] = { 0, 0, 0, 0, 0, 0, 0 }; // UID තියාගන්න
  uint8_t uidLength;                       // UID එකේ දිග
  bool cardFound = false;

  while(true) {
    // Card එකක් scan කරනවා
    cardFound = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 100);

    if (cardFound) {
      // Card එකක් හම්බුනා!
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_profont12_mf);
      u8g2.drawStr(0, 12, "Card Found!");

      // UID එක String එකක් කරනවා
      String uidString = "UID: ";
      for (uint8_t i = 0; i < uidLength; i++) {
        if (uid[i] < 0x10) uidString += "0";
        uidString += String(uid[i], HEX);
        uidString += " ";
      }
      u8g2.drawStr(0, 26, uidString.c_str());

      // Card Type එක හොයනවා
      String cardType = getNFCTagType(uidLength);
      u8g2.drawStr(0, 40, ("Type: " + cardType).c_str());

      // TODO: MIFARE Classic නම් data read කරන්නත් පුළුවන්
      // (ඒක ඊළඟට add කරමු)

      // Save කරන්නද?
      if (waitForSaveOrBack()) {
        // "Right" (Save)
        saveNFCCard(uidString, cardType);
      }
      // "Left" (Back)
      return; // NFC Menu එකට
    }
    
    // Back button එක එබුවොත් Read කරන එක නවත්තනවා
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      return;
    }
  }
}

// --- Card එකේ Type එක හොයන Function එක ---
String getNFCTagType(uint8_t uidLength) {
  // මේක සරලව UID එකේ දිග අනුව කියන්නේ
  // PN532 library එකේ තව advanced විදි තියෙනවා
  if (uidLength == 4) {
    return "MIFARE Classic 1K";
  } else if (uidLength == 7) {
    return "MIFARE Ultralight/NTAG";
  } else {
    return "Unknown";
  }
}

// --- Save/Back Buttons බලන Function එක (IR එකේ තිබ්බ එකම) ---
bool waitForSaveOrBack() {
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 64, "Left=Back, Right=Save");
  u8g2.sendBuffer();
  
  while(true) {
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      return false; // Save එපා
    }
    if (digitalRead(BTN_RIGHT) == LOW) {
      delay(200);
      return true; // Save ඕන
    }
  }
}

// --- NFC Signal එක SD Card එකේ Save කරන Function එක ---
void saveNFCCard(String uid, String type) {
  if (!SD.exists("/nfc_cards")) {
    SD.mkdir("/nfc_cards");
  }

  // ඊළඟ file number එක හොයනවා
  int fileNum = 0;
  String filename;
  do {
    fileNum++;
    filename = "/nfc_cards/NFC_" + String(fileNum) + ".txt";
  } while (SD.exists(filename));
  
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 20, "Saving as...");
  u8g2.drawStr(0, 40, filename.c_str());
  u8g2.sendBuffer();

  File file = SD.open(filename, FILE_WRITE);
  if (file) {
    // Data ටික file එකේ ලියනවා
    file.println(uid);
    file.println(type);
    // TODO: පස්සේ MIFARE data dump එකත් මෙතන save කරමු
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

// --- Save කරපු NFC Cards බලන Function එක ---
void browseNFCCards() {
  File root = SD.open("/nfc_cards");
  if (!root || !root.isDirectory()) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No Cards Found!");
    u8g2.sendBuffer();
    delay(1500);
    return;
  }

  // File list එක array එකකට දාගන්නවා
  String savedCards[30]; // උපරිම files 30ක්
  int cardCount = 0;
  
  File file = root.openNextFile();
  while(file && cardCount < 30) {
    savedCards[cardCount] = file.name();
    cardCount++;
    file.close();
    file = root.openNextFile();
  }
  root.close();

  if (cardCount == 0) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No Cards Found!");
    u8g2.sendBuffer();
    delay(1500);
    return;
  }

  int currentCard = 0;
  
  // File browser loop
  while(true) {
    // Menu එක අඳිනවා
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, "--- Saved Cards ---");
    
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
    u8g2.drawStr(0, 64, "OK=View, Left=Back");
    u8g2.sendBuffer();
    
    // Button check
    if (digitalRead(BTN_DOWN) == LOW) {
      currentCard = (currentCard + 1) % cardCount;
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      currentCard = (currentCard - 1 + cardCount) % cardCount;
      delay(200);
    }
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      return; // Browser එකෙන් back
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      // Card data එක පෙන්නමු
      displayNFCCardData("/nfc_cards/" + savedCards[currentCard]);
    }
  }
}

// --- Save කරපු File එකකින් Data පෙන්නන Function එක ---
void displayNFCCardData(String filename) {
  File file = SD.open(filename);
  if (!file) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "File read error!");
    u8g2.sendBuffer();
    delay(1000);
    return;
  }

  // File එකේ save කරපු data ටික ආයේ read කරනවා
  String uid = file.readStringUntil('\n');
  String type = file.readStringUntil('\n');
  file.close();

  uid.trim(); // අග කෙලවරේ තියෙන අමතර දේවල් අයින් කරනවා
  type.trim();

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 15, filename.c_str());
  u8g2.drawStr(0, 35, uid.c_str());
  u8g2.drawStr(0, 50, type.c_str());
  
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(0, 64, "Press any key to go back");
  u8g2.sendBuffer();

  delay(500); // button එක පාරවල් ගොඩක් press වෙන එක නවත්තන්න
  while(digitalRead(BTN_UP) == LOW || digitalRead(BTN_DOWN) == LOW || digitalRead(BTN_LEFT) == LOW || digitalRead(BTN_RIGHT) == LOW || digitalRead(BTN_OK) == LOW); // button release වෙනකල් ඉන්නවා
  while(digitalRead(BTN_UP) == HIGH && digitalRead(BTN_DOWN) == HIGH && digitalRead(BTN_LEFT) == HIGH && digitalRead(BTN_RIGHT) == HIGH && digitalRead(BTN_OK) == HIGH); // ඕනම button එකක් press කරනකල් ඉන්නවා
  delay(200);
}


// -----------------------------------------------------------------
// -------------------- INFRARED APP (පරණ කොටස) ------------------
// -----------------------------------------------------------------

// (මම IR App එකේ code එක මෙතනින් අයින් කලා file එක ලොකු වෙන නිසා)
// (ඔයා copy-paste කරද්දී, පරණ code එකේ තියෙන IR App එකේ functions
// ටික (runInfraredApp, drawInfraredMenu, readIRSignal, ...)
// මෙතනට paste කරගන්න.)
// (කලබල වෙන්න එපා, ඔයාගේ පරණ code එකේ තියෙන
// "INFRARED APP (අලුත් කොටස)" කියන තැන ඉඳන්
// "getProtocolName" function එක වෙනකල්
// ඔක්කොම ටික copy කරලා මෙතනට දාන්න.)

// --- මම IR Functions ටික මෙතනට copy-paste කරනවා ---
// --- (ඔයාට ආයෙ කරන්න දෙයක් නෑ, මේක සම්පූර්ණයි) ---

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
    savedSignals[signalCount] = file.name();
    signalCount++;
    file.close();
    file = root.openNextFile();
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