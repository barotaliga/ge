# tv-playlist-viewer: answers

## 1
From the node: the broadcast's playlist (its epoch placed on the viewer's clock in ms), whether an
answer came, how many of the watch's playlist answers were taken; the shelf of named playlists,
whether it came, how many shelf answers were taken; which shelf playlist is the current one (-1 the
broadcast's). What plays: the entry playing (-1 none); the entry wanted (-1 none), from a time, or
at the broadcast's moment when "wanted live"; the entry being fetched (one at a time) and which
playlist it belongs to; whether a picked playlist reached its end. The order next and previous walk,
its seed (1 at first) and whether shuffled. A shared moment to open: a hash, a time, a shelf
playlist id, and whether the link asked for the Playlists page; whether the opening was decided. A
long playlist being listed: its shelf index (-1 none), the entry and time to open at or a hash, and
whether its get went out. The overlay: playlist panel open and its cursor; Playlists page open and
its cursor; the pointer as last seen (-1, -1); whether the button was down last frame; a pending
"true up the live moment"; and until when the strip shows. (read)

## 2
The current list is the picked shelf playlist's when its index is valid, else the broadcast's; the
count and entries are that list's. "On air" means the broadcast's list has entries. The viewer shows
recordings (rather than a live stream) unless nothing is on air and the shelf is empty. The
Playlists page's rows are the shelf's count plus one when on air (the broadcast first). (read)

## 3
A shared text sets the shelf id from the engine's share-list reader, sets "asked for the page" when
the text is exactly "playlists" or "#playlists", and reads a hash and time with the share parser; it
counts as a shared moment when any of the three is present. After the hello, the viewer sends the
node the ask for its playlist, then the ask for its shelf. (read)

## 4
The broadcast stands at the engine's playlist position of the broadcast list at the viewer's clock
in whole ms (seconds times 1000, truncated): an entry and an offset. The viewer is live when it plays
an entry, wants nothing, walks the broadcast (not a shelf playlist), the broadcast's entry is the one
playing, and the player's timeline is within 3 s of the broadcast's offset. (read)

## 5
Play entry e at time a: only when e is in the current list; it becomes wanted from max(a, 0), not
live, and the end flag clears. Go live: only when on air; drops any listing; if walking a shelf
playlist, returns to the broadcast's list (nothing playing, end flag cleared, a new order of the
broadcast's count with the current shuffle and seed, no entry pinned); then wants max(playing, 0),
from 0, live (the entry is named again from the broadcast when carried out). Skip by n: from the
wanted entry when one is wanted and not live, else from the playing one, the engine's order step by
n gives the entry to play from 0. Shuffle on or off: set it; turning it on moves the seed (seed times
1664525 plus 1013904223, 32-bit wrap), so each time is a new order; the order is rebuilt with the
playing entry pinned. Open shelf playlist i at entry e and time a, optionally by hash: only for a
valid i; walk it, nothing playing or wanted. If its entries are empty but it has an entries key,
list it first: remember i, max(e, 0), a and the hash, mark the get not sent, clear the order, stop.
Else no listing, a new order (no entry pinned); with a hash, the entry is the hash's index (0 when
not found, and then the time is 0); then play max(e, 0) at the time. (read)

## 6
The clock in ms is seconds times 1000 truncated. If the watch's playlist answer count changed: take
it, mark the answer, copy the list, and place its epoch: the offset the node reported plus the
lengths (never negative) of every entry before the reported entry; epoch = now minus that (minus 0
when the node reported no entry). When walking the broadcast, a playing entry past the new count
becomes none, and the order is rebuilt pinned on the playing entry. If the shelf answer count
changed: take it; remember the current and listing playlists' ids; take the new shelf, but a long
playlist whose entries were fetched keeps them when its id is found in the old shelf, its new
entries are empty, it has a key and the old key matches. The listing index and, while a list is
being fetched, the fetch's playlist are found again by id. If the current playlist moved or left, it
is found again by id; gone, nothing plays or is wanted; the order is rebuilt pinned on the playing
entry. Then the opening (answer 7). With nothing to show or not yet started, the step ends. Then
the long playlist steps (answer 8), the live true-up, and playing (answer 9). The true-up: when
pending, nothing is wanted, the player has no seek pending and its timeline is above 0, clear it;
if the broadcast is still on the playing entry and its offset is ahead of the timeline by more than
0.25 s and less than 60 s, ask the player to seek there. Before answer 9, a live want is renamed to
the broadcast's entry when the broadcast has one. (read)

## 7
Once both the list and the shelf have answered, once: a shared shelf id that names a shelf playlist
opens it at entry 0 at the shared time, by the shared hash; else a shared hash found in the
broadcast's list (and the page not asked for) plays that entry at the shared time; else on air goes
live; else, with a shelf, its first playlist opens at 0 and the page is shown. The page is shown too
when the link asked for it and the shelf is not empty. (read)

## 8
While a list is being fetched (the fetch marker) and the watch says its fetch is done: the marker
clears; the bytes, the "missing" flag (then reset) are taken and the watch's fetched bytes and done
flag cleared. If the fetch's playlist is still valid: it reads with the engine's entries reader
unless missing; read, its list is replaced. If that playlist is the one being listed, listing ends;
missing, unreadable or empty fails the step with a player line (the TV no longer has it, or it
cannot be read here) and a detail naming the playlist id and key; else it opens at the remembered
entry, time and hash. Then, when listing, the get is not sent yet and nothing is being fetched: the
viewer sends a get for its entries key, marks the list fetch for that playlist, notes the get sent,
says it is loading the playlist's title, and the step ends as "loading". (read)

## 9
Already playing: when the wanted entry is the playing one and a recording is active, ask the player
to seek to the broadcast's offset (live) or the wanted time; live also unpauses and sets speed 1;
the want clears. Fetched: when an entry fetch is done, it counts only if it was for the playlist
current now (else it is an old one, dropped); the bytes and missing flag are taken as in answer 8.
When it is the wanted entry: the want clears; missing fails with a line saying the TV no longer has
the title; the game opens the bytes as a recording named by the entry's title, refusing with a line
that it cannot be played here; else it becomes the active recording (paced, smoothed, keeping the
sound setting), the playback is begun (with no highlights if they cannot be read), the start time
is the wanted time or, live, the broadcast's offset now (speed 1, true-up pending); a start above
0.5 s asks a seek; playing entry and the panel cursor become it; the step reports "opened" (the game
then starts over as for any new recording). Asked for: when an entry is wanted and nothing is being
fetched, the viewer sends a get for its hash, notes the fetch and its playlist, says it is loading
the title, and reports "loading". (read)

## 10
Nothing when an entry is wanted or nothing plays. In a shelf playlist: when the end was already
reached, nothing; when the order's last is the playing entry, the end is reached and the Playlists
page shows with its cursor on that playlist's row; else skip by one. On the broadcast: the next
entry wraps after the last; it was live to the end when the broadcast is on this entry with less
than 1.5 s of it left, or already on the next with less than 1.5 s into it; then the next is wanted
from 0, live only if the broadcast is already on it; else skip by one. (read)

## 11
Nothing when there is nothing to show. A pointer move (x not negative and changed), the button, or
any key down keeps the strip for 4 s. A click is the button going down this frame. Keys by USB HID
usage. A (or a click on the Playlists button), with a shelf: toggles the page, closes the panel; an
opened page's cursor goes to the current playlist's row (or 0 on the broadcast). Else Escape closes
an open page. Else Tab (or the Playlist button), with entries: toggles the panel, closes the page;
opened, its cursor is the playing entry (or 0). Else Escape closes an open panel. With the page open
since last frame: Down and Up move its cursor within the rows; Enter or a click on a shown row
picks; a pick closes the page and either goes live (the broadcast row) or opens that shelf
playlist at 0; a click outside the page and the strip closes it when something plays or is wanted.
While the page is open the keys are its own (returns true). With no entries, false. Then: period
or Next skips on, comma or Prev back, S or Shuffle toggles shuffle, B or the live button goes live
when on air and not already live. With the panel open since last frame: Down, Up, Enter or a click
on a row as for the page, a pick plays that entry from 0 and closes it; a click outside panel and
strip closes it. Returns whether the panel was or is open. (read)

## 12
Scale s = clamp(height over 720, 0.6, 2.5); pad 10s; a button 30s tall. A button's width is its
label's advance in the UI font at 17s plus 20s. The strip: at (pad, pad), the width minus two pads,
30s plus 12s tall; buttons start 6s below its top; text baseline 21s below that. The live button at
the strip's left plus 6s, as wide as "BACK TO LIVE" when on air, else no width. From the strip's
right minus 6s leftward, each button then a 6s gap: PLAYLISTS (only with a shelf), PLAYLIST,
SHUFFLE, "NEXT >", "< PREV". The title runs from the live button's right plus 12s to the last
button's left minus 12s (6s gap plus 6s). Panel rows are 34s; rows shown = min(count, 12); the first
shown is clamp(cursor minus half the rows, 0, count minus rows). Panel width min(width minus two
pads, 820s); height 48s plus rows times row height plus 10s; centred across; top the larger of the
strip's bottom plus pad and the centre; rows begin 48s below its top. Page rows are 58s; rows shown
= the least of: the page rows, 8, and the whole part of (height minus strip bottom minus 3 pads minus
48s) over 58s, but at least 1. Its first shown, width, height and top follow the same rules with its cursor. (read)

## 13
Colours: ink white; dim white at 0.7; live red #e5322d; plate #0c1014 at 0.78; button white at
0.16; on #2f8fdd at 0.85; a panel #0c1014 at 0.92; the playing row's text #6cc4ff. A button: a
rounded rect (5s) and its label at 17s centred, baseline 21s below its top. Text that does not fit
loses characters from its end until it plus two dots fits, then gets the two dots. When the panel
and page are closed, the strip's time is over and something plays: only a badge, when on air: LIVE
on red or NOT LIVE on plate, as wide as its label plus 20s, at the live button's place. Otherwise
the strip (plate, rounded 8s); live button LIVE on red when live, BACK TO LIVE on button colour
otherwise (when on air); PREV, NEXT; SHUFFLE and PLAYLIST and PLAYLISTS on "on" colour when
active. The title (18s, at the baseline, trimmed to fit): for the wanted (else playing) entry, "n/count"
and two spaces and its title, prefixed by the shelf playlist's title and two spaces when in one, and
by "Loading " while wanted; or, while listing, "Loading" with the playlist's title and three dots.
The page: its rect rounded 10s; "Playlists" at 22s (16s in, 32s down); the hint "Up/Down  Enter
plays  A closes" at 15s right-aligned 16s in, 31s down, dim. Each shown row: the cursor row's inset
(2s) highlight white 0.16, a pointed row's 0.08, rounded 5s. At the right, 16s in and 24s down,
dim at 16s: the count with " recording"/" recordings" and, when the length is known, two spaces and
minutes:seconds (seconds two digits). Then 14s gap. The broadcast row starts with an ON AIR tag (13s
text, tag its advance plus 12s wide, 18s tall, 9s down, red, rounded 4s, text centred at 22.5s down)
then 10s gap; its title "The broadcast"; others their title; at 18s, 24s down, trimmed to fit, in the
playing colour when playing. Under it at 15s, 45s down, trimmed to fit to the row width minus 36s, dim:
"What everyone sees now, round and round" for the broadcast, else the playlist's description. The
panel (when open, the page closed): rounded 10s; its heading at 22s, the shelf playlist's title
trimmed to fit to the panel width minus 290s, or "Playlist"; hint "Up/Down  Enter plays  Tab closes". Each
row: the same highlights; baseline 23s down; the number (from 1) right-aligned at 44s in, dim, 17s;
from the right 16s in: the length when known (dim 16s) then 14s; the game and map joined by a space
(either alone if the other is empty) then 14s; on the broadcast's list the broadcast's entry gets an
ON AIR tag (8s down, text at 21.5s) then 14s; the title at 56s in, 17s, trimmed to fit, in the playing
colour for the playing entry. (read)

## 14
Nothing unless an entry plays in the current list and the recording is active. The engine's share
text of that entry at the player's timeline, prefixed by "list=" with the shelf playlist's id and an
ampersand when in a shelf playlist. (read)
