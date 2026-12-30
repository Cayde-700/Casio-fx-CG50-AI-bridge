    # Commands, Controls & Serial Protocol

    ## Serial Protocol Specification

    * **Link parameters:** `9600 baud`, `8 data bits`, `No parity`, `1 stop bit` (`9600 8N1`), 3.3 V TTL.
    * **Calculator → ESP32 (Request):** Printable ASCII text (`0x20`–`0x7E`), up to 500 chars, terminated by `
` (`0x0A`).
    * **ESP32 → Calculator (Response):** Plain ASCII text with `
` line breaks, chunked to `<= 1900` bytes (appending `
[MORE]` when more text remains), terminated by ASCII EOT (`0x04`).

    ---

    ## Built-In ESP32 Commands

    Commands are case-insensitive and can be typed directly or triggered from the **`F5` Quick Menu**.

    ### Diagnostics & Memory
    | Command | Description |
    | :--- | :--- |
    | `STATUS` | Shows active provider, model ID, Wi-Fi SSID & RSSI (or `Sleep` / `Offline`), conversation turns, and free heap RAM in KB. |
    | `MORE` | Fetches the next chunk of a long reply when `[MORE]` appears at the bottom of the screen. |
    | `CLEAR` / `RESET` | Wipes conversation history and clears any pending `MORE` buffer. |

    ### AI Provider & Model Switching
    | Command | Description |
    | :--- | :--- |
    | `GEMINI` or `AI1` | Switch active provider to **Gemini** (persisted in NVS). |
    | `GPT`, `CHATGPT`, or `AI2` | Switch active provider to **OpenAI / ChatGPT** (persisted in NVS). |
    | `CLAUDE` or `AI3` | Switch active provider to **Anthropic Claude** (persisted in NVS). |
    | `DEEPSEEK`, `DS`, or `AI4` | Switch active provider to **DeepSeek** (persisted in NVS). |
    | `MODEL` | Display the current model ID for the active provider. |
    | `MODEL=<id>` | Override the active provider's model ID at runtime (e.g., `MODEL=gemini-3.8-flash` or `MODEL=gpt-6.2-sol`). Saved to NVS. |
    | `MODEL RESET` | Restore the default model ID for the active provider. |

    ### Wi-Fi Management
    | Command | Description |
    | :--- | :--- |
    | `WIFI` | Shows current SSID, IP address, and signal strength (`RSSI`), or sleep status. |
    | `WIFI SCAN` | Scans nearby 2.4 GHz networks and returns a numbered list (`1`–`8`) with signal strength. |
    | `WIFI=1,PASS` | Joins network `#1` from the most recent `WIFI SCAN` using password `PASS` (auto-retries lowercase if entered in ALL CAPS). |
    | `WIFI=SSID,PASS` | Joins a specific 2.4 GHz network by name (resolves exact AP capitalization automatically). |
    | `WIFI RESET` | Resets back to the primary/backup networks configured in `secrets.h`. |

    ---

    ## Calculator UI Controls & Key Mappings

    ### Function & Navigation Keys
    | Key | Typing Mode (`ABC` / `abc` / `123`) | Read Mode (`READ`) |
    | :--- | :--- | :--- |
    | **`Arrows`** | Move on-screen keyboard cursor | `UP`/`DN`: scroll 1 line; `LEFT`/`RIGHT`: page scroll |
    | **`EXE`** | Type highlighted character | Return to `ABC` typing mode |
    | **`F1` / `F2`** | Page-scroll reply up / down (3 lines) | Page-scroll reply up / down (7 lines) |
    | **`F3`** | Insert space | Insert space |
    | **`F4`** | Cycle `ABC` → `abc` → `123` → `READ` | Return to `ABC` |
    | **`F5` / `OPTN`** | Open 2-tab Quick Menu (`Commands` / `Templates`) | Open 2-tab Quick Menu |
    | **`F6`** | Send prompt (or send `MORE` if input empty & `+M` shown) | Send prompt / `MORE` |
    | **`VARS`** | Recall previous sent prompt (cycles last 6) | Recall previous prompt & enter typing mode |
    | **`DEL`** | Delete last character | Delete last character |
    | **`AC/ON`** | Clear input bar / cancel active request | Clear input bar / cancel active request |
    | **`EXIT`** | Cancel active request / close menu | Return to `ABC` typing mode |

    ### Direct Physical Math Keys
    These hardware keys type directly into the prompt bar regardless of the active on-screen keyboard page:

    | Physical Key | Inserted Text |
    | :--- | :--- |
    | `0`–`9`, `.`, `(`, `)`, `,` | Literal character |
    | `+`, `-`, `×`, `÷`, `(-)` | `+`, `-`, `*`, `/`, `-` |
    | `^` | `^` |
    | `a b/c` (fraction) | `/` |
    | `x²` | `^2` |
    | `SHIFT` + `x²` | `sqrt(` |
    | `X,θ,T` | `x` |
    | `SHIFT` + `×10^x` (`π`) | `pi` |
    | `sin`, `cos`, `tan`, `ln`, `log` | `sin(`, `cos(`, `tan(`, `ln(`, `log(` |
