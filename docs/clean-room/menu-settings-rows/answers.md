# menu-settings-rows: answers

## 1
A row names: its page; its id (for a setting, the setting's name); its words; its kind (action,
toggle, choice, slider, text, label, back); a hint line; for an action, the page it opens and the
console line it runs, and whether the menu closes after it, or (for a question's yes) whether the
question's page closes after it; what it needs the console to know (a setting or command name, or
nothing); whether it is built at all; where its value goes (nowhere, the client's settings, the
local server's settings applied when the game starts, or the hosting settings); a choice's list of
(words shown, value written); a slider's lowest, highest, step and unit, and whether it is shown
reversed; a bit position (none by default) and whether a toggle is inverted; for a key row, the
command whose keys it shows; for a mode list, the setting that lists the modes; whether it is a
text field typed in the console; whether it needs a game to be open; for a text item, its starting
words; and a sound name played when it is picked. (read)

## 2
To the client's settings: written at once, as the console line "<name> <value>". To the local
server's settings: as "sv <name> <value>", but on the hosting page only when START is pressed
(elsewhere at once). To the hosting settings: written as "<name> <value>" when START is pressed.
Nowhere: the row writes nothing (an action, a heading, or a row the game handles itself). (read)

## 3
A row is lit when it is built, it does not need a game or a game is open, and the name it needs is
empty or known to the console (a setting or a command of the client, or a setting of the local
server). Otherwise it is dimmed: shown, skipped by the focus. A key row is also dimmed when the
first word of its command is not known. Because the check runs at every refresh, a row lights by
itself once its setting or command is registered. Labels are never dimmed. Back rows are dimmed
only in a look that has no back rows (the escape key goes back there), except on the quit page and
the new-game question. (read)

## 4
The value is read from the client's setting of that name first, else the local server's, else it
is empty. A toggle is on when the value reads as a number that is not zero (for a bit row: when that
bit of the number is set), flipped when the row is inverted; a value that is not a number is off. A
choice picks the first choice whose value equals the setting's: two values are equal when both read
as numbers and the numbers are equal, else when they are equal ignoring case; with no match, the
row keeps the choice it had. A slider clamps the number to its range; reversed, it shows the
percentage from the highest (0) to the lowest (100), rounded to the nearest whole percent; a value
that is not a number leaves the slider where it was. A dimmed row, or a row that writes nowhere,
is not read. (read)

## 5
A toggle writes 1 when shown on and 0 when off (inverted: the other way round). A choice writes the
value of the choice picked (nothing if none is picked). A slider writes its value as the console
writes numbers; a reversed slider writes highest minus (shown percent / 100) x (highest minus
lowest). An empty value is written as two double quotes, so the setting becomes empty. (read)

## 6
A toggle with a bit position holds one bit of the named number setting (the row's needed name is
the setting; its own id is only the row's). A choice with a bit position holds as many bits from
that position as its highest choice value takes (a highest value of 2 or 3 takes two bits, 4 to 7
three). Reading takes those bits of the number. Writing reads the number afresh (0 if it is not a
number), clears those bits, puts the new value there (a toggle: all its bits set when on, after the
inversion; a choice: the picked value shifted to the position, cut to the bits), and writes the
whole number back on the same route as other values (client, or "sv" for the server, after which
every row is read again). (read)

## 7
The choices are the row's own fixed choices first (one: the windowed mode), then each word of the
listing setting's value, split on single spaces with empty words skipped. The row's setting holds
the picked position as a number (0 windowed, N the Nth mode); a value outside the list, or not a
number, shows position 0. Writing writes the position (0 when none). (read)

## 8
The row's one choice is the keys bound to the command, as the console lists them: no key shows
"???", one key shows its name, two or more show "<first> or <second>". Changing the row (left,
right or enter) asks the game to wait for the next key press and bind it to that command; the menu
model itself only reports that ask. A separate controls page lists its moves the same way but shows
"---" when the console is missing. (read)

## 9
A typed setting is a text row writing to the client's setting it needs. Its words are read from
the setting when its page opens and at refreshes while its page is not the one on top (so typing is
not overwritten). Keys only edit the words. Enter writes them, and leaving the page writes them, in
both cases only when the row is lit and the words differ from the setting's value. Double quotes
are removed from the words, and the result is written as "<name> "<words>"". (read)
A text field (typed in the console instead) shows its words, two spaces, then the setting's value;
a password setting with a value shows "SET". A server name is cut to fit an 18-glyph label column
together with the row's words and two spaces: if it is too long it ends in "..", and with fewer
than 3 places it is not shown. (read)

## 10
In an action's line, each "{id}" is replaced by the words of that item on the same page: a text
item's typed words; a choice item's picked words, or the picked value when the table gives that
choice row fixed values. If the named item is missing, the line is not run. It is also not run if
the item is a choice that is dimmed or has no valid pick, or if the words are empty. In those cases
the page stays. Semicolons, double quotes, spaces and newlines are removed from the inserted words,
so they stay one console word. After running, a question's yes closes its page; otherwise, when the
row does not close the menu, the game may refill the page. (read)

## 11
A row whose id starts with "tab:" followed by a page id opens that page in place of the page on top,
unless it is that page already or no such page exists. The current page is closed, the new one
opened, and the focus put on the row of the same id in the new page. Back then leaves the whole set
at once. (read)

## 12
First, when the console has a command that restores the game's default keys, that command runs and
the console runs it at once. Then every row that writes to the client's settings has its setting
(the bit rows' number setting) reset to its default, as a local change. Then every row is read
again. (read)

## 13
When the menu opens, after the console changed something, after a server setting was written
through a bit row, after a reset, and after a level row writes many settings at once. A page's
focus that lands on a row that is no longer a stop is cleared, so the menu moves it to the first
stop. (read)
