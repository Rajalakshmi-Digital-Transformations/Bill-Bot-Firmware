# Bill-Bot Firmware — Agent Guide (`AGENTS.md`)

Complete reference for AI agents and engineers working on the **Bill-Bot** ESP32 display/printer kiosk firmware (RIT ONE / Tillo ecosystem).

---

## 1. Repository & Remotes

- **Primary GitHub Repository (use this for releases & OTA):**
  `https://github.com/Rajalakshmi-Digital-Transformations/Bill-Bot-Firmware` (git remote: `rdt`, branch: `main`, visibility: `PUBLIC`)
- **Legacy Origin Remote:**
  `https://github.com/Sidharth-Prabhu/Bill-Bot2.0.git` (git remote: `origin`)
- **Current Firmware Version:** Managed by Git semver tags (`v*.*.*`). During CI builds, the version is injected into `#define FIRMWARE_VERSION` in `src/utils/constants.h`.
- **Latest Release at time of writing:** `v1.0.7`

---

## 2. Hardware & Pin Mapping

- **Board:** ESP32 Dev Module (`esp32dev`, ESP32-D0WDQ6, 240 MHz, 320 KB RAM, 4 MB Flash)
- **Partition Scheme:** `min_spiffs.csv` (`board_build.partitions = min_spiffs.csv`)
- **Serial Baud Rate:** `9600` (monitor & debug logs)
- **macOS Serial Port (typical):** `/dev/cu.usbserial-10` (upload speed `460800`)

### Display (320×240 ILI9341 TFT via `TFT_eSPI` + `LVGL 8.3.11`)
All `TFT_eSPI` configuration is pinned in **`platformio.ini`** (`-D USER_SETUP_LOADED=1`) so local and CI builds are identical:
| Macro | Value | Notes |
|---|---|---|
| `ILI9341_DRIVER` | `1` | Panel model `HSD028309_D8` |
| `TFT_WIDTH` | `240` | Rotated to `320×240` via `lcd.setRotation(3)` |
| `TFT_MISO` | `12` | SPI MISO |
| `TFT_MOSI` | `13` | SPI MOSI |
| `TFT_SCLK` | `14` | SPI Clock |
| `TFT_CS` | `15` | Chip Select |
| `TFT_DC` | `2` | Data/Command |
| `TFT_RST` | `-1` | Not wired to GPIO (requires software reset `0x01`) |
| `TFT_BL` | `27` | Backlight control (`HIGH` = on, `LOW` = off) |
| `TOUCH_CS` | `33` | Touch CS (touch driver currently commented out) |
| `SPI_FREQUENCY` | `15999999` | ~16 MHz |
| `SPI_READ_FREQUENCY` | `20000000` | 20 MHz |
| `LOAD_GLCD` / `LOAD_FONT4` | `1` | Fonts enabled |

### Peripherals (`src/utils/constants.cpp`)
| Peripheral | RX Pin | TX Pin | Notes |
|---|---|---|---|
| Thermal Printer | `25` | `32` | `noPaper()` uses DLE EOT 4; returns `false` if printer doesn't respond |
| QR Scanner | `16` | `17` | Sends order number directly (e.g. `ORD-87A3B2D9`) or `TEST-PRINT` |
| Reset Button | `21` | — | Hardware reset input |

---

## 3. PlatformIO & Dependencies (`platformio.ini`)

- **Platform (pinned):** `espressif32@7.0.1` (do **not** unpin — `espressif32@9.0.0` breaks `TFT_eSPI@2.5.43` with `'VSPI_HOST' was not declared in this scope`).
- **Framework:** `arduino`
- **Flash Mode / Freq:** `qio` / `80000000L`
- **Libraries:**
  - `bodmer/TFT_eSPI@^2.5.43`
  - `lvgl/lvgl@8.3.11` (`LV_COLOR_DEPTH = 16`, `LV_COLOR_16_SWAP = 0` in `include/lv_conf.h`)
  - `bblanchon/ArduinoJson@^7.4.2`
  - `tzapu/WiFiManager@^2.0.17`
- **Local CLI Path (macOS):** `/Users/sidharth/.platformio/penv/bin/pio`

---

## 4. Directory & Module Map

```text
Bill-Bot-Display/
├── .github/workflows/
│   └── release.yml                # GitHub Actions CI: builds firmware.bin on v*.*.* tags
├── include/
│   └── lv_conf.h                  # LVGL 8.3.11 config (16-bit color, swap=0)
├── platformio.ini                 # Build config, pinned platform, TFT_eSPI pin defines
├── AGENTS.md                      # This guide
└── src/
    ├── main.cpp                   # Entry point: calls setupSystem() and manageSystem()
    ├── core/
    │   └── bill_bot_system.{h,cpp}# Boot sequence, order QR processing, main loop
    ├── data/
    │   ├── database/
    │   │   └── database.{h,cpp}   # Backend HTTP client (pair, validate, order, log)
    │   └── local_data/
    │       └── local_storage.{h,cpp} # ESP32 NVS Preferences (apiKey, version, id)
    ├── drivers/
    │   ├── displays/
    │   │   ├── display_driver.{h,cpp} # TFT_eSPI + LVGL init, boot splash, displayStatus(), resetDisplayForReboot()
    │   │   └── ui/
    │   │       ├── images.{h,c}   # Registry of all LVGL image descriptors (5 images)
    │   │       ├── screens.{h,c}  # rit_screen, bill_bot_screen, status_screen layouts
    │   │       ├── ui.{h,c}       # EEZ Studio UI wrapper
    │   │       ├── vars.{h,cpp}   # status string getter/setter
    │   │       ├── styles.{h,c}   # LVGL styles
    │   │       ├── eez-flow.{h,cpp} # EEZ Flow runtime (note: boot splash is driven manually in display_driver.cpp)
    │   │       ├── ui_image_rit.c       # 240×240 RIT boot logo
    │   │       ├── ui_image_bill_bot.c  # 240×240 Bill Bot boot logo
    │   │       ├── ui_image_rit_one.c   # 280×51 RIT ONE logo (LV_IMG_CF_TRUE_COLOR_ALPHA)
    │   │       ├── ui_image_test.c      # 120×51 RIT header logo on status screen
    │   │       └── ui_image_test2.c     # 150×53 Bill Bot header logo on status screen
    │   ├── printers/
    │   │   ├── printer_driver.{h,cpp} # Thermal receipt printer driver & paper check
    │   │   └── tillo_logo.h       # Bitmap logo for printed receipts
    │   └── qr scanner/
    │       └── qr_scanner_driver.{h,cpp} # UART QR scanner driver
    ├── network/
    │   ├── internet/
    │   │   └── wifi_network.{h,cpp} # WiFiManager auto-connect & config portal ("BILL-BOT" / "admin@rit")
    │   └── OTA/
    │       └── ota_update.{h,cpp} # Robust HTTPS OTA updater (semver, MD5, progress, SWRESET reboot)
    └── utils/
        ├── constants.{h,cpp}      # FIRMWARE_VERSION, backend URLs, OTA URLs, pins (MUST stay tracked in git!)
        ├── dynamics.{h,cpp}       # Runtime globals: apiKey, serverVersion, currentVersion
        └── helpers.{h,cpp}        # checkApiKey(), OTP pairing flow, device ID, JSON error handling
```

> **Note:** `src/utils/constants.{h,cpp}` and `src/utils/dynamics.{h,cpp}` were previously in `.gitignore` and have been removed from it so GitHub Actions can compile the firmware cleanly. Keep them tracked.

---

## 5. Boot Sequence & Runtime Flow

1. **`setupSystem()`** (`src/core/bill_bot_system.cpp`):
   - Initializes `Serial` at `9600` baud.
   - Calls `setupDisplay()`:
     - Keeps backlight (`GPIO 27`) `LOW` while initializing and clearing the ILI9341 panel, then sets it `HIGH`.
     - Plays the boot splash sequence (driven directly in `display_driver.cpp`):
       1. **RIT logo** (`rit_screen`) — 2.5 s
       2. **Bill Bot logo** (`bill_bot_screen`) — 2.5 s
       3. **RIT ONE logo** (`rit_one_screen`, centered) — 2.5 s
       4. **Status screen** (`status_screen`) — stays active for all runtime messages.
   - Calls `setupQrScanner()` and `setupPrinter()`.
   - Sets `currentVersion = String(FIRMWARE_VERSION)` and persists it to NVS (`saveFirmwareVersion`).
   - Reads stored `apiKey` from NVS (`readApiKey`).
   - Calls `setupWifi()` (WiFiManager auto-connects to saved AP or opens config portal).
   - Calls **`checkFirmwareUpdate()`** (once on startup, **not** periodically at runtime):
     - Checks `https://ota.rit-services.in/version.txt` (fast timeout: `6 s`, `2` retries).
     - Compares semver strictly (`remote > local`).
     - If newer: downloads `firmware.md5` and streams `firmware.bin` with live % progress on the display, verifies MD5, saves version to NVS, calls `resetDisplayForReboot()` (backlight off → fill black → ILI9341 `SWRESET 0x01`), flushes serial, and calls `ESP.restart()`.
   - Sends boot log (`Firmware Version: <ver>`) to backend.
   - Calls `checkApiKey()`:
     - If empty → starts OTP pairing (`setupPairing()`).
     - If present → calls `validateApiKey()`. **Only** clears the stored API key and forces OTP re-pairing on explicit auth rejection (`HTTP 401`/`403` or `200` with `status != "VALID"`). Transient network/5xx/JSON errors preserve the key.

2. **`manageSystem()`** (main loop):
   - Updates display (`lv_timer_handler()`).
   - Re-opens Wi-Fi portal if connection is lost.
   - Shows `"Ready to Scan!"` and processes scanned QR order numbers against Spring Boot backend (`https://cmsapi.rit-services.in`).

---

## 6. Backend API & OTA Mirror Architecture

### Backend Endpoints (`src/utils/constants.cpp`)
- **Base URL:** `https://cmsapi.rit-services.in`
- Pair (OTP): `POST /api/terminals/pair`
- Validate API Key: `GET /api/terminals/validate` (header `X-API-KEY`)
- Order Lookup: `GET /api/terminals/orders/{orderNumber}`
- Device Logs: `POST /api/device-logs`

### OTA Endpoints (Hosted on Backend Mirror)
- `https://ota.rit-services.in/version.txt`
- `https://ota.rit-services.in/firmware.bin`
- `https://ota.rit-services.in/firmware.md5`

> **Why mirrored instead of direct GitHub?**
> On the `RIT A-BLOCK` campus Wi-Fi, outbound TLS (`:443`) from the ESP32 to `github.com` and `api.github.com` intermittently times out (`start_ssl_client: -1`). Hosting the OTA mirror on the same server behind Cloudflare (`ota.rit-services.in`) makes updates fast and reliable.

### Backend Server Setup (`100.71.179.34` via Tailscale SSH)
- **OTA Directory:** `/opt/projects/bb-ota/public/` (contains `firmware.bin`, `firmware.md5`, `version.txt`)
- **Sync Script:** `/opt/projects/bb-ota/sync_ota.py`
  - Fetches latest release metadata from `https://api.github.com/repos/Rajalakshmi-Digital-Transformations/Bill-Bot-Firmware/releases/latest`.
  - Skips download if `version.txt` already matches.
  - Downloads `firmware.bin`, `version.txt`, and `firmware.md5` into a temp directory, verifies MD5, and atomically replaces the files in `/opt/projects/bb-ota/public/`.
- **Systemd Timer:** `bb-ota-sync.timer` (enabled & active) — runs on boot and every **2 minutes**.
- **Nginx Config:** `/etc/nginx/sites-available/bb-ota.conf` (symlinked in `/etc/nginx/sites-enabled/bb-ota.conf`) serving `ota.rit-services.in` with `Cache-Control: no-cache` on `version.txt` and `firmware.md5`.
- **Cloudflare DNS:** `ota.rit-services.in` points to the same server/tunnel as `cmsapi.rit-services.in` (proxied).

---

## 7. How to Trigger a New OTA Release

1. Commit your code changes to `main`:
   ```bash
   git add <files>
   git commit -m "Describe your change"
   ```
2. Create and push a **new semver tag** (must be strictly higher than the current version) to the **`rdt`** remote:
   ```bash
   git tag -a v1.0.8 -m "Bill-Bot Firmware v1.0.8"
   git push rdt main
   git push rdt v1.0.8
   ```
3. **GitHub Actions** (`.github/workflows/release.yml`) automatically:
   - Injects the version (e.g. `1.0.8`) into `src/utils/constants.h`.
   - Builds the firmware with PlatformIO (`pio run -e esp32dev`).
   - Packages `firmware.bin`, `version.txt`, and `firmware.md5`.
   - Publishes the GitHub Release on `Rajalakshmi-Digital-Transformations/Bill-Bot-Firmware`.
4. **Backend Sync:** Within ~2 minutes, `bb-ota-sync.timer` on `100.71.179.34` pulls the new release into `/opt/projects/bb-ota/public/`. (To force an immediate sync via SSH: `python3 /opt/projects/bb-ota/sync_ota.py`.)
5. **Check live version:**
   ```bash
   curl -sS https://ota.rit-services.in/version.txt
   ```
6. **Device Update:** Restart any Bill-Bot — on startup it automatically detects `remote > local`, downloads and verifies MD5, resets the display, and reboots into the new firmware.

---

## 8. Building & Flashing Locally

### Build & Upload via PlatformIO (Full flash: bootloader + partitions + app)
```bash
/Users/sidharth/.platformio/penv/bin/pio run --target upload --upload-port /dev/cu.usbserial-10
```

### Flash Pre-built `firmware.bin` Directly (Already-provisioned boards)
Download from `https://ota.rit-services.in/firmware.bin` (or from GitHub Releases) and flash at app offset `0x10000`:
```bash
esptool.py --chip esp32 --port /dev/cu.usbserial-10 write_flash 0x10000 firmware.bin
```

### Read Serial Logs (9600 baud)
```bash
/Users/sidharth/.platformio/penv/bin/pio device monitor --port /dev/cu.usbserial-10 --baud 9600
```

---

## 9. Important Gotchas for Future Agents

1. **Always keep `TFT_eSPI` defines in `platformio.ini`:** Never rely on `.pio/libdeps/esp32dev/TFT_eSPI/User_Setup.h`. Without the `-D USER_SETUP_LOADED=1` flags in `platformio.ini`, CI builds use the wrong SPI pins (`MOSI=23, SCLK=18` instead of `13, 14`) and the screen stays frozen after OTA reboot.
2. **Always keep `platform = espressif32@7.0.1` pinned:** Newer `espressif32` releases break `TFT_eSPI@2.5.43`.
3. **Never wipe `apiKey` on transient HTTP errors:** Only `401`/`403` or explicit `status != "VALID"` in `validateApiKey()` should trigger OTP re-pairing.
4. **No hardware `TFT_RST` pin (`-1`):** Always use `resetDisplayForReboot()` before `ESP.restart()` so the ILI9341 panel clears properly on software reboot.
5. **Do not commit secrets:** Never commit SSH passwords or backend tokens into `AGENTS.md` or source files.
6. **EEZ Studio UI note:** `src/drivers/displays/ui/screens.c` and `images.{h,c}` were manually updated to include `img_rit_one` on both boot and status screens. If re-exporting from EEZ Studio, re-apply those changes.
7. **GitHub Actions `releases/latest` cache:** Immediately after a new release is published, `api.github.com/.../releases/latest` may briefly return the previous tag for 1–2 minutes; `bb-ota-sync.timer` retries automatically every 2 minutes.
