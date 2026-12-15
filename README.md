# Plant Pager

A Cardputer messaging + status board for two offices, backed by a .NET 11 Azure Functions app and Table Storage.

```
[Cardputer, City A] --guest Wi-Fi / HTTPS--> [Azure Functions + Table Storage] <--HTTPS-- [Cardputer, City B]
```

## Getting started

To change what your Cardputer does, you only need the firmware:

1. Install [PlatformIO](https://platformio.org/install) and clone this repo.
2. Copy `firmware/src/config.example.h` to `firmware/src/config.h` and fill in the Wi-Fi, server URL and key.
   Git ignores `config.h`, so your passwords stay on your PC.
3. Plug in the Cardputer over USB-C, then run `cd firmware` and `pio run -t upload`.
   The first build downloads several GB and takes about 10 minutes; later ones are much faster.

Then pick something from ["Your first change" ideas](#your-first-change-ideas). To run the server yourself, see Backend below.

## Backend (functions/)

**Local run** (needs the .NET 11 SDK, Azure Functions Core Tools, and Azurite for local storage):

```bash
cd functions
cp local.settings.example.json local.settings.json
azurite --silent &          # or the Azurite VS Code extension
func start                  # or: dotnet run
```

`func start` skips key checks locally. Use `func start --enableAuth` to test them.

**Deploy:**

1. Create a Function App on the **Flex Consumption** plan, runtime **.NET 11 (isolated)**.
   (Linux Consumption doesn't support .NET 10+.)
2. Add app setting `PagerTables` = connection string of a storage account (can be the same one the app uses).
   Optional: app setting `SecretPhrase` turns on an easter egg. A message containing it makes one random
   other pager play a surprise sound (`firmware/src/sounds.cpp`). It lives in a setting, not the code, so it stays a secret.
3. Publish: `func azure functionapp publish <app-name>` (or VS / GitHub Actions).
4. Copy the **default host key** (Function App → App keys) into the firmware's `config.h`.

| Method | Route | Auth | Purpose |
|---|---|---|---|
| GET  | /api/health | none | Up check |
| POST | /api/messages | key | `{ from, city, text }` (text trimmed to 140 chars) |
| GET  | /api/messages?since={id}&take={n} | key | Messages after id (`since=0` → last 24h) |
| PUT  | /api/status/{name} | key | `{ city, status }` |
| GET  | /api/status | key | Everyone's status |
| GET  | /api/ticker | key | Placeholder numbers — wire up to real data |

Quick test:

```bash
curl -H "x-functions-key: $KEY" -H "Content-Type: application/json" \
     -d '{"from":"Kevin","city":"GR","text":"coffee?"}' https://<app>.azurewebsites.net/api/messages
curl -H "x-functions-key: $KEY" "https://<app>.azurewebsites.net/api/messages?since=0"
```

### Web portal

Open `https://<app>.azurewebsites.net/api/portal` in any browser to chat, see the status board
and set your status without a pager. The first time, it asks for your name, city and the server key.
The key stays in that browser only (use **Sign out** on a shared computer).

The whole page is one file, `functions/wwwroot/portal.html` (plain HTML and JavaScript, no build step),
so it is an easy place to try changes: run the backend locally and open `http://localhost:7071/api/portal`.

## Firmware (firmware/)

1. Copy `firmware/src/config.example.h` to `config.h`: Wi-Fi, Function App URL, host key.
2. `cd firmware && pio run -t upload`
3. First boot asks for name and city (saved in flash). To change them later, press **G0** when the
   startup screen offers it.

Keys: **Tab** switches screens · **Enter** sends · **shake** sends "ok!" (from Chat) · **1–4** set status on the board.

### Optional: LED ticker

Plug a 16x16 WS2812B panel (the common serpentine kind) into the Grove port, and new messages scroll across it.
No panel? Skip this; the ticker is off by default and the LED pin isn't used.

| Panel wire | Connect to |
|---|---|
| DIN (the input end, not DOUT) | Grove **yellow** (G1) |
| GND | Grove **black** |
| 5V | Grove **red**, or a separate 5V supply (see below) |

Press **Tab** until you reach Settings, then **1** turns the ticker on or off and **-** / **+** change the brightness.
A new message scrolls 3 times in the sender's color, then keeps scrolling slowly and dimly.

**Power:**

- Connect or disconnect the panel only with everything switched off.
- 256 LEDs draw roughly 0.15–0.25 A even when dark, and full white at full brightness would need about 15 A.
  So brightness starts at 16 (out of 255), stops at 64, and the code limits the panel to an estimated 500 mA.
- M5Stack doesn't publish a current limit for the Grove port, so a separate 5V supply (2 A or more) is the safe choice,
  and the only good one for leaving it on. Connect its 5V and GND to the panel, join its GND to Grove black,
  and leave Grove red **unconnected**.
- From the Grove port, use it only for short tests at low brightness with USB plugged in. On battery it drains fast.
  If the pager restarts or the colors flicker, use the separate supply.
- The pager's data signal is 3.3V and the panel expects 5V. That usually works with a short wire. If it glitches,
  add a level shifter (74AHCT125). A 330 ohm resistor on DIN and a 1000 µF capacitor across 5V and GND also help.

Text scrambled or mirrored? Your panel starts in a different corner; see the note in `led_ticker.cpp`.

### Optional: arcade buttons

Two 30 mm arcade buttons on the Grove port: one changes your status, the other sends random ASCII art to the chat.
The `hardware` folder has a 3D-printed stand that holds the buttons and the pager: `button-stand-*.stl` prints in one piece,
or `button-stand-flat/` has flat parts that screw together (see `build.js` for sizes and six M3 x 16 mm screws).

| Button | One terminal | Other terminal |
|---|---|---|
| Change status | Grove **yellow** (G1) | Grove **black** |
| ASCII art | Grove **white** (G2) | Grove **black** |

Leave Grove red unconnected. Unplug the LED panel first: it uses the same pin, so it's one or the other.
Then press **Tab** until you reach Settings and press **3**. The pager restarts with the buttons on.
Add your own pictures to `ART[]` in `arcade_buttons.cpp`.

### Optional: Bluetooth

For places where the pager can't use the Wi-Fi, like a guest network with a sign-in page. The web portal,
open in Chrome or Edge on a Windows PC, Mac or Android phone, passes messages between the pager and the server.

```
[Cardputer] --Bluetooth--> [web portal in Chrome or Edge] --HTTPS--> [Azure Functions]
```

1. On the pager, press **Tab** until you reach Settings, then **2** to turn on Bluetooth. Note the pairing code.
2. On Windows, pair first: Settings → Bluetooth → Add device → your pager, and type the code. Android asks by itself.
3. Open the web portal, press **Connect my pager** and pick it from the list. The pager shows "(BT)" at the top.

While the page is connected, the pager uses it instead of Wi-Fi. Keep the page open; a phone stops it when it locks.
Only computers and phones paired with the code can connect, and the code changes each time Bluetooth starts.
The Bluetooth part of the page is `functions/wwwroot/bluetooth.js`.

## "Your first change" ideas

- Change the new-message beep in `pollMessages()`.
- Add a fifth status to `STATUSES[]`.
- Make `GetTicker` return real numbers.
- Change what a shake sends (`SHAKE_TEXT`).
- Change how long messages are kept in `MessageCleanup.cs`.
