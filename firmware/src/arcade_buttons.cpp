#include "arcade_buttons.h"
#include <Arduino.h>

// Add your own! Keep each one on a single line of plain keyboard characters.
// In C++ a backslash has to be typed twice, and a quote needs a backslash in front: \\ and \"
static const char* ART[] = {
  "\\(^o^)/",                // yay
  "(>_<)",                   // ouch
  "(o_O)?",                  // huh?
  "(-_-) zzZ",               // sleepy
  "=^.^=",                   // cat
  "(\\_/)",                  // bunny
  "<:3 )~~~~",               // mouse
  "><((((\">",               // fish
  "@( * o * )@",             // monkey
  "@}-->--",                 // rose
  "c[_] coffee?",            // mug
  "[o_o] beep boop",         // robot
  "\\m/ (>.<) \\m/",         // rock on
  "~~~~\\o/~~~~ help!",      // swimmer
  "^(;,;)^",                 // sea monster
  "*<|:-) ho ho ho",         // Santa
  "<3 <3 <3",                // hearts
};
static const int ART_COUNT = sizeof(ART) / sizeof(ART[0]);

struct Button {
  int pin;
  volatile bool pressed;
  volatile unsigned long lastChange;
};
static Button statusButton = { STATUS_BUTTON_PIN, false, 0 };
static Button artButton = { ART_BUTTON_PIN, false, 0 };

// The chip calls this the moment a button goes down or up. The metal contacts bounce for a few
// milliseconds, so a press only counts if the button was quiet just before it.
static void IRAM_ATTR onChange(void* arg) {
  Button* button = (Button*)arg;
  unsigned long now = millis();
  bool down = digitalRead(button->pin) == LOW;   // a pressed button connects the pin to ground
  if (down && now - button->lastChange > 50) button->pressed = true;
  button->lastChange = now;
}

static void start(Button& button) {
  pinMode(button.pin, INPUT_PULLUP);
  attachInterruptArg(button.pin, onChange, &button, CHANGE);
}

static bool takePress(Button& button) {
  bool pressed = button.pressed;
  if (pressed) button.pressed = false;
  return pressed;
}

void arcadeButtonsStart() { start(statusButton); start(artButton); }
bool statusButtonPressed() { return takePress(statusButton); }
bool artButtonPressed() { return takePress(artButton); }

const char* randomArt() {
  static int last = -1;
  int pick;
  do pick = random(ART_COUNT); while (pick == last);
  last = pick;
  return ART[pick];
}
