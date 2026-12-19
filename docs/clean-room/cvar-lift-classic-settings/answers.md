# cvar-lift-classic-settings: answers

## 1
(a) Only Quake II registers these four settings; no other game has them, under any spelling. (read)
Names and defaults (seen): "logfile" 0, "logfile_flush" 0, "logfile_name" "console", "logfile_prefix" "[%Y-%m-%d %H:%M] ". (read)
"logfile" and "logfile_flush" take whole numbers 0 to 9; all four are kept in the player's settings. (read)
(b) A change applies at once: the reference compares the four values with the file it holds each time a console line is printed, so the next printed line opens, reopens or closes the file. (read)
A change of mode, of name, of flush mode or of the folder reopens the file; going from on to 0 closes it. (read)
(c) The reference does no file work of its own: it hands the open file, the write, the flush and the prefix to the engine's existing server console log (the same one the server's own console log setting uses), which the implementer may read directly since it is MPL. Everything below about the file itself is that engine piece's behaviour as the reference calls it. (read)
Folder: a folder named "logs" (seen) under the first folder of the game's search path, or under the current folder when there is none; it is created when missing. (read)
File name: the "logfile_name" value with ".log" added (seen). (read)
Mode 1 empties the file when it opens (no numbered names); 2 and up add to its end. (read)
Flushing: 0 leaves it to the C library's own buffering (flushed when its buffer fills and when the file closes); 1 flushes after every line; 2 and up turn buffering off. (read)
Opening prints "Logging console to <path>" (printed). A failed open prints "Couldn't open <path> for logging." (printed) and the log stays off until a setting changes. (read)
Closing writes "Closing console log." (printed) into the old file before it closes. (read)
The prefix is passed as written to the engine's log writer for every line, together with the line's kind, which the reference always gives as the plain (normal) kind; what "<?>" and "@" print is therefore the engine log writer's own rule. (read)
The reference strips no colour codes or other characters before handing a line over, adds no size limit, and splits nothing itself: a printed text holding several line breaks is handed over line by line, each with its own prefix. (read)
Lines printed before the setting was read (at start) are not kept and never reach the file. (read)
Loading another game while the window runs turns the log off (the setting is gone with Quake II's layer). (read)
On a Quake II server config, the same spellings are read as the engine's server console log settings ("logfile" as "con_logfile", "logfile_prefix" as "con_logfile_prefix") (seen); that is the server side, apart from the client settings above. (read)

## 2
(a) Only Quake II registers "com_completion_mode" and "com_completion_treshold" (seen). (read)
Defaults: mode 1 (0 to 2); threshold 50, no less than 0. (read)
(b) Both are bound straight to the engine console view's existing list mode and its ask-first threshold, so a change applies at the next Tab. (read)
(c) The reference adds no behaviour of its own: what "asks first" looks like, what is completed, the common prefix, the columns, the order, mode 2's headings, a second Tab and a single match are all the engine console view's own behaviour, which the implementer may read directly. (read)

## 3
(a) "cl_chat_filter" (seen) is registered once in the classic layer, so Quake, QuakeWorld, Quake II and Quake III share it with one meaning and default (0). (read)
It acts only on lines that arrive at the chat print level (the server's chat level); other printed lines are untouched. (read)
On such a line it cuts the text at the first line break, then drops every character whose value with the top bit cleared is below 32 or is 127; so control codes go, and so do the high half's characters whose low seven bits are control codes; the rest of the high half (coloured letters) stays. (read)
It applies to every chat-level line alike: the player's own lines echoed back by the server, team lines and private lines, since the reference does not tell them apart for this setting. (read)
(b) At once, on the next line. (read)

## 4
(a) "cl_chat_notify" (seen), classic layer, every classic game, default 1. (read)
0 keeps chat-level lines out of the notify lines drawn at the top of the screen while the console is closed; the lines still go into the console's own scrollback. (read)
The chat sound is not tied to it: it still plays. (read)
(b) At once, for the next line. (read)

## 5
(a) "msg_filter" (seen), classic layer, every classic game, default 0, values 0 to 3. (read)
A line's kind is told from its text, and only for lines at the chat print level: a line beginning with the speaker's name followed by ": " is to everyone; a name in round brackets followed by ": " is a team line; a line whose speaker is a spectator, or that begins with "[SPEC] " and a name and ": ", is a spectator's line; anything else counts as other and is never hidden. (read)
1 hides lines to everyone and spectators' lines; 2 hides team lines; 3 both. (read)
A hidden line is dropped before it is shown or kept anywhere on the client: not in the console, not in the notify lines, not in the chat lines on screen, not in the console log file. (derived)
A demo being recorded keeps what the server sent, so the filter does not change a recording. (derived)
A server's own messages (not at the chat level, or not shaped as a speaker's line) are never hidden. (read)
(b) At once, for the next line. (read)

## 6
(a) "con_highlight" (seen), default 0, values 0 to 3, and "con_highlight_mark" (seen), default empty, classic layer, every classic game. (read)
"Names you": the player's current name as set, compared case-sensitively as any substring, found at the line's third character or later (so a line that only begins with the name, such as the player's own line, is not matched by its first two characters). Colour codes are not removed from either side before the comparison. (read)
It looks at every printed line, at any print level, and is applied before the chat filter of answer 3. (read)
2 and 3 put the mark at the very start of the whole line, with no space added; the mark is exactly the "con_highlight_mark" text. (read)
1 makes no visible difference in the reference (the console draws one colour), so 3 looks like 2. (read)
(b) At once, for the next line. (read)

## 7
(a) The classic layer's "con_timestamps" (seen): 0 none (default), 1 hours and minutes, 2 seconds too. (read)
Form: the local clock (the computer's time, not the game's), the hour as a number padded with a space to two places, a colon, the minutes as two digits, then one space, with no brackets; 2 adds a colon and two-digit seconds before that space, but only while the player watches as a spectator or while the server's "status" (seen) server info says "standby"; otherwise 2 prints as 1. (read)
The stamp goes before chat-level lines only. (read)
Quake II's own "con_timestamps" (seen) is that game's own meaning: it stamps every console line, using the engine console view's stamp pattern "con_timestampsformat" (seen); that is the engine console view's behaviour. (read)
"con_timeformat" (seen) is only named as related to it; the reference gives it no part in either meaning. (read)
(b) At once, for the next line. (read)

## 8
(a) "scr_chathud" (seen), classic layer, every classic game: 0 off (default), 1 each line in its own colour, 2 every line in a light green (red 0.45, green 1, blue 0.45). (read)
"scr_chathud_lines" (seen): 1 to 32, default 4. "scr_chathud_time" (seen): seconds; a line holds for that time less one second, then fades over the last second; 0 never fades, lines leave only when pushed off by new ones. (read)
It keeps chat-level lines only, not other server messages. (read)
It is the HUD's "chat" element: anchored at the bottom left, its top at 0.4 of the screen's height up from the bottom, a feed 520 units wide at a text size of 16, sharing the HUD's scale. Wrapping and whether a wrapped piece counts as a line are the engine HUD feed's own behaviour. (read)
It stays on screen when the HUD is hidden by the largest view size and for a free-flying spectator. (read)
Quake II alone also has "scr_chathud_x" and "scr_chathud_y" (seen), defaults 8 and -64, in the game's 2D pixels times its own screen scale: a negative y places the lines' foot that far up from the bottom, 0 or more places their top that far down from the top; under Quake II's own status bar the lines are drawn in the game's own letters there. (read)
The "clearchathud" (seen) command empties it. (read)
Lines reach it the same way in a demo as in a live game, so it shows in demos. (read)
Whether it hides while the console, a menu or the scoreboard is up: open.
(b) At once. (read)

## 9
(a) "demo_clock" (seen), spelled "cl_democlock" (seen) in Quake and QuakeWorld as a synonym. (read)
Printed form: hours, minutes and seconds, each two digits, colons between ("00:03:41"), hours taken modulo 100; whole seconds only. (read)
1 is the time on the demo's own timeline since it began; 2 is the game time the recording itself carries (the server's game clock at each recorded frame), for every game's demos. (read)
Paused playback does not advance the timeline, so paused time is not counted. (derived)
Placed at the left edge of the screen's safe area, two caption lines above the demo play bar, in the HUD's caption letters with a shadow. (read)
There is no "demo_clock_x" or "demo_clock_y" any more: they were dropped earlier this round. (read)
Quake II's "scr_demobar" (seen) value 2 also turns the clock on. (read)
(b) At once. (read)

## 10
(a) "demo_keys" (seen), every classic game, default 0. (read)
The keys are read once per demo: from the recording's own keys track, or from a player's own recording's commands. (read)
With none it prints "This recording keeps no player's keys: only a player's own recording and a server's recording with sv_demo_inputs 1 have them." (printed) and draws nothing. (read)
Placed at the left of the safe area, 5.6 times one and a half caption lines' height (caption size times 1.6) above the top of the HUD. (read)
It shows the player being watched and follows the view when it moves to another player. (read)
(b) At once. (read)

## 11
(a) "m_grab" (seen) is registered for every game, default 1, values 0 to 2; 0 takes the mouse only in fullscreen, 1 and 2 take it alike (also in a window). (read)
Spellings: Quake's "in_grab_windowed_mouse" (seen) and Quake II's "in_grab" (seen) are synonyms with the same values; no game gives 2 a meaning of its own. (read)
Quake II also maps its "in_mouse_release" (seen) to "m_release" (seen), and its "in_enable" (seen) 0 means the mouse is never taken. (read)
"m_release" (seen), every shooter, default 7, is a set of bits saying when a taken mouse is let go: 1 while the console is open, 2 while a menu is open (the pointer then hovers and clicks), 4 while a demo's play bar is up. This holds for every "m_grab" value. (read)
When the mouse cannot be taken it prints "The mouse could not be taken, so it does not turn the view." (printed) (read)
(b) At once. (read)

## 12
(a) "s_acoustics" (seen) is one of classic enhance's on/off settings, on by default, kept in the player's settings; it is registered once by classic enhance's picture settings and once more, as the same setting, by the menu that shows it. (read)
It is only a switch on the room effect: while on and a map is loaded, the room around the listener is probed from the map every quarter second and the sound glides to each new room over 0.4 s; off (or no map), the sound glides back to dry once. (read)
"r_enhance" (seen) 0 turns it off together with every other classic enhance switch, keeping the switch's own value for when enhance is on again. (read)
It works in every classic game (Quake, QuakeWorld, Quake II, Quake III, Team Arena). (read)
Whether classic mode ("vid_classic", seen) or "r_quality" (seen) 0 holds it: open.
(b) At once, at the next probe. (read)

## 13
(a) "s_hrtf" (seen), classic layer, every classic game, default 0, values 0 to 2, not kept in the player's settings; Quake II's "al_hrtf" (seen) is a synonym. (read)
1 "as the device chooses": the reference has no way to ask the device about headphones, so 1 behaves as off. 2 turns on the two-ear (binaural) mixing. (read)
(b) At once: the mix is told only when the on/off answer changes, with no sound restart. (read)

## 14
(a) "s_swapstereo" (seen), classic layer, every classic game, default 0, kept in the player's settings. (read)
It swaps the left and right channels of the whole mix at its output, after the room effect and after the two-ear mixing, so it covers everything the game plays through that mix, music and menu sounds included. (derived)
(b) At once: the mix is told only when the value changes. (read)

## 15
(a) The web download settings are registered in the classic layer, so every classic game that joins servers has them; Quake II's spellings are synonyms: "cl_http_downloads" for "cl_http", "cl_http_blocking_timeout" for "cl_http_timeout", "cl_http_default_url" for "cl_http_url", "cl_http_max_connections" for "cl_http_maxconnections" (seen). (read)
(b) All of them except "cl_http_timeout" are read when the player connects; a change applies from the next connect. (read)
"cl_http_timeout" (seen) is not a download setting at all: it is how many seconds of silence the server browser waits before giving up on a web list of servers (15 when no game has it, never below 1), read each time the list is refreshed. The help is right and the name is historical. (read)
The server's address: a Quake II server names it in its answer to the connect request as " dlserver=" and an address (seen); a QuakeWorld server of ours puts it in its server info as "*dlserver" (seen). With none, "cl_http_url" is used. (read)
An address that is not "http://" or "https://" or a code-hosting repository's address is ignored with "[HTTP] Ignoring download server URL with non-HTTP schema." (printed); one of 512 characters or more with "[HTTP] Ignoring oversize download server URL." (printed); an accepted one prints "[HTTP] Download server at <url>" (printed). (read)
Downloads over the web are off with "cl_http" 0, with "allow_download" (seen) -1, or with no address. (read)
A file's address: the server's address, then the game folder (the mod being played, or the game's base folder such as "baseq2" or "id1" when none), a slash, and the file's path, escaped for the web; asked with the program's own agent name and a referrer naming the game's scheme and the server. The first file queued tells the server "download http" (seen) when the address is the server's own. (read)
File lists ("cl_http_filelists", seen): with the first file, "<game folder>.filelist" is asked; with each map, "<game folder>/maps/<map>.filelist" (seen). A list is plain text, one path a line (a trailing carriage return ignored); blank lines and lines of 64 characters or more are skipped, and so is a line with no extension. (read)
A line naming a pack (".pak" or ".pkz") is fetched before the rest and prints "[HTTP] Filelist is requesting a .<kind> file '<line>'" (printed); a pack's line must have no folder in it. (read)
Only these kinds are taken: bsp, dm2, ent, jpg, loc, md2, md3, ogg, pcx, png, sp2, tga, txt, wal, wav; any other prints "[HTTP] Illegal file type '<line>' in filelist." (printed). So a list cannot name another list: lists do not nest. (read)
A leading "@" means look for the file in the game folder only; "@" on a pack prints "[HTTP] '@' prefix used on a pak file '<line>' in filelist." (printed). (read)
Backslashes become slashes; a path that begins or ends with a character not allowed in names, holds ".." or "//", or (not being a pack) has no folder, prints "[HTTP] Illegal path '<line>' in filelist." (printed). Paths are lower-cased; paths under "save/", "music/" or "video/" are skipped quietly, as is a file the player already has. (read)
Packed copies: for the first file the reference also asks ".xz", ".zst", ".bz2" and ".gz" copies beside the plain one, then keeps asking the form that was found; a server may also pack as it sends (gzip, zstd, xz or bzip2, all offered). Either way the file is unpacked and checked by its format before it is kept. (read)
A file named with its SHA-256 by the server is kept only when it matches, else "[HTTP] <path> [checksum mismatch]" (printed) and it goes back to the game's own download. (read)
A cut-short fetch resumes from what it holds, up to three tries. (read)
Success prints "[HTTP] <path> [<size>, <speed>/sec] [<n> remaining files]" (printed), with " from <packing>" after the size when it came packed. (read)
Failure: a 404 from the server's address leaves that file lacking; any other status, a 404 from the player's own "cl_http_url", a name that does not resolve, a connection refused, an untrusted certificate or a failed secure handshake turns web downloads off until the next connect and hands every file not yet fetched back to the game's own download over its channel; each failure prints "[HTTP] <path> [<why>]" (printed) with the files left. (read)
"cl_http_maxconnections" (seen): how many fetches run at once, default 2, held to 1 to 4. (read)
"cl_http_maxrate" (seen): kB a second for all fetches together, shared evenly by those running, 0 no cap. "cl_http_maxsize" (seen): MB, default 512; a larger file is refused with "Maximum file size exceeded" (printed). (read)
"cl_http_proxy" (seen): host:port, used for every fetch. "cl_http_debug" (seen) 1 prints "[HTTP] Fetching <url>..." (printed) as each fetch starts. "cl_http_insecure" (seen) 1 leaves a secure address's certificate unchecked. (read)
An address holding "{server}" (seen) has the joined server's host put in its place, and a certificate fingerprint the server sends beside it ("*dlpin" in QuakeWorld, " dlpin=" in Quake II, 64 hex digits; seen) is the one certificate trusted for it; such a server's files are not asked in packed forms. (read)
Protocols: http and https. A listen server's own window never downloads this way. (read)

## 16
Every one of these settings is kept, when it is kept at all, in the player's ordinary settings; none is written by a game's save or into a file of its own. (read)
Where they land today: a setting registered in a game's own layer is written to that game's own settings file (its game folder's settings folder), while the classic and shared layers' settings go to the series' one settings file. So Quake II's "logfile", "logfile_flush", "logfile_name", "logfile_prefix", "com_completion_mode", "com_completion_treshold", "scr_chathud_x" and "scr_chathud_y" (seen) sit in Quake II's own file today; moving them to the engine moves them to the series' file, and a value left in Quake II's own file would still be read there when Quake II loads (that file is read after the series' one). (derived)
"s_hrtf" is not kept at all (it is not marked to be saved). (read)
A player's per-game config (the one saved by "cfg_save_game", seen) holds whatever the player changed while that game was loaded, of every layer, and is unaffected by which layer registers a setting. (read)

## 17
Quake II's own menu: the "more" page under its downloads page has a row "HTTP downloads" (seen) that turns "cl_http" between off and on. (read)
Classic enhance's options page lists "s_acoustics" in its "SOUND" (seen) group as the row "ROOM ACOUSTICS" (seen), switching on and off, with the hint "Sounds echo by the room they are in. Off: dry sound." (seen). (read)
The server browser uses "cl_http_timeout" (answer 15) but shows no row for it. (read)
None of the other settings appears on a menu page in any game. (read)
