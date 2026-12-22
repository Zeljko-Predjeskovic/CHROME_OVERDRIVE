#!/bin/bash
# Runs the AUTOTEST build in PPSSPP and collects shots/ and shots/autotest.log.
# PPSSPP's Vulkan renderer gives black frame dumps, so the software renderer is switched on
# for the run only and the original config is restored afterwards.
# Usage: scripts/ppsspp_autotest.sh [timeout seconds]   (build first: make clean && make AUTOTEST=1)
set -u
cd "$(dirname "$0")/.."
INI="$HOME/.config/ppsspp/PSP/SYSTEM/ppsspp.ini"
APP=/Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL
TIMEOUT=${1:-600}
cp "$INI" "$INI.autotest-backup"
trap 'cp "$INI.autotest-backup" "$INI"; rm -f "$INI.autotest-backup"' EXIT
sed -i '' 's/^SoftwareRenderer = .*/SoftwareRenderer = True/' "$INI"
rm -rf shots log.txt
"$APP" "$PWD/EBOOT.PBP" > build/ppsspp.out 2>&1 &
PID=$!
for ((i = 0; i < TIMEOUT; i += 2)); do
    sleep 2
    [ -f shots/autotest.log ] && break
    kill -0 $PID 2>/dev/null || break
done
sleep 1
kill $PID 2>/dev/null
wait $PID 2>/dev/null
if [ -f shots/autotest.log ]; then cat shots/autotest.log; else echo "NO autotest.log after ${i}s"; ls shots 2>/dev/null; fi
