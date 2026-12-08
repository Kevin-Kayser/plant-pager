// Copy this file to config.h and fill in your values. config.h is git-ignored.
#pragma once

// Wi-Fi networks the pager may join (2.4 GHz only). It picks the strongest one it can find.
// Add a line per place. For a network without a password, use "".
struct WifiNetwork { const char* name; const char* password; };
const WifiNetwork WIFI_NETWORKS[] = {
  { "GuestNetwork", "GuestPassword" },
};

// Your Function App URL (no trailing slash, no /api)
#define PAGER_SERVER  "https://your-function-app.azurewebsites.net"
// Function key: Azure portal -> Function App -> App keys -> default (host key)
#define PAGER_KEY     "paste-host-key-here"

// How often to check for new messages. Every check costs a little on Azure, so slow down when it's quiet.
#define POLL_ACTIVE_MS  10000   // for 2 minutes after a key press or new message
#define POLL_IDLE_MS    60000   // the rest of the time
