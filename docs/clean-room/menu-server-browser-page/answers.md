# menu-server-browser-page: answers

## 1
The game hands the page: its server query (the status protocol it speaks, with the protocol number
the community masters are asked for and the listing protocol of the rendezvous's directory; with no
status protocol the page has nothing to ask); the forwarders' route query (how a forwarder is asked
for the servers it reaches, and how a server's answer is told to be a forwarder); the masters its
install lists (host:port words), asked beside the player's; the LAN ports a broadcast goes to (first
and last, 27500 to 27505 by default); the port a master listens on when its address names none
(27000 by default); the player's folder for the game (where the caches are kept; none means nothing
is kept); a reader that returns a file's text by its name in the game's files (for one open's file
sources); and, for labs, a transport for the list, one for the rendezvous's list and one for the
forwarders, in place of the page's own sockets. A game may also replace the sort with its own
one-column sort setting and the asking pace with its own pace setting (answer 13); both start
switched off. (read)

## 2
All archived. Booleans unless said.
sb_lan, default 1, help "Whether JOIN A GAME looks for servers on the LAN, by a broadcast.", values
"0: no; 1: yes (the default)", related sb_masters.
sb_masters, text, default empty, help "The masters JOIN A GAME asks for their servers, beside those
the loaded game's own server lists name.", values "\"\": none of your own (the default); TEXT:
host:port words with spaces between", related "sb_servers sb_mastercache".
sb_hubmasters, text, default empty, help "The community masters JOIN A GAME asks: the ones our own
servers announce themselves to (sv_master), a hub's.", values "\"\": none (the default); TEXT:
host:port words with spaces between (port 27900 when none is given)", related "sv_master
sb_mastercache".
sb_rendezvous, text, default empty, help "The rendezvous whose list JOIN A GAME reads: the matches
our own servers and windows list there (sv_visibility listed), even behind a home router.", values
"\"\": none (the default); TEXT: host:port (port 3478 when none is given)", related "sb_masters
sv_visibility".
sb_servers, text, default empty, help "The servers JOIN A GAME always asks, your favourites.",
values "\"\": none (the default); TEXT: host:port words with spaces between", related sb_masters.
sb_hidefull, default 0, help "Whether JOIN A GAME hides the servers with every slot taken (F).",
values "0: shows them (the default); 1: hides them", related sb_hideempty.
sb_hideempty, default 0, help "Whether JOIN A GAME hides the servers nobody is playing on (E).",
values "0: shows them (the default); 1: hides them", related "sb_hidenotempty sb_hidefull".
sb_mode, text, default empty, help "The one mode JOIN A GAME shows (M steps through those the
servers name).", values "\"\": every mode (the default); TEXT: a mode, such as ffa, team, duel or
coop", related sb_info_filter.
sb_maxping, integer 0 to 999, default 0, help "The highest ping JOIN A GAME shows, in milliseconds
(P).", values "0: any ping (the default); 1-999: hide servers slower than this", related
sb_showping. (read)

## 2 (continued)
sb_hidenotempty, default 0, help "Whether JOIN A GAME hides the servers somebody is on.", values "0:
shows them (the default); 1: only the empty servers are listed", related "sb_hidedead
sb_showplayers".
sb_hidedead, default 1, help "Whether JOIN A GAME hides the servers that didn't answer.", values "0:
lists them with no ping; 1: hides them (the default)", related "sb_hideempty sb_hidefull".
sb_hidehighping, default 0, help "Whether JOIN A GAME hides the servers above sb_pinglimit.", values
"0: shows them (the default); 1: hides them".
sb_pinglimit, integer 0 to 999, default 80, help "The ping above which sb_hidehighping hides a
server, in milliseconds.", values "80: the default; 0-999: that many milliseconds".
sb_info_filter, text, default empty, help "Words on the servers' own settings that show or hide them
in JOIN A GAME.", values "\"\": every server (the default); TEXT: +key or -key words, each with
=pattern if you like, such as +map=dm or -*gamedir=fortress", related sb_mode. Its words are read by
the engine's info filter reader; the first word it cannot read is kept for the footer.
sb_showaddress default 0 (related "sb_showmap sb_showping"), sb_showping default 1 (related
sb_maxping), sb_showgamedir default 0 (related sb_showmap), sb_showmap default 1 (related
sb_showplayers), sb_showplayers default 1 (related "sb_hidenotempty sb_showping"), sb_showfraglimit
default 0 (related sb_showtimelimit), sb_showtimelimit default 0 (related sb_showfraglimit). Helps:
"Whether JOIN A GAME shows each server's address." / "...each server's ping." / "...the game folder
each server runs." / "...each server's map." / "...each server's players and slots." / "...each
server's frag limit." / "...each server's time limit." (the dots stand for "Whether JOIN A GAME
shows"). Values "0: no (the default); 1: yes" for the ones off by default and "0: no; 1: yes (the
default)" for the ones on.
sb_status, default 1, help "Whether JOIN A GAME shows the selected server's facts and players.",
values "0: no; 1: yes (the default)", related sb_liveupdate. (read)

## 2 (continued)
sb_sortservers, text, default "32", help "How JOIN A GAME sorts its servers: column codes, the first
that differs deciding.", values "\"\": the busy servers first; TEXT: codes 1 name, 2 address, 3
ping, 4 game, 5 map, 6 players, 7 frag limit, 8 time limit, m mode, s skill, a - before the ones to
sort high to low (32, the default: by ping, then address)", related sb_showping.
sb_inforetries, integer 1 to 10, default 3, help "How many times JOIN A GAME asks a server before
giving it up.", values "3: the default; 1-10: that many queries", related "sb_infotimeout
sb_infospersec".
sb_infotimeout, integer 100 to 10000, default 1000, help "How long JOIN A GAME waits for a server
before asking again.", values "1000: the default; 100-10000: that many milliseconds", related
sb_inforetries.
sb_infospersec, integer 10 to 1000, default 100, help "How many servers JOIN A GAME asks a second.",
values "100: the default; 10-1000: that many queries a second", related sb_inforetries.
sb_masterretries, integer 1 to 10, default 3, help "How many times JOIN A GAME asks a master for its
servers.", values "3: the default; 1-10: that many asks", related "sb_mastertimeout sb_masters".
sb_mastertimeout, integer 100 to 10000, default 1000, help "How long JOIN A GAME waits for a master
before asking again.", values "1000: the default; 100-10000: that many milliseconds", related
sb_masterretries.
sb_liveupdate, a number 0 to 60, default 2, help "How often JOIN A GAME asks the selected server
again, so its players and scores stay current.", values "0: never; 2: every 2 seconds (the
default); 1-60: that many seconds", related sb_status.
sb_autohide, integer 0 to 2, default 1, help "Whether joining a server from JOIN A GAME closes the
menu.", values "0: the menu stays open; 1: it closes (the default); 2: it closes too", related
sb_autoupdate. The page reports it as "hide on join" when it is not 0.
sb_colorservers, default 0, help "Whether JOIN A GAME colours each server: grey when locked, green
when very near.", values "0: no (the default); 1: grey for a password or a cheat guard, green under
30 ms", related sb_maxping. (read)

## 2 (continued)
sb_findroutes, default 0, help "Whether JOIN A GAME looks for faster routes to the servers through
forwarders.", values "0: no (the default); 1: yes, and joining goes the fastest way", related
"cl_proxyaddr sb_ignore_proxy".
sb_showproxies, integer 0 to 2, default 1, help "Whether JOIN A GAME lists the forwarders among the
servers.", values "0: hidden; 1: listed (the default); 2: only the forwarders", related
sb_findroutes.
sb_ignore_proxy, text, default empty, help "Forwarders JOIN A GAME leaves out of its routes.",
values "\"\": none (the default); TEXT: addresses, or parts of them, with spaces between", related
sb_findroutes.
sb_proxinfopersec, integer 1 to 100, default 10, help "How many forwarders JOIN A GAME asks a
second.", values "10: the default; 1-100: that many a second", related sb_proxretries.
sb_proxretries, integer 1 to 10, default 3, help "How many times JOIN A GAME asks a forwarder for
its servers.", values "3: the default; 1-10: that many asks", related sb_proxtimeout.
sb_proxtimeout, integer 100 to 10000, default 1000, help "How long JOIN A GAME waits for a forwarder
before asking again.", values "1000: the default; 100-10000: that many milliseconds", related
sb_proxretries.
sb_listcache, default 0, help "Whether JOIN A GAME keeps its list between sessions, shown at once
the next time.", values "0: no (the default); 1: yes, in sb/servers.txt in the game's folder",
related sb_mastercache.
sb_mastercache, default 1, help "Whether each master's last list is kept, asked when the master is
silent.", values "0: no; 1: yes (the default), in sb/cache in the game's folder", related
"sb_listcache sb_masters".
sb_autoupdate, default 1, help "Whether JOIN A GAME looks for servers again each time it opens.",
values "0: the last list stays until you press R; 1: yes (the default)", related "sb_autohide
sb_listcache".
When the page has no console, the filter keys change its own fields directly. (read)

## 3
connectbr, help "connectbr <host>[:port]: Joins a server by the fastest route the server browser
found.", related "connect observebr". observebr, help "observebr <host>[:port]: Watches a server by
the fastest route the server browser found.", related connectbr. With no argument each prints
"connectbr: name a server (connectbr 192.168.1.20)" (or the same with observebr). With one, the
route join of answer 17 runs. (read)

## 4
The note is cleared. With no status protocol the note is "this game names no server protocol" and
opening fails with that reason. Unless a lab's transport was given, the page's own UDP socket is
opened once on any address and port; if it fails the note is "the browser's socket did not open: " +
the error + ". Check that the computer is on a network." and opening fails. The list's settings
start fresh. The masters are sb_masters' words followed by the install's masters; the servers are
sb_servers' words; the LAN is asked when sb_lan is on; the community masters and the address book
are asked. When one open's sources were given (answer 5) they replace all of that, and are used up.
With the LAN asked, one broadcast address per port from the first LAN port to the last is added (a
simulated broadcast under a lab's transport). Each master word is either a web list (answer 6) or a
host resolved with the master port as its default; an address that is already numeric (or a
simulated node) is taken as it is, a name is resolved, and a name that does not resolve is left out
with its error kept as the note (only the first). Duplicates are dropped. When the game has a
community master protocol and the community masters are asked, sb_hubmasters' words are resolved
with port 27900 as the default. When the game has a listing protocol, the community masters are
asked and sb_rendezvous is set, it is resolved with port 3478 as the default; the rendezvous's list
then uses a socket of its own (a lab's, or one opened once; if that fails the note, if still empty,
is "the rendezvous's socket did not open"), and the directory is started for the listing protocol at
that rendezvous, with no LAN of its own, seeded from the page's clock (microseconds times 2654435761
plus 7). The servers are resolved with the first LAN port as the default. (read)

## 4 (continued)
Then the address book: settings named adr0, adr1, adr2 and on are read in order until one is not
registered, each one's words resolved like the servers (empty ones add nothing). The list's settings
take: tries = sb_inforetries, timeout = sb_infotimeout ms, gap between asks = one second divided by
the asks a second (at least 1; answer 13), master tries = sb_masterretries, master timeout =
sb_mastertimeout ms. The list is started afresh on the first open or when its transport changed,
otherwise only its settings are replaced. The sort and info filter are read. On a first open with
sb_listcache on, the kept list is read (answer 9). A refresh follows when this is a first open with
nothing read from the cache, or sb_autoupdate is on, or one open's sources were given; otherwise the
rows are only built again. Opening then succeeds. (read)

## 5
A list of words used by the next open only, in place of the configured masters, servers, LAN,
community masters and address book (all of which are then off unless a word turns them on). Compared
without case: "favorites://" turns the address book on; "broadcast://" turns the LAN on; a word
starting with "quake2://" adds the rest as a server; a word starting with "file:///" reads the file
named by the rest through the game's reader, its line breaks and tabs taken as spaces, every word a
server (nothing when there is no such file or no reader); a word whose part after any leading plus,
minus and digits is a web address (answer 6) is a master. Any other word prints "Ignoring invalid
master URL: " followed by the word on the console. (read)

## 6
A web address starts with "http://" or "https://", in any case. A master word that is a web address
is a text list: one address a line. A master word starting with "+" or "-" is a binary list: after
the sign, digits (read while there are digits and the number is below 100000) give the record size,
6 when there are none; a size below 6 or a rest that is not a web address prints "Ignoring invalid
master URL: " followed by the word, and it is dropped. Each record's first four bytes are the IPv4
address and the next two the port, high byte first; a part record at the end is ignored. At each
refresh every web list is fetched again with the user agent set to the game's name, no redirect
followed, at most 1048575 bytes, and given up after the client's HTTP timeout setting (cl_http_timeout) in seconds (at
least 1; 15 when the game has no such setting). Each frame the fetches move on; a fetch that is over
and failed (not done, or a status of 400 or more) prints "[HTTP] Failed to fetch '<url>': " followed
by the status's words or the error; one that came adds every address read to the list as coming from
a master. (read)

## 7
The list is refreshed at the page's clock; the rendezvous's directory too when it is read; the web
lists are fetched again (answer 6); each master's kept list is added (answer 9); the caches and the
refresh-over hook are armed again; the routes are forgotten (not finding, not ready, the table
empty); the selection and the first row go back to 0; the rows are built. (read)

## 8
The page keeps its own clock in whole microseconds: each frame's seconds times a million are added
to a carry, the carry's whole part is moved onto the clock, and the fraction stays for the next
frame. Nothing more happens before the first open. Then: the settings are read again when their text
changed; the seconds since the selected server was last asked grow, and when sb_liveupdate is at
least 1, those seconds have reached it, the refresh is over and a row is selected, that server is
asked again and the count starts over; the web fetches move on; when the rendezvous's list is read,
its directory is updated and its listed matches are taken into the list; the list is updated; the
caches are written (answer 9); the refresh-over hook runs (answer 10); the routes move on (answer
17); and the rows are built again with the selection kept on the same server when it is still
listed. (read)

## 9
Nothing is kept without a game folder. The list cache is the file sb/servers.txt in the game folder:
on a first open with sb_listcache on it is read into the list in the engine's cache text form, and
the console says "Successfully read <n> servers", or "Corrupted data" when nothing was read and some
lines were bad, or "No servers read"; with servers read, nothing is written back for this refresh.
Each master's kept list is the file sb/cache/<address>.txt, the address in its printed form with
every dot and colon made an underscore; at each refresh the kept list of every master asked is read
(whatever sb_mastercache says) and its addresses are added as coming from the cache. Once a refresh
is over, and only once per refresh: with sb_mastercache on, each master that answered has its
addresses written to its file, one a line; with sb_listcache on, the list's cache text is written to
sb/servers.txt and the console says "Wrote server list contents to disk", or "Couldn't write
<path>." on failure. Folders are made as needed and files are overwritten. (read)

## 10
Once per refresh, when it is over: when the player has an alias named f_sbrefreshdone, it is queued
on the console, unless a setting tp_triggers exists and reads 0. (read)

## 11
The sort and info filter are read. The engine's filter is set from the page: hide full, hide empty,
hide not empty, hide silent (sb_hidedead), the one mode, the ping bound and the info rules. The ping
bound is sb_maxping, but with sb_hidehighping on and either no sb_maxping or sb_pinglimit below it,
the bound is sb_pinglimit (at least 1). The list's view gives the rows in the sort. When the game's
own sort setting is 0, the rows are reordered, keeping order among equals, so the servers that
answered come first in the order found and the silent ones last. When sb_showproxies is not 1, rows
are removed that are (with 0) or are not (with 2) forwarders; a forwarder is a server whose game
folder reads "qizmo", or one the route query's test calls a forwarder. The hidden count is the
number of rows a view with only the hide-silent filter would show, by ping, minus the rows shown,
never below 0. The selection is pulled back to the last row when it is past the end. (read)

## 12
The codes, in LEFT and RIGHT's order, with the words used for them: 3 ping, 6 players, 1 name, 5
map, m mode, 4 game, 2 address, 7 the info key fraglimit ("frag limit"), 8 the info key timelimit
("time limit"), s skill. The setting is read left to right: a "-" makes every code after it sort
high to low; an unknown code ends the reading. An empty sort is the engine's busy-first order. LEFT
and RIGHT: the code in front (after a leading "-" if any) is found in the order above; the next
(RIGHT) or the previous (LEFT) code in that order, wrapping, becomes the new front (with no known
front, RIGHT takes the first and LEFT the last); the rest of the old text follows with that code and
every "-" taken out; the text is cut at 31 characters and set. D puts a "-" in front of the text, or
takes away the one there. The words: "as found" when the game's own sort is 0; "busy first" with no
keys; otherwise the first two keys' words joined by ", then ", each followed by " (high to low)"
when it sorts that way. A key's word is its code's word above, or the engine's column name
otherwise. A column counts as sorted when it is the first key's column, and for an info key column
only when the key matches too. (read)

## 13
A game may bind its own one-column sort setting in place of sb_sortservers. Off is a special value
(99, the start). 0 is the order found (answer 11). 1 to 5 sort by name, game folder, map, players or
ping; a minus sorts the other way. The players run most first (so they are high to low for a plus
value). Ties go by name the same way, then by address (the engine's view does that). Values past 5
count as 5. While it is on: LEFT and RIGHT step its column through 1 to 5, wrapping, keeping its
sign dropped (from 0, RIGHT gives 1 and LEFT gives 5), and D turns its sign; neither touches
sb_sortservers. A game may also bind its own pace setting in place of sb_infospersec: off is -1 (the
start); 1 to 100 is that many asks a second (values above 100 count as 100); 0 is the player's rate
setting divided by 450, held between 1 and 100 (a rate of 15000 when there is none). (read)

## 14
F turns sb_hidefull over, E turns sb_hideempty over. M steps sb_mode through the modes of the
servers that answered: each answer's mode, made printable and lower case, without repeats, sorted A
to Z. From every mode it takes the first, from a mode it takes the next one after it, and past the
last it goes back to every mode (empty). P steps sb_maxping through 0, 50, 100, 150, 250: the first
bound above the present one, and 0 after 250. After a filter key the rows are built again and the
selection stays on the same server, or goes to the top when that server is gone. The words, joined
by ", ": "NOT FULL OR EMPTY", or "NOT FULL", or "NOT EMPTY" for the first two; "EMPTY ONLY" for
sb_hidenotempty; "SILENT SHOWN" when sb_hidedead is off; "<MODE> ONLY" in capitals; "PING UNDER
<bound>" when the ping bound of answer 11 is above 0; "INFO FILTER" when the info filter has rules.
(read)

## 15
A click inside a look's button acts as a key: leave as ESC, refresh as the refresh key, join as
ENTER, sort as RIGHT, up and down as UP and DOWN, the four filters as F, E, M and P. Two buttons are
doors to the page below this one: one names "specify" (the address typed by hand) and one names
"host" (hosting a server); either reports a door with that name at once. Then, in order: ESC leaves.
The refresh key (R or F5, as the game reports it) refreshes once the page has opened. A filter
letter acts (answer 14). UP and DOWN move the selection within the rows. LEFT and RIGHT step the
sort (answer 12), read the settings, build the rows and keep the selection on its server (or the
top). ENTER joins. The pointer moving over a row selects it, and a click on a row also joins; a
click elsewhere does not join, even with ENTER. A join needs a selected row. Each input reports
none, leave, join or door. (read)

## 16
The chosen address is the selected server's printed address. When it is a match the rendezvous
listed and it never answered, it sits behind a home router, so the reach words are its session
number, then, when its host id is set, "/" host id "/" its master's tag, then "@" and the address.
Otherwise the reach words are empty. When the console has a client reach setting (cl_reach) it is
set to the reach words. The page reports a join, and the game connects to the chosen address
("connect <address>"), closing the menu when sb_autohide is not 0. With sb_findroutes on, the join
goes by the route join of answer 17 instead. (read)

## 17
Only with sb_findroutes on, a route query given, and the page opened. Once the refresh is over, the
finder starts, once per refresh: on a lab's forwarder transport, or else (when the list itself is
not on a lab's transport) on a socket of the page's own opened once (if it fails, nothing is found
this frame); with a lab's list and no forwarder transport nothing is found. Its tries are
sb_proxretries, its timeout sb_proxtimeout ms, its gap one second divided by sb_proxinfopersec (at
least 1). It starts from the list, and then the forwarders whose printed address holds any word of
sb_ignore_proxy are taken out of those it asks. Each frame it moves on until it is done, and then
its table of routes is kept and the routes are ready. The best route to a list entry is the engine's
best route in that table to its address; there is none before the routes are ready or for an index
outside the list. The ping column shows "*" followed by the route's ping when the best route goes
through forwarders, otherwise the server's ping, or "-" when it did not answer. The footer's route
words (only with sb_findroutes on): "FINDING ROUTES" before they are ready, "NO ROUTE FOUND",
"DIRECT IS BEST", or "ROUTE <n> HOP <ping> MS" ("HOPS" for more than one). The route join
(connectbr, observebr, and a join with sb_findroutes): a target with no colon gets ":" and the first
LAN port; the list entry is the one whose address equals the parsed target, or whose printed address
equals the text as typed (the last that matches). With no route the console says "No route found,
trying to connect directly..."; with a direct best route "Direct route is the best route, connecting
directly..."; otherwise "Shortest path length: <ping> ms", then each forwarder on its own line after
two spaces, then the target after two spaces, then "Connecting using <n> proxy with best ping <ping>
ms" ("proxies" for more than one), and the chain is the forwarders' printed addresses joined by "@".
When the console has cl_proxyaddr it is set to the chain (empty for a direct join). To watch, the
spectator setting is set to 1 when it exists. Then "connect " and the address as typed is run.
(read)

## 18
Only with sb_colorservers on. The row's words are grey (0x7f7f7f) when the server wants a password,
or its info says needpass of 1 or more, anticheat of 2 or more, or nofake ENABLED (info keys
compared without case, the nofake value in capitals). Otherwise green (0x00ff00) when it answered in
under 30 ms (0 to 29). Otherwise the usual colours. The colour replaces both the row's text and dim
colours, selected or not. (read)

## 19
Title "SERVERS". Keys "ENTER JOIN   LEFT/RIGHT/D SORT   F/E/M/P FILTERS   R REFRESH   ESC BACK"
(three spaces between pairs). The separator is two spaces, a middle dot (U+00B7) and two spaces.
Column heads NAME, ADDRESS, MODE, GAME, MAP, PLAYERS, FL, TL, PING, SKILL. Title row words: "<n>
SERVER" or "<n> SERVERS", " OF <m> ASKED", "REFRESHING", "SORTED BY " followed by the sort's words
in capitals, " (<n> HIDDEN)". Footer: " WATCHING", "LAN", "NOBODY PLAYING". Empty states: "EVERY
SERVER FILTERED OUT", "LOOKING FOR SERVERS", "NO SERVERS FOUND", then "<n> server answered" or "<n>
servers answered" followed by " and the filters hide them. F, E, M and P change the filters.", "On
the LAN and at the masters.", "None answered on the LAN. Name masters with sb_masters, or servers
with sb_servers.", "None answered on the LAN or at the masters. R asks again.". A locked server's
name starts with "* ". The range "<first+1>-<last> OF <count>". (read)

## 20
s = (the smaller of width and height) / 720. Portrait means height greater than width. Margin = 24 x
s in portrait, 48 x s otherwise. ts = the larger of s and 0.75. Title size = style title size x ts,
word size = style small size x ts, line = word x 1.6, inner width = width - 2 x margin. Bold text
uses the style's title font, else the UI font at semibold; small text the style's small font, else
the UI font at medium. Problems, row boxes and buttons from the last frame are cleared, then the
whole frame is covered in black at 66% opacity. Title: bold at title size, left at the margin,
baseline at margin + title size, text colour, style tracking. The title row words: the answered
count with SERVER or SERVERS; when more servers are known than answered, " OF <known> ASKED"; then
the separator and "REFRESHING" while the page has opened and the refresh is not over, else "SORTED
BY " and the sort's words in capitals; then, when any filter words exist, the separator, the filter
words and " (<hidden> HIDDEN)". When the title's width (with tracking) plus these words' width plus
24 x s is more than the inner width, the words go on the next line (title baseline + line) at the
margin, cut to the inner width; otherwise they are right-aligned at width - margin on the title's
baseline. Small, dim. (read)

## 21
Widths at the reference size, multiplied by s: NAME takes what is left; ADDRESS 176 (with
sb_showaddress); MODE 96 (none when the inner width is below 760 x s); GAME 96 (with
sb_showgamedir); MAP 120 (with sb_showmap); PLAYERS 104 (with sb_showplayers); FL 48 (with
sb_showfraglimit, the info key fraglimit); TL 48 (with sb_showtimelimit, the info key
timelimit); PING 72 (with sb_showping); SKILL 64 (none below 760 x s). PLAYERS, FL, TL, PING and SKILL are
right-aligned, the rest left. While the inner width - 24 x s - the others' widths is below 200 x s,
columns are dropped in the order ADDRESS, GAME, FL, TL, MODE, SKILL (each check made before each
drop, in that order). NAME's width = the larger of 80 x s and the inner width - 24 x s - the others'
widths. The columns run from x = margin + 12 x s, each starting where the last ended. The heads'
baseline is the title baseline + line x 2.4 in portrait, x 1.6 otherwise; each shown head is bold at
word x 0.85 with tracking, at its x (left) or at its x + width - 8 x s (right), in the bright accent
colour when the sort is by that column, else dim. (read)

## 22
Keys baseline = height - margin; the keys small at word size at the margin, cut to the inner width,
dim. Players baseline = keys baseline - line x 1.3; facts baseline = players baseline - line. The
note is the open's note, else the info filter's first unread word. With a note it is drawn at the
facts baseline in the bright accent colour, cut to the inner width. Otherwise, with a selected row
and sb_status on, the facts are drawn there, dim, cut: the address; then, each after the separator,
the game folder in capitals (when set), the match state made printable in capitals (when set), each
mod made printable in capitals, "<watchers>/<watcher slots> WATCHING" when either is above 0, "LAN"
when it was found on the LAN, and the route words (answer 17) when there are any. With a selected
row and sb_status on, the players line is drawn at the players baseline in the text colour, cut:
every player that is not watching, made printable, with " (<team>)" when it has a team, then " " and
the frags, joined by ", "; "NOBODY PLAYING" when there are none. (read)

## 23
Rows top = heads baseline + line x 0.6; bottom = (the facts baseline when sb_status is on or there
is a note, else the keys baseline) - line x 1.2. Row height = the larger of word x 1.9 and 34 x
s; fits = (bottom - top) / row height, whole, at least 1; the first row is kept so the selection shows
and between 0 and rows minus fits. With no rows: at the middle height between top and bottom,
centred on the width, bold at title x 0.7 with tracking in the text colour, "EVERY SERVER FILTERED
OUT" when the hidden count is above 0, else "LOOKING FOR SERVERS" while refreshing, else "NO SERVERS
FOUND"; under it at + line x 1.4, small, centred, dim, cut to the inner width: the hidden sentence,
else the refreshing sentence, else the no-masters sentence when no masters and no community masters
are asked, else the last sentence (answer 19); nothing else is drawn, not even the layout problem.
Each shown row: a box at x = margin, width inner, height row height - 4 x s, rounded by the style
radius x s, accent when selected else slab; text baseline = box top + box height / 2 + word x
0.36; text colour focus when selected else text, dim colour focus when selected else dim, both replaced by
the row colour (answer 18). Cells: the name (with "* " when locked, made printable), the printed
address, the mode made printable in capitals, the game folder, the map, "<players> / <slots>", the
fraglimit and timelimit info values made printable ("-" when missing), the ping words (answer 17),
the skill ("-" when below 0). The name is bold, the rest small, all at word size, each cut to its
width - 12 x s, drawn at its x or right-aligned at x + width - 8 x s. The name uses the text colour,
the rest the dim colour, except that PLAYERS uses the bright accent colour when the server is full
(slots above 0 and players at or above them), or the text colour when that full row is selected.
With more rows than fit, the range is drawn small at word x 0.85, right-aligned at width - margin,
baseline bottom + line x 0.8, dim. Row boxes are kept for the pointer. The one problem: "the keys
are wider than the screen at <width>x<height>" when the keys at word size are wider than the inner
width. (read)

## 24
It asks the page for the first row to show for a number of rows that fit (the same keeping as answer
23, without changing the browser's page size), whether a refresh is under way (opened and not over),
whether the LAN and any masters are asked, the four filter keys' states (hide full, hide empty, the
mode, the ping bound), the list, the rows, the selection, the sort words, the filter words, the
hidden count, the note and the clock. After drawing it hands back its row boxes and its buttons
(each a box and one press, answer 15), which also clears the problems. (read)

## 25
Made printable: every byte has its high bit dropped; the bytes 0x12 to 0x1b become the digits 0 to
9; then bytes below 0x20 and 0x7f are dropped. Words are split at spaces, commas and semicolons,
empty words dropped. Capitals here change only the letters a to z. A right-cut: the text when it
fits the width; else the longest start that fits in the width minus the width of "..." (not below
0), followed by "...". (read)
