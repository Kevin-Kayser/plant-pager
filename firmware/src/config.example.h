// Copy this file to config.h and fill in your values. config.h is git-ignored.
#pragma once

#define WIFI_SSID     "GuestNetwork"
#define WIFI_PASS     "GuestPassword"

// Your Function App URL (no trailing slash, no /api)
#define PAGER_SERVER  "https://your-function-app.azurewebsites.net"
// Function key: Azure portal -> Function App -> App keys -> default (host key)
#define PAGER_KEY     "paste-host-key-here"

#define POLL_MS       5000   // how often to check for new messages

// Root CA for your Function App's TLS certificate, in PEM format.
// Get it with:  openssl s_client -showcerts -connect your-function-app.azurewebsites.net:443 </dev/null
// and copy the LAST certificate in the chain (the root), or export it from your browser.
static const char* ROOT_CA = R"PEM(
-----BEGIN CERTIFICATE-----
PASTE ROOT CERTIFICATE HERE
-----END CERTIFICATE-----
)PEM";

// For first-day bench testing ONLY: skip certificate validation.
// Comment this out once ROOT_CA is filled in.
#define PAGER_TLS_INSECURE
