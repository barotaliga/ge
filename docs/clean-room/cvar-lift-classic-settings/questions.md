# cvar-lift-classic-settings: questions

Context: the engine (MPL) takes over 26 player settings that today are registered in the classic
layer or one game's layer of our own GPL tree. "The reference" here is that GPL code in this
repository: the classic layer and the game modules that register, read and act on each setting
below (the reader finds them; the implementer will not open them). The player-facing help each
setting has today is known (from the player's manual) and is restated briefly so the answer can
add only what the help leaves out. Answer behaviour a player can see or a config can rely on:
defaults, ranges, what each value does, when a change takes effect, edge cases. Name only what a
player sees (a setting, a command, a printed line, a file name), marked (seen) or (printed).

For every setting, please also say: (a) which games read it (Quake, QuakeWorld, Quake II,
Quake III, Team Arena) and whether any game uses a different default, spelling or meaning there;
(b) whether a change applies at once or only on the next map, connect, restart or file open;
(c) any other setting or command it depends on.

## Console log file

1. "logfile" (0 none, 1 a new file each time it opens, 2+ appended), "logfile_name" (default
   "console", ".log" added, in a logs folder beside the settings), "logfile_flush" (0 now and
   then, 1 each line, 2+ nothing held back), "logfile_prefix" (time pattern; "<?>" the line's
   kind, "@" the seconds). Questions: which folder exactly; what "a new file each time it opens"
   means (truncate, or a numbered name); when the file opens and closes (setting changed, name
   changed, quit); what the line kinds are that "<?>" prints and their letters or words; what "@"
   prints (seconds since what, how many decimals); are colour codes or non-printing characters
   stripped before writing; is a line split at line breaks with the prefix on each piece; how
   are lines printed before the setting was read (at startup) handled; what is printed in the
   console when the file cannot be opened; what "now and then" means for flushing; any limit on
   the file's size.

## Tab completion

2. "com_completion_mode" (0 one a line, 1 columns, 2 columns with commands, settings and aliases
   apart) and "com_completion_treshold" (default 50: how many matches before it asks first).
   Questions: what "asks first" looks like and how the player answers it (keys, wording
   printed); what is completed (commands, settings, aliases, a command's arguments such as map
   names or file names); how the common prefix is filled in; how column widths are chosen (the
   console's width, the longest match); the order matches are listed in; what mode 2's group
   headings look like (printed); does a second Tab press differ from the first; what happens with
   one match (a space added?).

## Chat lines

3. "cl_chat_filter" (cut at the first line break, letters that do not print removed). Which
   characters count as not printing (control codes, the high half of the character set, colour
   codes); is it applied to the player's own lines too; to team lines and private messages?
4. "cl_chat_notify" (chat also in the messages at the top). Does 0 also keep chat out of the
   console's notify area while the console is closed; is the chat sound still played?
5. "msg_filter" (0 none, 1 lines to everyone and spectators' lines, 2 team lines, 3 both). How
   is a line's kind told (by the message type from the server, by a prefix in its text); does it
   hide the line from the console too, from the log file, from demos being recorded; are a
   server's own messages ever hidden?
6. "con_highlight" (0 none, 1 drawn plain, 2 begun with "con_highlight_mark", 3 both) and
   "con_highlight_mark". What "names you" means exactly: the player's name as typed, without
   colour codes, case-insensitive, whole word or any substring; is the player's own line
   excluded; what "drawn plain" means (colour removed, another colour); where the mark goes
   (before the speaker's name or before the whole line, with a space?).
7. "con_timestamps" (classic layer: 0 none, 1 hours and minutes, 2 seconds too while watching or
   before the match; Quake II's own: every console line, as "con_timestampsformat" writes it).
   The exact printed form of 1 and 2 (brackets, separator, trailing space); local clock or game
   clock; which lines get it in each meaning (chat only, or every line); what "con_timeformat"
   does beside it.
8. "scr_chathud" (0 off, 1 plain colour, 2 alternate colour), "scr_chathud_lines" (1..32, default
   4), "scr_chathud_time" (0 until pushed off, else seconds, fading over the last one), and its
   place "scr_chathud_x"/"scr_chathud_y". Questions: which lines it keeps (chat only, or also
   server messages); how a long line is wrapped and whether a wrapped piece counts as one of the
   lines, its place's units and default (lower left, how far from the edges, in what units),
   does it hide while the console or a menu is up, or while the scoreboard shows; does it show in
   demos; its text size relative to the console's.

## Demos, mouse and sound

9. "demo_clock" (0 none, 1 time since the demo began, 2 the recording's own clock), spelled
   "cl_democlock" in Quake and QuakeWorld, with "demo_clock_x"/"demo_clock_y". The printed form
   (minutes:seconds, hours, tenths); what "the recording's own clock" is for each game's demos
   (game time, the match clock, wall time of recording); does it count paused time; its default
   place and units.
10. "demo_keys" (0 hidden, 1 the watched player's keys when the recording keeps them). Anything
    beyond what the engine's keys overlay already draws: where it is placed by default, whether
    it follows the watched player when the view switches players, what shows for a recording
    without keys (nothing, or a printed note).
11. "m_grab" (1 the game takes the mouse in a window, 0 only fullscreen; 2 is said to be "as 1"),
    spelled "in_grab_windowed_mouse" in Quake and QuakeWorld and "in_grab" in Quake II, related
    to "m_release". Does any value differ between games (Quake II's own 2, for example: grab
    only while playing, free in menus and the console); is the mouse ever released while the
    console or a menu is open in each value; what "m_release" does.
12. "s_acoustics" (rooms echo; on by default; registered in two layers with the same meaning).
    Is it anything more than a switch on the room effect; does it apply at once?
13. "s_hrtf" (0 off, 1 as the device chooses, 2 on), spelled "al_hrtf" in Quake II. What "as
    the device chooses" decides by (the device's name, the platform's report of headphones),
    does a change apply at once or restart the sound.
14. "s_swapstereo" (left and right swapped). Is it applied after the room effect and HRTF or
    before; does it affect music and the menus' sounds too?

## Web downloads

15. "cl_http" (fetch files from the web address a server names; spelled "cl_http_downloads" in
    Quake II), "cl_http_filelists", "cl_http_maxrate" (kB a second, all together, 0 no limit),
    "cl_http_maxsize" (MB, default 512), "cl_http_proxy" (host:port), "cl_http_timeout" (seconds,
    default 15; spelled "cl_http_blocking_timeout" in Quake II; the help says "a web list of
    servers" while its name says downloads: which is it?), "cl_http_url" (the player's own
    address when the server names none; spelled "cl_http_default_url"). Questions: how a server
    names its web address (a setting the server sends, its name as seen); how a file's address
    is formed from it (game folder, path); what a file list is (its format as a player or server
    admin writes it, which lines it may hold, how deep lists may nest); what happens on a failed
    web fetch (fall back to the server's own download?); how many fetches at once (the related
    "cl_http_maxconnections"); "cl_http_debug" and "cl_http_insecure" (what each does); which
    protocols (http, https); what is printed while fetching and on failure.

## Everything else

16. Is any of these settings stored in a different file from the player's main settings, or
    written by a game's own save, so that moving it to the engine would change where it is kept?
17. Do any of these settings appear on a menu page (which page, which row's words, which
    values the row cycles through)?
