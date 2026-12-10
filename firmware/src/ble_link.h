// Optional Bluetooth link, for places where the pager can't use the Wi-Fi (like a guest network
// with a sign-in page). The web portal, open in Chrome or Edge, passes our requests on to the server.
// Not using it? Ignore this file. Bluetooth is off until you turn it on in Settings.
#pragma once
#include <Arduino.h>

void bleStart(const String& name);
void bleStop();

// True while a paired app is connected.
bool bleConnected();

// The 6-digit code to type on the phone or PC when pairing. New every time Bluetooth starts.
uint32_t blePairingCode();

// Same as httpJson(), but through the web portal. Returns the HTTP status code, or a negative number.
int bleRequest(const char* method, const String& path, const String& body, String& out);
