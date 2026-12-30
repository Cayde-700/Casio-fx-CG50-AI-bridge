    // fx-CG50 Multi-AI Serial Bridge — ESP32-C3 SuperMini Firmware
    // Dependencies:
    //   - Arduino-ESP32 board package
    //   - ArduinoJson 7.x (by Benoit Blanchon, via Arduino Library Manager)
    //
    // Setup:
    //   1. Copy secrets.example.h -> secrets.h in this folder.
    //   2. Enter your 2.4 GHz Wi-Fi credentials and API key(s) in secrets.h.
    //   3. Disconnect AAA battery power before connecting USB-C to flash.

    #include <WiFi.h>
    #include <WiFiClientSecure.h>
    #include <HTTPClient.h>
    #include <Preferences.h>
    #include <ArduinoJson.h>
    #include "secrets.h"

    // 0 = onboard blue LED permanently OFF. Set to 1 for desk debugging.
    #define USE_STATUS_LED 0

    // === WI-FI FALLBACK NETWORKS ===
    const char* WIFI1_SSID = SECRET_WIFI1_SSID;
    const char* WIFI1_PASS = SECRET_WIFI1_PASS;
    const char* WIFI2_SSID = SECRET_WIFI2_SSID;
    const char* WIFI2_PASS = SECRET_WIFI2_PASS;

    // === API KEYS ===
    const char* API_KEYS[4] = {
      SECRET_GEMINI_KEY, SECRET_OPENAI_KEY, SECRET_CLAUDE_KEY, SECRET_DEEPSEEK_KEY
    };

    // === PROVIDERS & DEFAULT MODELS ===
    const int AI_GEMINI   = 0;
    const int AI_OPENAI   = 1;
    const int AI_CLAUDE   = 2;
    const int AI_DEEPSEEK = 3;

    const char* PROVIDER_NAMES[4] = { "Gemini", "ChatGPT", "Claude", "DeepSeek" };
    const char* DEFAULT_MODELS[4] = {
      "gemini-3.5-flash-lite",
      "gpt-6-luna",
      "claude-haiku-5-5",
      "deepseek-flash"
    };

    const char* SYSTEM_PROMPT =
      "Plain ASCII text only, no markdown, no LaTeX, no emojis, formatted for a 38-char calculator screen. "
      "For general questions, be concise. "
      "For any maths question, ALWAYS show clear step-by-step working followed by 'Answer: ...' at the end. "
      "Use ASCII math symbols only: ^ for powers, / for fractions, * for multiply, sqrt() for roots.";

    // === HARDWARE PINS (ESP32-C3 SuperMini <-> fx-CG50 2.5mm TRS Serial) ===
    const int CG50_RX_PIN = 20;   // Connected to 2.5mm TIP  (CG50 TX)
    const int CG50_TX_PIN = 21;   // Connected to 2.5mm RING (CG50 RX)
    const int STATUS_LED  = 8;    // Onboard blue LED (active-low)
    #define LED_ON  LOW
    #define LED_OFF HIGH

    // === POWER & PROTOCOL LIMITS ===
    const size_t        MAX_INPUT_LEN    = 500;
    const size_t        CHUNK_SIZE       = 1900;   // fx-CG50 receive buffer is 2048 bytes
    const size_t        MAX_REPLY_LEN    = 6000;   // total reply retained for MORE paging
    const size_t        MAX_HIST_CHARS   = 300;    // max characters stored per history turn
    const int           MAX_ATTEMPTS     = 2;      // 1 retry on 429 / 5xx / dropped link
    const unsigned long WIFI_TRY_MS      = 8000;   // bounded 8 s Wi-Fi connect timeout
    const unsigned long WIFI_IDLE_OFF_MS = 45000;  // shut radio down after 45 s idle (saves AAA/NiMH)

    // === RUNTIME STATE ===
    Preferences prefs;
    String currentSsid     = "";
    String currentPass     = "";
    int    currentProvider = AI_GEMINI;
    String models[4];

    #define MAX_SCAN_LIST 8
    String scannedSsids[MAX_SCAN_LIST];
    int    scannedCount = 0;

    #define MAX_HISTORY 10
    String histRoles[MAX_HISTORY];
    String histTexts[MAX_HISTORY];
    int    histCount = 0;

    String        inputBuffer    = "";
    String        pendingReply   = "";   // remainder served by the MORE command
    unsigned long lastActivityMs = 0;

    // ---------------------------------------------------------------- LED helper

    void setLed(bool on) {
    #if USE_STATUS_LED
      digitalWrite(STATUS_LED, on ? LED_ON : LED_OFF);
    #else
      (void)on;
      digitalWrite(STATUS_LED, LED_OFF);
    #endif
    }

    // ---------------------------------------------------------------- NVS settings

    void saveSettings() {
      prefs.begin("cg50ai", false);
      prefs.putString("ssid", currentSsid);
      prefs.putString("pass", currentPass);
      prefs.putInt("provider", currentProvider);
      for (int i = 0; i < 4; i++) {
        prefs.putString(("m" + String(i)).c_str(), models[i]);
      }
      prefs.end();
    }

    void loadSettings() {
      prefs.begin("cg50ai", true);
      currentSsid     = prefs.getString("ssid", WIFI1_SSID);
      currentPass     = prefs.getString("pass", WIFI1_PASS);
      currentProvider = prefs.getInt("provider", AI_GEMINI);
      for (int i = 0; i < 4; i++) {
        models[i] = prefs.getString(("m" + String(i)).c_str(), DEFAULT_MODELS[i]);
      }
      prefs.end();
      if (currentProvider < 0 || currentProvider > 3) currentProvider = AI_GEMINI;
    }

    // ---------------------------------------------------------------- Wi-Fi

    bool hasUppercase(const String& s) {
      for (size_t i = 0; i < s.length(); i++) {
        if (s[i] >= 'A' && s[i] <= 'Z') return true;
      }
      return false;
    }

    // TX power locked at 8.5 dBm to avoid SuperMini antenna detuning and AAA voltage sags.
    // Enables Wi-Fi Modem Sleep once connected to reduce idle battery draw.
    bool connectSingleWiFi(const String& ssid, const String& pass, unsigned long timeoutMs) {
      if (ssid.length() == 0) return false;

      WiFi.disconnect(true);
      delay(150);
      WiFi.mode(WIFI_STA);
      WiFi.setSleep(false);
      WiFi.setTxPower(WIFI_POWER_8_5dBm);

      if (pass.length() > 0) WiFi.begin(ssid.c_str(), pass.c_str());
      else                   WiFi.begin(ssid.c_str());
      WiFi.setTxPower(WIFI_POWER_8_5dBm);   // re-apply immediately after begin()

      Serial.print("Connecting to Wi-Fi: " + ssid);
      unsigned long start = millis();
      bool blinkState = false;
      while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
        delay(350);
        Serial.print(".");
        blinkState = !blinkState;
        setLed(blinkState);
      }
      setLed(false);

      if (WiFi.status() == WL_CONNECTED) {
        WiFi.setSleep(true);
        currentSsid    = ssid;
        currentPass    = pass;
        lastActivityMs = millis();
        Serial.printf("
Wi-Fi connected! IP: %s | RSSI: %d dBm
",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        return true;
      }

      WiFi.disconnect(false);
      Serial.println("
Timed out: " + ssid);
      return false;
    }

    // Tries saved network first, then primary, then backup (skipping duplicates)
    bool connectBestWiFi() {
      String savedSsid = currentSsid;
      String savedPass = currentPass;

      if (connectSingleWiFi(savedSsid, savedPass, WIFI_TRY_MS)) return true;
      if (savedSsid != WIFI1_SSID && connectSingleWiFi(WIFI1_SSID, WIFI1_PASS, WIFI_TRY_MS)) return true;
      if (savedSsid != WIFI2_SSID && connectSingleWiFi(WIFI2_SSID, WIFI2_PASS, WIFI_TRY_MS)) return true;
      return false;
    }

    int runCleanScan(int maxMsPerChan) {
      WiFi.mode(WIFI_STA);
      WiFi.disconnect(false);
      WiFi.scanDelete();
      delay(200);
      WiFi.setSleep(false);
      WiFi.setTxPower(WIFI_POWER_8_5dBm);

      int n = WiFi.scanNetworks(false, false, false, maxMsPerChan);
      scannedCount = 0;
      if (n > 0) {
        int limit = (n > MAX_SCAN_LIST) ? MAX_SCAN_LIST : n;
        for (int i = 0; i < limit; i++) scannedSsids[scannedCount++] = WiFi.SSID(i);
      }
      return n;
    }

    String scanWiFiNetworks() {
      Serial.println("[Scan] Scanning 2.4 GHz networks...");
      int n = runCleanScan(300);
      Serial.printf("[Scan] Result count/code: %d
", n);

      if (n < 0) {
        WiFi.scanDelete();
        if (n == -1) return "Scan failed (-1).
Try WIFI SCAN again.";
        if (n == -2) return "Scan busy (-2).
Wait 3s and retry.";
        return "Scan error: " + String(n);
      }
      if (n == 0) {
        WiFi.scanDelete();
        return "0 networks found.
Check 2.4GHz / antenna.";
      }

      String out = "Found " + String(n) + " networks:
";
      for (int i = 0; i < scannedCount; i++) {
        out += String(i + 1) + ". " + scannedSsids[i] + " (" + String(WiFi.RSSI(i)) + "dBm)
";
      }
      out += "Join: WIFI=1,PASS";
      WiFi.scanDelete();
      return out;
    }

    // Maps case-insensitive calculator input to the AP's exact mixed-case SSID
    String resolveRealSsidCase(const String& typedSsid) {
      for (int i = 0; i < scannedCount; i++) {
        if (scannedSsids[i].equalsIgnoreCase(typedSsid)) return scannedSsids[i];
      }
      int n = runCleanScan(200);
      WiFi.scanDelete();
      if (n > 0) {
        for (int i = 0; i < scannedCount; i++) {
          if (scannedSsids[i].equalsIgnoreCase(typedSsid)) return scannedSsids[i];
        }
      }
      return typedSsid;
    }

    // ---------------------------------------------------------------- text sanitizer

    String sanitizeForCalc(String s) {
      s.replace("Ã", "*");
      s.replace("Ã·", "/");
      s.replace("â", "-");
      s.replace("â", "-");
      s.replace("â", "-");
      s.replace("Â²", "^2");
      s.replace("Â³", "^3");
      s.replace("â", "sqrt");
      s.replace("Ï", "pi");
      s.replace("â¤", "<=");
      s.replace("â¥", ">=");
      s.replace("â ", "!=");
      s.replace("â", "~=");
      s.replace("â", "'");
      s.replace("â", "'");
      s.replace("â", """);
      s.replace("â", """);
      s.replace("â¢", "-");
      s.replace("â", "->");

      String clean;
      size_t reserveLen = (s.length() < MAX_REPLY_LEN) ? s.length() : MAX_REPLY_LEN;
      clean.reserve(reserveLen);
      for (size_t i = 0; i < s.length() && clean.length() < MAX_REPLY_LEN; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '
' || (c >= 32 && c <= 126)) clean += (char)c;
      }
      clean.trim();
      return clean;
    }

    // ---------------------------------------------------------------- history

    void addHistory(const String& role, const String& text) {
      String t = text.substring(0, MAX_HIST_CHARS);
      if (histCount < MAX_HISTORY) {
        histRoles[histCount] = role;
        histTexts[histCount] = t;
        histCount++;
      } else {
        for (int i = 1; i < MAX_HISTORY; i++) {
          histRoles[i - 1] = histRoles[i];
          histTexts[i - 1] = histTexts[i];
        }
        histRoles[MAX_HISTORY - 1] = role;
        histTexts[MAX_HISTORY - 1] = t;
      }
    }

    void clearHistory() {
      histCount    = 0;
      pendingReply = "";
      Serial.println("[History] Chat history wiped.");
    }

    // ---------------------------------------------------------------- HTTP

    // POST JSON with up to 2 custom headers; retries once on 429 / 5xx / dropped link.
    // Temporarily disables Modem Sleep during TLS I/O for low latency, then re-enables it.
    int httpPostJson(const String& url,
                     const char* h1Key, const String& h1Val,
                     const char* h2Key, const String& h2Val,
                     const String& body, String& response) {
      int code = -1;
      WiFi.setSleep(false);

      for (int attempt = 0; attempt < MAX_ATTEMPTS; attempt++) {
        if (attempt > 0 && WiFi.status() != WL_CONNECTED) {
          Serial.println("[HTTP] Link lost, reconnecting before retry...");
          connectBestWiFi();
          WiFi.setSleep(false);
        }

        WiFiClientSecure client;
        client.setInsecure();
        HTTPClient https;
        https.setReuse(false);
        https.setConnectTimeout(12000);
        https.setTimeout(25000);

        if (!https.begin(client, url)) {
          code = -1;
        } else {
          https.addHeader("Content-Type", "application/json");
          if (h1Key != nullptr) https.addHeader(h1Key, h1Val);
          if (h2Key != nullptr) https.addHeader(h2Key, h2Val);
          code = https.POST(body);
          response = (code > 0) ? https.getString() : "";
          https.end();
        }

        bool retryable = (code < 0 || code == 429 || code >= 500);
        if (code == 200 || !retryable) break;
        if (attempt + 1 < MAX_ATTEMPTS) delay(1000);
      }

      if (WiFi.status() == WL_CONNECTED) WiFi.setSleep(true);
      return code;
    }

    String describeError(int code, const String& body) {
      String msg = "";
      JsonDocument doc;
      if (!deserializeJson(doc, body)) {
        JsonVariantConst err = doc["error"];
        if (err.is<const char*>())                 msg = err.as<String>();
        else if (err["message"].is<const char*>()) msg = err["message"].as<String>();
      }
      String out = String(PROVIDER_NAMES[currentProvider]) + " error " + String(code);
      if (code < 0) out += " (" + HTTPClient::errorToString(code) + ")";
      if (msg.length()) out += ":
" + msg.substring(0, 160);
      return out;
    }

    // ---------------------------------------------------------------- AI providers

    bool askGemini(const String& prompt, String& out) {
      JsonDocument req;
      req["systemInstruction"]["parts"][0]["text"] = SYSTEM_PROMPT;
      req["generationConfig"]["maxOutputTokens"]   = 1024;
      JsonArray contents = req["contents"].to<JsonArray>();
      for (int i = 0; i < histCount; i++) {
        JsonObject m = contents.add<JsonObject>();
        m["role"]             = (histRoles[i] == "assistant") ? "model" : "user";
        m["parts"][0]["text"] = histTexts[i];
      }
      JsonObject last = contents.add<JsonObject>();
      last["role"]             = "user";
      last["parts"][0]["text"] = prompt;

      String body;
      serializeJson(req, body);

      String url = String("https://generativelanguage.googleapis.com/v1beta/models/")
                   + models[AI_GEMINI] + ":generateContent";

      String resp;
      int code = httpPostJson(url, "x-goog-api-key", String(API_KEYS[AI_GEMINI]), nullptr, "", body, resp);
      if (code != 200) {
        Serial.println("[Gemini Error] " + resp);
        out = describeError(code, resp);
        return false;
      }

      JsonDocument doc;
      if (deserializeJson(doc, resp)) { out = "Error: Parse failed."; return false; }

      String text = "";
      for (JsonVariantConst part : doc["candidates"][0]["content"]["parts"].as<JsonArrayConst>()) {
        if (part["thought"] | false) continue;
        if (part["text"].is<const char*>()) text += part["text"].as<String>();
      }
      if (text.length() == 0) { out = "Error: No text in response."; return false; }
      out = sanitizeForCalc(text);
      return true;
    }

    bool askOpenAICompat(const char* url, int provider, const String& prompt, String& out) {
      bool isOpenAI = (provider == AI_OPENAI);

      JsonDocument req;
      req["model"] = models[provider];
      if (isOpenAI) {
        req["reasoning_effort"]      = "low";
        req["max_completion_tokens"] = 1500;
      } else {
        req["max_tokens"] = 1024;
      }
      JsonArray msgs = req["messages"].to<JsonArray>();
      JsonObject sys = msgs.add<JsonObject>();
      sys["role"]    = "system";
      sys["content"] = SYSTEM_PROMPT;
      for (int i = 0; i < histCount; i++) {
        JsonObject m = msgs.add<JsonObject>();
        m["role"]    = histRoles[i];
        m["content"] = histTexts[i];
      }
      JsonObject last = msgs.add<JsonObject>();
      last["role"]    = "user";
      last["content"] = prompt;

      String body;
      serializeJson(req, body);

      String resp;
      int code = httpPostJson(String(url), "Authorization", String("Bearer ") + API_KEYS[provider], nullptr, "", body, resp);
      if (code != 200) {
        Serial.println("[API Error] " + resp);
        out = describeError(code, resp);
        return false;
      }

      JsonDocument doc;
      if (deserializeJson(doc, resp)) { out = "Error: Parse failed."; return false; }

      JsonVariantConst content = doc["choices"][0]["message"]["content"];
      if (!content.is<const char*>() || strlen(content.as<const char*>()) == 0) {
        out = "Error: No text in response.";
        return false;
      }
      out = sanitizeForCalc(content.as<String>());
      return true;
    }

    bool askClaude(const String& prompt, String& out) {
      JsonDocument req;
      req["model"]      = models[AI_CLAUDE];
      req["max_tokens"] = 1024;
      req["system"]     = SYSTEM_PROMPT;
      JsonArray msgs = req["messages"].to<JsonArray>();
      for (int i = 0; i < histCount; i++) {
        JsonObject m = msgs.add<JsonObject>();
        m["role"]    = histRoles[i];
        m["content"] = histTexts[i];
      }
      JsonObject last = msgs.add<JsonObject>();
      last["role"]    = "user";
      last["content"] = prompt;

      String body;
      serializeJson(req, body);

      String resp;
      int code = httpPostJson("https://api.anthropic.com/v1/messages",
                              "x-api-key", String(API_KEYS[AI_CLAUDE]),
                              "anthropic-version", String("2023-06-01"),
                              body, resp);
      if (code != 200) {
        Serial.println("[Claude Error] " + resp);
        out = describeError(code, resp);
        return false;
      }

      JsonDocument doc;
      if (deserializeJson(doc, resp)) { out = "Error: Parse failed."; return false; }

      String text = "";
      for (JsonVariantConst block : doc["content"].as<JsonArrayConst>()) {
        if (strcmp(block["type"] | "", "text") == 0) text += block["text"].as<String>();
      }
      if (text.length() == 0) { out = "Error: No text in response."; return false; }
      out = sanitizeForCalc(text);
      return true;
    }

    bool keyMissing(int provider) {
      String k = String(API_KEYS[provider]);
      return (k.length() < 8 || k.startsWith("your-"));
    }

    // ---------------------------------------------------------------- routing

    String askActiveAI(const String& prompt) {
      if (keyMissing(currentProvider)) {
        return "Error: Set " + String(PROVIDER_NAMES[currentProvider]) + " key in secrets.h.";
      }

      if (WiFi.status() != WL_CONNECTED) {
        if (!connectBestWiFi()) {
          return "No Wi-Fi.
Check credentials or run WIFI SCAN.";
        }
      }

      Serial.printf("[WiFi] RSSI: %d dBm | AI: %s | Heap: %uB
",
                    WiFi.RSSI(), PROVIDER_NAMES[currentProvider], ESP.getFreeHeap());

      String reply;
      bool ok;
      switch (currentProvider) {
        case AI_OPENAI:
          ok = askOpenAICompat("https://api.openai.com/v1/chat/completions", AI_OPENAI, prompt, reply);
          break;
        case AI_CLAUDE:
          ok = askClaude(prompt, reply);
          break;
        case AI_DEEPSEEK:
          ok = askOpenAICompat("https://api.deepseek.com/chat/completions", AI_DEEPSEEK, prompt, reply);
          break;
        default:
          ok = askGemini(prompt, reply);
          break;
      }

      if (ok) {
        addHistory("user", prompt);
        addHistory("assistant", reply);
      }
      return reply;
    }

    // ---------------------------------------------------------------- commands

    String handleWifiCommand(const String& rawInput) {
      String upper = rawInput;
      upper.toUpperCase();

      if (upper == "WIFI") {
        String status;
        if (WiFi.status() == WL_CONNECTED) {
          status = "Connected
IP: " + WiFi.localIP().toString() + "
RSSI: " + String(WiFi.RSSI()) + "dBm";
        } else if (WiFi.getMode() == WIFI_OFF) {
          status = "Radio sleeping (auto-wakes on send)";
        } else {
          status = "Disconnected";
        }
        return "Wi-Fi: " + currentSsid + "
" + status + "
Set: WIFI=SSID,PASS
Scan: WIFI SCAN";
      }

      if (upper == "WIFI SCAN") return scanWiFiNetworks();

      if (upper == "WIFI RESET") {
        currentSsid = WIFI1_SSID;
        currentPass = WIFI1_PASS;
        if (connectBestWiFi()) {
          saveSettings();
          return "Wi-Fi OK: " + currentSsid + "
IP: " + WiFi.localIP().toString();
        }
        return "Reset failed.
No configured network found.";
      }

      // Supported formats: WIFI=SSID,PASS | WIFI=1,PASS (after scan) | WIFI SSID PASS
      String args = rawInput.substring(5);
      args.trim();

      String newSsid, newPass;
      int sep = args.indexOf(',');
      if (sep != -1) {
        newSsid = args.substring(0, sep);
        newPass = args.substring(sep + 1);
      } else if (upper.startsWith("WIFI ")) {
        int sp = args.indexOf(' ');
        if (sp != -1) {
          newSsid = args.substring(0, sp);
          newPass = args.substring(sp + 1);
        } else {
          newSsid = args;
        }
      } else {
        newSsid = args;   // open network
      }

      newSsid.trim();
      if (newSsid.length() == 0) return "Format: WIFI=SSID,PASS
or WIFI=1,PASS after scan";

      int idx = newSsid.toInt();
      if (idx >= 1 && idx <= scannedCount && String(idx) == newSsid) {
        newSsid = scannedSsids[idx - 1];
      } else {
        newSsid = resolveRealSsidCase(newSsid);
      }

      if (connectSingleWiFi(newSsid, newPass, WIFI_TRY_MS)) {
        saveSettings();
        return "Wi-Fi OK: " + currentSsid + "
IP: " + WiFi.localIP().toString();
      }

      // Auto-retry lowercase password if calculator sent ALL-CAPS
      if (newPass.length() > 0 && hasUppercase(newPass)) {
        String lowerPass = newPass;
        lowerPass.toLowerCase();
        if (connectSingleWiFi(newSsid, lowerPass, WIFI_TRY_MS)) {
          saveSettings();
          return "Wi-Fi OK: " + currentSsid + "
IP: " + WiFi.localIP().toString();
        }
      }
      return "Wi-Fi failed: " + newSsid + "
Check PASS or 2.4GHz.";
    }

    String switchProvider(int p) {
      currentProvider = p;
      saveSettings();
      return "Switched to " + String(PROVIDER_NAMES[p]) + ".
Model: " + models[p];
    }

    String handleModelCommand(const String& rawInput) {
      String upper = rawInput;
      upper.toUpperCase();

      if (upper == "MODEL") {
        return String(PROVIDER_NAMES[currentProvider]) + " model:
" + models[currentProvider];
      }
      if (upper == "MODEL RESET") {
        models[currentProvider] = DEFAULT_MODELS[currentProvider];
        saveSettings();
        return "Model reset:
" + models[currentProvider];
      }

      String id = rawInput.substring(5);
      if (id.startsWith("=") || id.startsWith(" ")) id = id.substring(1);
      id.trim();
      id.toLowerCase();
      if (id.length() < 3 || id.length() > 60) return "Format: MODEL=model-id";

      models[currentProvider] = id;
      saveSettings();
      return String(PROVIDER_NAMES[currentProvider]) + " model set:
" + id;
    }

    // ---------------------------------------------------------------- serial output

    void sendToCalc(String text) {
      pendingReply = "";
      if (text.length() > CHUNK_SIZE) {
        int cut = text.lastIndexOf('
', CHUNK_SIZE);
        if (cut < (int)CHUNK_SIZE / 2) cut = text.lastIndexOf(' ', CHUNK_SIZE);
        if (cut < (int)CHUNK_SIZE / 2) cut = CHUNK_SIZE;
        pendingReply = text.substring(cut);
        pendingReply.trim();
        text = text.substring(0, cut);
        text.trim();
        text += "
[MORE]";
      }
      Serial.println("[Reply] " + text);
      Serial1.print(text);
      Serial1.write(0x04);   // EOT terminator expected by fx-CG50 add-in
    }

    String handleCommand(const String& input) {
      String cmd = input;
      cmd.toUpperCase();

      if (cmd == "CLEAR" || cmd == "RESET") { clearHistory(); return "Chat memory cleared."; }
      if (cmd == "MORE")  return pendingReply.length() ? pendingReply : "Nothing more.";

      if (cmd == "STATUS") {
        String wifiState;
        if (WiFi.status() == WL_CONNECTED) {
          wifiState = " (" + String(WiFi.RSSI()) + "dBm)";
        } else if (WiFi.getMode() == WIFI_OFF) {
          wifiState = " (Sleep)";
        } else {
          wifiState = " (Offline)";
        }
        return "AI: " + String(PROVIDER_NAMES[currentProvider])
               + "
Model: " + models[currentProvider]
               + "
Wi-Fi: " + currentSsid + wifiState
               + "
History: " + String(histCount / 2) + " turns"
               + "
Free RAM: " + String(ESP.getFreeHeap() / 1024) + "KB";
      }

      if (cmd == "GEMINI" || cmd == "AI1")                  return switchProvider(AI_GEMINI);
      if (cmd == "GPT" || cmd == "CHATGPT" || cmd == "AI2") return switchProvider(AI_OPENAI);
      if (cmd == "CLAUDE" || cmd == "AI3")                  return switchProvider(AI_CLAUDE);
      if (cmd == "DEEPSEEK" || cmd == "DS" || cmd == "AI4") return switchProvider(AI_DEEPSEEK);

      if (cmd == "MODEL" || cmd.startsWith("MODEL=") || cmd.startsWith("MODEL ")) {
        return handleModelCommand(input);
      }
      if (cmd == "WIFI" || cmd.startsWith("WIFI=") || cmd.startsWith("WIFI ")) {
        return handleWifiCommand(input);
      }

      return askActiveAI(input);
    }

    // ---------------------------------------------------------------- Arduino lifecycle

    void setup() {
      setCpuFrequencyMhz(80);   // 80 MHz cuts battery draw while handling TLS + 9600-baud UART easily

      pinMode(STATUS_LED, OUTPUT);
      digitalWrite(STATUS_LED, LED_OFF);

      Serial.begin(115200);
      delay(500);

      WiFi.persistent(false);
      WiFi.setAutoReconnect(false);

      pinMode(CG50_RX_PIN, INPUT_PULLUP);
      Serial1.begin(9600, SERIAL_8N1, CG50_RX_PIN, CG50_TX_PIN);

      loadSettings();
      connectBestWiFi();
      lastActivityMs = millis();
      Serial.println(String("=== fx-CG50 Multi-AI Bridge Active (")
                     + PROVIDER_NAMES[currentProvider] + ") ===");
    }

    void loop() {
      while (Serial1.available()) {
        char c = (char)Serial1.read();

        if (c == '' || c == '
') {
          inputBuffer.trim();
          if (inputBuffer.length() > 0) {
            setLed(true);
            Serial.println("
[CG50] " + inputBuffer);

            String answer = handleCommand(inputBuffer);
            sendToCalc(answer);

            inputBuffer    = "";
            lastActivityMs = millis();
            setLed(false);
          }
        } else if (c >= 32 && c <= 126 && inputBuffer.length() < MAX_INPUT_LEN) {
          inputBuffer += c;
        }
      }

      // Shut off the 2.4 GHz radio after idle timeout to maximize AAA/NiMH battery life
      if (WiFi.getMode() != WIFI_OFF && (millis() - lastActivityMs > WIFI_IDLE_OFF_MS)) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        Serial.println("[Power] Wi-Fi radio turned OFF (idle timeout).");
      }
    }
