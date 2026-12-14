# tv-demo-sources: answers

## 1
Matching is on a lower-case copy; the source keeps the text as spelled. "hub:" then a web address:
spaces trimmed both ends and trailing slashes dropped; "http://" added when it has no scheme; it
must read as an HTTP address whose path is exactly "/". The item is the host; files lie under the
address plus "/"; the listing is the address plus "/v1/demos?per=500&page=" (the page number
appended); the browser page is the address plus "/demos". Archive forms: "archive:", or
"https://archive.org/details/", "https://archive.org/download/" and the same with http, followed by
the rest; trailing slashes dropped; the item is up to the first slash and the path after it (a file
or folder the source keeps to). The item must be non-empty and only letters, digits, underscore,
hyphen and dot. Files lie under "https://archive.org/download/<item>/"; the listing is
"https://archive.org/metadata/<item>"; the page "https://archive.org/details/<item>". GitHub forms:
"github:", "https://github.com/" or "http://github.com/" then owner/repo; optional "@ref" on the repo
or, in the page form, "tree/<ref>" after it; then an optional folder; a ".git" ending on the repo is
dropped; the ref defaults to HEAD; owner, repo and ref must be non-empty. Files lie under
"https://raw.githubusercontent.com/<owner>/<repo>/<ref>/<folder>/" (no folder part when none); the
listing is "https://api.github.com/repos/<owner>/<repo>/git/trees/<ref>:" plus the URL-escaped folder
and "/" (nothing when none) plus "?recursive=1"; the page "https://github.com/<owner>/<repo>/tree/
<ref>" plus "/<folder>" when one; the item is owner/repo. Anything else is not a source. (read)

## 2
A name's ending is the text after its last dot, lower case, but only when the dot comes after the
last slash; else none. A recording is a name whose ending is in the game's list (one game lists:
dem, qwd, mvd, dz, dm2, mvd2, dm_66, dm_67, dm_68, ged, geds). A listing holds at most 100000
recordings; at the first one past that it says once that the rest are passed over (naming the
source and the number). A recording without a key gets the SHA-256 in hex of the source's name as
spelled, a newline, and the recording's path, so it is the same every run and a shared link keeps
working. (read)

## 3
Starting resets the listing, keeps the source and options (the HTTP options; the most archives a
crowd may have before small ones are taken whole, 64; the small size, 4 MiB; the largest directory
read, 64 MiB), marks it running at stage 0, page 1, and asks the listing address (a hub's with "1"
appended) whole. A ranged ask sets the range and caps the answer at the larger of the range's size
and 64 MiB, so a server that sends the whole file is cut off. A step: not running means over; the
HTTP step not finished means not over. At stage 0, an answer not done or not status 200 fails
("its listing (<address>) did not come:" and the error or status text). A hub's page is read
(answer 6); with pages left and fewer than the most recordings, the next page is asked and the step
is not over; else done. An archive item's metadata or a repository's tree is read (answers 4, 5),
then the first archive is opened (answer 8). Later stages are archive answers. The step is over
when the state is no longer running. A failure keeps its reason. (read)

## 4
The JSON is read flat (a parse failure fails with "the item's metadata does not read:" and why).
The title is the "metadata.title" value, else the item. The kept path is the source's path, lower
case. Files "files.<i>" are walked from 0 until one has no name; any file at all must exist, else
fail saying the item has no files. A file is skipped when a kept path is set and its lower-case path
is neither it nor under it. Its size is "files.<i>.size" read as an unsigned decimal (0 when
missing). Each is taken with its URL being the files address plus the URL-escaped path (slashes
kept): an ending of zip or the game's packed kinds is an archive (path, URL, size, and whether zip), and
otherwise a recording name becomes a recording (path, URL, size); else nothing. Then the archives are
sorted (answer 7). (read)

## 5
The JSON is read flat (a failure fails with "the repository's listing does not read:"). A true
"truncated" says GitHub cut the listing short. The title is the item. Entries "tree.<i>" from 0
until one has no path; only type "blob"; size the number (never below 0). Each is taken as in
answer 4, then the archives are sorted. (read)

## 6
The JSON is read flat (failure: "the hub's demo list does not read:"). No "pages" fails, asking
whether it is a hub with an archive. Pages = max(that number, 1). The title is the item plus
"'s demos". Entries "demos.<i>" from 0 until one has no sha256. Skipped unless kind is "demo", the
hash is 64 characters and the file starts with "/" (a run plays in no TV). The server name, or
"unnamed server", with slashes made hyphens. The start (seconds since 1970, 0 when missing) in UTC
as "YYYY-MM-DD HHMM", then a space and the mode, a space and the map, each when not empty; slashes
made hyphens. The path is "<server>/<that>.ged"; the URL the files address plus the file without its
leading slash; bytes the size (never below 0); the key is the hash, and the fetched bytes are checked
against it. (read)

## 7
A crowd is more archives than the option allows. Archives of size 0 are skipped. In a crowd, one
smaller than the small size is not opened: if it is of a packed kind the recording player opens
whole, it becomes a recording (path, URL, size); a small zip is dropped. All others are kept to be
opened, in the order found. (read)

## 8
Archives are opened one at a time; with none left the listing is done. A zip: its tail is the last
min(size, 65557) bytes, asked as a range; then the end record (answer 9) gives the directory's place
and count; a directory larger than the most allowed passes the archive over; else its range is
asked. A game's packed kind: its first 12 bytes are asked; the game's head reader gives the
directory's offset and entry count (or why not); a directory offset at or past the size, or a
directory (size minus offset) larger than the most, passes it over; else the range from the offset
to the end is asked, and the game's directory reader gives entries (name, kind, data offset, packed
size, size, a middle number, a check). Entries whose kind the game marks as not a file, or whose
name is not a recording, or whose packed size is 0 are skipped; each other becomes a recording at
"<archive path>/<name>", the archive's URL, the range from its data offset for its packed size, its
pack kind and numbers, bytes its size. The piece used from a ranged answer starts at the asked
offset minus the answer's offset (empty when outside), so a server that sent the whole file still
works. An answer not done or not status 200 or 206, or any read failure, says "<source>: <path> is
passed over: <why>" and moves on to the next archive. (read)

## 9
The end record: from the tail's last 22 bytes backward, the first place holding the little-endian
signature 0x06054b50; there the count is the 16-bit value at +10, the directory size the 32-bit value
at +12 and its offset the 32-bit at +16; it is good only when offset plus size is within the
archive. No signature (or a tail under 22 bytes) is no zip directory. The directory: for each of the
count entries, 46 bytes must remain and start with 0x02014b50, else "damaged at entry <i>". Method
at +10, CRC at +16, packed at +20, size at +24, name length at +28, extra at +30, comment at +32,
local header offset at +42. The name must fit ("runs past its end"); backslashes become slashes; the
walk moves 46 plus the three lengths. Skipped: empty names, names ending in a slash, non-recordings,
a packed size of 0xFFFFFFFF, or local offset plus 30 plus the name length plus packed past the
archive. Each other is a recording "<archive path>/<name>" at the archive's URL, from the local
offset to min(local plus 30 plus name length plus packed plus 1023, size minus 1) (slack for the
local header's extra field), pack zip, bytes its size, key made as in answer 2. (read)

## 10
Recordings are grouped by folder (the path up to its last slash, empty at the top), folders sorted
by name, each folder's recordings sorted by path. A folder of more than the engine's most a
playlist holds is cut into parts (ceiling of count over that most). Stop once the shelf's most is
reached. Each part: title the folder's last part (the source's title for the top), with " (<k> of
<n>)" when cut; description the source's title, plus ": <folder>" when not the top. The id is the
engine's playlist id of "<item lower case>-<folder or 'all'>.x", plus "-<k>" when cut; made unique
against the ids taken by adding "-2", "-3"... and then added to the taken list. Entries: key as the
hash, the name after the last slash, the bytes. (read)

## 11
Starting keeps the recording, marks running, and asks its URL with the range from its start (0 when
whole) to its end. A step: not done or not 200/206 fails with the error or status text. For a zip
entry at its first stage: if the answer starts with the local header (0x04034b50) and the data
(30 plus the 16-bit name length at +26 plus extra at +28, plus packed) runs past what came, it asks
again exactly for the data (from start plus that offset, packed bytes), keeping the first 30 header
bytes; at that second stage the header's two lengths are zeroed, the data appended, and that is
unpacked. Unpacking: whole files are taken as they are; otherwise the piece from the recording's
start (failing when the answer does not hold it); a game's packed entry needs the packed bytes
("short") and is written back by the game's entry reader; a zip entry needs its local header where
the directory says, and its data within the answer, then is inflated and CRC-checked by the
engine's zip unpacker. When the key is a checked hash, a mismatch of the fetched bytes' SHA-256
fails ("not the one the hub listed"). (read)

## 12
The cache folder is made (failure: it cannot be made, give a folder). The source's own shelf ids
(remembered by the source's name) are not counted as taken; every other id on the node's shelf is.
Playlists are made (answer 10). The count of new recordings is reset; each recording's key joins the
node's remote set and, when new to the hold, is kept and counted. For each playlist: one with the
same id already on the shelf whose entry count and entries bytes are equal is skipped (the same as
before); a new one past the shelf's most is logged as left out. A playlist longer than the engine's
inline limit has its entries bytes written to "<cache>/<sha256 of those bytes>.list" (written to a
".part" file then renamed; a failure fails the call), any library file of that key removed, and the
file held in the library (not listed) under that key, named "<id>.list", so a changed list is a new
file. The log gets "playlist <id>: <title>, <n> recording(s) from <source>" plus " (renewed)" when
it was there. A renewed one replaces the old in place; a new one is remembered as the source's and
appended. A playlist the source no longer has stays. (read)

## 13
For each key the node's viewers want: unknown to the hold, it is marked unfetched (missing); if a
file named by the key is in the cache, it is held in the library (not listed) with the recording's
file name and size; else, unless being fetched or queued, it is queued. The wanted set is cleared.
Fetches start from the queue's front while fewer than 4 run. Each running fetch is stepped; when
over, done and written to the cache (".part" then rename), it is held, the counts of fetched and
bytes grow, and the log says "fetched <path> (<KiB> KiB)"; otherwise it is marked unfetched, the
failed count grows, and the log says "<path> did not come:" with the error, or that the cache cannot
be written. Finished fetches are removed. (read)
