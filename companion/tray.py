"""Optional system tray icon for ESP-Companion (gracefully degrades if headless)."""
import os
import threading
import time
import webbrowser
from PIL import Image, ImageDraw


def _make_icon(state):
    # state: "ok" (green), "paused" (amber), "offline" (gray)
    ring_col = {"ok": (80, 250, 123, 255), "paused": (241, 250, 140, 255)}.get(
        state, (139, 150, 168, 255)
    )
    img = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.ellipse((4, 4, 60, 60), fill=(23, 28, 38, 255), outline=ring_col, width=7)
    d.ellipse((23, 23, 41, 41), fill=ring_col)
    return img


def run_tray(app, web_url, stop_event):
    if not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY") or os.name == "nt"):
        app.log("tray: no graphical display, running headless")
        return False
    try:
        import pystray
    except Exception as e:
        app.log(f"tray: pystray unavailable ({e}), running headless")
        return False

    icons = {st: _make_icon(st) for st in ("ok", "paused", "offline")}

    def cur_state():
        s = app.get_status()
        if s["paused_reason"]:
            return "paused"
        return "ok" if s["esp_connected"] else "offline"

    def on_open(icon, item):
        webbrowser.open(web_url)

    def on_pause(icon, item):
        app.handle_action("set_pause", {"paused": not app.manual_pause})

    def on_resend(icon, item):
        app.handle_action("resend_art", {})

    def on_quit(icon, item):
        stop_event.set()
        icon.stop()

    menu = pystray.Menu(
        pystray.MenuItem("Open Dashboard", on_open, default=True),
        pystray.MenuItem(
            "Pause for Flashing",
            on_pause,
            checked=lambda item: app.manual_pause,
        ),
        pystray.MenuItem("Resend Cover Art", on_resend),
        pystray.Menu.SEPARATOR,
        pystray.MenuItem("Quit", on_quit),
    )

    icon = pystray.Icon("esp-companion", icons["offline"], "ESP-Companion", menu)

    def setup(ic):
        ic.visible = True
        last_st = None
        while not stop_event.is_set():
            st = cur_state()
            if st != last_st:
                last_st = st
                ic.icon = icons[st]
                ic.title = {
                    "ok": "ESP-Companion (Connected)",
                    "paused": "ESP-Companion (Paused)",
                    "offline": "ESP-Companion (Disconnected)",
                }[st]
                try:
                    ic.update_menu()
                except Exception:
                    pass
            time.sleep(0.5)
        try:
            ic.stop()
        except Exception:
            pass

    try:
        icon.run(setup)
        return True
    except Exception as e:
        app.log(f"tray: disabled ({e})")
        return False
