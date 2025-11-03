/*
  DIY Flipper - ප්‍රධාන UI Code (පළමු පියවර)
  - නිර්මාණය කලේ: Gemini (ඔයාගේ programming යාලුවා)
  - විස්තරය: මේකෙන් අපේ OLED display එකේ Flipper Zero එක වගේ menu එකක්
    ඇඳලා, ඒකේ buttons වලින් navigate කරන්න හදනවා.
*/

// --- 1. පුස්තකාල (Libraries) ---
#include <Wire.h>             // I2C වලින් කතා කරන්න
#include <U8g2lib.h>          // අපේ OLED Display එකට!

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

// --- 3. Display එක Setup කිරීම ---
// U8g2 ට කියනවා අපේ display එක මොකක්ද කියලා (SH1106, 128x64, I2C)
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* scl=*/ OLED_SCL, /* sda=*/ OLED_SDA);

// --- 4. Menu එකේ දේවල් ---
const char* mainMenu[] = {
  "Sub-GHz",
  "NFC",
  "Infrared",
  "iButton",
  "WiFi",
  "Bluetooth",
  "GPIO",
  "Settings"
};

int totalMenuItems = 8;
int currentMenuItem = 0; // අපි දැන් ඉන්නේ 0 වෙනි item එකේ (Sub-GHz)

// --- 5. SETUP (Device එක on උනාම එක පාරක් වෙන දේවල්) ---
void setup() {
  Serial.begin(115200); // Computer එකත් එක්ක කතා කරන්න (Debug කරන්න)
  Serial.println("DIY Flipper Booting...");

  // --- Display එක පණ ගන්වමු ---
  u8g2.begin();
  u8g2.enableUTF8Print(); // සිංහල උනත් දාන්න පුළුවන් වෙන්න

  // --- Buttons ටික Setup කරමු ---
  // INPUT_PULLUP කියන්නේ, අපි button එකට resistor දැම්මේ නැති නිසා,
  // ESP32 එකේ ඇතුලෙම තියෙන resistor එක on කරන්න කියලා.
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);

  Serial.println("Setup Complete. Drawing menu...");

  // --- මුල්ම Menu එක අඳිමු ---
  drawMenu();
}

// --- 6. LOOP (නිතරම check වෙන දේවල්) ---
void loop() {
  // මේකේ screen එක අඳින්නේ නෑ. ඒකෙන් display එක flicker වෙනවා.
  // අපි button එකක් එබුවොත් විතරක් screen එක අඳිමු.
  checkButtons();
}

// --- 7. Menu එක අඳින Function එක ---
void drawMenu() {
  u8g2.clearBuffer(); // Display එකේ තියෙන දේවල් මකනවා

  // ලස්සන font එකක් තෝරගන්නවා
  u8g2.setFont(u8g2_font_profont12_mf); 

  int y = 12; // අකුරු අඳින්න පටන්ගන්න උස

  for (int i = 0; i < totalMenuItems; i++) {
    // අපි select කරන් ඉන්න item එකද කියලා බලනවා
    if (i == currentMenuItem) {
      // ඔව් නම්...
      // ලස්සන box එකක් අඳිනවා (Flipper එකේ වගේ)
      u8g2.drawRBox(0, y - 10, 128, 12, 2); // x, y, width, height, radius
      u8g2.setDrawColor(0); // අකුරු වල පාට "inverse" (කළු box එකේ සුදු)
      u8g2.drawStr(4, y, mainMenu[i]);
      u8g2.setDrawColor(1); // පාට ආයෙමත් normal (සුදු) කරනවා
    } else {
      // select කරලා නැති item එකක් නම්...
      // නිකන්ම අකුරු ටික අඳිනවා
      u8g2.drawStr(4, y, mainMenu[i]);
    }
    y += 14; // ඊළඟ item එක අඳින්න පල්ලෙහාට යනවා
  }
  
  u8g2.sendBuffer(); // අඳින දේවල් Display එකට යවනවා
}

// --- 8. Buttons බලන Function එක ---
void checkButtons() {
  // 'digitalRead' එක 'LOW' වෙනවා කියන්නේ button එක එබුවා කියන එක
  // (අපි PULLUP පාවිච්චි කරන නිසා)

  // DOWN Button
  if (digitalRead(BTN_DOWN) == LOW) {
    currentMenuItem++; // ඊළඟ item එකට යනවා
    // Menu එකේ අන්තිමට ගියොත්, ආපහු මුලට (0) එනවා
    if (currentMenuItem >= totalMenuItems) {
      currentMenuItem = 0;
    }
    drawMenu(); // Menu එක ආයෙමත් අඳිනවා
    delay(150); // Button එක ගොඩක් සැරයක් press වෙන එක නවත්තන්න
  }

  // UP Button
  if (digitalRead(BTN_UP) == LOW) {
    currentMenuItem--; // කලින් item එකට යනවා
    // Menu එකේ මුලම එකේ ඉඳන් උඩට ගියොත්, අන්තිම එකට යනවා
    if (currentMenuItem < 0) {
      currentMenuItem = totalMenuItems - 1;
    }
    drawMenu(); // Menu එක ආයෙමත් අඳිනවා
    delay(150); // debounce
  }

  // OK Button
  if (digitalRead(BTN_OK) == LOW) {
    // දැනට, මොකක්ද select උනේ කියලා පෙන්නමු
    // පස්සේ, අපි මේක ඇතුලේ අලුත් functions ලියමු
    drawSelectedScreen(mainMenu[currentMenuItem]);
    delay(1000); // තත්පරයක් පෙන්නලා...
    drawMenu();  // ආයෙමත් ප්‍රධාන menu එකට යමු
    delay(150); // debounce
  }

  // LEFT සහ RIGHT වලට දැනට වැඩක් නෑ
  // if (digitalRead(BTN_LEFT) == LOW) { ... }
  // if (digitalRead(BTN_RIGHT) == LOW) { ... }
}

// --- 9. "Selected" Screen එක අඳින Function එක ---
void drawSelectedScreen(const char* selectedItem) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB10_tr); // ටිකක් ලොකු font එකක්
  
  // Screen එක මැදින් වගේ අඳිනවා
  u8g2.drawStr(20, 30, "Selected:");
  u8g2.drawStr(20, 50, selectedItem);
  
  u8g2.sendBuffer();
}