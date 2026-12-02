#!/usr/bin/env bash
# Quake III Arena's two ends against the original program on real UDP sockets (M65m), black-box.
# A WORKING SCRIPT (porting/ is deleted when porting ends).
#
#   porting/parity/q3-interop/run.sh <the original's checkout> <out dir> [<recording to serve>]
#
# The original's checkout is niclaslindstedt/quake3, built (`make`), its packs in `baseq3/`
# (never committed). It runs here as a dedicated server and, under Xvfb, as a client with its
# agent tools. Three steps, each a run of the `se-q3-interop` lab or of the original:
#
#   1. its server (q3dm17, sv_pure 0, bot_enable 0: its bot library does not start on this Linux
#      build); our client end joins, walks, talks and records       -> <out>/join/
#   2. the original plays our recording (a timedemo) and pictures it -> <out>/original-plays-ours.png
#   3. our server end serves a recording (the third argument; default: the game's own `four`,
#      unpacked from the point release's pak8.pk3); the original's client joins, says a line,
#      pictures what it sees twice and leaves                      -> <out>/serve/, original-on-ours-*.png
set -euo pipefail
Q3=${1:?the original checkout}
OUT=$(mkdir -p "${2:?out dir}" && cd "$2" && pwd)
GE=$(cd "$(dirname "$0")/../../.." && pwd)
LABS=${LABS:-$GE/build/debug/labs}
PORT=${PORT:-27961}
SERVE=${3:-}
cd "$Q3"
mkdir -p baseq3/demos baseq3/agent/home
pkill -x quake3 || true

echo "== 1. our client end on the original's server"
./quake3 +set dedicated 1 +set sv_pure 0 +set bot_enable 0 +set net_port "$PORT" \
  +set fs_homepath "$Q3/baseq3/agent/home" +map q3dm17 </dev/null >"$OUT/original-server.log" 2>&1 &
SERVER=$!
sleep 6
(cd "$GE" && "$LABS" se-q3-interop --server=127.0.0.1:"$PORT" --seconds=14 \
  --record="$Q3/baseq3/demos/geinterop.dm_68" --out="$OUT/join") | tee "$OUT/join.log"
sleep 1
kill "$SERVER" || true
wait "$SERVER" 2>/dev/null || true

echo "== 2. the original plays our recording"
xvfb-run -a tools/agentshot.py --demo geinterop --out "$OUT/original-plays-ours" | tee "$OUT/original-plays-ours.txt"

echo "== 3. the original's client on our server end"
if [ -z "$SERVE" ]; then
  SERVE=$OUT/four.dm_68
  unzip -o -j -q baseq3/pak8.pk3 demos/four.dm_68 -d "$OUT"
fi
(cd "$GE" && "$LABS" se-q3-interop --listen=$((PORT + 1)) --level="$SERVE" --seconds=60 \
  --out="$OUT/serve") >"$OUT/serve.log" 2>&1 &
LAB=$!
sleep 1
cat >baseq3/agent/interop.cfg <<CFG
agent_sleep 400 exec agent/interop2.cfg
CFG
cat >baseq3/agent/interop2.cfg <<CFG
say hello from the original
agent_capture $OUT/original-on-ours-1.png
agent_sleep 500 exec agent/interop3.cfg
CFG
cat >baseq3/agent/interop3.cfg <<CFG
agent_capture $OUT/original-on-ours-2.png
agent_info $OUT/original-on-ours.json
agent_sleep 5 disconnect
agent_sleep 60 agent_quit
CFG
timeout 90 xvfb-run -a ./quake3 +safe +set fs_homepath "$Q3/baseq3/agent/home" +set ttycon 0 \
  +set r_fullscreen 1 +set r_mode -1 +set r_customwidth 640 +set r_customheight 480 \
  +set r_swapInterval 0 +set vid_hidden 1 +set s_initsound 0 +set rate 25000 +set name original \
  +connect 127.0.0.1:$((PORT + 1)) +agent_when_ready exec agent/interop.cfg \
  >"$OUT/original-client.log" 2>&1 || true
wait "$LAB" || true
cat "$OUT/serve.log"
