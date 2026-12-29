#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
VENV="$DIR/.venv"
UNIT_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"

python3 -m venv --system-site-packages "$VENV"
"$VENV/bin/pip" install --upgrade pip >/dev/null
"$VENV/bin/pip" install -r "$DIR/requirements.txt"

mkdir -p "$UNIT_DIR"
cat <<UNIT > "$UNIT_DIR/pc-monitor.service"
[Unit]
Description=ESP-Companion PC Host Service
After=graphical-session.target

[Service]
Type=simple
Environment=PYTHONUNBUFFERED=1
ExecStart=$VENV/bin/python -u $DIR/pc_monitor.py
Restart=always
RestartSec=3

[Install]
WantedBy=default.target
UNIT

systemctl --user daemon-reload
systemctl --user enable --now pc-monitor.service
systemctl --user restart pc-monitor.service
echo "Installed pc-monitor.service -> http://127.0.0.1:8765"
