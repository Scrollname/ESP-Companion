#!/usr/bin/env python3
"""ESP-Companion host service: PC telemetry, media/cover art, Discord RPC, osu!/tosu, Web UI, and tray."""
import argparse
import base64
import collections
import fcntl
import glob
import http.client
import io
import json
import os
import pathlib
import shutil
import signal
import socket
import struct
import subprocess
import sys
import threading
import time
import urllib.parse
import urllib.request
import uuid

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import psutil
import serial
from PIL import Image, ImageOps
from serial.tools import list_ports

import tray
import web_ui

CONFIG_DIR = pathlib.Path.home() / ".config/esp-companion"
CONFIG_PATH = CONFIG_DIR / "config.json"
LEGACY_DISCORD_CFG = pathlib.Path.home() / ".config/watch-discord.json"
FLASH_PROCS = ("esptool", "arduino-cli", "avrdude")
ART_W, ART_H = 96, 96
ART_SWAP_BYTES = False

DEFAULT_CONFIG = {
    "serial_port": "auto",
    "stats_interval": 1.0,
    "gpu_backend": "auto",
    "art_enabled": True,
    "auto_pause_flash": True,
    "tray_enabled": False,
    "discord_enabled": True,
    "discord_client_id": "",
    "discord_client_secret": "",
    "discord_access_token": "",
    "discord_refresh_token": "",
    "osu_enabled": True,
    "osu_auto_switch": True,
    "osu_host": "127.0.0.1",
    "osu_port": 24050,
    "web_host": "127.0.0.1",
    "web_port": 8765,
}


class ConfigStore:
    def __init__(self, path=CONFIG_PATH):
        self.path = path
        self.lock = threading.Lock()
        self.data = dict(DEFAULT_CONFIG)
        self._load()

    def _load(self):
        changed = False
        if self.path.exists():
            try:
                loaded = json.loads(self.path.read_text())
                if isinstance(loaded, dict):
                    self.data.update(loaded)
            except Exception:
                pass
        elif LEGACY_DISCORD_CFG.exists():
            try:
                old = json.loads(LEGACY_DISCORD_CFG.read_text())
                if isinstance(old, dict):
                    for k_old, k_new in (
                        ("client_id", "discord_client_id"),
                        ("client_secret", "discord_client_secret"),
                        ("access_token", "discord_access_token"),
                        ("refresh_token", "discord_refresh_token"),
                    ):
                        if old.get(k_old):
                            self.data[k_new] = old[k_old]
                    changed = True
            except Exception:
                pass
        if changed or not self.path.exists():
            self._save_locked()

    def _save_locked(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.data, indent=2))
        os.chmod(tmp, 0o600)
        os.replace(tmp, self.path)

    def get(self, key, default=None):
        with self.lock:
            return self.data.get(key, default)

    def snapshot(self):
        with self.lock:
            return dict(self.data)

    def update(self, patch):
        with self.lock:
            self.data.update(patch)
            self._save_locked()
            return dict(self.data)


class GpuReader:
    def __init__(self):
        self._has_nvidia = shutil.which("nvidia-smi") is not None
        self._amd_card = self._find_sysfs_card("0x1002", require="gpu_busy_percent")
        self._intel_card = self._find_sysfs_card("0x8086")

    @staticmethod
    def _read_int(path, default=0):
        try:
            return int(pathlib.Path(path).read_text().strip())
        except Exception:
            return default

    @staticmethod
    def _find_sysfs_card(vendor_hex, require=None):
        for dev in sorted(glob.glob("/sys/class/drm/card*/device")):
            vp = os.path.join(dev, "vendor")
            try:
                if pathlib.Path(vp).read_text().strip().lower() != vendor_hex:
                    continue
                if require and not os.path.exists(os.path.join(dev, require)):
                    continue
                return dev
            except Exception:
                continue
        return None

    def _hwmon_temp(self, dev_dir):
        for tp in sorted(glob.glob(os.path.join(dev_dir, "hwmon/hwmon*/temp1_input"))):
            v = self._read_int(tp, 0)
            if v > 0:
                return v // 1000
        return 0

    def _read_nvidia(self):
        if not self._has_nvidia:
            return None
        try:
            out = subprocess.check_output(
                [
                    "nvidia-smi",
                    "--query-gpu=utilization.gpu,temperature.gpu,memory.used,memory.total",
                    "--format=csv,noheader,nounits",
                ],
                text=True,
                stderr=subprocess.DEVNULL,
                timeout=2,
            )
            vals = [int(float(x.strip())) for x in out.splitlines()[0].split(",")]
            return vals[0], vals[1], vals[2], vals[3], "NVIDIA"
        except Exception:
            return None

    def _read_amd(self):
        dev = self._amd_card
        if not dev:
            return None
        load = self._read_int(os.path.join(dev, "gpu_busy_percent"), 0)
        temp = self._hwmon_temp(dev)
        vu = self._read_int(os.path.join(dev, "mem_info_vram_used"), 0) // 1048576
        vt = self._read_int(os.path.join(dev, "mem_info_vram_total"), 0) // 1048576
        return load, temp, vu, vt, "AMD"

    def _read_intel(self):
        dev = self._intel_card
        if not dev:
            return None
        card_dir = os.path.dirname(dev)
        act, mx = 0, 0
        for a, m in (
            (os.path.join(card_dir, "gt_act_freq_mhz"), os.path.join(card_dir, "gt_max_freq_mhz")),
            (os.path.join(card_dir, "gt/gt0/rps_act_freq_mhz"), os.path.join(card_dir, "gt/gt0/rps_max_freq_mhz")),
        ):
            if os.path.exists(a) and os.path.exists(m):
                act = self._read_int(a, 0)
                mx = self._read_int(m, 0)
                break
        load = min(100, int(round(100 * act / mx))) if mx > 0 else 0
        temp = self._hwmon_temp(dev)
        return load, temp, 0, 0, "Intel"

    def read(self, backend="auto"):
        if backend == "none":
            return 0, 0, 0, 0, "Disabled"
        order = (
            ("nvidia", "amd", "intel")
            if backend == "auto"
            else (backend,)
        )
        fn_map = {
            "nvidia": self._read_nvidia,
            "amd": self._read_amd,
            "intel": self._read_intel,
        }
        for name in order:
            fn = fn_map.get(name)
            if fn:
                res = fn()
                if res is not None:
                    return res
        return 0, 0, 0, 0, "None"


def flashing_running():
    for p in psutil.process_iter(["name", "cmdline"]):
        try:
            txt = (p.info["name"] or "") + " " + " ".join(p.info["cmdline"] or [])
            if any(k in txt.lower() for k in FLASH_PROCS):
                return True
        except (psutil.NoSuchProcess, psutil.AccessDenied):
            pass
    return False


def cpu_temp():
    try:
        temps = psutil.sensors_temperatures()
    except Exception:
        return 0
    for name in ("coretemp", "k10temp", "zenpower", "cpu_thermal", "acpitz"):
        if temps.get(name):
            return int(temps[name][0].current)
    return 0


class DiscordRPC:
    def __init__(self, cfg: ConfigStore, log_fn):
        self.cfg = cfg
        self.log = log_fn
        self.sock = None
        self.authed = False
        self.in_vc = False
        self.muted = False
        self.deaf = False
        self.chan = ""
        self.last_try = 0.0

    def _find_ipc(self):
        base = os.environ.get("XDG_RUNTIME_DIR", "/tmp")
        for sub in ("", "app/com.discordapp.Discord", "snap.discord"):
            for i in range(10):
                p = os.path.join(base, sub, f"discord-ipc-{i}")
                if os.path.exists(p):
                    return p
        return None

    def _send(self, op, payload):
        data = json.dumps(payload).encode()
        self.sock.sendall(struct.pack("<II", op, len(data)) + data)

    def _recv(self):
        hdr = b""
        while len(hdr) < 8:
            chunk = self.sock.recv(8 - len(hdr))
            if not chunk:
                raise OSError("IPC closed")
            hdr += chunk
        op, length = struct.unpack("<II", hdr)
        body = b""
        while len(body) < length:
            chunk = self.sock.recv(length - len(body))
            if not chunk:
                raise OSError("IPC closed")
            body += chunk
        return op, json.loads(body.decode())

    def _cmd(self, cmd, args=None):
        nonce = str(uuid.uuid4())
        self._send(1, {"cmd": cmd, "args": args or {}, "nonce": nonce})
        for _ in range(10):
            op, msg = self._recv()
            if op == 1 and msg.get("nonce") == nonce:
                return msg
        return {}

    def _oauth_token(self, cid, csec, code=None, refresh=None):
        data = {"client_id": cid, "client_secret": csec}
        if code:
            data.update({"grant_type": "authorization_code", "code": code, "redirect_uri": "http://127.0.0.1"})
        else:
            data.update({"grant_type": "refresh_token", "refresh_token": refresh})
        req = urllib.request.Request(
            "https://discord.com/api/oauth2/token",
            data=urllib.parse.urlencode(data).encode(),
            headers={"Content-Type": "application/x-www-form-urlencoded", "User-Agent": "WatchRPC/1.0"},
        )
        with urllib.request.urlopen(req, timeout=10) as r:
            tok = json.loads(r.read().decode())
        patch = {"discord_access_token": tok["access_token"]}
        if "refresh_token" in tok:
            patch["discord_refresh_token"] = tok["refresh_token"]
        self.cfg.update(patch)
        return tok["access_token"]

    def close(self):
        if self.sock:
            try:
                self.sock.close()
            except Exception:
                pass
        self.sock = None
        self.authed = False
        self.in_vc = False
        self.chan = ""

    def reconnect(self):
        self.close()
        self.last_try = 0.0

    def ensure(self):
        if not self.cfg.get("discord_enabled", True):
            self.close()
            return False
        if self.authed and self.sock:
            return True
        if time.time() - self.last_try < 10:
            return False
        self.last_try = time.time()
        snap = self.cfg.snapshot()
        cid = snap.get("discord_client_id", "")
        csec = snap.get("discord_client_secret", "")
        if not cid or not csec:
            return False
        ipc = self._find_ipc()
        if not ipc:
            return False
        try:
            self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            self.sock.settimeout(3)
            self.sock.connect(ipc)
            self._send(0, {"v": 1, "client_id": cid})
            self._recv()  # READY
            tok = snap.get("discord_access_token", "")
            r = {}
            if tok:
                r = self._cmd("AUTHENTICATE", {"access_token": tok})
                if r.get("evt") == "ERROR" and snap.get("discord_refresh_token"):
                    tok = self._oauth_token(cid, csec, refresh=snap["discord_refresh_token"])
                    r = self._cmd("AUTHENTICATE", {"access_token": tok})
            if not tok or r.get("evt") == "ERROR":
                self.sock.settimeout(30)
                auth = self._cmd(
                    "AUTHORIZE",
                    {"client_id": cid, "scopes": ["rpc", "rpc.voice.read", "rpc.voice.write"]},
                )
                self.sock.settimeout(3)
                code = (auth.get("data") or {}).get("code")
                if not code:
                    self.close()
                    return False
                tok = self._oauth_token(cid, csec, code=code)
                r = self._cmd("AUTHENTICATE", {"access_token": tok})
            self.authed = r.get("evt") != "ERROR"
            if self.authed:
                self.log("discord: connected")
            return self.authed
        except Exception as e:
            self.log(f"discord err: {e}")
            self.close()
            return False

    def poll(self):
        if not self.ensure():
            return None
        try:
            ch = self._cmd("GET_SELECTED_VOICE_CHANNEL").get("data")
            vs = self._cmd("GET_VOICE_SETTINGS").get("data") or {}
            self.in_vc = bool(ch and ch.get("id"))
            self.chan = (ch.get("name") or "")[:28] if self.in_vc else ""
            self.muted = bool(vs.get("mute"))
            self.deaf = bool(vs.get("deaf"))
            return f"DC {int(self.in_vc)} {int(self.muted)} {int(self.deaf)} {self.chan}\n"
        except Exception:
            self.close()
            return None

    def handle(self, cmd):
        if not self.ensure():
            return
        try:
            if cmd == "DC_MUTE":
                self._cmd("SET_VOICE_SETTINGS", {"mute": not self.muted})
            elif cmd == "DC_DEAF":
                self._cmd("SET_VOICE_SETTINGS", {"deaf": not self.deaf})
            elif cmd == "DC_LEAVE":
                self._cmd("SELECT_VOICE_CHANNEL", {"channel_id": None})
        except Exception:
            self.close()


class OsuBridge:
    def __init__(self, cfg: ConfigStore, stop_event: threading.Event):
        self.cfg = cfg
        self.stop_event = stop_event
        self.lock = threading.Lock()
        self.queue = collections.deque(maxlen=64)
        self.in_play = False
        self.connected = False
        self.state_name = ""
        self._last_stats = ""
        self._last_keys = ""
        self._last_stats_sent = 0.0
        self._prev_mask = 0
        self._taps = collections.deque()
        threading.Thread(target=self._run, daemon=True).start()

    def reset_cache(self):
        with self.lock:
            self._last_stats = ""
            self._last_keys = ""

    def pop_lines(self):
        with self.lock:
            if not self.queue:
                return ""
            out = "".join(self.queue)
            self.queue.clear()
            return out

    def _enqueue(self, line):
        with self.lock:
            self.queue.append(line)

    @staticmethod
    def _fmt(v, dec=1):
        val = float(v or 0)
        txt = f"{val:.{dec}f}"
        return txt.rstrip("0").rstrip(".") if "." in txt else txt

    def _get(self, conn, path):
        conn.request("GET", path)
        resp = conn.getresponse()
        body = resp.read()
        if resp.status != 200:
            return None
        return json.loads(body)

    def _run(self):
        conn = None
        conn_target = None
        last_v2 = 0.0
        while not self.stop_event.is_set():
            if not self.cfg.get("osu_enabled", True):
                self.in_play = False
                self.connected = False
                self.state_name = ""
                if conn is not None:
                    try:
                        conn.close()
                    except Exception:
                        pass
                    conn = None
                    conn_target = None
                time.sleep(0.5)
                continue

            target = (self.cfg.get("osu_host", "127.0.0.1"), int(self.cfg.get("osu_port", 24050)))
            if conn is not None and conn_target != target:
                try:
                    conn.close()
                except Exception:
                    pass
                conn = None

            try:
                if conn is None:
                    conn = http.client.HTTPConnection(target[0], target[1], timeout=1.0)
                    conn_target = target
                now = time.monotonic()

                if now - last_v2 >= 0.15:
                    last_v2 = now
                    d = self._get(conn, "/json/v2")
                    if d:
                        self.connected = True
                        st_obj = d.get("state") or {}
                        st = int(st_obj.get("number") or 0)
                        self.state_name = st_obj.get("name") or str(st)
                        self.in_play = (st == 2)

                        bm = (d.get("beatmap") or {}).get("stats") or {}
                        bpm_d = bm.get("bpm") or {}
                        bpm = int(round((bpm_d.get("realtime") if st == 2 else bpm_d.get("common")) or bpm_d.get("common") or 0))
                        sr_d = bm.get("stars") or {}
                        sr = (sr_d.get("live") if st == 2 and sr_d.get("live") else sr_d.get("total")) or 0
                        ar = (bm.get("ar") or {}).get("converted", 0)
                        cs = (bm.get("cs") or {}).get("converted", 0)
                        od = (bm.get("od") or {}).get("converted", 0)

                        play = d.get("play") or {}
                        pp_d = play.get("pp") or {}
                        pp_cur = int(round(pp_d.get("current") or 0))
                        pp_fc = int(round(pp_d.get("fc") or 0))
                        perf = (d.get("performance") or {}).get("accuracy") or {}
                        pp100 = int(round(perf.get("100") or 0))
                        pp98 = int(round(perf.get("98") or 0))
                        pp95 = int(round(perf.get("95") or 0))

                        hits = play.get("hits") or {}
                        c300 = int(hits.get("300") or 0)
                        c100 = int(hits.get("100") or 0)
                        c50 = int(hits.get("50") or 0)
                        cmiss = int(hits.get("0") or 0)
                        acc = play.get("accuracy")
                        if acc is None:
                            tot = c300 + c100 + c50 + cmiss
                            acc = (300 * c300 + 100 * c100 + 50 * c50) / (3.0 * tot) if tot else 100.0
                        combo_obj = play.get("combo")
                        combo = int(combo_obj.get("current", 0) if isinstance(combo_obj, dict) else (combo_obj or 0))

                        mods_d = play.get("mods") or {}
                        mods = (mods_d.get("name") or "").strip()
                        rate = float(mods_d.get("rate") or 1.0)
                        if not mods:
                            mods = f"{rate:.2f}x" if abs(rate - 1.0) > 0.01 else "NM"
                        elif abs(rate - 1.0) > 0.01 and not any(m in mods for m in ("DT", "NC", "HT", "DC")):
                            mods = f"{mods} {rate:.2f}x"
                        mods = mods.replace("|", "")[:14]

                        line = (
                            f"OSU:{st}|{bpm}|{self._fmt(ar,1)}|{self._fmt(cs,1)}|{self._fmt(od,1)}|{self._fmt(sr,2)}|"
                            f"{pp_cur}|{pp_fc}|{pp100}|{pp98}|{pp95}|{float(acc):.2f}|"
                            f"{c100}|{c50}|{cmiss}|{combo}|{mods}|{c300}\n"
                        )
                        if line != self._last_stats or (now - self._last_stats_sent >= 3.0):
                            self._last_stats = line
                            self._last_stats_sent = now
                            self._enqueue(line)

                pdat = self._get(conn, "/json/v2/precise")
                if pdat:
                    ks = pdat.get("keys") or {}
                    k1, k2, m1, m2 = ks.get("k1") or {}, ks.get("k2") or {}, ks.get("m1") or {}, ks.get("m2") or {}
                    mask = (
                        (1 if k1.get("isPressed") else 0)
                        | (2 if k2.get("isPressed") else 0)
                        | (4 if m1.get("isPressed") else 0)
                        | (8 if m2.get("isPressed") else 0)
                    )
                    rising = mask & ~self._prev_mask
                    self._prev_mask = mask
                    if rising:
                        for bit in (1, 2, 4, 8):
                            if rising & bit:
                                self._taps.append(now)
                    while self._taps and now - self._taps[0] > 1.0:
                        self._taps.popleft()
                    kps = len(self._taps)
                    kline = f"OSUK:{mask}|{int(k1.get('count') or 0)}|{int(k2.get('count') or 0)}|{int(m1.get('count') or 0)}|{int(m2.get('count') or 0)}|{kps}\n"
                    if kline != self._last_keys:
                        self._last_keys = kline
                        self._enqueue(kline)

                time.sleep(0.02 if self.in_play else 0.04)
            except Exception:
                self.in_play = False
                self.connected = False
                self.state_name = ""
                if conn is not None:
                    try:
                        conn.close()
                    except Exception:
                        pass
                    conn = None
                time.sleep(2.0)


class CompanionApp:
    def __init__(self, stop_event: threading.Event):
        self.stop_event = stop_event
        self.cfg = ConfigStore()
        self.gpu_reader = GpuReader()
        self.logs = collections.deque(maxlen=150)
        self.log_lock = threading.Lock()
        self.state_lock = threading.Lock()

        self.manual_pause = False
        self.display_asleep = False
        self.paused_reason = ""
        self.esp_connected = False
        self.esp_port = ""
        self.hw = {}
        self.media = {}

        self._art_last_url = ""
        self._art_last_check = 0.0
        self._reopen_serial = False
        self._send_osu_cfg = True
        self._send_sleep = False
        self._last_time_sync = 0.0

        self.dc = DiscordRPC(self.cfg, self.log)
        self.osu = OsuBridge(self.cfg, stop_event)

    def log(self, msg):
        ts = time.strftime("%H:%M:%S")
        line = f"[{ts}] {msg}"
        with self.log_lock:
            self.logs.append(line)
        print(line, flush=True)

    def is_paused(self):
        if self.manual_pause:
            self.paused_reason = "manual"
            return True
        if self.cfg.get("auto_pause_flash", True) and flashing_running():
            self.paused_reason = "flashing"
            return True
        self.paused_reason = ""
        return False

    def find_port(self):
        pref = self.cfg.get("serial_port", "auto")
        if pref and pref != "auto":
            return pref if os.path.exists(pref) else None
        for p in list_ports.comports():
            if p.vid == 0x303A:
                return p.device
        return None

    def pc2_line(self):
        vm = psutil.virtual_memory()
        d = shutil.disk_usage("/")
        gl, gt, vu, vt, gvendor = self.gpu_reader.read(self.cfg.get("gpu_backend", "auto"))
        cores = [int(x) for x in psutil.cpu_percent(percpu=True)]
        cpu = int(sum(cores) / max(1, len(cores)))
        ct = cpu_temp()
        ru, rt = int(vm.used / 1e8), int(vm.total / 1e8)
        du, dt = int(d.used // 1073741824), int(d.total // 1073741824)
        with self.state_lock:
            self.hw = {
                "cpu": cpu,
                "cpu_temp": ct,
                "gpu_load": gl,
                "gpu_temp": gt,
                "gpu_vendor": gvendor,
                "vram_used": vu,
                "vram_total": vt,
                "ram_used": ru,
                "ram_total": rt,
                "disk_used": du,
                "disk_total": dt,
            }
        return "PC2 %d %d %d %d %d %d %d %d %d %d %d %s\n" % (
            cpu, ct, gl, gt, ru, rt, du, dt, vu, vt, len(cores), " ".join(map(str, cores))
        )

    def pc_meta_line(self):
        try:
            status = subprocess.check_output(
                ["playerctl", "status"], stderr=subprocess.DEVNULL, text=True
            ).strip()
            meta = subprocess.check_output(
                ["playerctl", "metadata", "--format", "{{title}}\t{{artist}}\t{{position}}\t{{mpris:length}}"],
                stderr=subprocess.DEVNULL,
                text=True,
            ).strip()
            if status and meta:
                parts = meta.split("\t")
                title = parts[0] if len(parts) > 0 else ""
                artist = parts[1] if len(parts) > 1 else ""
                pos_s, dur_s = 0, 0
                try:
                    if len(parts) > 2 and parts[2]:
                        pos_s = int(float(parts[2]) / 1_000_000)
                except Exception:
                    pass
                try:
                    if len(parts) > 3 and parts[3]:
                        dur_s = int(float(parts[3]) / 1_000_000)
                except Exception:
                    pass
                with self.state_lock:
                    self.media = {"status": status, "title": title, "artist": artist}
                clean = f"{status}\t{title}\t{artist}\t{pos_s}\t{dur_s}".replace("\r", " ").replace("\n", " ")
                return f"META:{clean}\n"
        except Exception:
            pass
        with self.state_lock:
            self.media = {"status": "Idle", "title": "", "artist": ""}
        return ""

    def _art_fetch_url(self):
        try:
            return subprocess.check_output(
                ["playerctl", "metadata", "mpris:artUrl"], stderr=subprocess.DEVNULL, text=True
            ).strip()
        except Exception:
            return ""

    def _art_load_image(self, url):
        try:
            if url.startswith("file://"):
                p = urllib.request.url2pathname(url[7:])
                if os.path.exists(p):
                    return Image.open(p)
            elif url.startswith("data:") and "," in url:
                return Image.open(io.BytesIO(base64.b64decode(url.split(",", 1)[1])))
            elif url.startswith(("http://", "https://")):
                req = urllib.request.Request(url, headers={"User-Agent": "WatchArt/1.0"})
                with urllib.request.urlopen(req, timeout=5) as r:
                    return Image.open(io.BytesIO(r.read()))
        except Exception as e:
            self.log(f"art load err: {e}")
        return None

    @staticmethod
    def _art_to_rgb565(img):
        img = ImageOps.fit(img.convert("RGB"), (ART_W, ART_H), Image.Resampling.LANCZOS)
        buf = bytearray(ART_W * ART_H * 2)
        i = 0
        for r, g, b in img.getdata():
            val = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            if ART_SWAP_BYTES:
                buf[i] = val & 0xFF
                buf[i + 1] = (val >> 8) & 0xFF
            else:
                buf[i] = (val >> 8) & 0xFF
                buf[i + 1] = val & 0xFF
            i += 2
        return bytes(buf)

    def _wait_art(self, ser, expect, timeout=1.5):
        end = time.monotonic() + timeout
        while time.monotonic() < end and not self.is_paused() and not self.stop_event.is_set():
            line = ser.readline().decode(errors="ignore").strip()
            if not line:
                continue
            if line in expect or line in ("ART_OOM", "ART_TIMEOUT"):
                return line
        return ""

    def send_cover_art(self, ser):
        if not self.cfg.get("art_enabled", True):
            return
        now = time.monotonic()
        if now - self._art_last_check < 1.5:
            return
        self._art_last_check = now
        url = self._art_fetch_url()
        if not url or url == self._art_last_url:
            return
        img = self._art_load_image(url)
        if img is None:
            return
        raw = self._art_to_rgb565(img)
        ser.write(f"ART:{ART_W}:{ART_H}:{len(raw)}\n".encode("ascii"))
        ser.flush()
        resp = self._wait_art(ser, ("ART_GO",), 1.5)
        if resp != "ART_GO":
            self.log(f"art err (GO): {resp!r}")
            time.sleep(0.5)
            return
        for off in range(0, len(raw), 128):
            ser.write(raw[off:off + 128])
            ser.flush()
            want = ("ART_OK",) if off + 128 >= len(raw) else ("ART_ACK",)
            resp = self._wait_art(ser, want, 1.5)
            if resp not in want:
                self.log(f"art err (chunk {off}): {resp!r}")
                time.sleep(0.5)
                return
        self._art_last_url = url
        self.log(f"art sent OK ({len(raw)} B)")

    # ---- Web UI / Tray API ----
    def get_public_config(self):
        c = self.cfg.snapshot()
        return {
            "serial_port": c.get("serial_port", "auto"),
            "stats_interval": c.get("stats_interval", 1.0),
            "gpu_backend": c.get("gpu_backend", "auto"),
            "art_enabled": bool(c.get("art_enabled", True)),
            "auto_pause_flash": bool(c.get("auto_pause_flash", True)),
            "tray_enabled": bool(c.get("tray_enabled", False)),
            "discord_enabled": bool(c.get("discord_enabled", True)),
            "discord_client_id": c.get("discord_client_id", ""),
            "discord_secret_set": bool(c.get("discord_client_secret")),
            "osu_enabled": bool(c.get("osu_enabled", True)),
            "osu_auto_switch": bool(c.get("osu_auto_switch", True)),
            "osu_host": c.get("osu_host", "127.0.0.1"),
            "osu_port": int(c.get("osu_port", 24050)),
        }

    def update_config(self, body):
        old = self.cfg.snapshot()
        patch = {}
        if "serial_port" in body:
            patch["serial_port"] = str(body["serial_port"]).strip() or "auto"
        if "stats_interval" in body:
            patch["stats_interval"] = max(0.5, min(5.0, float(body["stats_interval"])))
        if "gpu_backend" in body and body["gpu_backend"] in ("auto", "nvidia", "amd", "intel", "none"):
            patch["gpu_backend"] = body["gpu_backend"]
        for bk in ("art_enabled", "auto_pause_flash", "tray_enabled", "discord_enabled", "osu_enabled", "osu_auto_switch"):
            if bk in body:
                patch[bk] = bool(body[bk])
        if "discord_client_id" in body:
            patch["discord_client_id"] = str(body["discord_client_id"]).strip()
        if body.get("discord_client_secret"):
            patch["discord_client_secret"] = str(body["discord_client_secret"]).strip()
        if "osu_host" in body:
            patch["osu_host"] = str(body["osu_host"]).strip() or "127.0.0.1"
        if "osu_port" in body:
            patch["osu_port"] = max(1, min(65535, int(body["osu_port"])))

        new = self.cfg.update(patch)
        if patch.get("serial_port") != old.get("serial_port"):
            self._reopen_serial = True
        if "osu_auto_switch" in patch:
            self._send_osu_cfg = True
        if (
            patch.get("discord_client_id") != old.get("discord_client_id")
            or "discord_client_secret" in patch
            or patch.get("discord_enabled") != old.get("discord_enabled")
        ):
            self.dc.reconnect()
        self.log("config updated")
        return self.get_public_config()

    def handle_action(self, action, body):
        if action == "set_pause":
            self.manual_pause = bool(body.get("paused"))
            self.log("serial paused (manual)" if self.manual_pause else "serial resumed")
            return {"ok": True, "message": "Serial paused." if self.manual_pause else "Serial resumed."}
        if action == "set_sleep":
            self.display_asleep = bool(body.get("asleep"))
            self._send_sleep = True
            self.log("display sleep" if self.display_asleep else "display wake")
            return {"ok": True, "message": "Display sleeping." if self.display_asleep else "Display awake."}
        if action == "resend_art":
            self._art_last_url = ""
            self._art_last_check = 0.0
            self.log("queued cover art resend")
            return {"ok": True, "message": "Cover art resend queued."}
        if action == "restart":
            self.restart_requested = True
            self.log("restarting service...")
            ev = getattr(self, "_stop_event", None)
            if ev is not None:
                threading.Timer(0.25, ev.set).start()
            return {"ok": True, "message": "Restarting service..."}
        if action == "reconnect_discord":
            self.dc.reconnect()
            self.log("reconnecting Discord RPC")
            return {"ok": True, "message": "Reconnecting Discord RPC..."}
        if action == "clear_logs":
            with self.log_lock:
                self.logs.clear()
            return {"ok": True, "message": "Logs cleared."}
        return {"ok": False, "message": "Unknown action"}

    def get_status(self):
        with self.state_lock:
            hw = dict(self.hw)
            media = dict(self.media)
        with self.log_lock:
            logs = list(self.logs)
        return {
            "esp_connected": self.esp_connected,
            "esp_port": self.esp_port,
            "manual_pause": self.manual_pause,
            "display_asleep": self.display_asleep,
            "paused_reason": self.paused_reason,
            "discord_enabled": bool(self.cfg.get("discord_enabled", True)),
            "discord_authed": self.dc.authed,
            "discord_in_vc": self.dc.in_vc,
            "discord_chan": self.dc.chan,
            "osu_enabled": bool(self.cfg.get("osu_enabled", True)),
            "osu_connected": self.osu.connected,
            "osu_state": self.osu.state_name,
            "hw": hw,
            "media": media,
            "logs": logs,
        }

    # ---- Main serial loop ----
    def run_serial_loop(self):
        while not self.stop_event.is_set():
            if self.is_paused():
                self.esp_connected = False
                self.pc2_line()  # keep web UI live while paused
                time.sleep(0.5)
                continue

            port = self.find_port()
            if not port:
                self.esp_connected = False
                self.esp_port = ""
                self.pc2_line()
                self.pc_meta_line()
                time.sleep(1.5)
                continue

            self._reopen_serial = False
            try:
                with serial.Serial(port, 115200, timeout=0.015, write_timeout=5) as s:
                    s.dtr = False
                    s.rts = False
                    s.reset_input_buffer()
                    s.reset_output_buffer()
                    self.esp_connected = True
                    self.esp_port = port
                    self._art_last_url = ""
                    self._art_last_check = 0.0
                    self.osu.reset_cache()
                    self._send_osu_cfg = True
                    self._send_sleep = self.display_asleep
                    self._last_time_sync = 0.0
                    self.log(f"connected to {port}")
                    time.sleep(0.3)

                    while not self.stop_event.is_set() and not self.is_paused() and not self._reopen_serial:
                        now_mono = time.monotonic()
                        if self._last_time_sync == 0.0 or now_mono - self._last_time_sync >= 10:
                            self._last_time_sync = now_mono
                            now_wall = time.time()
                            lt = time.localtime(now_wall)
                            tz_sec = getattr(lt, "tm_gmtoff", -time.timezone)
                            usec = int((now_wall - int(now_wall)) * 1_000_000)
                            s.write(f"TIME:{int(now_wall)}|{int(tz_sec)}|{usec}\n".encode())
                            s.flush()
                        payload = self.pc2_line() + self.pc_meta_line()
                        s.write(payload.encode(errors="ignore"))
                        s.flush()

                        dc_line = self.dc.poll()
                        if dc_line:
                            s.write(dc_line.encode())
                            s.flush()

                        if not self.osu.in_play:
                            self.send_cover_art(s)

                        interval = float(self.cfg.get("stats_interval", 1.0))
                        end = time.monotonic() + interval
                        while (
                            time.monotonic() < end
                            and not self.stop_event.is_set()
                            and not self.is_paused()
                            and not self._reopen_serial
                        ):
                            if self._send_osu_cfg:
                                self._send_osu_cfg = False
                                s.write(f"OSUAUTO:{1 if self.cfg.get('osu_auto_switch', True) else 0}\n".encode())
                                s.flush()
                            if self._send_sleep:
                                self._send_sleep = False
                                s.write(f"SLEEP:{1 if self.display_asleep else 0}\n".encode())
                                s.flush()
                            osu_out = self.osu.pop_lines()
                            if osu_out:
                                s.write(osu_out.encode(errors="ignore"))
                                s.flush()
                            raw = s.readline().decode(errors="ignore").strip()
                            if raw.startswith("DC_"):
                                self.dc.handle(raw)
                                dc_line = self.dc.poll()
                                if dc_line:
                                    s.write(dc_line.encode())
                                    s.flush()
                            elif raw.startswith("SLEEP:"):
                                self.display_asleep = (raw.split(":", 1)[1].strip() == "1")
                                self.log("display woke (device)" if not self.display_asleep else "display slept (device)")
                            elif raw.startswith("MEDIA:"):
                                cmd = raw.split(":", 1)[1].strip()
                                action = {"PLAYPAUSE": "play-pause", "NEXT": "next", "PREV": "previous"}.get(cmd)
                                if action:
                                    subprocess.run(
                                        ["playerctl", action],
                                        stdout=subprocess.DEVNULL,
                                        stderr=subprocess.DEVNULL,
                                        timeout=2,
                                    )
                                    time.sleep(0.15)
                                    meta = self.pc_meta_line()
                                    if meta:
                                        s.write(meta.encode(errors="ignore"))
                                        s.flush()
            except (serial.SerialException, OSError) as e:
                self.esp_connected = False
                self.log(f"serial err: {e}")
                time.sleep(2.0)
            finally:
                self.esp_connected = False


def main():
    parser = argparse.ArgumentParser(description="ESP-Companion host service")
    parser.add_argument("--no-web", action="store_true", help="Disable local web dashboard")
    parser.add_argument("--no-tray", action="store_true", help="Disable system tray icon")
    parser.add_argument("--web-port", type=int, default=None, help="Override web dashboard port")
    args = parser.parse_args()

    lock_fp = open("/tmp/pc_monitor.lock", "w")
    try:
        fcntl.flock(lock_fp, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        sys.exit(0)

    stop_event = threading.Event()
    signal.signal(signal.SIGTERM, lambda *_: stop_event.set())
    signal.signal(signal.SIGINT, lambda *_: stop_event.set())

    app = CompanionApp(stop_event)

    web_srv = None
    web_host = app.cfg.get("web_host", "127.0.0.1")
    web_port = args.web_port or int(app.cfg.get("web_port", 8765))
    web_url = f"http://{web_host}:{web_port}"
    if not args.no_web:
        try:
            web_srv = web_ui.start_web_server(app, web_host, web_port)
            app.log(f"web dashboard at {web_url}")
        except OSError as e:
            app.log(f"web server failed on {web_url}: {e}")

    app._stop_event = stop_event
    app.restart_requested = False
    worker = threading.Thread(target=app.run_serial_loop, daemon=True)
    worker.start()

    tray_ran = False
    if not args.no_tray and app.cfg.get("tray_enabled", False):
        tray_ran = tray.run_tray(app, web_url, stop_event)

    if not tray_ran:
        while not stop_event.is_set():
            time.sleep(0.5)

    stop_event.set()
    if web_srv:
        web_srv.shutdown()
        web_srv.server_close()
    worker.join(timeout=2.0)

    if getattr(app, "restart_requested", False):
        worker.join(timeout=2.0)
        import os, sys
        os.execv(sys.executable, [sys.executable, "-u", *sys.argv])


if __name__ == "__main__":
    main()
