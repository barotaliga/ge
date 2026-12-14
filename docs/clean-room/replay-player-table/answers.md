# replay-player-table: answers

## 1
A template is text in which a percent sign starts a code; everything else is copied as it is. A
code is: the percent sign, an optional minus, an optional run of decimal digits (the width), then
one letter. The letters known, with what the game fills in for each: n the name; h health; a
armour; f frags; l the place the player is in (from the map's place names, or the game's word for
"somewhere" when it has none); w the weapon in hand and its ammunition; W the best weapon owned and
its ammunition; v a rating of the player's kit (a number printed with six decimals); P ping and p
powerups, which the game may leave empty when its recordings do not keep them for every player.
The default one game uses puts the powerups and the name first, then the place between the font's
gold brackets, then health slash armour, then the weapon in hand. (read)

## 2
The template is read left to right into one output line. A plain character is copied. At a percent
sign: an optional minus means left alignment; the digits after it are the width (decimal, any
length); the next character is the letter. If the template ends before a letter (a percent sign,
minus or digits with nothing after), the row ends there and the rest is dropped. A letter that is
not known is dropped together with its percent sign, minus and width, and reading goes on after it.
A known letter's value is padded with spaces to the width: on the left (right alignment) by default,
on the right with the minus. A value longer than the width is not cut. (read)

## 3
With the header switched on (a setting), the table's first line is the header: the same template
filled with a word for each code instead of a value, at the same widths and alignment, so the
columns line up. The words are: n Nick, h Health, a Armor, f Frags, l Location, w Cur.Weap., W Best
Weap., v Value, P Ping, p Powerup. The header line is marked as a header so the drawing shows it in
the warning colour. (read)

## 4
One row for every slot (0 to 31, in slot order, teams mixed) that has a non-empty name and is not a
spectator. There is no table at all (no header either) when the recording is not one of every
player, or while the match is at its intermission. (read)

## 5
Character by character: the top bit of each byte is cleared first (the font's second, red half
reads as the plain letter). A colour code (an ampersand, the letter c and three hex digits) is
skipped whole when all of it is there; an ampersand followed by r (reset) is skipped as two
characters. Space, forward slash, backslash, double quote, semicolon, newline and carriage return
become underscores. Capital A to Z become small. Then underscores at both ends are trimmed; a name
that is nothing but underscores becomes empty. (read)

## 6
Nothing is followed when the wanted text is empty. Otherwise every slot with a non-empty name that
is not a spectator is tried in slot order: the wanted text is searched for, as it is (it must
already be written in small letters), inside the slot's plain name. The slot whose match starts
earliest in its name wins; on equal starts the lower slot wins (a later slot must match strictly
earlier to replace it). No match means nothing is followed. The search runs once, at the
recording's first frame; a player who joins later is missed. (read)
