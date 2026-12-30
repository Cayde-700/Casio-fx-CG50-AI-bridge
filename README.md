# CASIO fx-CG50 Multi-AI Serial Bridge

A lightweight hardware and software mod that connects a **CASIO fx-CG50** graphing calculator to **Gemini, ChatGPT, Claude, and DeepSeek** over Wi-Fi using an internal **ESP32-C3 SuperMini** wired to the calculator's 2.5 mm 3-pin UART serial port.

Designed for low battery draw on 4x AAA / NiMH cells, high RF stability on the ESP32-C3 SuperMini's ceramic antenna, and a responsive native C add-in (`.g3a`) written with PrizmSDK (`libfxcg`).

---

## Features

### ESP32-C3 SuperMini Firmware (`firmware/cg50_ai_bridge/`)
* **Multi-Provider Support:** Switch at runtime between **Gemini**, **OpenAI (ChatGPT)**, **Anthropic (Claude)**, and **DeepSeek**, and override model IDs on the fly (`MODEL=...`).
* **Battery-Optimized Operation:** Runs at `80 MHz`, locks TX power at `8.5 dBm` (prevents voltage sags and SuperMini RF detuning), enables Wi-Fi Modem Sleep when idle, and powers the radio completely off after 45 seconds of inactivity (auto-waking on the next prompt).
* **Reliable JSON & Paging:** Uses `ArduinoJson 7.x` with automatic retry on `429` / `5xx` / dropped links, ASCII math sanitization for the 38-char calculator display, and `[MORE]` chunking for replies up to 6,000 characters.
* **Persistent Configuration:** Stores active provider, custom model IDs, and Wi-Fi credentials in NVS (`Preferences`) with automatic 2-network fallback and live `WIFI SCAN` / join commands.
* **Clean Credential Isolation:** All Wi-Fi passwords and API keys live in a gitignored `secrets.h` file.

### fx-CG50 Native Add-In (`calculator/src/main.c`)
* **Physical Math Keys:** Type directly with the calculator's hardware keys (`0–9`, `+ - * / ^ x^2 sqrt( pi x sin( cos( tan( ln( log( ( ) ,`).
* **3-Page On-Screen Keyboard + Read Mode (`F4`):** Cycles through `ABC`, `abc`, `123` (numbers + symbols like `=`, `,`, `!`, `-`), and an 8-line full-screen `READ` view.
* **2-Tab Quick Menu (`F5` / `OPTN`):** Fast 1-key access to system commands (`STATUS`, `MORE`, `CLEAR`, `WIFI SCAN`, `WIFI RESET`, `GEMINI`, `GPT`, `CLAUDE`, `DEEPSEEK`) and math templates (`Solve:`, `Diff:`, `Int:`, `Factor:`, `Simplify:`, `Expand:`, `Prove:`, `Explain:`, `Check:`).
* **Prompt History (`VARS`):** Recalls your last 6 sent prompts for quick editing.
* **Non-Freezing Serial I/O:** Hardware RTC (`RTC_GetTicks`) 35-second timeout, 3-second idle cutoff if an EOT byte drops, live elapsed-seconds counter, and instant cancel via `AC/ON` or `EXIT`.
* **One-Tap Paging (`F6`):** Automatically detects `[MORE]` and switches `F6` from `F6:SND` to `F6:MOR` when the input bar is empty.

---

## System Architecture

```text
+---------------------------+      UART 9600 8N1      +---------------------------+      HTTPS / TLS      +-----------------------+
|       CASIO fx-CG50       |  TX (TIP) -> GPIO 20    |   ESP32-C3 SuperMini      |   2.4 GHz Wi-Fi       |  Gemini / OpenAI /    |
|   Native C Add-in (.g3a)  | <---------------------> |   ArduinoJson 7.x Bridge  | <-------------------> |  Claude / DeepSeek    |
|   PrizmSDK (libfxcg)      |  RX (RING) <- GPIO 21   |   80 MHz | 8.5 dBm TX     |   Auto-Sleep (45s)    |  REST APIs            |
+---------------------------+     GND (SLEEVE)        +---------------------------+                       +-----------------------+
```

---

## Repository Layout

```text
fx-cg50-ai-bridge/
├── README.md
├── LICENSE
├── .gitignore
├── firmware/
│   └── cg50_ai_bridge/
│       ├── cg50_ai_bridge.ino     # ESP32-C3 SuperMini firmware
│       └── secrets.example.h      # Copy to secrets.h and add your keys
├── calculator/
│   └── src/
│       └── main.c                 # CASIO fx-CG50 PrizmSDK add-in source
└── docs/
    ├── HARDWARE.md                # Wiring, power safety, NiMH & RF antenna tips
    ├── BUILDING.md                # Arduino IDE + PrizmSDK build & flash guide
    └── COMMANDS.md                # Controls, serial protocol & command reference
```

---

## Quick Start

1. **Wire the hardware:** Connect the fx-CG50 2.5 mm serial port (`TIP` → `GPIO 20`, `RING` → `GPIO 21`, `SLEEVE` → `GND`) and power the ESP32-C3 SuperMini through a physical slide switch. See [`docs/HARDWARE.md`](docs/HARDWARE.md).
2. **Configure credentials:** Copy `firmware/cg50_ai_bridge/secrets.example.h` to `firmware/cg50_ai_bridge/secrets.h` and fill in your 2.4 GHz Wi-Fi SSID/password and at least one API key.
3. **Flash the ESP32-C3:** Install **ArduinoJson 7.x** in Arduino IDE, turn the battery switch **OFF**, plug in USB-C, and upload `cg50_ai_bridge.ino`. See [`docs/BUILDING.md`](docs/BUILDING.md).
4. **Build and install the `.g3a`:** Compile `calculator/src/main.c` with **PrizmSDK**, connect the fx-CG50 via Mini-USB (`F1: USB Flash`), and copy the resulting `.g3a` into the calculator's root folder.
5. **Verify:** Launch the add-in, press `F5` → `1` (`STATUS`), and confirm Wi-Fi RSSI, active model, and free RAM appear on screen.

---

## Controls Cheat Sheet

| Key | Action |
| :--- | :--- |
| **`F1` / `F2`** | Page-scroll AI reply up / down (3 lines in typing mode, 7 lines in `READ` mode) |
| **`F3`** | Insert space |
| **`F4`** | Cycle `ABC` → `abc` → `123` → `READ` (8-line view) |
| **`F5` / `OPTN`** | Open 2-tab Quick Menu (`Commands` / `Templates`; `LEFT`/`RIGHT` switches tabs) |
| **`F6`** | Send prompt — or auto-send `MORE` when input is empty and `+M` is shown |
| **`VARS`** | Cycle through your last 6 sent prompts |
| **`DEL`** | Backspace |
| **`AC/ON`** | Clear current prompt (or cancel an active request) |
| **`EXIT`** | Return from `READ` mode or menu (or cancel an active request) |

---

## Documentation

* **[Hardware & Power Guide (`docs/HARDWARE.md`)](docs/HARDWARE.md)** — Pinout, battery & NiMH configuration, USB-C flashing safety, and ESP32-C3 SuperMini antenna notes.
* **[Build & Flash Guide (`docs/BUILDING.md`)](docs/BUILDING.md)** — Step-by-step Arduino IDE and PrizmSDK compilation instructions.
* **[Commands & Serial Protocol (`docs/COMMANDS.md`)](docs/COMMANDS.md)** — Full list of calculator commands, runtime model/Wi-Fi switching, and UART framing details.

---

## License

Released under the [MIT License](LICENSE).
