#!/bin/bash

# === Pi connection info ===
PI_USER="pi"
PI_HOST="10.101.223.243"
PI_PATH="~/Desktop"

# === Files to transfer ===
FILES=("main.sh" "lib.sh" "config.sh" "ui.sh")

echo "[🔁] Syncing files to Pi..."
scp "${FILES[@]}" "$PI_USER@$PI_HOST:$PI_PATH" || {
  echo "[❌] Failed to transfer files."
  exit 1
}

echo "[🕒] Current Pi time:"
ssh pi@10.101.223.243 'date "+%Y-%m-%dT%H:%M:%S"'

echo "[🚀] Running main.sh on Pi..."
ssh "$PI_USER@$PI_HOST" "bash $PI_PATH/main.sh"
