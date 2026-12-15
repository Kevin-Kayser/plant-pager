// Surprise sounds, made from plain beeps. Add your own: write a function and put it in SOUNDS below.
// Notes are frequencies in Hz (A4 = 440). A handy chart: search "note frequency chart".
#include <M5Cardputer.h>
#include "sounds.h"

static void note(int hz, int ms) {          // hz 0 = rest
  if (hz > 0) M5Cardputer.Speaker.tone(hz, ms);
  delay(ms);
}

static void slide(int fromHz, int toHz, int ms) {   // smooth glide between two pitches
  const int step = 10;
  for (int t = 0; t < ms; t += step) {
    M5Cardputer.Speaker.tone(fromHz + (toHz - fromHz) * t / ms, step * 3);
    delay(step);
  }
}

// The phone ringtone everyone knows. The tune is from Francisco Tarrega's "Gran Vals" (1902).
static void ringtone() {
  const int E5 = 659, D5 = 587, Fs4 = 370, Gs4 = 415, Cs5 = 554, B4 = 494, D4 = 294, E4 = 330, A4 = 440, Cs4 = 277;
  const int tune[][2] = {
    {E5, 1}, {D5, 1}, {Fs4, 2}, {Gs4, 2}, {Cs5, 1}, {B4, 1}, {D4, 2}, {E4, 2},
    {B4, 1}, {A4, 1}, {Cs4, 2}, {E4, 2}, {A4, 5},
  };
  for (auto& n : tune) { note(n[0], n[1] * 120 - 15); delay(15); }
}

// Climbing notes, like grabbing an extra life.
static void powerUp() {
  const int notes[] = { 523, 659, 784, 1047, 1319, 1568, 2093 };
  for (int hz : notes) note(hz, 55);
  note(2637, 220);
}

// A sparkly pickup chime.
static void sparkle() {
  note(1760, 60);
  for (int i = 0; i < 6; i++) { note(2637, 35); note(3520, 35); }
}

// The "!" moment when you've been spotted.
static void alert() {
  for (int i = 0; i < 10; i++) { note(1480, 18); note(1976, 18); }
  delay(80);
  note(988, 200);
}

// Hit marker: two quick ticks and a thud.
static void hitMarker() {
  note(3200, 15); delay(40);
  note(3200, 15); delay(40);
  slide(400, 120, 160);
}

// A short victory fanfare.
static void fanfare() {
  note(392, 120); note(523, 120); note(659, 120); note(784, 240);
  delay(60);
  note(659, 110); note(784, 500);
}

// A siren that only goes up.
static void rocket() {
  slide(300, 2600, 700);
  note(2600, 150);
}

// Late-90s dance floor: fast pounding notes that climb, then a whoosh. An original riff, not a cover.
static void dustStorm() {
  const int step = 105;                                    // one fast note at about 140 beats per minute
  const int bars[][8] = {                                  // each bar bounces between a note and the one an octave up
    {440, 880, 440, 440, 880, 440, 880, 440},
    {523, 1047, 523, 523, 1047, 523, 1047, 523},
    {392, 784, 392, 392, 784, 392, 784, 392},
    {587, 1175, 698, 1397, 784, 1568, 880, 1760},
  };
  for (auto& bar : bars)
    for (int hz : bar) { note(hz, step - 35); delay(35); }   // short gaps make it pound
  slide(500, 3000, 400);
}

struct Sound { const char* name; void (*play)(); };
static const Sound SOUNDS[] = {
  {"ringtone", ringtone}, {"power-up", powerUp}, {"sparkle", sparkle}, {"alert", alert},
  {"hit marker", hitMarker}, {"fanfare", fanfare}, {"rocket", rocket},
  {"dust storm", dustStorm},
};
static const int SOUND_COUNT = sizeof(SOUNDS) / sizeof(SOUNDS[0]);

void playRandomSound() {
  static int last = -1;
  int pick;
  do { pick = random(SOUND_COUNT); } while (pick == last && SOUND_COUNT > 1);
  last = pick;
  Serial.printf("Secret phrase! Playing: %s\n", SOUNDS[pick].name);

  auto& speaker = M5Cardputer.Speaker;
  uint8_t volume = speaker.getVolume();
  speaker.setVolume(200);          // a bit louder than the message beep
  SOUNDS[pick].play();
  delay(100);
  speaker.stop();
  speaker.setVolume(volume);
}
