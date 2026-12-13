# menu-config-controls: answers

## 1
The load page lists every file a player could run by name with the console's run-a-file command:
the files ending in ".cfg" (any case) directly inside each of the console's own folders (where it
saves its config), and the files ending in ".cfg" at the top level of the game's content (no
folder in the name). A name must be longer than the four-letter ending. They are put in name order
compared without case (a stable order: the console's folders first, in their order, then the
content), and a name found twice, ignoring case, is kept once with the spelling found first. (read)

## 2
The page's own rows are a label "No Files Found." and a back row. Each time the page opens, the
files are put first, one row each, with the id "cfg:" followed by the file name, the file name as
its words and the hint "Run the settings and keys in this file.". The page's own rows (except the
label) follow. Only when there are no files does the label take the files' place. A focus beyond
the rows, or on a row that is not a stop, is cleared, so the menu moves it to the first stop. (read)

## 3
Picking a file row runs the console line "exec <file name>" (the name as listed, with its ending)
and closes the page, going back one page. (read)

## 4
The save page has a text row "Enter filename:" (hint: "The name of the file your keys and settings
are written to."), an action row "SAVE" (hint: "Write your keys and settings to that file.") and a
back row. Enter on the text row, or picking SAVE, cleans the typed name (5). An empty result
writes nothing and the page stays. Otherwise it runs "writeconfig <name>" (the console's command
that writes the binds and saved settings, adding the ending) and closes the page. (read)

## 5
Semicolons, double quotes, spaces, newlines and tabs are removed. Then a trailing ".cfg" (any case)
is removed, if the name is still longer than four characters, because the writing command adds it
back. (read)

## 6
While a level is being played, the rows that open either page are dimmed, so a config cannot change
a running match's settings under it. (read)

## 7
A move is the console command a key is bound to, the words its row shows, and an optional tab
name. A list with no tab names is one page. Otherwise the tabs are taken in the order they first
appear in the list. The first tab's page has the controls page's own id, and every other tab's page
has that id followed by "_" and the tab name in lower case. Each page's tab rows open the others
(the menu's tab rows). Row ids are "c" followed by the move's position in the whole list,
counting from 0. An id that is not "c" followed only by digits, or that is past the list's end,
names no move. (read)

## 8
A key counts when its game-mode bind's command, in lower case, equals one of the move's spellings:
the move's command in lower case; any older spelling the game declares for it (one game lists
"impulse 10" for the next-weapon move and "impulse 12" for the previous one); and every name the
loaded game declares as a synonym of that command. Keys are listed in the order of the binds
table. (read)

## 9
No key shows "---". Otherwise each key's name is shown in upper case, except the wheel, which
shows as "WHEEL UP" and "WHEEL DN". The first key always shows, and each next one is added after
", " only while the whole text stays within 12 characters. The menu's general key rows (outside this
page) show "???", the name, or "<first> or <second>" (the menu-rows topic). (read)

## 10
Binding: the pressed key is first turned into the console's own key name, and a name that is no key
binds nothing. When the move already has two or more keys, all of them are unbound first. Then the
key is bound to the move's command in game mode, so a third key replaces the two before it.
Clearing unbinds every key that counts as the move's (8). (read)

## 11
When there is no console, or the console knows neither a setting nor a command by the first word of
the move's command. The move's keys are read again at every refresh. (read)

## 12
The list of moves and their words (the shooter genre's shared list: attack, the four steps, jump,
walk or run, sidestep, the turns, weapon next and previous, swim down and up, the three chats, the
three voice keys, look up and down, center view, mouse look, keyboard look, in that order), a
game's own list and tabs, and a game's older spellings are not the engine's. The engine takes the
list from the game. (read)
