# ESP-Companion for Waveshare ESP32-S3-Touch-LCD-1.47
[![Web Flasher](https://img.shields.io/badge/Web_Flasher-Install_in_Browser-d94e1f?style=for-the-badge)](https://scrollname.github.io/ESP-Companion/)
[![Build Firmware](https://github.com/Scrollname/ESP-Companion/actions/workflows/web-flasher.yml/badge.svg)](https://github.com/Scrollname/ESP-Companion/actions/workflows/web-flasher.yml)


Desktop companion firmware and Linux host service for the Waveshare ESP32-S3-Touch-LCD-1.47 (320×172). Connects over USB-C to display a PC-synced clock, live system telemetry, media controls with album art, Discord voice controls, an osu! overlay, and a Pomodoro timer.

## Preview

| PC Monitor | Media Control | Analog Clock |
| :---: | :---: | :---: |
| ![PC Monitor](docs/images/monitor.jpg) | ![Media Control](docs/images/media.jpg) | ![Analog Clock](docs/images/clock.jpg) |

![Web Dashboard](docs/images/dashboard.jpg)

## Features

### Firmware (`firmware/esp_companion/`)
- PC Monitor: live CPU (overall + per-core), GPU (load/temp/VRAM), RAM, and disk usage with selectable themes and layouts
- Media Control: track metadata, play/pause/skip controls, and 96×96 RGB565 album art over USB serial
- Discord Voice: mute, deafen, and disconnect from the active voice channel
- osu! Companion: beatmap stats (BPM, AR/CS/OD, SR, mods), PP/accuracy/hit counters, key overlay, and optional auto-switch
- Clock & Timer: customizable analog/digital clock faces synced from the PC, plus a Pomodoro/countdown timer

### Linux Host (`companion/`)
- Web dashboard at `http://127.0.0.1:8765` for telemetry, serial port selection, Discord/osu! config, logs, and themes
- Optional system tray icon for connection status, cover-art resend, and serial pause
- Auto-pauses serial when `esptool`, `arduino-cli`, or `avrdude` is running
- Cross-vendor GPU telemetry for NVIDIA (`nvidia-smi`), AMD (`amdgpu`), and Intel (`i915`/`xe`)

## Controls

See [docs/CONTROLS.md](docs/CONTROLS.md) for touch gestures and screen navigation.

## Repository Structure

```text
.
├── companion/
│   ├── pc_monitor.py      # Serial, telemetry, Discord IPC, and tosu service
│   ├── web_ui.py          # Local HTTP dashboard (127.0.0.1:8765)
│   ├── tray.py            # Optional system tray icon
│   ├── requirements.txt   # Python dependencies
│   └── install.sh         # Creates venv and installs systemd --user unit
├── docs/
│   ├── CONTROLS.md        # Touch navigation guide
│   └── images/            # Preview screenshots
└── firmware/
    └── esp_companion/     # Arduino ESP32-S3 sketch (LVGL 8.x + custom fonts)
```

### Installation

### Option 1: One-Click Web Flasher (Recommended)

No Arduino IDE setup required. Pre-built binaries are compiled automatically from `main` via GitHub Actions.

1. Connect your **Waveshare ESP32-S3-Touch-LCD-1.47** via a data-capable USB-C cable.
2. Open the **[ESP-Companion Web Flasher](https://scrollname.github.io/ESP-Companion/)** in desktop Chrome, Edge, Opera, or Brave.
3. Click **Install ESP-Companion** and select the USB JTAG / Serial port.
   - *Bootloader tip:* If it doesn't enter flashing mode automatically, hold **BOOT**, tap **RST**, then release **BOOT**.
   - *Linux:* Make sure your user is in the `dialout` (or `uucp`) group for `/dev/ttyACM*` access.

### Option 2: Build from Source (Arduino IDE)

Tested with Arduino IDE 2.x and `esp32` by Espressif Systems `3.1.1`.

1. Install the `esp32` board package (`3.1.1`) via Boards Manager.
2. Install via Library Manager:
   - GFX Library for Arduino (`1.5.9`)
   - lvgl (`8.4.0`) — use the `lv_conf.h` included in `firmware/esp_companion/`
3. Open `firmware/esp_companion/esp_companion.ino`.
4. Set Tools for the Waveshare ESP32-S3-Touch-LCD-1.47:
   - Board: `ESP32S3 Dev Module`
   - USB CDC On Boot: `Enabled`
   - Flash Size: `16MB (128Mb)`
   - Partition Scheme: `16M Flash (3MB APP/9.9MB FATFS)`
   - PSRAM: `OPI PSRAM`
5. Flash over USB-C.

## PC Companion Setup (Linux)

### Prerequisites
- Python 3.10+ with `python3-venv`
- `playerctl` (media metadata, controls, and cover art)
- User in the `dialout` group (for `/dev/ttyACM*` access)
- Optional: [tosu](https://github.com/tosuapp/tosu) (`127.0.0.1:24050`) for osu! integration

### Install & Run

```bash
git clone [https://github.com/Scrollname/ESP-Companion.git](https://github.com/Scrollname/ESP-Companion.git)
cd ESP-Companion
./companion/install.sh
```

This creates a venv in `companion/.venv` and enables `pc-monitor.service` under `systemd --user`. Open `http://127.0.0.1:8765` to configure settings (saved to `~/.config/esp-companion/config.json` with `0600` permissions).

### Discord Voice Integration (Optional)
1. Create an app in the [Discord Developer Portal](https://discord.com/developers/applications).
2. Under OAuth2 → Redirects, add `http://127.0.0.1`.
3. Enter the Client ID and Client Secret in the dashboard's Discord RPC card and save.
4. Approve the authorization prompt in the Discord desktop app.

### Service Commands

```bash
systemctl --user status pc-monitor.service
systemctl --user restart pc-monitor.service
journalctl --user -u pc-monitor.service -f
```

## License & Credits

Licensed under the [MIT License](LICENSE).

- [LVGL](https://lvgl.io/) — MIT License
- Bundled UI fonts (Inter, Outfit, monospace) — SIL Open Font License (OFL)
