# THE PORTING TARGETS. A working file: porting/ is deleted when porting ends, and the root
# Makefile includes this only while it exists.
.PHONY: golden golden-libm golden-q3-move golden-q3-arms golden-q3-game golden-rtcw-move ledger

# The ledgers' counts from their rows (porting/ledger-count.mjs): every ledger by section, or
# ARGS=--missing for the missing count alone, ARGS=<file.md> for one ledger. No ledger keeps a
# total by hand.
ledger:
	node porting/ledger-count.mjs $(ARGS)

# Rewrites tests/golden/core_* (bar quat and solar), loop_*, core_num* and racing_* from the
# TypeScript oracle (needs Node 22+ and checkouts of oss-game-framework and game5 beside this
# one, or FRAMEWORK=path GAME5=path; no npm install in either).
FRAMEWORK ?= ../oss-game-framework
GAME5 ?= ../game5
golden:
	node --experimental-strip-types --disable-warning=ExperimentalWarning porting/parity/golden-core.mjs --framework $(FRAMEWORK)
	node porting/parity/golden-num.mjs
	node --experimental-strip-types --disable-warning=ExperimentalWarning porting/parity/golden-racing.mjs --framework $(FRAMEWORK) --game5 $(GAME5)

# Rewrites tests/golden/libm_*.txt, core_quat.txt, core_solar.txt and mountain_generate.txt:
# everything that reaches a transcendental. Needs game5's pinned Node (NODE=path, ../game5/.nvmrc) on Linux x86-64 with
# glibc; the scripts refuse anything else and say why (porting/parity/oracle-node.mjs).
NODE ?= node
golden-libm:
	$(NODE) porting/parity/golden-libm.mjs --game5 $(GAME5)
	$(NODE) --experimental-strip-types --disable-warning=ExperimentalWarning porting/parity/golden-core-libm.mjs --game5 $(GAME5) --framework $(FRAMEWORK)
	$(NODE) --experimental-strip-types --disable-warning=ExperimentalWarning porting/parity/golden-mapgen.mjs --game5 $(GAME5) --framework $(FRAMEWORK)

# Rewrites tests/golden/classic_q3_move.txt from Quake III Arena's own move, compiled as a module
# and run on our module VM (porting/parity/q3-move/README.md). Needs a finished build and the
# reference checkout beside this one (Q3=path); ARGS=--check compares and writes nothing.
Q3 ?= ../quake3
golden-q3-move:
	porting/parity/q3-move/record.sh $(ARGS) $(Q3)

# Rewrites tests/golden/rtcw_move_sp.txt and rtcw_move_mp.txt from Return to Castle Wolfenstein's
# own move, built natively as a library the recorder loads (porting/parity/rtcw-move/README.md);
# ARGS=hands rewrites tests/golden/rtcw_hands_sp.txt from its weapon step alone (ARGS=hands-mp:
# rtcw_hands_mp.txt).
# Needs a built ge_classic and the reference checkout beside this one (RTCW=path).
RTCW ?= ../rtcw
golden-rtcw-move:
	porting/parity/rtcw-move/record.sh $(ARGS) $(RTCW)

# tests/golden/classic_q3_arms.txt from Quake III Arena's own weapon, damage and item code
# (porting/parity/q3-arms/README.md), the same way.
golden-q3-arms:
	porting/parity/q3-arms/record.sh $(ARGS) $(Q3)

# tests/golden/shooters_edge_q3_game.txt from recorded matches played by our rules and by Quake
# III Arena's own game module side by side, every step compared
# (porting/parity/q3-game/README.md). ARGS=--check compares and writes nothing; about a minute.
golden-q3-game:
	porting/parity/q3-game/record.sh $(ARGS) $(Q3)
