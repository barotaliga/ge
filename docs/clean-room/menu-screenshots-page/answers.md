# menu-screenshots-page: answers

## 1
Four states: the grid of thumbnails; the viewer (one picture large); the delete question over
either (shown as the viewer when a full picture is loaded, otherwise over the grid); and an empty
folder. The whole frame is first covered in black at 62% opacity, or 90% in the viewer (or the
question shown as the viewer). (read)

## 2
Title "SCREENSHOTS". Grid keys "ENTER VIEW   DEL DELETE   ESC BACK" and viewer keys
"LEFT/RIGHT PREVIOUS/NEXT   DEL DELETE   ESC BACK" (three spaces between pairs). Question
"DELETE THIS SCREENSHOT?" with keys "ENTER DELETE   ESC KEEP". Empty folder: "NO SCREENSHOTS YET",
then "F12 takes one. They are kept in:". An unreadable file: "DOES NOT READ". The facts are joined by
two spaces, a middle dot (U+00B7) and two spaces. The reveal button reads "O SHOW IN " followed by
the system file manager's name (FINDER, EXPLORER or FILES, from the engine's reveal helper). In an
empty folder it reads "O OPEN IN " followed by that name. (read, printed)

## 3
s = (the smaller of width and height) / 720. Portrait means height greater than width. Margin =
24 x s in portrait, 48 x s otherwise. Text scale ts = the larger of s and 0.75. The title size is
the menu style's title size x ts, the word size is the style's small size x ts, and the line height
is word size x 1.6. Inner width = width - 2 x margin. Fonts: the style's title font, else the UI font
at semibold, for bold text; the style's small font, else the UI font at medium, for small text. (read)

## 4
The title is drawn bold at the title size, left at the margin, with its baseline at margin + title
size, in the style's text colour and with the style's tracking. Beside it: in the viewer,
"<selected+1> / <count>"; on the grid, "<count> SCREENSHOT" (one) or "<count> SCREENSHOTS", and,
when there is more than one page, the fact separator followed by "PAGE <page+1> / <pages>". Nothing
is shown when the folder is empty. It is drawn small, in the dim text colour. If the title's width
plus this text's width plus 24 x s is more than the inner width, it goes under the title (left
aligned at the margin, baseline one line lower). Otherwise it is right aligned at width - margin on
the title's baseline. (read)

## 5
The keys' baseline is at height - margin, and the facts' baseline one line above it. With pictures,
the reveal button's words are drawn small, right aligned at width - margin, in the bright accent.
Its click box starts at its left edge, top at the baseline minus the word size, its width the text's
width and its height 1.3 x the word size. The keys (grid or viewer words, the question using the
viewer's) are drawn small and dim at the margin, cut on the right to fit the inner width minus the
button's width minus 24 x s. On the facts line: when the gallery has an error, it is shown cut on
the right to the inner width, in the bright accent. Otherwise, for the current entry, its name is
bold at the word size, cut on the right to the inner width. Its facts follow: the taken time (when
known) plus the separator, then "<w> x <h>" plus the separator (when the width is known), then the
format's file ending in upper case, the separator, and the engine's byte-size text. When the name's
width + 18 x s + the facts' width fits the inner width, the name is drawn at the margin and the
facts (dim) start at margin + name width + 18 x s, on the facts line. Otherwise the name goes one
line higher and the facts, cut on the right to the inner width, go on the facts line. (read)

## 6
Cut on the right: if the text fits, keep it. Otherwise keep as many leading characters as fit in
the width minus the width of "...", then add "...". Cut on the left (used for the folder path):
if the text fits, keep it. Otherwise drop leading characters one at a time and put "..." in front,
until it fits. If nothing fits, show just "...". (read)

## 7
Top = the title's baseline + 2.2 lines in portrait, 1.2 lines otherwise. Bottom = the facts'
baseline - 2.6 lines in portrait, 1.6 otherwise. The area is (margin, top), the inner width wide,
and (bottom - top) high, or 0 if that is negative. (read)

## 8
The engine's gallery cell helper is asked for cells in the area, with a target cell width of 150 x s
(portrait) or 230 x s, the frame's aspect (width / height), and a gap of 14 x s. The gallery is told
the columns and rows. The grid is centred across the area. It is centred down the area when it is
shorter than the area, and otherwise starts at the area's top. Cells run left to right, then top to
bottom, from the page's first entry, up to a page's worth or the end of the list. Each cell is a
slab in the style's slab colour with corner radius = style radius x s. A loaded thumbnail fits
inside the cell inset by 3 x s, keeping its aspect, with corner radius 0.6 x the cell's. A cell
whose file failed to read shows the unreadable words small at the cell's centre (baseline at centre
+ 0.35 x word size), in the disabled text colour. A cell still loading is just the slab. Last, a
ring with no fill and the cell's radius: for the selected cell it is the cell grown by 3 x s, border
4 x s, in the bright accent; for the others it is the cell itself, border 1, in the slab border
colour. (read)

## 9
The full picture fits the area keeping its aspect, with an edge feather of 0.5. Until it has
loaded, the selected entry's thumbnail is stretched to the same box. When neither is there and the
entry has a read error, the unreadable words are drawn bold at 0.7 x the title size, centred at the
frame's centre, in the dim colour. (read)

## 10
The frame is covered again with black at 50%. The box is the smaller of 560 x s and the inner width
wide, and 4.6 lines + 0.7 x title size high, centred in the frame. It has the style's corner radius
x s, a fill of RGB 0x15100c at 96%, and a border of 2 x s in the accent. Inside, centred at the
box's middle: the question bold at 0.7 x title size with the tracking, baseline at the box top + one
line + 0.7 x title size; then 1.5 lines lower the file's name, small and dim, cut on the right to
the box width minus 2 lines; then 1.5 lines lower the keys, bold at the word size with the tracking,
in the bright accent. (read)

## 11
Centred at half the frame's height (cy): "NO SCREENSHOTS YET" bold at 0.8 x the title size with the
tracking, in the text colour, at cy. The how line, small and dim, at cy + 1.4 lines. The gallery's
folder, cut on the left to the inner width, small and dim, at cy + 2.4 lines. The open button,
small, in the bright accent, centred at cy + 3.6 lines. Its click box is the text's width, centred,
with its top at that baseline minus the word size and its height 1.3 x the word size. The grid is
not clickable. (read)

## 12
A point on a cell drawn last frame gives that entry's index (the page's first + the cell's place).
This works only while the grid is shown; otherwise it gives none. A point inside the reveal (or
open) button's box hits it, and the button is clickable only when drawn. The page lists a problem
when the question is wider than its box minus 2 lines: "the delete's question is wider than its box
at <width>x<height>". The list is cleared at every draw. (read)

## 13
Each thumbnail place, and the full picture, keeps one image slot at a fixed address (slots are
added as needed and never moved). A slot is refilled (size, pixels, and a fresh revision number
from a counter the page keeps) only when the gallery's picture stamp for it changed. A lab can pin
which desktop's file manager name is shown, so its pictures match on every machine. (read)
