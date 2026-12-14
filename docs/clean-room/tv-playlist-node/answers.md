# tv-playlist-node: answers

## 1
Configuration: the node's name on the hub and in its viewers' chat (the game gives a default); the
most game-window viewers over UDP (32; browsers are counted apart); the WebSocket viewers' TCP port
(0 none); the masters it is listed on (none: unlisted); a seed (1); a folder of playlist files to
browse (empty: none); demo sources (each fetched when first picked and kept in a cache folder) and
that cache folder; how often each source is listed again while running (0: only at start). The
running node keeps: the configuration, its UDP transport, the TV host, the WebSocket server and
whether it is open, the entry last said to be on the air (-1), the demo sources' hold, the sources
being watched (each: the source, its listing in progress, whether listing now, when the next listing
starts on the node's clock), and a log of operator lines, oldest first. (read)

## 2
The game opens the bytes as its recording player would (format read off the bytes, packed files
unpacked). It then walks a series entry by entry: each entry is scanned for its length, which is
summed; the first entry's game name and map are kept; stepping to the next entry may fail (the
measure fails) or say there is none (stop). The length in ms is the summed seconds times 1000,
truncated. A length of zero or less fails, saying the recording holds no frames and to record it
again or take it off the list. A failed open or scan fails with its reason. (read)

## 3
The file is read whole (failing, when it cannot open, with the path and a hint to name a text file of
recordings, one a line). For a shelf playlist, its head lines (title and description) are taken off
first by the engine's head reader. The text is parsed into lines by the engine's playlist parser (a
parse error is prefixed with the path). Each line's file, when relative, is beside the list file.
The playlist's entries are cleared, then for each line: the file is read whole; empty or missing,
the log gets "<path>, line <n>: <file> did not open; left out" and it is skipped. Else an entry: its
byte count, the SHA-256 in hex, its file name, the line's title. If any entry already in the node's
broadcast playlist, or in any shelf playlist (the first found, broadcast first), has the same hash,
its game, map and length are copied; else it is measured, and a failure logs "<path>, line <n>:
<name> cannot be played, left out: <reason>" and skips it. Unless the node's library already holds
that hash, a library file is added (hash, name, path, bytes, game). The log then gets "<k>. <title>
(<game>, <map>, <m:ss>)" with k counting from 1 and the length as minutes and two-digit seconds, and
the entry is appended. No entries left fails, saying the playlist names no recording that plays.
Reading the broadcast list replaces the node's playlist only on success. (read)

## 4
Every regular file ending in ".txt" in the folder, sorted by path; a folder that does not open fails
with a hint. The shelf is cleared. For each file: past the engine's most shelf playlists, it is left
out with a log line saying the node keeps at most that many; its id is the engine's id from the file
name, and an empty id or one already on the shelf is left out ("its name gives no id of its own;
rename it"); else the log gets "playlist <id>:" and the list is read as in answer 3 with its title
and description; a failure logs the reason with "; left out". A playlist with no title takes its id
as its title, and is added. An empty shelf at the end fails, saying the folder holds no playlist
that plays and how to write one (title:, description:, then a recording a line). (read)

## 5
For each source name: one that does not read as a demo source is logged ("not a demo source"
naming the three accepted forms: archive item, GitHub owner/repo, hub address) and skipped. Else a
listing starts with the hold's HTTP client on a monotonic clock in seconds from now, and is stepped
until done, sleeping 2 ms between steps; its lines go to the log. Not done: "<name>: <error>; left
out". No recordings: "<name>: no recording there; left out". Else "<name>: <count> recordings
(<title>)", the listing is added to the hold (an error there fails the whole call), and when
watching is wanted the source is added to the watch list. None listed fails, telling to check the
names and the network. (read)

## 6
Open the UDP transport on the bind address (failure fails). With a WebSocket port, listen on the
same host at that port (failure fails) and mark it open. Load the broadcast list when named, the
shelf folder when named, then set the hold's cache folder and list the sources when named, with
watching. Any failure fails. If no list, no shelf folder and no sources were named, fail, telling to
give a list, a folder of playlists or a source. Then start (answer 7) on the wall-clock ms given.
(read)

## 7
Keep the configuration. Take the node's playlist, library, shelf and set of remote (not yet
fetched) recordings aside, initialise the TV host on the transport with the most viewers and the
seed, then put the four back. Set the node's name and most viewers from the configuration; the
public protocol id is the game's protocol name, version 1. The playlist's epoch is the engine's
epoch for node clock 0 at the given wall-clock ms, so a node started again stands where it would
have stood. Hook the WebSocket server when open. With masters, list the host on them with listed
version 1 and the seed plus 1. (read)

## 8
Update the TV host at the time in microseconds; then the source refresh at that time in seconds;
then, when the node has remote recordings, step the hold. Then, where the playlist stands at the
time in ms: no entry, or the same entry as last said, ends the frame; else remember it and log "on
the air: <k>. <title>, <m:ss offset> of <m:ss length>". The refresh, only when its period is above
0, for each watched source: when not listing, its next time is set to now plus the period the first
time; before that time it waits; then a fresh listing starts and it is listing. A listing in
progress is stepped; not finished, it waits. Finished: not listing, next time now plus the period;
not done logs "<name>: listed again, <error>; kept as it was"; else the listing is added to the
hold (an error is logged prefixed with the name); new recordings added log "<name>: listed again,
<n> new recordings"; the listing is cleared (its recordings live on in the hold). Nothing is ever
taken away. (read)

## 9
Status: "tv: a playlist of <n>", then ", <m> to browse" with a shelf, then with remote recordings ",
<fetched> of <remote> fetched (<KiB> KiB)" (bytes over 1024, whole), then with an entry on the air
", on the air <k>. <title>", then ", viewers <count>, sent <KiB> KiB". Close: unlist from the
masters at the time, close the WebSocket server when open, close the transport. (read)
