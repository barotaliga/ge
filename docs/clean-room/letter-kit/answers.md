# letter-kit: answers

## 1
The screen is a fixed-size canvas (320 wide in its own units) placed on the window by an origin
and one scale (window pixels per canvas unit). A canvas rectangle maps to the window as origin plus
position times scale, and size times scale. A glyph sheet is a square picture of 16 by 16 cells,
filled in reading order: the cell for byte b is column b mod 16, row b div 16. A cell is 8 canvas
units on a side; the picture may be finer than that (an upscaled copy) by a whole density factor,
so a cell is 8 times the density in texels. A glyph is drawn as one textured box: its rectangle is
the glyph's place, one glyph width wide (normally 8; narrower for a look whose letters are narrower
than tall) and 8 tall; its texture window is the cell's texels; sampling is nearest when the
density is 1 or less (the pack's own pixels stay crisp) and filtered otherwise; no edge feather;
an opacity from 0 to 1 is carried through. Byte 0 and the space byte draw nothing. (read)

## 2
A line is drawn glyph by glyph, left to right, the n-th character at the start plus n glyph
widths: a fixed advance, no kerning, every character advancing (a space too, it only draws
nothing). The sheet's second set is the same character's code with the top bit set (code plus 128,
for codes below 128): the classic menu writes its labels in it (the sheet's other colour). The
choice of set is one switch for the whole line. (read)

## 3
Each character's second-set cell (code with the top bit set) is drawn into a 16 by 16 canvas box,
the n-th at the start plus 16 n; a space is skipped (no box) but still advances. Same texture
window rule and sampling rule as a single glyph; no opacity. It is used for a row word that the
game has neither a picture nor letters for. (read)

## 4
A letter set maps a character to its own picture (see-through around the ink). A game may have a
second set for the focused look of the same letters; where the second set lacks the needed pieces,
the first is used. Laying out a word gives back its total width in canvas units and, when asked,
the left edge of every character (a space's edge is left at 0), or a width of 0 meaning the word
cannot be written in this set. A picture's canvas size is its texel size divided by the set's
density. (read)

## 5
The spacing is the game's own rule, applied by one walk. The walk keeps a running x from 0; it
skips spaces but remembers that one was seen; for each other character it looks the letter up
(a missing letter ends the walk with width 0); before every letter but the first it adds the gap
the game gives for the pair: one value between touching letters, and across a space a value that
may depend on the next letter's shape (one game uses a small gap before a letter whose left side is
round and a larger one before a straight stem). It records the letter's left edge, adds the
picture's width, and clears the space flag. A game whose words sit on a frame instead starts x at
the frame's left end, advances each character by its own cell width (a space by a fixed cell),
records one edge more for the frame's right end, and adds the right end to the total. (read, run)

## 6
A drawn word is a list of pieces in draw order: a picture, the canvas x of the piece from the
word's left, the first column of the picture used and the width used (both canvas units; a piece
may be part of a picture, so a long frame can be built from a repeated strip), and a shade that
multiplies the picture's colour (1 for none). The frame's pieces come first, then the letters over
them. The focused look takes its letters from the second set when that set has the frame's left
end, else from the first. (read)

## 7
There are three colour levels: full colour, half colour and none (grey). Full returns the set itself. For
the other two, each picture is copied and every pixel's red, green and blue become the luma plus a
retained share of the difference from it: luma = 0.2126 red + 0.7152 green + 0.0722 blue; the share
retained is one half for half colour and zero for grey; each result is rounded to the nearest whole
number and clamped to 0..255; alpha is untouched. The copies are stored per set and level and made
again when the set's first picture's pixel storage has moved or the set's size changed (the letters
were cut again). An empty set is returned as it is. Used by a list where the game being played is
shown in colour, one that can be mixed in at half, the rest grey. (read)

## 8
The game's menu table may carry two hooks: one draws the word for a row id at a canvas position, in
its focused look or not and at a colour level, and answers whether it drew it; the other answers the word's
width in canvas units, 0 when there is none. Without the hooks, or when the draw hook answers no,
the caller writes the word in big glyphs (answer 3). The width hook with no table answers 0.
(read)

## 9
The first letter that is not a space stays as written; every later capital A..Z becomes small;
everything else is unchanged. "MOUSE SPEED" becomes "Mouse speed". (read)
