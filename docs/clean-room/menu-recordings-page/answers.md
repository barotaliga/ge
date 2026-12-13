# menu-recordings-page: answers

## 1
Two archived settings, named menu_demo_dir and menu_demo_sort. The folder setting
(menu_demo_dir) is text, empty by default, help "The folder DEMOS opens
on, the one the last demo played from.", values "\"\": the game's folder (the default); TEXT: that
folder". The order setting (menu_demo_sort) is an integer from -3 to 3, default -2, help "The order DEMOS lists the
recordings in.", values "-2: newest first (the default); 2: oldest first; 1: by name, A to Z; -1: Z
to A; 3: smallest first; -3: largest first; 0: by name". Both are bound to the page's own fields and
the order is handed to the folder browser on opening and on a relist. A game may register its own
spelling of the order as a synonym. (read)

## 2
Five things, all optional: the file extensions to list (each with its dot; the browser also lists a
packed file whose inner name ends in one); the game's own places (normally its folder, shown
first); the player's places (when none are given, the engine's usual user places: home, Downloads,
Desktop, Documents and the drives); the recordings found inside the game's own packs, as ready
browser entries; and a check, called on ENTER with the chosen path, which either accepts and fills a
one-line facts text, or refuses and fills the reason. (read)

## 3
The places are the game's places followed by the player's places. When there are packed recordings
a place named "PACKS" stands right after the game's places. On opening, the page clears its facts,
its refusal and its scroll, keeps the packed selection within range, then opens the folder setting's
folder if it is set and opens; otherwise the first place, in order, that opens. (read)

## 4
"PACKS" lists the packed entries as rows without a browser listing behind them. UP and DOWN move the
selection (kept within the list), the pointer moving over a row selects it, and a click on a row or
ENTER plays it: the chosen path is that entry's path and the facts read "from the game's own
files". ESC leaves. Its where line reads "inside the game's own files" and it has no note. Folder
keys, relisting and the check do not apply there. (read)

## 5
LEFT and RIGHT step to the previous or next place, wrapping around, passing over any place whose
folder no longer opens (each place is tried at most once). With no place lit, RIGHT starts from the
first and LEFT from the last. A click on a place chip shows that place. Either way a refusal note
left from the check is cleared. The lit place is PACKS while in it; otherwise it is the browser's
place for the open folder (the longest place path the folder starts with), shifted by one past PACKS
when PACKS stands before it. (read)

## 6
On a folder: UP/DOWN move, ENTER or a click opens a folder or chooses a file, ESC leaves the page,
BACKSPACE and DELETE (and the ".." row) go up a folder, R or F5 relists the open folder with the
current order, keeping the selection on the same name. The pointer moving over a row selects it; a
click is a press only when it lands on a row. Moving or opening a folder clears a refusal note. When
a file is chosen, the game's check is asked: a refusal puts its reason in the browser's note and the
page stays; an acceptance stores the facts, sets the folder setting to the open folder (so the page
reopens there) and reports "play". (read)

## 7
The result of each input is one of none, leave or play. After play the page gives the chosen path
(the packed entry's path while in PACKS, else the browser's chosen file) and the facts line. It also
gives the where line (the open folder, or the PACKS words), the note (the browser's, none in PACKS),
the rows (the packed entries in PACKS, else the browser's entries), the selected index, the selected
entry, and the place names in order with PACKS inserted at its position. (read)

## 8
A look that draws itself asks the page for the first row to show, giving how many rows fit (at least
one): the page hands that to the browser as its page size and scrolls so the selection is visible,
first row kept between 0 and rows minus fits. After drawing, the look hands back its row boxes, its
buttons (a box with one press: leave, open, previous place or next place) and its layout problems;
place chips are then not clickable. A click inside a button acts first: leave leaves, open acts as
ENTER, previous and next act as LEFT and RIGHT. (read)

## 9
Title "DEMOS". Keys "ENTER PLAY   LEFT/RIGHT PLACES   BACKSPACE UP   R RELIST   ESC BACK" (three
spaces between pairs). Footer prefixes "IN THE PACKS ", "UP TO ", "FOLDER " (each followed by the
path). Folder rows read the name plus "/" with "FOLDER" at the right; the up row reads "..  UP A
FOLDER" (two spaces). Empty folder: "NO DEMOS HERE", then "Recorded games, plain or packed (.gz,
.zip, .7z, .rar, .dz, .lzh, .bz2).". The range reads "<first+1>-<last> OF <count>". (read)

## 10
s = (the smaller of width and height) / 720. Portrait means height greater than width. Margin = 24 x
s in portrait, 48 x s otherwise. ts = the larger of s and 0.75. Title size = style title size x ts,
word size = style small size x ts; line = word x 1.6; inner width = width - 2 x margin. Bold text
uses the style's title font, else the UI font at semibold; small text the style's small font, else
the UI font at medium. The whole frame is first covered in black at 66% opacity. All boxes, row
lists and problems from the last frame are cleared before drawing. (read)

## 11
Title: bold at title size, left at the margin, baseline at margin + title size, text colour, style
tracking. The where line, small at word size in the dim colour: in portrait on the next line (title
baseline + line) at the margin, cut from the left to the inner width; otherwise right-aligned at
width - margin on the title's baseline, cut from the left to inner width - title width - 32 x s.
Places: one chip per name, height = the larger of word x 1.7 and 30 x s, padding 14 x s, gap 8 x s,
width = name width at word x 0.85 + 2 x padding. They start at x = margin, y = (the where line's
baseline, which is the title baseline in landscape) + line x 0.8, and wrap to a new row (y + chip
height + gap) when a chip that is not the first on its row would pass the right edge. Each chip is a
rounded box (style radius x s) in the accent colour when lit, else the slab colour, with the name at
x + padding, baseline = chip top + chip height / 2 + word x 0.3, focus text colour when lit, else
text colour. Chip boxes are kept for clicks. (read)

## 12
Keys baseline = height - margin; the keys are drawn small at word size at the margin, cut to the
inner width, dim colour. Facts baseline = keys baseline - line x 1.3. With a note: it is drawn in
the style's bright accent colour; when it does not fit the inner width it is cut where it stops
fitting, moved back to the last space if that space is past half the cut, and drawn as two lines
(the first at facts baseline - line, the rest, from one character past the cut, at facts baseline, cut with an
ellipsis). Without a note, the selected entry: in PACKS "IN THE PACKS " + path, the up row "UP TO "
+ path, a folder "FOLDER " + path, a file its path; cut from the left to the inner width, dim
colour, at the facts baseline. (read)

## 13
Rows top = last chip row's top + chip height + line x 0.9; bottom = facts baseline - line x 2.2. Row
height = the larger of word x 1.9 and 34 x s; fits = (bottom - top) / row height, whole, at least
one, handed to the browser as its page size; the scroll keeps the selection visible as in 8. Each
row is a box at x = margin, width = inner, height = row height - 4 x s, rounded, accent when
selected else slab; text baseline = box top + box height / 2 + word x 0.36; colours focus text when
selected, else text (and dim for the side columns, focus when selected). Size column width 110 x s;
age column 150 x s, none in portrait; name width = inner - 24 x s - size - age. Folders: bold name
(as in 9) at margin + 12 x s cut to the name width, "FOLDER" small at word x 0.85 right-aligned at the
box's right - 12 x s. Files: bold name the same way; the age words (not in PACKS, not in portrait)
right-aligned at the box's right - 12 x s - size width; the size words right-aligned at the box's
right - 12 x s. When the open folder (not PACKS) has no files: at y = top + (shown rows) x row height
+ line x 2, if y + line x 1.4 < bottom + line, "NO DEMOS HERE" bold at title x 0.6, centred, text
colour, tracking, then the second line small at word size centred at y + line x 1.4, cut to the
inner width, dim. When there are more rows than fit, the range is drawn small at word x 0.85,
right-aligned at width - margin, baseline bottom + line x 0.8, dim. Row boxes are kept for the
pointer. (read)

## 14
A right-cut: the text if it fits; else the longest start that fits in width minus the ellipsis
"..." width, followed by "...". A left-cut (for paths): the text if it fits; else "..." followed by
the shortest tail that fits in width minus the ellipsis width. Problems, each with "<width>x<height>"
at the end: "the keys are wider than the screen at " when the keys at word size are wider than the
inner width, and "no row fits under the places at " when top + row height is greater than bottom (no room
for one row). (read)
