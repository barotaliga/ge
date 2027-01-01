---
name: player-config
topic: "settings, keys and configs: change one, try one, find out why it is as it is"
description: "Use when a player of a game on this engine wants their settings, keys or configs looked at or changed without going through the menus: set me up for duels, bind this key, make the picture brighter, why is my field of view 90, why does this setting do nothing, which configs do I have, what would this config change, save my config, put it back as it was. Finding a setting by what it does, tracing what set it, trying a config before using it, and changing one with every comment and key kept."
---

# A player's config

Everything here goes through `<game's CLI>`. Add `--json` to any command for one object: `ok`, `result`,
`summary`, `next` (on a refusal `error` and `next`). Where there are several games, name the one meant:
`<game's CLI> help` lists the flag for it at its end, and every command takes it.

Values come from the game itself: the commands below start it without a window, let it read its configs as
it always does, and ask it. That takes a few seconds. When the answer says it was worked out by the CLI
instead, tell the player so.

## Look

| Question | Command |
| --- | --- |
| What is set, and by what? | `<game's CLI> config show` (`--all`: also what is at its default) |
| Which configs are there, and which does the game read? | `<game's CLI> config list` |
| What is in this one? | `<game's CLI> config show duel` |
| Which setting does this? | `<game's CLI> settings search field of view` |
| Why is it that value? Why does it do nothing? | `<game's CLI> settings trace fov` (several names at once are quicker) |
| What would this config change? | `<game's CLI> config try duel` |
| Why would it be that value with this config? | `<game's CLI> settings trace fov --with=duel` |
| What does a key do? | `<game's CLI> config bind mouse2` |
| Is a config right? | `<game's CLI> settings check duel.cfg` (a path) |

If the player starts the game with words of their own (`+set fov 110` in a shortcut), pass them:
`--args="+set fov 110"`. They win over every config, so ask when nothing else explains a value.

## Read a trace

Every line is one place that gave the setting a value, the oldest first; `>` marks the one in force. Below a
value you may find why it was not taken: outside the range, held by a ruleset, waiting for a restart. `It has
no effect now` names another setting that switches this one off or takes its place: change that one, or tell
the player what they would give up. A setting nobody set is at its default, and the line says whose.

The order is the whole story: defaults, then what the game keeps (`config list` shows the files in order),
then `autoexec.cfg`, then the command line. Later wins. So a value that comes back at every start is nearly
always in `autoexec.cfg`, and a change made to an earlier file does nothing.

## Change

1. **Know what they want.** Search for each setting; read its help and its range. Never guess a name.
2. **Look at what they have**: `config show`. Keep what they chose; change only what was asked for.
3. **Make the change**, then trace it. A change is done when the trace shows the new value in force.

```sh
<game's CLI> settings set fov 110
<game's CLI> settings reset fov                       # its default again
<game's CLI> config bind mouse2 "+jump"               # "" makes the key do nothing; --remove gives the default back
<game's CLI> config alias zoom "fov 30"
```

Each edits one line, and keeps every comment, key and unknown line. With `--file=duel` (or `--file=autoexec`) it
goes into that config instead, made when it is not there.

**The game is running?** It writes its config when it quits, over what you changed, so these refuse. Ask the
player to quit it, or give them the line to type in its console. `--file=` with a config of their own works
either way. Use `--while-running` only when they say so.

## A setup for an occasion

For "set me up for duels", make a config of its own, so their usual one stays:

1. `config show`, and ask only what you cannot find out (the mouse speed they like, the keys for weapons).
2. `settings set <name> <value> --file=duel` and `config bind <key> "<command>" --file=duel` for each.
3. `config try duel`: what changes, and under `Asked for, but without effect` what does not and why. Fix those.
4. Tell them: `cfg_load duel` in the console loads it for now. To have it at every start, either
   `config use duel` makes it their config, or `config alias f_start "cfg_load duel" --file=autoexec` loads it
   after everything else.

`config save <name>` keeps the config they have now under a name: do it before a big change.

## Put it back

Every change kept the file as it was: `<game's CLI> config backups`, then `config restore <id>`. Say so to the
player after a change, with the id from the answer's `backup`.

## Tell them

In their words: what the setting does (its help), what it was, what it is now, which file. Never JSON. When you
found a cause, name the file and the line. A server may hold some settings while they play on it, and says so in
its rules; no config changes that.
