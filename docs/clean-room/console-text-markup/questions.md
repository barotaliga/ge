# console-text-markup: questions

The engine's console (engine/console) wants the text markup a community QuakeWorld client gives
its players: letters drawn in the glyph sheet's second (coloured) set, glyphs typed by escape,
the gold digits, and colour runs. Answer in behaviour terms. Call the source "the reference".
Byte values are cells of the classic 16 by 16 glyph sheet (cell = byte).

1. What does a caret followed by a character do to that character? Which characters does it not
   touch (space, end of text, another caret), and how does a player write a literal caret?
2. What does a dollar sign followed by "x" and two hexadecimal digits do? Case, the value zero,
   invalid digits, and what is left in the text when the escape fails.
3. What other dollar-sign escapes exist (single characters after the dollar sign), what glyph
   does each give, and which ones give the gold digits? How does a player write a literal dollar
   sign? What happens to a dollar sign followed by a character with no meaning, or at the end?
4. In what order are the escapes tried, and is the output scanned again (so that an escape that
   produces a caret or a dollar sign could start another)?
5. Where is this escape pass applied: echo, say and say_team, setting a variable, the player's
   own name and other identity settings, HUD text, centre print, help text, text the server
   sends? Which of those leave the caret alone? Is there a switch that turns the pass off?
6. How does the escape pass meet the console's own "$name" expansion of variables in a command
   line, and the teamplay "%" message macros? Which runs first, and what does quoting change?
7. What does an ampersand, "c" and three hexadecimal digits do? What does ampersand "r" do?
   How is each digit turned into a colour level, in the console and in text drawn on screen?
8. Where are the colour runs honoured (console lines, notify lines, centre print, HUD strings,
   chat from other players), and is there a switch? Do the codes take room on the line?
9. How long does a colour run last: to the end of the line, the end of one print, across a
   line wrap? What happens to an ampersand sequence that is incomplete or has a bad digit, and
   can a literal ampersand-c be printed?
10. How does a colour run combine with letters from the second (coloured) set: does it tint
    them too?
11. Is there any whole-line markup (a first byte that turns the whole line to the second set),
    and how are chat lines drawn (the white text in braces)? How do colour runs survive in chat?
12. How does the help (describe) output use the second set for its headings and value names?
