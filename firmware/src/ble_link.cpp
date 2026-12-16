#include "ble_link.h"
#include <ArduinoJson.h>
#include <BLE.h>
#include <atomic>
#include <freertos/stream_buffer.h>

// How it works: both sides send lines of JSON, cut into small pieces because Bluetooth packets are small.
//   pager -> app: {"id":7,"method":"GET","path":"/status","body":""}
//   app -> pager: {"id":7,"code":200,"body":"[...]"}
// The app says hello with an empty line once it has paired.

// These must match functions/wwwroot/bluetooth.js (the web portal).
static const BLEUUID SERVICE_ID("7a1f0001-5b0e-4d0c-9a55-3f2b6c8d1e20");
static const BLEUUID TO_APP_ID("7a1f0002-5b0e-4d0c-9a55-3f2b6c8d1e20");
static const BLEUUID FROM_APP_ID("7a1f0003-5b0e-4d0c-9a55-3f2b6c8d1e20");

static const unsigned long REPLY_TIMEOUT_MS = 15000;
static const size_t MAX_REPLY = 16384;

static BLEServer server;
static BLECharacteristic toApp;
static uint32_t pairingCode = 0;

// Bluetooth callbacks run in their own task, so they only touch these three.
static std::atomic<int> app(-1);            // connection number of the paired app, -1 = none
static std::atomic<bool> waiting(false);    // true while bleRequest() wants a reply
static StreamBufferHandle_t incoming = NULL;

void bleStart(const String& name) {
  if (!incoming) incoming = xStreamBufferCreate(2048, 1);
  if (!BLE.begin("Pager " + name)) { Serial.println("Bluetooth: failed to start"); return; }

  // Only a phone or PC that was paired with the code on our screen may talk to us.
  pairingCode = BLESecurity::generateRandomPassKey();
  BLESecurity security = BLE.getSecurity();
  security.setStaticPassKey(pairingCode);
  security.setIOCapability(BLEIOCapability::DisplayOnly);
  security.setAuthenticationMode(true, true, true);   // remember the device, require the code, modern encryption

  server = BLE.createServer();
  server.onDisconnect([](BLEServer&, const BLEConnInfo& conn, uint8_t) {
    if (app == conn.getHandle()) app = -1;
  });
  server.advertiseOnDisconnect(true);

  BLEService service = server.createService(SERVICE_ID);
  // The library drops a characteristic that has a read permission but no Read property, so this one needs both.
  toApp = service.createCharacteristic(TO_APP_ID, BLEProperty::Read | BLEProperty::Indicate, BLEPermission::ReadAuthenticated);
  BLECharacteristic fromApp = service.createCharacteristic(FROM_APP_ID, BLEProperty::Write, BLEPermission::WriteAuthenticated);
  fromApp.onWrite([](BLECharacteristic& chr, const BLEConnInfo& conn) {
    if (!conn.isAuthenticated()) return;
    app = conn.getHandle();
    size_t length = 0;
    const uint8_t* data = chr.getValue(&length);
    if (waiting && length) xStreamBufferSend(incoming, data, length, pdMS_TO_TICKS(1000));
  });
  server.start();

  BLEAdvertising advertising = BLE.getAdvertising();
  advertising.addServiceUUID(SERVICE_ID);
  advertising.setName("Pager " + name);
  advertising.setScanResponse(true);
  advertising.start();
  Serial.println("Bluetooth: on");
}

void bleStop() {
  app = -1;
  BLE.end();
  Serial.println("Bluetooth: off");
}

bool bleConnected() { return app >= 0; }
uint32_t blePairingCode() { return pairingCode; }

static bool sendLine(const String& line) {
  int mtu = server.getPeerMTU(app);
  size_t piece = constrain(mtu - 3, 20, 180);
  unsigned long start = millis();
  for (size_t at = 0; at < line.length();) {
    if (!bleConnected() || millis() - start > REPLY_TIMEOUT_MS) return false;
    size_t length = min(piece, line.length() - at);
    if (toApp.indicate(app, (const uint8_t*)line.c_str() + at, length)) at += length;
    else delay(10);   // queue is full, try again in a moment
  }
  return true;
}

int bleRequest(const char* method, const String& path, const String& body, String& out) {
  static int lastRequest = 0;
  int id = ++lastRequest;

  JsonDocument request;
  request["id"] = id; request["method"] = method; request["path"] = path; request["body"] = body;
  String line;
  serializeJson(request, line);

  xStreamBufferReset(incoming);
  waiting = true;
  int code = -1;
  if (sendLine(line + "\n")) {
    code = -11;   // same number HTTPClient uses for "no reply in time"
    String reply;
    unsigned long start = millis();
    while (code == -11 && bleConnected() && millis() - start < REPLY_TIMEOUT_MS) {
      char buffer[128];
      size_t length = xStreamBufferReceive(incoming, buffer, sizeof(buffer), pdMS_TO_TICKS(100));
      for (size_t i = 0; i < length; i++) {
        if (buffer[i] != '\n') {
          if (reply.length() < MAX_REPLY) reply += buffer[i];
          continue;
        }
        JsonDocument answer;
        if (!deserializeJson(answer, reply) && answer["id"] == id) {   // skips blank lines and late replies
          code = answer["code"].as<int>();
          out = answer["body"].as<String>();
        }
        reply = "";
      }
    }
  }
  waiting = false;
  return code;
}
