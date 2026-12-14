#!/usr/bin/env bash
# Run the built game without taking over the desktop.
#
#   scripts/run-headless.sh [seconds] [width] [height]
#
# Uses gamescope's headless backend at 640x480 by default. XBE_HEADLESS=1 skips
# gamescope and the swapchain entirely: the backend presents offscreen and the
# frame loop free-runs. XBE_CAPTURE_DIR + XBE_VK_CAPTURE_EVERY=N write
# front_NNNNN.bmp frames into local/. The process is killed after `seconds`
# (default 20).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SECONDS_TO_RUN="${1:-20}"
W="${2:-640}"
H="${3:-480}"
REFRESH="${PE3_REFRESH:-60}"
EXE="$ROOT/out/build/linux-release/PunchEvening"

[ -x "$EXE" ] || { echo "error: $EXE is not built; run ./build.sh first" >&2; exit 1; }

cd "$(dirname "$EXE")"
if [ -n "${XBE_HEADLESS:-}" ]; then
    exec timeout "${SECONDS_TO_RUN}s" env SDL_VIDEODRIVER=dummy \
        SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}" ./PunchEvening
fi
command -v gamescope >/dev/null 2>&1 || { echo "error: gamescope is required for the headless run" >&2; exit 1; }
exec timeout "${SECONDS_TO_RUN}s" gamescope \
    --backend headless -W "$W" -H "$H" -w "$W" -h "$H" -r "$REFRESH" -- \
    env XBE_NO_LAUNCHER=1 SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}" ./PunchEvening
