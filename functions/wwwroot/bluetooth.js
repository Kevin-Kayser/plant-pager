// Pager over Bluetooth: this page passes the pager's requests on to the server,
// for places where the pager can't use the Wi-Fi. Works in Chrome and Edge (Web Bluetooth).
//
// Both sides send lines of JSON, cut into small pieces because Bluetooth packets are small:
//   pager -> page: {"id":7,"method":"GET","path":"/status","body":""}
//   page -> pager: {"id":7,"code":200,"body":"[...]"}
// See firmware/src/ble_link.cpp.

// These must match ble_link.cpp.
const SERVICE_ID   = "7a1f0001-5b0e-4d0c-9a55-3f2b6c8d1e20";
const TO_APP_ID    = "7a1f0002-5b0e-4d0c-9a55-3f2b6c8d1e20";
const FROM_APP_ID  = "7a1f0003-5b0e-4d0c-9a55-3f2b6c8d1e20";
const PIECE_SIZE   = 180;

let pager = null;       // the Bluetooth device the user picked
let wantConnected = false;

function bleLog(text) {
  const line = document.createElement("div");
  line.textContent = new Date().toLocaleTimeString() + "  " + text;
  const log = document.getElementById("bleLog");
  log.prepend(line);
  while (log.childElementCount > 30) log.lastChild.remove();
}

function showBleState(text) { document.getElementById("bleState").textContent = text; }

// Only the calls a pager needs; anything else gets "403 forbidden".
function isAllowed(request) {
  if (typeof request.path !== "string" || request.path.includes("..")) return false;
  const path = request.path.split("?")[0];
  if (request.method === "GET") return ["/messages", "/status", "/ticker"].includes(path);
  if (request.method === "POST") return path === "/messages";
  if (request.method === "PUT") return path.startsWith("/status/");
  return false;
}

// Does the pager's request with the key this page holds, and returns the reply for the pager.
async function forward(request) {
  if (!isAllowed(request)) return { id: request.id, code: 403, body: "" };
  try {
    const response = await fetch("/api" + request.path, {
      method: request.method,
      headers: { "x-functions-key": settings.key, "Content-Type": "application/json" },
      body: request.body ? request.body : undefined,
    });
    return { id: request.id, code: response.status, body: await response.text() };
  } catch (e) {
    return { id: request.id, code: 502, body: "" };
  }
}

async function send(fromApp, text) {
  const data = new TextEncoder().encode(text);
  for (let at = 0; at < data.length; at += PIECE_SIZE)
    await fromApp.writeValueWithResponse(data.slice(at, at + PIECE_SIZE));
}

// The first write makes the computer or phone ask for the pairing code, so keep trying for a minute.
async function sayHello(fromApp) {
  for (let attempt = 1; ; attempt++) {
    try { await send(fromApp, "\n"); return; }
    catch (e) {
      if (attempt >= 20) throw e;
      if (attempt === 1) bleLog("Waiting for pairing. The code is on the pager's Settings screen.");
      await new Promise(done => setTimeout(done, 3000));
    }
  }
}

async function connect() {
  showBleState("Connecting to " + pager.name + "...");
  const gatt = await pager.gatt.connect();
  const service = await gatt.getPrimaryService(SERVICE_ID);
  const toApp = await service.getCharacteristic(TO_APP_ID);
  const fromApp = await service.getCharacteristic(FROM_APP_ID);
  await sayHello(fromApp);

  // Pieces arrive one by one; a whole request ends with a line break.
  let partial = "";
  const decoder = new TextDecoder();
  toApp.addEventListener("characteristicvaluechanged", async event => {
    partial += decoder.decode(event.target.value, { stream: true });
    let end;
    while ((end = partial.indexOf("\n")) >= 0) {
      const line = partial.slice(0, end);
      partial = partial.slice(end + 1);
      let request;
      try { request = JSON.parse(line); } catch { continue; }
      const reply = await forward(request);
      bleLog(request.method + " " + request.path.split("?")[0] + " -> " + reply.code);
      // Starts with a line break too, so a half-received reply can't spoil this one.
      try { await send(fromApp, "\n" + JSON.stringify(reply) + "\n"); }
      catch (e) { bleLog("Couldn't answer the pager: " + e.message); }
    }
  });
  await toApp.startNotifications();
  showBleState("Connected to " + pager.name + ". Keep this page open.");
  bleLog("Connected. The pager now uses this page instead of Wi-Fi.");
}

// Reconnects every 5 seconds while the user wants to stay connected (the pager restarted, walked away...).
async function stayConnected() {
  while (wantConnected) {
    try {
      if (!pager.gatt.connected) await connect();
      return;
    } catch (e) {
      bleLog("Connection problem: " + e.message);
      showBleState("Trying again in 5 seconds...");
      await new Promise(done => setTimeout(done, 5000));
    }
  }
}

async function choosePager() {
  if (!navigator.bluetooth) {
    showBleState("This browser can't use Bluetooth. Use Chrome or Edge.");
    return;
  }
  try {
    // The browser shows its own list of nearby pagers to pick from.
    pager = await navigator.bluetooth.requestDevice({ filters: [{ services: [SERVICE_ID] }] });
  } catch (e) {
    return;   // the user closed the list
  }
  pager.addEventListener("gattserverdisconnected", () => {
    if (!wantConnected) return;
    bleLog("The pager disconnected.");
    stayConnected();
  });
  wantConnected = true;
  document.getElementById("bleConnect").classList.add("hidden");
  document.getElementById("bleStop").classList.remove("hidden");
  stayConnected();
}

function stopBluetooth() {
  wantConnected = false;
  if (pager && pager.gatt.connected) pager.gatt.disconnect();
  showBleState("Not connected.");
  bleLog("Stopped.");
  document.getElementById("bleConnect").classList.remove("hidden");
  document.getElementById("bleStop").classList.add("hidden");
}

document.getElementById("bleConnect").onclick = choosePager;
document.getElementById("bleStop").onclick = stopBluetooth;
