#include "led_ticker.h"
#include <FastLED.h>
#include <FastLED_NeoMatrix.h>

static const int SIZE = 16;
static const int LOUD_PASSES = 3;     // a new message scrolls this many times at full brightness...
static const int LOUD_STEP_MS = 25;   // ...moving one pixel this often
static const int QUIET_STEP_MS = 90;  // after that it keeps scrolling, slower and dimmer

// Everything the LED task needs to know. The main program sends a complete copy through a
// one-slot queue, so the two tasks never touch the same memory at the same time.
struct Ticker {
  bool on = false;
  uint8_t brightness = LED_BRIGHTNESS_DEFAULT;
  uint8_t hue = 0;
  uint32_t messageNo = 0;   // goes up by one for each new message
  char text[200] = "";
};

static Ticker latest;                  // used only by the main program
static QueueHandle_t mailbox = NULL;   // stays NULL until the ticker is first turned on

static CRGB leds[SIZE * SIZE];
// Text scrambled or mirrored? Panels start in different corners: try NEO_MATRIX_BOTTOM,
// NEO_MATRIX_RIGHT or NEO_MATRIX_COLUMNS here.
static FastLED_NeoMatrix matrix(leds, SIZE, SIZE,
  NEO_MATRIX_TOP + NEO_MATRIX_LEFT + NEO_MATRIX_ROWS + NEO_MATRIX_ZIGZAG);

// ---------- LED task (core 0) ----------
static void ledTask(void*) {
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, SIZE * SIZE);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MA);
  FastLED.setDither(0);          // dithering flickers at this frame rate
  matrix.setTextWrap(false);
  matrix.setTextSize(2);         // 12 pixels per letter, fills the panel's height

  Ticker now;
  uint32_t shownNo = 0;
  int x = SIZE, passes = 0;

  while (true) {
    // While on, just check for news. While off, sleep here until something changes.
    xQueueReceive(mailbox, &now, now.on ? 0 : portMAX_DELAY);

    if (!now.on) {
      FastLED.clear(true);       // one blank frame, then leave the pin alone
      while (!now.on) xQueueReceive(mailbox, &now, portMAX_DELAY);
    }
    if (now.messageNo != shownNo) {
      shownNo = now.messageNo;
      x = SIZE;
      passes = 0;
    }

    bool loud = passes < LOUD_PASSES;
    CRGB color = CHSV(now.hue, 255, 255);
    FastLED.setBrightness(loud ? now.brightness : max(now.brightness / 3, 3));
    matrix.fillScreen(0);
    matrix.setTextColor(matrix.Color(color.r, color.g, color.b));
    matrix.setCursor(x, 1);
    matrix.print(now.text);
    FastLED.show();

    if (--x < -12 * (int)strlen(now.text)) {   // scrolled all the way out
      x = SIZE;
      if (loud) passes++;
    }
    vTaskDelay(pdMS_TO_TICKS(loud ? LOUD_STEP_MS : QUIET_STEP_MS));
  }
}

// ---------- Called from the main program ----------
// The same name always gets the same color, on every pager.
static uint8_t hueFor(String name) {
  name.toLowerCase();
  uint32_t hash = 2166136261u;
  for (char c : name) hash = (hash ^ (uint8_t)c) * 16777619u;
  return hash >> 24;
}

void ledTickerSet(bool on, int brightness) {
  latest.on = on;
  latest.brightness = constrain(brightness, LED_BRIGHTNESS_MIN, LED_BRIGHTNESS_MAX);
  if (on && !mailbox) {
    mailbox = xQueueCreate(1, sizeof(Ticker));
    xQueueOverwrite(mailbox, &latest);
    xTaskCreatePinnedToCore(ledTask, "led", 8192, NULL, 1, NULL, 0);   // core 0; the main program uses core 1
  } else if (mailbox) {
    xQueueOverwrite(mailbox, &latest);
  }
}

void ledTickerMessage(const String& from, const String& text) {
  latest.hue = hueFor(from);
  latest.messageNo++;
  strlcpy(latest.text, (from + ": " + text).c_str(), sizeof(latest.text));
  if (mailbox) xQueueOverwrite(mailbox, &latest);
}
