// The pager's font only has plain keyboard characters. Messages typed in the web portal can contain
// emoji and accented letters, which would show up as junk, so they are turned into text first.
#pragma once
#include <Arduino.h>

// Turns emoji into text like :) or <3, accented letters into plain ones (é -> e),
// and anything else it doesn't know into ?. Add your own in ascii_text.cpp.
String toAscii(const String& text);
