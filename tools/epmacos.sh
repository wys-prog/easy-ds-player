#!/bin/bash

# EasyRPG Player memory profiler for macOS

APP="/Users/wys/Documents/ends/build/EasyRPG Player.app/Contents/MacOS/EasyRPG Player"
PROJECT="$HOME/Games"

TIMESTAMP=$(date +"%Y-%m-%d_%H-%M-%S")
LOGDIR="$./easyrpg-profiles/$TIMESTAMP"

mkdir -p "$LOGDIR"

echo "======================================"
echo " EasyRPG Player Memory Profiler"
echo "======================================"
echo "Logs: $LOGDIR"

# Launch the game
"$APP" --window --project-path "$PROJECT" &
PID=$!

echo "PID: $PID"

# Cleanup when the game exits or script is interrupted
cleanup() {
    echo ""
    echo "Collecting final memory information..."

    vmmap "$PID" > "$LOGDIR/vmmap-final.txt" 2>&1
    heap "$PID" > "$LOGDIR/heap-final.txt" 2>&1

    echo "Profiler finished."
    echo "Logs saved to: $LOGDIR"
}

trap cleanup EXIT

# Header
echo "timestamp,rss_kb,virtual_kb" > "$LOGDIR/memory.csv"

# Initial heap snapshot
heap "$PID" > "$LOGDIR/heap-initial.txt" 2>&1

# Monitor memory
while kill -0 "$PID" 2>/dev/null; do

    NOW=$(date +"%H:%M:%S")

    INFO=$(ps -p "$PID" -o rss=,vsz=)

    if [ -n "$INFO" ]; then
        read RSS VSZ <<< "$INFO"

        echo "$NOW,$RSS,$VSZ" >> "$LOGDIR/memory.csv"

        printf "\r[%s] RSS: %6s MB | Virtual: %7s MB" \
            "$NOW" \
            "$((RSS / 1024))" \
            "$((VSZ / 1024))"
    fi

    sleep 1
done

wait "$PID"
