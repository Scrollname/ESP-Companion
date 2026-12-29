# Touch & Navigation Controls

ESP-Companion is designed for one-handed touch navigation on the **Waveshare ESP32-S3-Touch-LCD-1.47** (320×172).

## Global Gestures & Hardware

| Input | Action |
| :--- | :--- |
| **Swipe right from left edge** | Go back (or close an open options sheet first) |
| **Tap screen (while asleep)** | Wake display |
| **BOOT button (GPIO 0)** | Hardware button shortcut / wake |

> When the Linux host service (`pc-monitor.service`) connects over USB, the display automatically wakes and switches to **PC Mode**.

## Screen-by-Screen Controls

### Home (Clock)
* **Swipe up:** Open the **App Drawer**
* **Swipe left:** Open **Media Control**
* **Swipe right:** Open **PC Mode**

### App Drawer
* **Tap an icon:** Open **PC**, **Media**, **Timer**, **Look**, or **Settings**
* **Swipe up from bottom edge** (or **swipe right from left edge**): Return to **Home**

### PC Mode
* **Tap a card:** Open **PC Monitor**, **Discord**, or **osu! Companion**
* **Swipe left:** Open **Media Control** (swiping back returns to **PC Mode**)
* **Swipe right from left edge:** Return to **Home**

### PC Monitor
* **Tap CPU / Memory / GPU panel:** Open fullscreen detail view
* **Swipe down from top / sheet gesture:** Open monitor options (**Theme**, **Graph Mode**: Bars / Line / Area, **Layout**: btop / GPU Top / Cards, **Box Style**: Outline / Filled / Minimal)
* **Swipe right from left edge:** Close options sheet, exit fullscreen, or return to **PC Mode**

### Media Control
* **Tap Play/Pause, Previous, Next:** Control active PC media player via `playerctl`
* **Swipe down from top edge:** Open Media options (**Text Scroll**, **Full Card**, **Layout Style**, **Album Art**: Dim / Bright / Off)
* **Swipe up** (when options are open): Close Media options

### Discord Voice
* **Tap Mute / Deafen / Disconnect:** Control your active Discord desktop voice session
* **Sheet gesture:** Open/close Discord options sheet

### osu! Companion
* Automatically opens during gameplay when **Auto-switch** is enabled in the web dashboard (`http://127.0.0.1:8765`)
* **Sheet gesture:** Open/close osu! display options
* **Swipe right from left edge:** Close sheet or return to **PC Mode**

### Timer
* **Tap controls:** Start, pause, or reset the Pomodoro/countdown timer (keeps the screen awake while running)
* **Sheet gesture:** Open/close Timer presets and options

### Look & Settings
* **Look:** Tap tiles to customize the Home clock face (digital/analog dial, seconds, date layout)
* **Settings:** Adjust **Brightness** slider, **Screen Sleep** (`15 s`, `30 s`, `1 min`, `Never`), **Drawer Labels** (`Aa`), **Media Style**, and **Monochrome (`B/W`)** UI mode
