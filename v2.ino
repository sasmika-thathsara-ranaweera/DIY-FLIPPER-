/*
  DIY Flipper - UI + Infrared App (දෙවන පියවර)
  - විස්තරය: Main UI එකට අමතරව, IR signals read, send,
    සහ SD Card එකේ save/load කරන functionality එක.
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C
#include <U8g2lib.h>          // OLED Display
#include <SPI.h>              // SD Card
#include <SD.h>               // SD Card
#include <IRremote.h>         // Infrared!

// --- 2. Pin Map එක (අපි plan කරපු විදියට) ---
// I2C (OLED & NFC)
#define OLED_SCL 9
#define OLED_SDA 8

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
#define CC1101_CS 11 // (දැනට use කරන්නේ නෑ)

// Infrared
#define IR_RECV_PIN 7   // TSOP38238 (IR Receiver) OUT
#define IR_SEND_PIN 15  // IR LED (Transistor Base එකට)

// --- 3. Display එක Setup කිරීම ---
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* scl=*/ OLED_SCL, /* sda=*/ OLED_SDA);

// --- 4. IR (Infrared) Setup ---
// IR Receiver එක setup කරනවා
IRrecv IrReceiver(IR_RECV_PIN);
// IR Sender එක setup කරනවා
IRsend IrSender(IR_SEND_PIN);
// IR data තියාගන්න තැනක්
decode_results results; 

// --- 5. Main Menu එක ---
const char* mainMenu[] = {
  "Sub-GHz",
  "NFC",
  "Infrared", // මේකට තමයි අපි වැඩේ දාන්නේ
  "iButton",
  "WiFi",
  "Bluetooth",
  "GPIO",
  "Settings"
};
int totalMenuItems = 8;
int currentMenuItem = 0;

// --- 6. SETUP (Device එක on උනාම එක පාරක් වෙන දේවල්) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting...");

  // --- Display ---
  Wire.begin(OLED_SDA, OLED_SCL); // I2C pins
  u8g2.begin();
  u8g2.enableUTF8Print();
  drawBootScreen(); // ලස්සන boot screen එකක් දාමු

  // --- Buttons ---
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);

  // --- SD Card ---
  Serial.print("Initializing SD card...");
  // SPI bus එක පටන් ගන්නවා (SCK, MISO, MOSI)
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
  
  if (!SD.begin(SD_CS)) {
    Serial.println(" failed!");
    u8g2.drawStr(0, 40, "SD Card Failed!");
    u8g2.sendBuffer();
    while (1); // SD card නැතුව වැඩේ නවත්තනවා
  }
  Serial.println(" OK!");
  u8g2.drawStr(0, 40, "SD Card OK!");
  u8g2.sendBuffer();

  // --- Infrared ---
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK); // IR Receiver on කරනවා
  IrSender.begin(); // IR Sender on කරනවා
  Serial.println("IR System OK!");
  u8g2.drawStr(0, 55, "IR System OK!");
  u8g2.sendBuffer();
  
  delay(1500); // Boot screen එක බලන්න පොඩි වෙලාවක්

  // --- Main Menu එක අඳිමු ---
  drawMenu();
}

// --- 7. LOOP (නිතරම check වෙන දේවල්) ---
void loop() {
  // Main Menu එකේ buttons බලනවා
  checkButtons();
}

// --- 8. Main Menu එක අඳින Function එක ---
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

// --- 9. Main Menu Buttons බලන Function එක ---
void checkButtons() {
  if (digitalRead(BTN_DOWN) == LOW) {
    currentMenuItem++; 
    if (currentMenuItem >= totalMenuItems) currentMenuItem = 0;
    drawMenu(); 
    delay(200); // debounce
  }

  if (digitalRead(BTN_UP) == LOW) {
    currentMenuItem--; 
    if (currentMenuItem < 0) currentMenuItem = totalMenuItems - 1;
    drawMenu(); 
    delay(200); // debounce
  }

  if (digitalRead(BTN_OK) == LOW) {
    delay(200); // debounce
    
    // --- Infrared App එකට යොමු කිරීම ---
    if (currentMenuItem == 2) { // 2 = "Infrared"
      runInfraredApp();
      // App එකෙන් back ආවට පස්සේ, Main Menu එක ආයේ අඳිනවා
      drawMenu();
    } else {
      // අනිත් menu items වලට දැනට මේක
      drawSelectedScreen(mainMenu[currentMenuItem]);
      delay(1000); 
      drawMenu();
    }
  }
}

// --- 10. Boot Screen එක ---
void drawBootScreen() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr);
  u8g2.drawStr(15, 20, "DIY Flipper");
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 40, "Booting...");
  u8g2.sendBuffer();
}

// --- 11. "Selected" Screen එක (තාවකාලික) ---
void drawSelectedScreen(const char* selectedItem) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr); 
  u8g2.drawStr(20, 30, "Selected:");
  u8g2.drawStr(20, 50, selectedItem);
  u8g2.sendBuffer();
}


// -----------------------------------------------------------------
// -------------------- INFRARED APP (අලුත් කොටස) ------------------
// -----------------------------------------------------------------

const char* irMenu[] = {"Read Signal", "Saved Signals", "Back"};
int irMenuIndex = 0;

// --- IR App එකේ Main Function එක ---
void runInfraredApp() {
  irMenuIndex = 0;
  drawInfraredMenu(); // IR menu එක අඳිනවා

  // මේක IR App එක ඇතුලේ වෙනම loop එකක්
  while(true) {
    // IR App එකේ buttons බලනවා
    if (digitalRead(BTN_DOWN) == LOW) {
      irMenuIndex++;
      if (irMenuIndex >= 3) irMenuIndex = 0;
      drawInfraredMenu();
      delay(200);
    }
    
    if (digitalRead(BTN_UP) == LOW) {
      irMenuIndex--;
      if (irMenuIndex < 0) irMenuIndex = 2;
      drawInfraredMenu();
      delay(200);
    }
    
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      if (irMenuIndex == 0) { // "Read Signal"
        readIRSignal();
      } else if (irMenuIndex == 1) { // "Saved Signals"
        browseIRSignals();
      } else if (irMenuIndex == 2) { // "Back"
        return; // මේ function එකෙන් එලියට ගිහින් main loop එකට යනවා
      }
      // වැඩේ ඉවර උනාම IR menu එක ආයේ අඳිනවා
      drawInfraredMenu();
    }
  }
}

// --- IR App එකේ Menu එක අඳිනවා ---
void drawInfraredMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 

  // Title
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

// --- IR Signal එකක් Read කරන Function එක ---
void readIRSignal() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(0, 15, "Listening for IR...");
  u8g2.drawStr(0, 30, "Point remote & press");
  u8g2.sendBuffer();
  
  IrReceiver.resume(); // Receiver එක ලෑස්ති කරනවා

  // Signal එකක් එනකල් බලන් ඉන්නවා
  while(true) {
    if (IrReceiver.decode()) {
      // Signal එකක් ආවා!
      u8g2.clearBuffer();
      u8g2.drawStr(0, 12, "Signal Received!");
      
      // Protocol (e.g., NEC, SONY)
      String protocol = getProtocolName(IrReceiver.decodedIRData.protocol);
      u8g2.drawStr(0, 26, ("Proto: " + protocol).c_str());
      
      // Address
      String addr = "Addr: 0x" + String(IrReceiver.decodedIRData.address, HEX);
      u8g2.drawStr(0, 40, addr.c_str());

      // Command
      String cmd = "Cmd: 0x" + String(IrReceiver.decodedIRData.command, HEX);
      u8g2.drawStr(0, 54, cmd.c_str());
      
      u8g2.sendBuffer();
      
      // Signal එක save කරන්නද?
      if (waitForSaveOrBack()) {
        // "Right" (Save)
        saveIRSignal(IrReceiver.decodedIRData);
      }
      // "Left" (Back)
      IrReceiver.resume(); // ඊළඟ signal එකට ලෑස්ති වෙනවා
      return;
    }
    
    // Back button එක එබුවොත් Read කරන එක නවත්තනවා
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      IrReceiver.resume();
      return;
    }
  }
}

// --- Save/Back Buttons බලන Function එක ---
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

// --- Signal එක SD Card එකේ Save කරන Function එක ---
void saveIRSignal(IRData data) {
  // Folder එක check කරනවා
  if (!SD.exists("/ir_signals")) {
    SD.mkdir("/ir_signals");
  }

  // ඊළඟ file number එක හොයනවා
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
    // Data ටික file එකේ ලියනවා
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

// --- Save කරපු Signals බලන/Send කරන Function එක ---
void browseIRSignals() {
  File root = SD.open("/ir_signals");
  if (!root || !root.isDirectory()) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "No Signals Found!");
    u8g2.sendBuffer();
    delay(1500);
    return;
  }

  // File list එක array එකකට දාගන්නවා
  String savedSignals[30]; // උපරිම files 30ක් පෙන්නමු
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
  
  // File browser loop එක
  while(true) {
    // Menu එක අඳිනවා
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_profont12_mf);
    u8g2.drawStr(0, 12, "--- Saved Signals ---");
    
    // List එකේ 4ක් පෙන්නනවා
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
    
    // Button check
    if (digitalRead(BTN_DOWN) == LOW) {
      currentSignal++;
      if (currentSignal >= signalCount) currentSignal = 0;
      delay(200);
    }
    if (digitalRead(BTN_UP) == LOW) {
      currentSignal--;
      if (currentSignal < 0) currentSignal = signalCount - 1;
      delay(200);
    }
    if (digitalRead(BTN_LEFT) == LOW) {
      delay(200);
      return; // Browser එකෙන් back
    }
    if (digitalRead(BTN_OK) == LOW) {
      delay(200);
      // Signal එක Send කරමු!
      sendIRSignal("/ir_signals/" + savedSignals[currentSignal]);
    }
  }
}

// --- File එකකින් data අරන් IR Send කරන Function එක ---
void sendIRSignal(String filename) {
  File file = SD.open(filename);
  if (!file) {
    u8g2.clearBuffer();
    u8g2.drawStr(0, 30, "File read error!");
    u8g2.sendBuffer();
    delay(1000);
    return;
  }

  // File එකේ save කරපු data ටික ආයේ read කරනවා
  // 1. Protocol
  decode_type_t protocol = (decode_type_t)file.readStringUntil('\n').toInt();
  // 2. Address
  uint16_t address = file.readStringUntil('\n').toInt();
  // 3. Command
  uint16_t command = file.readStringUntil('\n').toInt();
  // 4. Bits
  uint8_t bits = file.readStringUntil('\n').toInt();
  file.close();

  // Sending...
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont12_mf);
  u8g2.drawStr(20, 30, "Sending Signal...");
  u8g2.drawStr(0, 50, filename.c_str());
  u8g2.sendBuffer();

  IrReceiver.disable(); // Read කරන එක පොඩ්ඩක් නවත්තනවා

  // Signal එක 3 පාරක් send කරනවා
  IrSender.send(protocol, address, command, 3);
  
  IrReceiver.enable(); // ආයේ read on කරනවා

  delay(1000); // "Sending" message එක බලන්න
}

// --- IR Protocol එකේ Number එක "Name" එකක් කරන පොඩි function එකක් ---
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