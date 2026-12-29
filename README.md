# ESP-Companion

Desktop companion firmware and Linux host service for the **Waveshare ESP32-S3-Touch-LCD-1.47** (320×172). Connects over USB CDC to display a PC-synced clock, live PC telemetry, media playback with album art, Discord voice controls, an `osu!` live overlay, and a Pomodoro timer.

## Preview

| PC Monitor | Media Control | Analog Clock |
| :---: | :---: | :---: |
| ![PC Monitor](docs/images/monitor.jpg) | ![Media Control](docs/images/media.jpg) | ![Analog Clock](docs/images/clock.jpg) |

![Web Dashboard](docs/images/dashboard.jpg)

## Features

### ESP32-S3 Firmware (`firmware/esp_companion/`)
- **PC Monitor:** Live CPU (overall + per-core), GPU load/temp/VRAM, RAM, and disk usage with selectable themes and layouts
- **Media Control:** Track metadata, play/pause/skip controls, and 96×96 RGB565 album art streamed over USB serial
- **Discord Voice:** Mute, deafen, and disconnect from the active voice channel
- **osu! Companion:** Live beatmap stats (BPM, AR/CS/OD, SR, mods), PP/accuracy/hit counters, key overlay with tap trail, and optional auto-switch during gameplay
- **Clock & Timer:** Customizable analog/digital clock faces synced from your PC over USB, plus a built-in Pomodoro/countdown timer

### Linux PC Companion (`companion/`)
- **Local Web Dashboard (`http://127.0.0.1:8765`):** Live telemetry, serial port selection, Discord/osu! config, collapsible log viewer, and selectable UI themes
- **System Tray Icon:** Connection status indicator with quick access to the dashboard, cover-art resend, and serial pause
- **Auto-Pause for Flashing:** Releases the serial port automatically when `esptool`, `arduino-cli`, or `avrdude` is running (plus a manual **Pause for Flashing** toggle)
- **Cross-Vendor GPU Telemetry:** Auto-detects NVIDIA (`nvidia-smi`), AMD (`amdgpu` sysfs), and Intel (`i915`/`xe` sysfs)

## Controls

See **[docs/CONTROLS.md](docs/CONTROLS.md)** for the full touch gesture and screen-by-screen navigation guide.

## Repository Structure

```text
.
├── companion/
│   ├── pc_monitor.py      # Main serial, telemetry, Discord IPC, and tosu service
│   ├── web_ui.py          # Stdlib local HTTP dashboard (127.0.0.1:8765)
│   ├── tray.py            # Optional pystray system tray icon
│   ├── requirements.txt   # Python dependencies
│   └── install.sh         # Creates venv and installs systemd --user unit
└── firmware/
    └── phone_link/        # Arduino ESP32-S3 sketch (LVGL 8.x + custom fonts)
```



## Firmware Setup (Arduino IDE)

Tested with **Arduino IDE 2.x** and **esp32 by Espressif Systems `3.1.1`**.

1. Install the **esp32** board package (`3.1.1`) via Boards Manager.
2. Install the required libraries via Library Manager:
   - **GFX Library for Arduino** (`1.5.9`)
   - **lvgl** (`8.4.0`) — copy or use the `lv_conf.h` included in `firmware/esp_companion/`
3. Open `firmware/esp_companion/esp_companion.ino`.
4. Configure **Tools** for the Waveshare ESP32-S3-Touch-LCD-1.47:
   - **Board:** `ESP32S3 Dev Module`
   - **USB CDC On Boot:** `Enabled`
   - **Flash Size:** `16MB (128Mb)`
   - **Partition Scheme:** `16M Flash (3MB APP/9.9MB FATFS)`
   - **PSRAM:** `OPI PSRAM`
5. Flash over USB-C.


## PC Companion Setup (Linux)

### Prerequisites
- Python 3.10+ with `python3-venv`
- `playerctl` (for media metadata, controls, and cover art)
- User membership in the `dialout` group (for `/dev/ttyACM*` access)
- Optional: [tosu](https://github.com/tosuapp/tosu) (default `127.0.0.1:24050`) for `osu!` integration

### Install & Run

```bash
git clone [https://github.com/Scrollname/ESP-Companion.git](https://github.com/Scrollname/ESP-Companion.git)
cd ESP-Companion
./companion/install.sh
```

The installer sets up a local virtual environment in `companion/.venv` and enables `pc-monitor.service` under `systemd --user`. Once running, open **`http://127.0.0.1:8765`** to configure settings.

Config is stored at `~/.config/esp-companion/config.json` (`0600` permissions).

### Discord Voice Integration (Optional)
1. Create an application in the [Discord Developer Portal](https://discord.com/developers/applications).
2. Under **OAuth2 → Redirects**, add `http://127.0.0.1`.
3. Paste the **Client ID** and **Client Secret** into the **Discord RPC** card in the web dashboard and click **Save Settings**.
4. Approve the local authorization prompt inside the Discord desktop app.

### Useful Service Commands

```bash
systemctl --user status pc-monitor.service
systemctl --user restart pc-monitor.service
journalctl --user -u pc-monitor.service -f
```

## License & Third-Party Credits

This project is licensed under the [MIT License](LICENSE).

- [LVGL](https://lvgl.io/) — MIT License
- Bundled UI fonts (**Inter**, **Outfit**, monospace) — SIL Open Font License (OFL)
