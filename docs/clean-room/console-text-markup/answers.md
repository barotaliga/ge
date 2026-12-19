# console-text-markup: answers

The reference has two separate markups that run at different times. The ESCAPE pass (caret and
dollar sign, questions 1 to 6) turns typed text into glyph bytes once, when a command takes the
text in; what comes out is plain bytes, kept, sent and logged as bytes. The COLOUR runs
(ampersand, questions 7 to 11) stay in the text as characters and are read every time text is
printed to the console or drawn on screen.

## 1
A caret followed by any character other than a space replaces both with that one character
moved into the glyph sheet's second set: the character's byte with the top bit set (byte plus
128; a byte already at 128 or above stays the same). So "^h^i" shows "hi" in the second
(brown and gold) letters. Both characters are used up. A caret followed by a space, or a caret
that is the last character, is left as a plain caret. A caret followed by another caret gives
the second set's caret, not a literal caret. A literal caret is written with the dollar escape
of question 3 (dollar sign, caret). In chat (say, say_team) the caret is not read at all: it is
sent as a plain caret (question 5). (read)

## 2
A dollar sign, a lower-case "x" and two hexadecimal digits are replaced by the one byte those
digits spell (first digit the high half, second the low half), so "$x8a" gives byte 138. The
digits may be upper or lower case; the "x" must be lower case. The value zero gives a space
instead (no byte zero can be made). Any byte 1 to 255 can be made, including the control cells
below 32 and the whole second set. If either digit is not hexadecimal, nothing is replaced: the
dollar sign stays as it is and the scan goes on with the "x", which is copied plainly too, so
"$xzz" stays "$xzz". A "$x" with fewer than two characters after it fails the same way. (read)

## 3
These single characters after a dollar sign are replaced by one glyph byte (the letter after
the dollar sign is what the player types, so each line is (seen)):
- digits "$0" to "$9": cells 18 to 27, the sheet's row of gold (coloured) digits, digit d at
  cell 18 + d. These are the golden numbers. (seen)
- "$[" and "$]": cells 16 and 17, the gold square brackets. (seen)
- "$G", "$R", "$Y", "$B", "$W": cells 134, 135, 136, 137 and 132, the round lamps (green, red,
  yellow, blue, white) of the second set. (seen)
- "$(", "$=", "$)": cells 128, 129, 130, the left end, middle and right end of the second set's
  bar; "$a": cell 131, the bar's slider knob. (seen)
- "$<", "$-", "$>": cells 29, 30, 31, the left end, middle and right end of the first set's bar
  (the line used as a separator); "$,": cell 28, the small dot. (seen)
- "$.": cell 156, the second set's dot. "$b": cell 139, the solid block. "$c" and "$d": both
  cell 141, the small arrow. (seen)
- "$\" : cell 13, the arrow mark (the glyph chat lines of a custom team message start with).
  "$:": cell 10, which is a line feed: it breaks the line. (seen)
- "$$": a literal dollar sign. "$^": a literal caret. (seen)
The letters are case sensitive ("$g" is not a lamp). A dollar sign followed by any other
character is left alone: the dollar sign is copied and the next character is read normally
(so "$q" stays "$q", and "$^h" gives a plain caret then a plain "h"). A dollar sign at the end
of the text is kept. (read)

## 4
At each position the pass tries, in order: the hexadecimal escape (dollar, "x", two digits),
then the single-character dollar escapes, with the digits checked as part of that step; then
the caret (outside chat only); otherwise the character is copied. The pass goes left to right
once and never scans its own output again, so an escape that yields a caret or a dollar sign
starts nothing ("$^x" is a plain caret then a plain "x"; "$$x41" is "$x41" as text). Each
escape consumes exactly the characters named above: four for the hexadecimal one, two for the
others. (read)

## 5
A switch, "cl_parseFunChars" (seen), default 1, turns the escape pass on; at 0 the text passes
through unchanged everywhere. Where the pass runs, and whether the caret is read: (read)
- "echo": yes, caret read; the line is printed to the console after the pass. (seen)
- "say" and "say_team": yes, but in chat mode: dollar escapes are read, the caret is not. The
  bytes that result are what is sent to the server, so other players receive the glyphs
  themselves. The fake-name prefix a player can put on team messages gets the same chat-mode
  pass. (seen)
- "set_ex" (setting a variable with expansion): yes, caret read, the result is stored as the
  variable's value. Plain "set" does not run the pass. (seen)
- the player's identity settings sent to the server (name, team and the like): yes, caret read,
  whenever one changes; so a name can be written with "^" letters, "$" gold digits and lamps,
  and the server and every other player see the bytes. (read)
- HUD text that the player configures: the free-text HUD element, the team overlay's names and
  place names, score display formats, the weapon-statistics format, the place names in the
  demo announcer, and the prefixes put before relayed spectator chat: yes, caret read. (read)
- Not run on: text the program itself prints, text the server sends (prints, chat, centre
  prints), help text. Those are printed as the bytes they already are; only the colour runs of
  question 7 are read in them. (read)

## 6
A command line's "$name" expansion (a variable's value, or a named macro, put in place of
"$name") happens first, when the command line is executed, and only outside double quotes. It
takes the longest variable name that matches the characters after the dollar sign; when nothing
matches it leaves the dollar sign and the word as they were. So "$x20" outside quotes survives
unless a variable named "x", "x2" or "x20" exists, and inside quotes it always survives. For
"echo" and the chat commands the teamplay macros (the "%" ones, such as health and armour) are
expanded next, and the escape pass runs last over the result. So the safe way to write escapes
is inside quotes. A macro's value that contains a dollar escape is turned into its glyph by the
later pass. (read)

## 7
An ampersand, a lower-case "c" and three hexadecimal digits (either case) set the colour of
the characters that follow: the digits are red, green and blue, each 0 to 15. The five
characters are removed. An ampersand followed by "r" resets the colour to white and the two
characters are removed. In the console a level becomes 255 times the digit divided by 16 (so
"f" gives 239, "0" gives 0); in text drawn on screen it becomes the digit times 16 (so "f"
gives 240). Either way white is the reset colour and full opacity is kept; the colour multiplies
the glyph's own colours. (read)

## 8
Colour runs are read in every console print (console lines and the notify lines over the game
both show the stored colours), and in every piece of text drawn on screen without its own colour
list: centre prints, HUD strings, overlays. The codes never take room: line width, word wrap
and centring count only the characters that are shown. A switch, "scr_coloredText" (seen),
default 1, decides whether the colours show on screen; at 0 the codes are still removed but the
text is drawn white. (read; that the switch also governs console lines is derived from the
console being drawn through the same text path.) The reference turns the reading off for a few
of its own prints that must show a path or a name exactly as it is (an internal "literal" mark
on that print); there the ampersand sequences are shown as typed. (read)

## 9
The colour starts white at the beginning of each print call and lasts until the next colour
code, an ampersand "r", or the end of that print call, whatever line breaks or wraps happen in
between: a run that is not reset carries across a newline within the same print and is gone at
the next print. In drawn text the same holds for one drawn string. An ampersand not followed by
"c" or "r", an ampersand "c" with fewer than three characters after it, or with any of the three
not hexadecimal, is printed as plain text (the ampersand and what follows stay). There is no
escape for a literal ampersand-c-and-three-hex-digits: it is always read as a colour, except in
the literal prints of question 8. (read)

## 10
The colour is stored per character and applies to every glyph, the second set's included: a
brown or gold letter under a colour run is tinted by that colour (multiplied), it is not
replaced by a first-set letter. (read)

## 11
A print whose first byte is 1 or 2 drops that byte and draws the rest of the print in the second
set (every byte below 128 gets the top bit). Chat lines from the server are drawn in the second
set: every character below 128 gets the top bit, except line ends and that leading 1 or 2. Text
a player puts in curly braces in a chat line is the exception: the braces are removed and the
text between them is kept in the first (white) set. This holds for every chat line when the
switch "cl_parseWhiteText" (seen) is 1 (the default), for team chat only at 2, and never at 0,
the brace search starts after the sender's name part of the line, so braces in a name do not
count. Because the rest of a chat line is moved into the second set, an ampersand colour code
there no longer reads as one (its ampersand is no longer the plain character); a colour code
inside braces stays plain and colours the text that follows it. (read; the last sentence is
derived from the order in which the two happen.) A player's own echoed text gets no second-set
treatment unless it uses the escapes. (read)

## 12
The help output for a command or a variable prints its description in the first set, and prints
its section headings ("syntax", "arguments", "values", "remarks") (printed) and each argument's or
value's name in the second set; the explanation after a value's name, and "Boolean value. Use"
before an inline "0 or 1" in the second set, stay in the first. The description texts may carry
ampersand colour runs, read when printed like any print. (read)
