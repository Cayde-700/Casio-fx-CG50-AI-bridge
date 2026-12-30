# Hardware & Wiring Guide

## Bill of Materials

* **CASIO fx-CG50** graphing calculator
* **ESP32-C3 SuperMini** development board (3.3 V logic, onboard 5 V-to-3.3 V LDO)
* **4x AAA NiMH rechargeable batteries** (e.g., Eneloop) or **1.5 V Lithium AAAs** (recommended over alkaline cells)
* **SPST micro slide switch** (inline on the ESP32 power lead)
* **30 AWG silicone hookup wire** (flexible, low-profile for internal routing)
* *(Optional)* **10 µF – 100 µF electrolytic/ceramic capacitor** across `5V` and `GND` on the ESP32-C3 to smooth Wi-Fi TX current spikes
* *(Optional)* **Black electrical tape** to mask the onboard red power LED

---

## Serial & Power Pinout

The fx-CG50's 2.5 mm 3-pin serial jack uses 3.3 V TTL UART (9600 bps, 8N1), which matches the ESP32-C3's native 3.3 V GPIO levels without a level shifter.

| fx-CG50 Connection | Signal | ESP32-C3 SuperMini Pin | Notes |
| :--- | :--- | :--- | :--- |
| 2.5 mm Jack **TIP** | Calculator TX → ESP32 RX | **GPIO 20** (`RX`) | Configured with `INPUT_PULLUP` |
| 2.5 mm Jack **RING** | Calculator RX ← ESP32 TX | **GPIO 21** (`TX`) | Drives calculator RX |
| 2.5 mm Jack **SLEEVE** | Ground | **GND** (`G`) | Common ground required |
| Battery Pack `+` (via slide switch) | 4.8 V – 6.0 V input | **5V** (`VBUS`) | Feeds onboard LDO regulator |
| Battery Pack `-` | Ground | **GND** (`G`) | Common ground |

> **CRITICAL SAFETY WARNING — USB-C Flashing:**
> Always flip the inline battery **slide switch OFF** (or remove the AAA batteries) **before** plugging a USB-C cable into the ESP32-C3 SuperMini. Connecting USB 5 V while the battery pack is wired to the `5V` pin can back-feed current into the AAA cells or damage the board.

---

## Battery & Power Optimization

### Recommended Cells: NiMH or Lithium AAA
Standard alkaline AAAs have high internal resistance and sag below the fx-CG50's low-battery cutoff during 2.4 GHz transmit bursts while half their capacity remains.

* **NiMH rechargeable AAAs (1.2 V nominal, 4.8 V pack):** Handle Wi-Fi current bursts cleanly.
  * **Important:** Change the calculator's battery profile to match NiMH so it does not misread 4.8 V as nearly empty:
    **`MENU` → `SYSTEM` → `F4` (Battery) → `F2` (NiMH)**.
  * Charge all 4 cells together before long sessions—one weak cell in series will drop the pack voltage first.
* **1.5 V Lithium AAAs:** Flat discharge curve and high current capacity; keep the calculator profile on **Alkaline**.

### Firmware Power Features
* **CPU Clock (`80 MHz`):** Halves active MCU power with zero noticeable lag over 9600-baud UART.
* **TX Power (`WIFI_POWER_8_5dBm`):** Prevents LDO brownouts and antenna self-interference on the SuperMini.
* **Modem Sleep + 45 s Idle Radio Shutoff:** Drops idle Wi-Fi consumption and shuts the 2.4 GHz radio down completely (`WIFI_OFF`) after 45 seconds of inactivity. Sending any prompt automatically wakes the radio in ~1–2 seconds.
* **Physical Switch:** Always switch the ESP32 OFF when storing the calculator so quiescent LDO current does not drain the cells overnight.

---

## ESP32-C3 SuperMini RF & Antenna Notes

The SuperMini's tiny red ceramic 2.4 GHz chip antenna is sensitive to nearby metal, ground planes, and stray wires:

1. **Keep wires clear of the red ceramic antenna:** Do not route power or ground wires across the top edge of the board over the ceramic antenna.
2. **Avoid resting flat against copper ground planes:** Place thin insulating tape or foam under the SuperMini so it does not sit directly flush against the calculator mainboard's ground fill.
3. **Open-air sanity test:** Before closing the calculator shell, test `WIFI SCAN` in open air powered via USB-C (battery switch OFF). If `WIFI SCAN` finds `0 networks` in open air next to a 2.4 GHz hotspot, inspect the board for a defective RF joint or swap the SuperMini.
4. **2.4 GHz only:** The ESP32-C3 does not support 5 GHz Wi-Fi. When using a phone hotspot, ensure **2.4 GHz compatibility mode** is enabled.
5. **LED light bleed:** `USE_STATUS_LED` is set to `0` in firmware to disable the blue `GPIO 8` LED. Cover the board's hardware red power LED with a small square of black electrical tape before reassembling the case if you do not want light visible through the shell.
