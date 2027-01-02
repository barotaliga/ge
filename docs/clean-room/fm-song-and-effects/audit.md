# fm-song-and-effects: audit

Round 1, 2027-01-02. The auditor read both programs of the reference and our ten files, as handed over that
day. First pass by the similarity gate, then every file by eye. "Ours" is the file under `engine/audio/`.

## 1

`engine/audio/fm.hpp`: no resemblance (read). Operators and voices are set as plain values, and the class has its own split.

## 2

`engine/audio/fm.cpp`: no resemblance (read). The envelope is a continuous fall and climb;
the wave tables are worked out, not listed. The pitch multiples and key scaling are the numbers in the maker's manual.

## 3

`engine/audio/fm_bank.hpp`: no resemblance (read).

## 4

`engine/audio/fm_bank.cpp`: no resemblance (read). The record's layout is the file format's own.

## 5

`engine/audio/fm_driver.hpp`: no resemblance (read). Its paragraph "WHICH NOTE GIVES WAY" tells the choice as the same
running comparison as the function in 6, so it is to be reworded with it.

## 6

`engine/audio/fm_driver.cpp`: resembles (read), in one place, with a second place open.

- The function `gives_way`: structure. It is one pass over the sounding notes that starts from the first and replaces its choice
  on the same two tests, in the same order, as the reference. The rule does not force that form: the
  outcome can be stated, and reached, without a running choice. It is too short for the similarity gate, which passed it.
- The table `kCurve`: order of constants, open. All 128 numbers equal the reference's, and the gate fails on it.
  If all pairs of strength and volume are read from the original, the level formula leaves one possible value
  for every entry but the first two, which may each be 0 or 1. (derived) So equal numbers are what honest
  measuring gives. What is still wanted is to solve the table again from the builder's own readings.
- The function `pitch_at`: no resemblance. It is the formula of answer 3.
- The function `level_of`: no resemblance. It is the formula of answer 2.

## 7

`engine/audio/fm_song.hpp`: no resemblance (read).

## 8

`engine/audio/fm_song.cpp`: no resemblance (read). Voices are ordered by a clock, and pan, bend
and seeking are our own. Two short lines that move a note by octaves into range are alike, as any hand would write them.

## 9

`engine/audio/song.hpp`: no resemblance (read). The gate warned about the controllers' numbers, which are the MIDI standard's.

## 10

`engine/audio/song.cpp`: no resemblance (read). It reads both formats straight into one list of events, in our own split.

## 11

The facts, `answers.md`: facts only, with one remark (read). The screen passes, and no phrase of the reference's comments
or table beyond single points was found. The remark: in answer 5, the two sentences that begin "The sounding voices compete" and end
"The last winner is let go" tell the choice step by step, close to how the reference makes it. The line after
them, "In effect", gives the same rule as an outcome and is enough. Build from that line.

# Round 2, 2027-01-02: the facts again

## 12

`answers.md`, the two points of answer 5 that begin "When none is free" and "So loudness never counts": facts only (read).
They tell the outcome and no steps, and the outcome is the same as before: in every case tried, of up to
six voices on four channels, both wordings take the same voice. (derived) They replace the line "In effect", which 11 had pointed to.
As the record is never edited, they belong in it as a new round beside the first wording, which is what the builder
had been given.

## 13

`answers.md`, the two measured points at its end: facts only (read). They come from the original game, not from the reference.

# Round 3, 2027-01-02: the two files written anew, and the table

The other eight files are byte for byte those of round 1, so their verdicts stand.

## 14

`engine/audio/fm_driver.hpp`: no resemblance (read). The reworded paragraph tells the outcome, as round 3 of the answers does.

## 15

`engine/audio/fm_driver.cpp`: no resemblance (read).

- The function `gives_way` is a search of our own, from the newest note back to the newest second voice. Nothing of the
  earlier form is left.
- The table `kCurve` still equals the reference's, and the similarity gate still fails on it. That is accepted, because the
  numbers come from the original game. The auditor read the builder's 17 recordings with a reader of its own: they give
  the builder's 4,288 readings. (measured) Solved from those readings alone, with the formula of answer 2, 124 of the 128
  entries have one possible value, and it is ours. (derived)
- The four others were left with two values each. Entries 0 and 1 make no difference to any note. (derived) Entry 0 follows answer
  2. Entries 1, 53 and 121 were taken by one stated rule, the higher of the two. A reading of strength 10 at volume 53, and one of
  strength 121 at volume 17, would settle the last two; it is advised and holds nothing up.

Files that resemble: none.
