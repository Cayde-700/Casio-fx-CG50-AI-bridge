#pragma once

// Copy this file to "secrets.h" in the same folder and fill in your credentials.
// "secrets.h" is listed in .gitignore so your keys are never committed to GitHub.

// Primary and fallback 2.4 GHz Wi-Fi networks
#define SECRET_WIFI1_SSID "YOUR_PRIMARY_WIFI_SSID"
#define SECRET_WIFI1_PASS "YOUR_PRIMARY_WIFI_PASSWORD"

#define SECRET_WIFI2_SSID "YOUR_BACKUP_WIFI_SSID"
#define SECRET_WIFI2_PASS "YOUR_BACKUP_WIFI_PASSWORD"

// API keys (fill in at least one provider you plan to use)
#define SECRET_GEMINI_KEY   "your-gemini-api-key"
#define SECRET_OPENAI_KEY   "your-openai-api-key"
#define SECRET_CLAUDE_KEY   "your-anthropic-api-key"
#define SECRET_DEEPSEEK_KEY "your-deepseek-api-key"
