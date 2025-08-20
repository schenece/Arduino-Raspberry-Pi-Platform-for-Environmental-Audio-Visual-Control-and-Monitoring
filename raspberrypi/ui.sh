#!/bin/bash

# Load initial config and overrides
source ./config.sh
source ./lib.sh

CONFIG_FILE="./config.sh"
MAIN_SCRIPT="./main.sh"

print_line() {
    echo "----------------------------------------"
}

print_schedule_summary() {
    source "$CONFIG_FILE"
    print_line
    echo "📅 Current Schedule Configuration:"
    echo "Start Time      : ${START_HOUR}:${START_MINUTE}"
    echo "Session Duration: ${DURATION_HOUR}h ${DURATION_MINUTE}m ${DURATION_SECOND}s"
    echo "Chunk Duration  : ${FILE_DURATION_HOUR}h ${FILE_DURATION_MINUTE}m ${FILE_DURATION_SECOND}s"
    print_line
}

edit_schedule() {
    echo "🛠 Editing Recording Schedule"

    read -p "Start Hour (0–23): " new_start_hour
    read -p "Start Minute (0–59): " new_start_min

    read -p "Duration - Hours: " new_dur_hour
    read -p "Duration - Minutes: " new_dur_min
    read -p "Duration - Seconds: " new_dur_sec

    read -p "Chunk Size - Hours: " new_chunk_hour
    read -p "Chunk Size - Minutes: " new_chunk_min
    read -p "Chunk Size - Seconds: " new_chunk_sec

    # === Update config.sh ===
    sed -i '' "s/^START_HOUR=.*/START_HOUR=${new_start_hour}/" "$CONFIG_FILE"
    sed -i '' "s/^START_MINUTE=.*/START_MINUTE=${new_start_min}/" "$CONFIG_FILE"

    sed -i '' "s/^DURATION_HOUR=.*/DURATION_HOUR=${new_dur_hour}/" "$CONFIG_FILE"
    sed -i '' "s/^DURATION_MINUTE=.*/DURATION_MINUTE=${new_dur_min}/" "$CONFIG_FILE"
    sed -i '' "s/^DURATION_SECOND=.*/DURATION_SECOND=${new_dur_sec}/" "$CONFIG_FILE"

    sed -i '' "s/^FILE_DURATION_HOUR=.*/FILE_DURATION_HOUR=${new_chunk_hour}/" "$CONFIG_FILE"
    sed -i '' "s/^FILE_DURATION_MINUTE=.*/FILE_DURATION_MINUTE=${new_chunk_min}/" "$CONFIG_FILE"
    sed -i '' "s/^FILE_DURATION_SECOND=.*/FILE_DURATION_SECOND=${new_chunk_sec}/" "$CONFIG_FILE"

    # Reload and Print updated values
    source "$CONFIG_FILE"
    print_schedule_summary
}

check_active_window() {
    source "$CONFIG_FILE"

    echo "⏱ Checking Active Window..."
    current_iso=$(get_current_iso)
    read -r win_start win_end <<< "$(compute_active_window "$current_iso" "$START_HOUR" "$START_MINUTE" "$SESSION_TOTAL_DURATION")"

    if [[ -z "$win_start" || -z "$win_end" ]]; then
        echo "[⚠] Failed to compute active window. Please check your config values."
        echo "     START_HOUR=$START_HOUR"
        echo "     START_MINUTE=$START_MINUTE"
        echo "     SESSION_TOTAL_DURATION=$SESSION_TOTAL_DURATION"
        return 1
    fi

    echo "     ⏳ Current Active Window: $win_start → $win_end"

    if is_within_window "$current_iso" "$win_start" "$win_end"; then
        echo "[✅] Yes — we are *within* the active window."
        # echo "     ⏳ Window: $win_start → $win_end"
    else
        echo "[✖] No — we are *outside* the active window."
        # echo "     ⏳ Window: $win_start → $win_end"
    fi
}

run_main() {
    echo "🚀 Starting main.sh..."
    bash "$MAIN_SCRIPT"
}

monitor_files() {
    echo "📂 Watching session folder every 1s..."
    watch -n 1 'ls -lh session_* | grep -E "\.wav|\.h264"'
}

# === MENU LOOP ===
while true; do
    print_line
    echo "🎛 FIELD RECORDING SYSTEM LAUNCHER"
    print_line
    echo "1) View Current Schedule"
    echo "2) Edit Schedule"
    echo "3) Check Active Window"
    echo "4) Run main.sh"
    echo "5) Monitor session folder"
    echo "6) Exit"
    read -p "Select an option [1–6]: " choice

    case $choice in
        1) print_schedule_summary ;;
        2) edit_schedule ;;
        3) check_active_window ;;
        4) run_main ;;
        5) monitor_files ;;
        6) echo "👋 Exiting. Goodbye!"; break ;;
        *) echo "❗ Invalid option. Try again." ;;
    esac
done