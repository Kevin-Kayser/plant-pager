// Optional arcade buttons, wired to the Grove port (see hardware/button-stand.scad for a stand).
// No buttons? Ignore this file. They are off until you turn them on in Settings.
#pragma once

const int STATUS_BUTTON_PIN = 1;   // Grove yellow wire (G1), which the LED ticker uses too: one or the other
const int ART_BUTTON_PIN = 2;      // Grove white wire (G2)

// Call once at startup, only if the buttons are turned on.
void arcadeButtonsStart();

// True once for each press, even if the pager was busy talking to the server at that moment.
bool statusButtonPressed();
bool artButtonPressed();

// A random picture, never the same one twice in a row.
const char* randomArt();
