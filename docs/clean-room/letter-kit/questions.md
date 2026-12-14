# letter-kit: questions

The engine's bitmap fonts (engine/charset) gain the letter kit classic games write their menus
with: words drawn from a game's 16 x 16 glyph sheet at a fixed screen scale, words laid out from a
set of letter pictures (one picture a character) by a game's own spacing rule, the same letters in
less colour, and a seam through which a game draws a word in its own letters. Each game keeps its
own letters and spacing numbers; the engine gives every game the walk. Every lab digest that draws
a classic menu must stay unchanged, so the boxes drawn must be the same.

1. How is one cell of a glyph sheet found and drawn on a scaled screen?
2. How is a line of text written in a glyph sheet, and what is the sheet's second set?
3. How is text written at twice the cells' size?
4. What is a letter set, and what does a word laid out from it give back?
5. How is the space between two letters decided, and what happens at a space or at a character
   the set lacks?
6. How does a word drawn from pictures take part of a picture, a shade, or a lit look?
7. How are copies of a letter set made in less colour, and when are they made again?
8. How does a game draw a row's word in its own letters, and what happens when it cannot?
9. How is a label changed so that only its first letter stays a capital?
