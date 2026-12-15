// Optional LED ticker: scrolls messages on a 16x16 WS2812B panel plugged into the Grove port.
// No panel? Ignore this file. The ticker is off until you turn it on in Settings.
#pragma once
#include <Arduino.h>

const int LED_PIN = 1;          // Grove yellow wire (G1). Not G2 (white): the M5 library pulses G2 at startup.
const int LED_MAX_MA = 500;     // power limit for the panel; raise it only with a separate 5V supply

const int LED_BRIGHTNESS_DEFAULT = 16;   // out of 255
const int LED_BRIGHTNESS_MIN = 4;
const int LED_BRIGHTNESS_MAX = 64;

// Call at startup and whenever a setting changes. The LED pin isn't used until `on` is true.
void ledTickerSet(bool on, int brightness);

// Call when a message from someone else arrives.
void ledTickerMessage(const String& from, const String& text);
