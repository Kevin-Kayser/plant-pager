#include "ascii_text.h"

// Emoji and symbols, and the text that replaces them. Add your own!
// The number is the character's Unicode code (search the web for "unicode" plus the emoji).
// In C++ a backslash has to be typed twice: "\\o/" shows as \o/
struct Swap { uint32_t code; const char* text; };
static const Swap SWAPS[] = {
  { 0x1F600, ":D" },  { 0x1F603, ":D" },  { 0x1F604, ":D" },  { 0x1F601, ":D" },
  { 0x1F606, "XD" },  { 0x1F602, "XD" },  { 0x1F923, "XD" },  { 0x1F605, "^^;" },
  { 0x1F642, ":)" },  { 0x1F60A, ":)" },  { 0x1F609, ";)" },  { 0x1F60E, "B)" },
  { 0x1F60D, "<3" },  { 0x1F618, ":*" },  { 0x1F61B, ":P" },  { 0x1F61C, ";P" },
  { 0x1F914, "hmm" }, { 0x1F610, ":|" },  { 0x1F644, "-_-" }, { 0x1F62E, ":O" },
  { 0x1F631, ":O" },  { 0x1F622, ":'(" }, { 0x1F62D, "T_T" }, { 0x1F621, ">:(" },
  { 0x1F634, "zzZ" }, { 0x1F44D, "(y)" }, { 0x1F44E, "(n)" }, { 0x1F44B, "o/" },
  { 0x1F44F, "*clap*" }, { 0x1F64F, "_/\\_" }, { 0x1F389, "\\o/" }, { 0x1F525, "*fire*" },
  { 0x2764, "<3" },   { 0x1F494, "</3" }, { 0x2B50, "*" },    { 0x2705, "[x]" },
  { 0x274C, "X" },    { 0x2615, "c[_]" }, { 0x1F355, "pizza" }, { 0x1F384, "*tree*" },
  { 0x1F385, "*<|:-)" }, { 0x1F331, "plant" }, { 0x1FAB4, "plant" }, { 0x1F4AF, "100" },
  { 0x1F4A9, "poo" }, { 0x1F680, "rocket" },
  // Punctuation that word processors and phones like to use
  { 0x2018, "'" },    { 0x2019, "'" },    { 0x201C, "\"" },   { 0x201D, "\"" },
  { 0x2013, "-" },    { 0x2014, "-" },    { 0x2026, "..." },  { 0x2022, "*" },
  { 0x00A0, " " },
};

// À to ÿ (codes 0xC0 to 0xFF) without their accents, one letter each
static const char* PLAIN = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";

// Invisible helpers inside emoji (skin tones, joiners, color selectors): left out
static bool invisible(uint32_t c) {
  return c == 0xFE0F || c == 0xFE0E || c == 0x200D || c == 0x20E3 || (c >= 0x1F3FB && c <= 0x1F3FF);
}

String toAscii(const String& text) {
  String out;
  const uint8_t* s = (const uint8_t*)text.c_str();
  size_t n = text.length(), i = 0;
  while (i < n) {
    uint8_t b = s[i];
    if (b < 0x80) { out += (char)b; i++; continue; }   // plain character: keep it

    // Read one character made of several bytes (UTF-8)
    int more = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : b >= 0xC0 ? 1 : -1;
    uint32_t code = more == 3 ? (b & 0x07) : more == 2 ? (b & 0x0F) : (b & 0x1F);
    bool ok = more > 0 && i + more < n;
    for (int k = 1; ok && k <= more; k++) {
      if ((s[i + k] & 0xC0) != 0x80) ok = false;
      else code = (code << 6) | (s[i + k] & 0x3F);
    }
    if (!ok) { out += '?'; i++; continue; }   // broken byte
    i += more + 1;

    if (invisible(code)) continue;
    if (code >= 0xC0 && code <= 0xFF) { out += PLAIN[code - 0xC0]; continue; }
    const char* swap = nullptr;
    for (const Swap& w : SWAPS) if (w.code == code) { swap = w.text; break; }
    out += swap ? swap : "?";
  }
  return out;
}
