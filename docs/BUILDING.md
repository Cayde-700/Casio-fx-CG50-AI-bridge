# Build & Flash Guide

This project has two separate builds:
1. **ESP32-C3 Firmware** (Arduino IDE + `ArduinoJson 7.x`)
2. **CASIO fx-CG50 Add-In (`.g3a`)** (PrizmSDK / `sh3eb-elf-gcc`)

---

## Part 1: Build & Flash the ESP32-C3 Firmware

### Prerequisites
1. Install **[Arduino IDE 2.x](https://www.arduino.cc/en/software)**.
2. Install the **esp32** board package by Espressif Systems via **Tools → Board → Boards Manager**.
3. Install **ArduinoJson (version 7.x)** by Benoit Blanchon via **Sketch → Include Library → Manage Libraries...** *(do not install `Arduino_JSON` or v6.x)*.

### Configure `secrets.h`
1. Open `firmware/cg50_ai_bridge/`.
2. Duplicate `secrets.example.h` and rename the copy to `secrets.h`.
3. Fill in your 2.4 GHz Wi-Fi credentials and at least one API key (`SECRET_GEMINI_KEY`, `SECRET_OPENAI_KEY`, `SECRET_CLAUDE_KEY`, or `SECRET_DEEPSEEK_KEY`).

> `secrets.h` is listed in `.gitignore` so your personal credentials will never be committed to GitHub.

### Board Settings & Upload
1. Flip the calculator's ESP32 battery slide switch **OFF** (or remove the batteries).
2. Connect the ESP32-C3 SuperMini to your PC via USB-C.
3. Select the following in Arduino IDE **Tools**:
   * **Board:** `ESP32C3 Dev Module`
   * **USB CDC On Boot:** `Enabled` *(required to view debug output in Serial Monitor)*
   * **Port:** Select the COM / tty port for the ESP32-C3
4. Click **Verify**, then **Upload**.
5. *(Optional)* Open **Serial Monitor** at `115200 baud` to confirm Wi-Fi connection, IP address, and RSSI.

---

## Part 2: Build & Install the fx-CG50 `.g3a` Add-In

### Prerequisites (Windows)
1. Download and extract **PrizmSDK** (tested with `PrizmSDK-win-0.6`) into a path **without spaces or parentheses** (for example, `C:\PrizmSDK\`).

### Compile `main.c`
1. Copy `calculator/src/main.c` into your PrizmSDK project folder as:
   `PrizmSDK/projects/example/src/example.c` *(overwriting the sample file; ensure no duplicate `.c` files remain in `src/`)*.
2. *(Optional)* To rename the add-in shown in the fx-CG50 Main Menu, edit `PrizmSDK/projects/example/Makefile`, locate `MKG3AFLAGS`, and change `-n basic:example` to `-n basic:YourAppName`.
3. Open Command Prompt inside `PrizmSDK/projects/example/` (type `cmd` into the File Explorer address bar and press Enter) and run:
   ```bat
   make.bat
   ```
   *(Running `make.bat` inside an open Command Prompt keeps the window open so you can read any compiler output.)*
4. Confirm `example.g3a` is generated in `PrizmSDK/projects/example/` with zero `error:` messages.

### Install onto the CASIO fx-CG50
1. Connect the fx-CG50 to your PC with a Mini-USB cable.
2. On the calculator prompt, press **`F1` (USB Flash)**.
3. Copy the compiled `.g3a` file straight into the **root directory** of the calculator's USB drive (do **not** place it inside `@MainMem` or a subfolder).
4. Safely eject the USB drive in your OS, unplug the cable, wait for the calculator to finish updating flash memory, and launch the add-in from the bottom of **`MENU`**.

---

## Common Build Troubleshooting

* **`fatal error: ArduinoJson.h: No such file or directory`**
  Install **ArduinoJson 7.x by Benoit Blanchon** in Arduino IDE Library Manager.
* **`make.bat` opens and closes immediately**
  Run `make.bat` from an open Command Prompt window so you can see the output. If `make` or `sh3eb-elf-gcc` is not found, verify your PrizmSDK folder path contains no spaces.
* **API returns HTTP `429` or billing error**
  Check your provider console (e.g., Google AI Studio Billing / Rate Limits) to verify your key is active and has available quota or prepaid credits.
