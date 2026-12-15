// Plant Pager — Cardputer client
// Tab      : switch screen (Chat -> Status board -> Ticker -> Settings)
// Enter    : send message (Chat)
// Shake    : send "ok!" (Chat)
// 1/2/3/4  : set your status (Status board)
// 1, - and + : LED ticker on/off and brightness (Settings)
// 2        : Bluetooth on/off (Settings)
// 3        : arcade buttons on/off (Settings)
// M        : new-message beep on/off (Settings)
// G0       : change name/city (only while the startup screen offers it)

#include <M5Cardputer.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <algorithm>
#include <vector>
#include "config.h"
#include "led_ticker.h"
#include "ascii_text.h"
#include "arcade_buttons.h"
#include "ble_link.h"
#include "sounds.h"

// ---------- State ----------
enum Screen { CHAT, BOARD, TICKER, SETTINGS, SCREEN_COUNT };
Screen screen = CHAT;

Preferences prefs;
String myName, myCity, input;
int64_t lastId = 0;        // server ids are 64-bit (time-based); ESP32 'long' is only 32-bit
unsigned long lastPoll = 0, lastWifiTry = 0;
unsigned long lastActive = 0;   // last key press or new message
bool dirty = true;
bool ledOn = false;        // LED ticker settings, saved in flash
bool messageBeep = true;   // beep when a message arrives (the secret-phrase sound plays either way)
int ledBrightness = LED_BRIGHTNESS_DEFAULT;
bool bleOn = false;        // Bluetooth setting, saved in flash
bool buttonsOn = false;    // arcade buttons setting, saved in flash

struct Line { String who; String text; bool mine; };
std::vector<Line> chat;          // most recent last
const size_t MAX_CHAT = 30;

const char* STATUSES[] = { "Available", "Heads down", "On the floor", "Away" };
const int STATUS_COUNT = sizeof(STATUSES) / sizeof(STATUSES[0]);
int myStatus = 0;                // which one is ours now

auto& D = M5.Display;   // not M5Cardputer.Display: that one isn't set up yet at this point, and crashes

// ---------- Wi-Fi ----------
WiFiMulti wifi;   // knows every network in config.h and joins the strongest one in range

void connectWifi() {
  WiFi.disconnect();   // stop any half-finished attempt, or the scan fails
  bool ok = wifi.run(10000) == WL_CONNECTED;
  Serial.println(ok ? "Wi-Fi: connected" : "Wi-Fi: not connected");
  lastWifiTry = millis();
  dirty = true;
}

// ---------- HTTP helpers ----------
// One TLS client reused across requests: the handshake is the slow part on an ESP32.
WiFiClientSecure tls;
HTTPClient http;

void setupTls() {
  tls.useBuiltinCACertBundle();    // only talk to servers with a valid certificate, like a browser does
  http.setReuse(true);
  http.setTimeout(15000);          // Azure can take several seconds to wake up after a quiet spell
}

// All API routes live under /api on Azure Functions.
int httpJson(const char* method, const String& path, const String& body, String& out) {
  if (bleConnected()) return bleRequest(method, path, body, out);   // the web portal passes it on
  if (WiFi.status() != WL_CONNECTED) return -1;
  if (!http.begin(tls, String(PAGER_SERVER) + "/api" + path)) return -2;
  http.addHeader("x-functions-key", PAGER_KEY);
  http.addHeader("Content-Type", "application/json");
  int code = http.sendRequest(method, body);
  if (code > 0) out = http.getString();
  http.end();
  return code;
}

String idToString(int64_t v) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%lld", (long long)v);
  return String(buf);
}

// Makes text safe to put in a URL: "Kevin K" -> "Kevin%20K".
String urlEncode(const String& text) {
  String out;
  for (char c : text) {
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') out += c;
    else { char buf[4]; snprintf(buf, sizeof(buf), "%%%02X", (unsigned char)c); out += buf; }
  }
  return out;
}

void beep(int freq = 2400, int ms = 60) { M5Cardputer.Speaker.tone(freq, ms); }

// ---------- Keyboard ----------
struct Keys { String text; bool tab = false, del = false, enter = false, any = false; };

// Returns only the keys pressed since the last call. Fast typists press the next key before
// letting go of the last one, so keys that are still held down must not be typed again.
Keys newKeys() {
  static std::vector<Point2D_t> held;
  M5Cardputer.update();
  auto& kb = M5Cardputer.Keyboard;
  Keys keys;
  for (auto& pos : kb.keyList()) {
    if (std::find(held.begin(), held.end(), pos) != held.end()) continue;   // already held
    keys.any = true;
    uint8_t key = kb.getKeyValue(pos).value_first;
    if (key == KEY_TAB) keys.tab = true;
    else if (key == KEY_BACKSPACE) keys.del = true;
    else if (key == KEY_ENTER) keys.enter = true;
    else if (key >= ' ' && key <= '~') keys.text += (char)kb.getKey(pos);   // getKey applies Shift
  }
  held = kb.keyList();
  return keys;
}

// ---------- Text entry (blocking, used at setup) ----------
// Names end up in a web address, so leave out symbols like / ? # that would break it.
bool allowedInName(char c) { return isalnum(c) || c == ' ' || c == '-' || c == '.' || c == '\''; }

String prompt(const String& label) {
  String value;
  bool redraw = true;
  while (true) {
    Keys keys = newKeys();
    if (keys.any) {
      for (char c : keys.text) if (value.length() < 20 && allowedInName(c)) value += c;
      if (keys.del && value.length()) value.remove(value.length() - 1);
      if (keys.enter && value.length()) return value;
      redraw = true;
    }
    if (redraw) {
      D.fillScreen(BLACK);
      D.setTextColor(GREEN); D.setCursor(4, 20); D.print(label);
      D.setTextColor(WHITE); D.setCursor(4, 50); D.print("> " + value + "_");
      redraw = false;
    }
    delay(10);
  }
}

// Shows who this pager belongs to for 2 seconds. Returns true if G0 was pressed to change it.
// (Holding G0 while powering on can't be used: that puts the Cardputer in download mode.)
bool wantsNewName() {
  D.fillScreen(BLACK);
  D.setTextColor(WHITE); D.setCursor(4, 20); D.print("Hi " + myName + "!");
  D.setTextColor(GREEN); D.setCursor(4, 50); D.print("Press G0 to change name");
  for (unsigned long start = millis(); millis() - start < 2000; delay(10)) {
    M5Cardputer.update();
    if (M5Cardputer.BtnA.isPressed()) return true;
  }
  return false;
}

// ---------- Network actions ----------
void sendMessage(const String& text) {
  JsonDocument doc;
  doc["from"] = myName; doc["city"] = myCity; doc["text"] = text;
  String body, out; serializeJson(doc, body);
  int code = httpJson("POST", "/messages", body, out);
  if (code != 200) { chat.push_back({"!", "send failed (" + String(code) + ")", true}); dirty = true; }
  // Our own message comes back on the next poll, so nothing else to do here.
}

void setStatus(int number) {
  myStatus = number;
  JsonDocument doc;
  doc["city"] = myCity; doc["status"] = STATUSES[number];
  String body, out; serializeJson(doc, body);
  String path = myName; path.replace(" ", "%20");   // names may contain spaces
  httpJson("PUT", "/status/" + path, body, out);
}

void pollMessages() {
  static bool firstPoll = true;
  String out;
  // "me" tells the server this pager is online, so it can be picked for the secret-phrase sound.
  String path = "/messages?since=" + idToString(lastId) + "&me=" + urlEncode(myName);
  if (httpJson("GET", path, "", out) != 200) return;
  JsonDocument doc;
  if (deserializeJson(doc, out)) return;
  bool fromOthers = false, buzzMe = false;
  for (JsonObject m : doc.as<JsonArray>()) {
    int64_t id = m["id"].as<int64_t>();
    String from = toAscii(m["from"].as<String>());   // emoji -> text, see ascii_text.cpp
    bool mine = from.equalsIgnoreCase(myName);
    String text = toAscii(m["text"].as<String>());
    // The first poll returns history: no beep or LED ticker for that.
    if (!mine && !firstPoll) { fromOthers = true; ledTickerMessage(from, text); }
    // Someone said the secret phrase and the server picked this pager to make a noise.
    const char* buzz = m["buzz"];
    if (buzz && myName.equalsIgnoreCase(buzz) && !firstPoll) buzzMe = true;
    chat.push_back({from, text, mine});
    if (chat.size() > MAX_CHAT) chat.erase(chat.begin());
    if (id > lastId) lastId = id;
    lastActive = millis();
    dirty = true;
  }
  firstPoll = false;
  if (buzzMe) playRandomSound();
  else if (fromOthers && messageBeep) { beep(2800, 40); delay(60); beep(3400, 40); }
}

// ---------- Shake ----------
const char* SHAKE_TEXT = "ok!";
const float SHAKE_FORCE = 2.2;   // in g; lying still is 1.0. Higher = needs a harder shake.

// True after three hard jolts within a second, so one bump on the desk doesn't count.
bool wasShaken() {
  static unsigned long firstJolt = 0, lastJolt = 0, lastShake = 0;
  static int jolts = 0;
  float x, y, z;
  unsigned long now = millis();
  if (now - lastShake < 5000 || !M5.Imu.getAccel(&x, &y, &z)) return false;   // one shake per 5 seconds
  if (sqrtf(x * x + y * y + z * z) < SHAKE_FORCE || now - lastJolt < 80) return false;
  if (now - firstJolt > 1000) { firstJolt = now; jolts = 0; }
  lastJolt = now;
  if (++jolts < 3) return false;
  jolts = 0;
  lastShake = now;
  return true;
}

// ---------- Drawing ----------
void drawHeader(const char* title) {
  D.fillRect(0, 0, D.width(), 14, DARKGREEN);
  D.setTextColor(WHITE, DARKGREEN);
  D.setCursor(4, 3); D.print(title);
  String right = myName + "@" + myCity + (bleConnected() ? " (BT)" : WiFi.status() == WL_CONNECTED ? "" : " (no wifi)");
  D.setCursor(D.width() - D.textWidth(right) - 4, 3); D.print(right);
  D.setTextColor(WHITE, BLACK);
}

// Splits text into lines of at most `width` letters, at a space where possible.
std::vector<String> wrapText(String text, int width) {
  std::vector<String> lines;
  while ((int)text.length() > width) {
    int cut = text.lastIndexOf(' ', width);
    if (cut <= 0) cut = width;        // one very long word: cut it anywhere
    lines.push_back(text.substring(0, cut));
    text = text.substring(cut);
    text.trim();
  }
  lines.push_back(text);
  return lines;
}

void drawChat() {
  drawHeader("Chat");
  const int lineH = 11, top = 18, bottom = D.height() - 16;
  int maxLines = (bottom - top) / lineH;
  // Fill the screen from the bottom up, newest message first.
  int line = maxLines;
  for (int i = (int)chat.size() - 1; i >= 0 && line > 0; i--) {
    String who = chat[i].who + ":";
    std::vector<String> lines = wrapText(who + " " + chat[i].text, 39);
    for (int n = (int)lines.size() - 1; n >= 0 && line > 0; n--) {
      line--;
      D.setCursor(2, top + line * lineH); D.setTextColor(WHITE); D.print(lines[n]);
      if (n > 0) continue;
      D.setCursor(2, top + line * lineH); D.setTextColor(chat[i].mine ? CYAN : YELLOW, BLACK);
      D.print(lines[0].substring(0, who.length()));   // the name again, in color
    }
  }
  D.drawFastHLine(0, D.height() - 15, D.width(), DARKGREY);
  D.setCursor(2, D.height() - 11); D.setTextColor(GREEN);
  D.print("> " + input.substring(max(0, (int)input.length() - 36)) + "_");
}

void drawBoard() {
  drawHeader("Status  (1-4 to set)");
  String out;
  int y = 20;
  if (httpJson("GET", "/status", "", out) == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, out)) {
      for (JsonObject s : doc.as<JsonArray>()) {
        String st = s["status"].as<String>();
        D.setTextColor(st == "Available" ? GREEN : st == "Away" ? DARKGREY : ORANGE);
        D.setCursor(2, y);
        D.printf("%-10s %-10s %s", toAscii(s["name"].as<String>()).c_str(), toAscii(s["city"].as<String>()).c_str(), toAscii(st).c_str());
        y += 11;
      }
    }
  } else {
    D.setCursor(2, y); D.print("Server unreachable");
  }
}

void drawTicker() {
  drawHeader("Ticker");
  String out;
  if (httpJson("GET", "/ticker", "", out) != 200) { D.setCursor(2, 24); D.print("Server unreachable"); return; }
  JsonDocument doc; deserializeJson(doc, out);
  int y = 26;
  D.setTextSize(2);
  for (JsonObject t : doc.as<JsonArray>()) {
    D.setTextColor(DARKGREY); D.setCursor(4, y); D.setTextSize(1); D.print(t["label"].as<String>());
    D.setTextColor(WHITE); D.setTextSize(2); D.setCursor(4, y + 10); D.print(t["value"].as<String>());
    y += 34;
  }
  D.setTextSize(1);
}

void drawSettings() {
  drawHeader("Settings");
  D.setCursor(4, 26); D.printf("1    LED ticker: %s", ledOn ? "on" : "off");
  D.setCursor(4, 42); D.printf("- +  LED brightness: %d", ledBrightness);
  D.setCursor(4, 58); D.printf("2    Bluetooth: %s", !bleOn ? "off" : bleConnected() ? "connected" : "on");
  if (bleOn) { D.setCursor(4, 74); D.printf("     Pairing code: %06lu", (unsigned long)blePairingCode()); }
  D.setCursor(4, 90); D.printf("3    Arcade buttons: %s", buttonsOn ? "on" : "off");
  D.setCursor(4, 106); D.printf("M    Message beep: %s", messageBeep ? "on" : "off");
}

void draw() {
  D.startWrite();
  D.fillScreen(BLACK);
  if (screen == CHAT) drawChat();
  else if (screen == BOARD) drawBoard();
  else if (screen == TICKER) drawTicker();
  else drawSettings();
  D.endWrite();
  dirty = false;
}

// ---------- Settings ----------
void changeSetting(char key) {
  if (key == '2') {
    bleOn = !bleOn;
    prefs.putBool("bleOn", bleOn);
    if (bleOn) bleStart(myName); else bleStop();
    return;
  }
  if (key == '3') {
    buttonsOn = !buttonsOn;
    prefs.putBool("buttonsOn", buttonsOn);
    if (buttonsOn) prefs.putBool("ledOn", false);   // they share a pin
    ESP.restart();   // start clean, so the pin has only one job
  }
  if (key == '1' && buttonsOn) { beep(400, 150); return; }   // turn the arcade buttons off first
  if (key == 'm' || key == 'M') {
    messageBeep = !messageBeep;
    prefs.putBool("msgBeep", messageBeep);
    return;
  }
  if (key == '1') ledOn = !ledOn;
  else if (key == '-' || key == '_') ledBrightness = max(ledBrightness - 4, LED_BRIGHTNESS_MIN);
  else if (key == '=' || key == '+') ledBrightness = min(ledBrightness + 4, LED_BRIGHTNESS_MAX);
  else return;
  prefs.putBool("ledOn", ledOn);
  prefs.putInt("ledBright", ledBrightness);
  ledTickerSet(ledOn, ledBrightness);
  if (key == '1' && ledOn) ledTickerMessage("LED", "test");   // so you can see it works right away
}

// ---------- Setup / loop ----------
void setup() {
  Serial.begin(115200);
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);   // true = enable keyboard; the screen is already landscape
  D.setFont(&fonts::Font0);
  D.setTextSize(1);
  M5Cardputer.Speaker.setVolume(120);

  prefs.begin("pager", false);
  myName = prefs.getString("name", "");
  myCity = prefs.getString("city", "");
  if (!myName.isEmpty() && wantsNewName()) { prefs.remove("name"); prefs.remove("city"); myName = ""; myCity = ""; }
  if (myName.isEmpty()) { myName = prompt("Your name:"); prefs.putString("name", myName); }
  if (myCity.isEmpty()) { myCity = prompt("Your city:"); prefs.putString("city", myCity); }

  buttonsOn = prefs.getBool("buttonsOn", false);
  if (buttonsOn) arcadeButtonsStart();
  ledOn = prefs.getBool("ledOn", false);
  messageBeep = prefs.getBool("msgBeep", true);
  ledBrightness = prefs.getInt("ledBright", LED_BRIGHTNESS_DEFAULT);
  ledTickerSet(ledOn, ledBrightness);
  bleOn = prefs.getBool("bleOn", false);
  if (bleOn) bleStart(myName);

  D.fillScreen(BLACK); D.setCursor(4, 20); D.print("Connecting to Wi-Fi...");
  WiFi.mode(WIFI_STA);
  for (auto& n : WIFI_NETWORKS) wifi.addAP(n.name, n.password);
  connectWifi();
  setupTls();

  setStatus(0);   // Available
  pollMessages();
  beep(1800, 80);
  dirty = true;
}

void loop() {
  Keys keys = newKeys();

  if (keys.any) {
    lastActive = millis();
    if (keys.tab) {
      screen = (Screen)((screen + 1) % SCREEN_COUNT);
    } else if (screen == CHAT) {
      for (char c : keys.text) if (input.length() < 140) input += c;
      if (keys.del && input.length()) input.remove(input.length() - 1);
      if (keys.enter && input.length()) { sendMessage(input); input = ""; lastPoll = 0; }
    } else if (screen == BOARD) {
      for (char c : keys.text) {
        if (c >= '1' && c <= '4') { setStatus(c - '1'); beep(); }
      }
    } else if (screen == SETTINGS) {
      for (char c : keys.text) changeSetting(c);
    }
    dirty = true;
  }

  if (screen == CHAT && wasShaken()) {
    beep();
    sendMessage(SHAKE_TEXT);
    lastActive = millis();
    lastPoll = 0;
  }

  if (buttonsOn && statusButtonPressed()) {
    beep();
    setStatus((myStatus + 1) % STATUS_COUNT);
    screen = BOARD;   // show the result
    lastActive = millis();
    dirty = true;
  }
  if (buttonsOn && artButtonPressed()) {
    beep();
    sendMessage(randomArt());
    screen = CHAT;
    lastActive = millis();
    lastPoll = 0;
    dirty = true;
  }

  // Every screen checks for messages; board/ticker also refresh on key press and on every check.
  unsigned long pollMs = millis() - lastActive < 120000 ? POLL_ACTIVE_MS : POLL_IDLE_MS;
  if (millis() - lastPoll > pollMs) {
    lastPoll = millis();
    // Searching for Wi-Fi freezes the keyboard for a few seconds, so wait at least 30 seconds between tries.
    if (!bleConnected() && WiFi.status() != WL_CONNECTED && millis() - lastWifiTry > 30000) connectWifi();
    pollMessages();
    if (screen != CHAT) dirty = true;
  }

  if (dirty) draw();
  delay(10);
}
