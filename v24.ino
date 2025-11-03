/*
  DIY Flipper - "GOAT King" v23 - "The Emperor's Shadow" (Probe Sniffer)
  - විස්තරය: WiFi App එකට "Passive Spy" ( গুপ্তচর) tool එකක් add කිරීම.
    - "Probe Request Sniffer" tool එක add කලා.
    - මේක "sniffer" (promiscuous) mode එකෙන් වැඩ කරලා, phone/laptops
      "හොයන" (searching for) WiFi නම් (SSIDs) අල්ලගන්නවා.
    - අල්ලගන්න හැම SSID එකක්ම SD Card එකේ log file එකක save කරනවා.
*/

// --- 1. පුස්තකාල (Libraries) ---
// (v22 එකේ වගේමයි, කිසිම වෙනසක් නෑ)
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
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include <Preferences.h>
#include <HardwareSerial.h>
#include "driver/rmt.h" 

// --- 2. Pin Map එක (වෙනසක් නෑ) ---
// (Pins Redacted)
#define RMT_TX_PIN CC1101_GDO0 // (v22 එකේ වගේමයි)

// --- 3. Global Settings (වෙනස් කලා) ---
Preferences preferences; 
bool g_vibrationEnabled = true;
unsigned long lastButtonTime = 0;
unsigned long buttonDebounceDelay = 200; 
HardwareSerial Serial1(1); 
rmt_channel_t rmtChannel = RMT_CHANNEL_0; 

// -- WiFi Globals (වෙනස් කලා) --
String scannedNetworks[30];
int networkCount = 0;
uint8_t targetBSSID[6]; 
int targetChannel = 1;  
volatile bool g_deauthDetected = false; 

// -- "The Shadow" (Probe Sniffer) Globals (අලුත්ම) --
#define MAX_PROBES 50 // Screen එකේ පෙන්නන max ගාන
String g_foundProbes[MAX_PROBES];
int g_probeCount = 0;
File g_probeLogFile; // SD Card log file
bool g_probeLogOpen = false;


// --- (අනිත් Globals ඔක්කොම v22 එකේ වගේමයි) ---
// (Globals Redacted)

// --- (Callbacks & Classes v22 එකේ වගේමයි) ---
class TrackerDetectorCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v22 code ... */ };
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks { /* ... v22 code ... */ };

// --- 12. Main Menu ---
const char* mainMenu[] = {"Sub-GHz", "NFC", "LF RFID (125kHz)", "Infrared", "iButton", "WiFi", "Bluetooth", "BadUSB", "GPIO", "Settings"};
int totalMenuItems = 10; 
int currentMenuItem = 0;

// --- 13. Vibration Function ---
void playVibration(int duration) { /* ... v22 code ... */ }

// --- 14. SETUP (වෙනස් කලා) ---
void setup() {
  Serial.begin(115200);
  Serial.println("\nDIY Flipper Booting (v23 - The Shadow)"); // <-- Version වෙනස් කලා
  
  // (v22 setup...)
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

  // --- අලුත්: "wifi_probes" folder එක හදනවා ---
  if (!SD.exists("/wifi_probes")) { SD.mkdir("/wifi_probes"); }
  
  IrReceiver.begin(IR_RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin();
  u8g2.drawStr(0, 50, "IR System OK!"); u8g2.sendBuffer();
  nfc.begin();
  if (nfc.getFirmwareVersion()) { u8g2.drawStr(0, 58, "NFC OK!"); nfc.SAMConfig(); }
  int state = radio.beginOOK(currentSubGhzFreq, 0.5, 5.0, 100.0, 0, 16); 
  if (state == RADIOLIB_ERR_NONE) { u8g2.drawStr(0, 64, "CC1101 SubGHz OK!"); }
  u8g2.sendBuffer();
  BLEDevice::init("DIY Flipper");
  pBLEScan = BLEDevice::getScan();
  pAdvertising = BLEDevice::getAdvertising(); 
  Serial1.begin(9600, SERIAL_8N1, RDM6300_RX_PIN, RDM600_TX_PIN); 
  setupRMT();
  
  delay(1000); 
  drawMenu();
  lastButtonTime = millis(); 
}

// --- (Loop, Main Menu, Buttons, Boot, Temp Screens v22 එකේ වගේමයි) ---
// (Functions Redacted)

// -----------------------------------------------------------------
// ----------------- WIFI APP ("The Shadow" Update) ----------------
// -----------------------------------------------------------------

// --- 802.11 Packet Structures (වෙනස් කලා - Probe Request) ---
typedef struct { 
  uint16_t frame_ctrl; uint16_t duration; uint8_t da[6]; uint8_t sa[6]; uint8_t bssid[6]; uint16_t seq_ctrl; 
} wifi_ieee80211_mac_hdr_t;

typedef struct {
  wifi_ieee80211_mac_hdr_t hdr;
  uint8_t payload[0];
} wifi_ieee80211_packet_t;

// --- Deauth Sniffer Callback (v22 එකේ වගේමයි, නම වෙනස් කලා) ---
void wifi_deauth_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return; 
  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  wifi_ieee80211_packet_t* ipkt = (wifi_ieee80211_packet_t*)pkt->payload;
  wifi_ieee80211_mac_hdr_t* hdr = &ipkt->hdr;
  uint16_t frame_ctrl = hdr->frame_ctrl;
  uint8_t packetType = (frame_ctrl & 0b0000000000001100) >> 2;
  uint8_t packetSubtype = (frame_ctrl & 0b0000000011110000) >> 4;
  if (packetType == 0 && packetSubtype == 0x0C) {
    if (memcmp(hdr->addr3, targetBSSID, 6) == 0) {
      g_deauthDetected = true; 
    }
  }
}

// --- "The Shadow" (Probe) Sniffer Callback (අලුත්ම) ---
void wifi_probe_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return; 

  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  wifi_ieee80211_packet_t* ipkt = (wifi_ieee80211_packet_t*)pkt->payload;
  wifi_ieee80211_mac_hdr_t* hdr = &ipkt->hdr;
  uint16_t frame_ctrl = hdr->frame_ctrl;
  uint8_t packetType = (frame_ctrl & 0b0000000000001100) >> 2;
  uint8_t packetSubtype = (frame_ctrl & 0b0000000011110000) >> 4;

  // Management (0) සහ Probe Request (4) ද?
  if (packetType == 0 && packetSubtype == 0x04) {
    // ඔව්! Probe Request එකක්!
    // Packet එකේ SSID (Tag 0) එක "parse" (విడగొట్టు) කරනවා
    int payloadLen = pkt->rx_ctrl.sig_len - 24; // 24 = header length
    uint8_t* payload = ipkt->payload;
    
    int pos = 0;
    while(pos < payloadLen) {
      uint8_t tagType = payload[pos];
      uint8_t tagLen = payload[pos+1];
      
      if (tagType == 0) { // Tag 0 = SSID
        if (tagLen > 0 && tagLen < 33) { // Valid SSID (hidden නෙමෙයි)
          char ssid[33];
          memcpy(ssid, &payload[pos+2], tagLen);
          ssid[tagLen] = '\0';
          String ssidStr = String(ssid);
          
          // MAC Address එක (SA = Source Address)
          char macStr[18];
          sprintf(macStr, "%02X:%02X:%02X:%02X:%02X:%02X",
            hdr->sa[0], hdr->sa[1], hdr->sa[2], hdr->sa[3], hdr->sa[4], hdr->sa[5]);
          
          // "List" (තිරය) එකේ තියෙනවද?
          bool found = false;
          for(int i=0; i<g_probeCount; i++) {
            if (g_foundProbes[i].indexOf(ssidStr) != -1 && g_foundProbes[i].indexOf(macStr) != -1) {
              found = true;
              break;
            }
          }
          
          if (!found && g_probeCount < MAX_PROBES) {
            // අලුත්! "List" (තිරය) එකට add කරනවා
            String entry = String(macStr) + " -> " + ssidStr;
            g_foundProbes[g_probeCount] = entry;
            g_probeCount++;
            
            // "Log" (SD Card) file එකට add කරනවා
            if(g_probeLogOpen) {
              g_probeLogFile.println(entry);
              g_probeLogFile.flush(); // ක්ෂණිකව save කරනවා
            }
          }
        }
        break; // SSID එක හම්බවුනා, loop එකෙන් එළියට යනවා
      }
      pos += (tagLen + 2); // ඊළඟ tag එකට යනවා
    }
  }
}

// --- WiFi Menu (වෙනස් කලා) ---
const char* wifiMenu[] = {"Scan Networks", "Probe Sniffer", "Beacon Spam", "Deauth Attack", "Defensive Tools", "Back"};
int wifiMenuIndex = 0;
int totalWifiMenuItems = 6; // 6ට වෙනස් කලා

void runWiFiApp() {
  WiFi.mode(WIFI_STA); 
  WiFi.disconnect(); 
  delay(100);

  wifiMenuIndex = 0; 
  drawWiFiMenu();
  while(true) {
    if (digitalRead(BTN_DOWN) == LOW) {
      playVibration(40);
      wifiMenuIndex = (wifiMenuIndex + 1) % totalWifiMenuItems;
      drawWiFiMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_UP) == LOW) {
      playVibration(40);
      wifiMenuIndex = (wifiMenuIndex - 1 + totalWifiMenuItems) % totalWifiMenuItems;
      drawWiFiMenu(); 
      lastButtonTime = millis();
    }
    else if (digitalRead(BTN_OK) == LOW) { 
      playVibration(60);
      lastButtonTime = millis();
      switch (wifiMenuIndex) {
        case 0: scanWiFiNetworks(false); break; // false = Just scanning
        case 1: runProbeSniffer(); break; // <-- "The Shadow"
        case 2: runBeaconSpam(); break;
        case 3: runDeauthAttack(); break;
        case 4: runDefensiveTools(); break;
        case 5: 
          esp_wifi_set_promiscuous(false); // Sniffer off
          WiFi.mode(WIFI_OFF); 
          return;
      }
      drawWiFiMenu(); 
    }
  }
}

// WiFi Menu (වෙනස් කලා)
void drawWiFiMenu() {
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_profont12_mf); 
  int y = 12; 
  u8g2.drawStr(0, y, "--- WiFi (Emperor) ---"); y += 14;
  for (int i = 0; i < totalWifiMenuItems; i++) { 
    if (i == wifiMenuIndex) { 
      u8g2.drawRBox(0, y - 10, 128, 12, 2); 
      u8g2.setDrawColor(0); 
      u8g2.drawStr(4, y, wifiMenu[i]); 
      u8g2.setDrawColor(1); 
    } else { 
      u8g2.drawStr(4, y, wifiMenu[i]); 
    } 
    y += 9; // Spacing
  }
  u8g2.sendBuffer();
}

// --- "The Shadow" (Probe Sniffer) Main Function (අලුත්ම) ---
void runProbeSniffer() {
  g_probeCount = 0;
  
  // 1. SD Card Log File එක හදනවා
  int fileNum = 0; String filename; 
  do { 
    fileNum++; 
    filename = "/wifi_probes/PROBE_LOG_" + String(fileNum) + ".txt"; 
  } while (SD.exists(filename));
  
  g_probeLogFile = SD.open(filename, FILE_WRITE);
  if (g_probeLogFile) {
    g_probeLogOpen = true;
    g_probeLogFile.println("--- WiFi Probe Sniffer Log (Project Sinha) ---");
    g_probeLogFile.flush();
  } else {
    g_probeLogOpen = false;
  }
  
  // 2. Sniffer (Promiscuous) Mode on කරනවා
  esp_wifi_set_promiscuous(false);
  esp_wifi_stop();
  delay(100);
  esp_wifi_start();
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE); // Channel 1න් පටන් ගමු
  esp_wifi_set_promiscuous_rx_cb(wifi_probe_sniffer_cb); // "The Shadow" callback එක

  int currentChannel = 1;
  unsigned long lastChannelHop = millis();
  int currentDeviceView = 0; // Screen එකේ scroll කරන්න

  while(true) {
    // 3. "Stop" button එක check කරනවා
    if (digitalRead(BTN_LEFT) == LOW) { 
      playVibration(40); 
      lastButtonTime = millis();
      esp_wifi_set_promiscuous(false); // Sniffer off
      esp_wifi_stop();
      if(g_probeLogOpen) g_probeLogFile.close(); // Log file එක close කරනවා
      g_probeLogOpen = false;
      return; 
    }
    
    // 4. UI (Display) එක "live" (ක්ෂණිකව) update කරනවා
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_profont12_mf); 
    u8g2.drawStr(0, 10, ("Shadow Sniffer (Ch " + String(currentChannel) + ")").c_str());
    u8g2.drawStr(100, 10, ("(" + String(g_probeCount) + ")").c_str());
    
    // List එක "scroll" (scroll) කරන්න
    if (digitalRead(BTN_DOWN) == LOW) { if(currentDeviceView < g_probeCount - 1) currentDeviceView++; lastButtonTime = millis(); }
    if (digitalRead(BTN_UP) == LOW) { if(currentDeviceView > 0) currentDeviceView--; lastButtonTime = millis(); }

    // List එක අඳිනවා
    for (int i = 0; i < 4; i++) {
      int fileIndex = currentDeviceView - (currentDeviceView % 4) + i;
      if (fileIndex < g_probeCount) {
        if (fileIndex == currentDeviceView) {
          u8g2.drawRBox(0, (i*12)+18, 128, 12, 2); u8g2.setDrawColor(0);
          u8g2.drawStr(4, (i*12)+28, g_foundProbes[fileIndex].c_str()); u8g2.setDrawColor(1);
        } else {
          u8g2.drawStr(4, (i*12)+28, g_foundProbes[fileIndex].c_str());
        }
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf); 
    u8g2.drawStr(0, 64, "U/D=Scroll, Left=Stop"); 
    u8g2.sendBuffer();

    // 5. Channel "Hop" (පනිනවා)
    // (තත්පර 2කට සැරයක් channel 1, 6, 11 අතර මාරු වෙනවා)
    if (millis() - lastChannelHop > 2000) {
      if (currentChannel == 1) currentChannel = 6;
      else if (currentChannel == 6) currentChannel = 11;
      else currentChannel = 1;
      
      esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
      lastChannelHop = millis();
    }
  }
}

// --- (Deauth Detector v22 එකේ වගේමයි) ---
void runDeauthDetector() {
  /* ... v22 code ... */ 
  // (wifi_sniffer_cb -> wifi_deauth_sniffer_cb වලට වෙනස් කරන්න)
  esp_wifi_set_promiscuous_rx_cb(wifi_deauth_sniffer_cb);
  /* ... v22 code ... */ 
}


// -----------------------------------------------------------------
// ----------------- (අනිත් Apps ඔක්කොම මෙතන) -------------------
// -----------------------------------------------------------------
// (මෙතන ඔයාගේ පරණ v22 code එකේ (RMT Beast + LF RFID)
// Settings, GPIO, BadUSB, Bluetooth (Shield), iButton (GOAT), 
// NFC (GOAT), SubGHz (RMT Beast), Infrared (GOAT), සහ 
// LF RFID App code ඔක්කොම copy-paste කරන්න)
//
// (Code Redacted for Brevity -
//  Please copy-paste ALL functions from v22
//  into this space.)
// -----------------------------------------------------------------