# fm-song-and-effects: answers

Round 1. "The reference" is two programs: A plays the game's songs and effects anew, B imitates the
computer and its sound card. Every fact is from A, except in 11, which is B's. Marks: (read) as the
reference does it; (derived) worked out by the reader from what it does; (guess) the reference itself says or shows
it is not sure. What was measured on the original game wins over all of this. A is somebody's later
study of the game, not the game.

"Step" of loudness means the chip's 0.75 dB step, 0 loudest and 63 quietest.

## 1

- Nine voices of two operators each, one channel (mono). That holds even on a card with the newer chip. (read)
- Eighteen voices and stereo need the newer chip and a setting the player makes outside the game: the
  environment variable "DMXOPTION" holding "-opl3". (seen)
- Four-operator sounds and the chip's own rhythm section are never used. (read)
- At the start the card's wave choice is switched on, tremolo and vibrato are at their shallow depths, and
  the keyboard split bit (register 8, bit 6) is set, which matters for question 9. (read)

## 2

Most audible of all: the instrument's own loudness for its carrier is NOT used.

- A curve turns any volume from 0 to 127 into 0 to 127, rising faster at the quiet end. Points on it:
  0 gives 0, 27 gives 41, 37 gives 59, 55 gives 81, 79 gives 101, 113 gives 121, 127 gives 127. Straight
  lines between these are never off by more than about 1. (derived)
- Loudness is curve(strength) times (curve(channel volume) + 1), divided by 256 and rounded down: 0 to 63.
  The carrier gets step 63 less that number. (read)
- So half strength on a full channel is 19 steps down, some 14 dB, and the very quietest notes are 47 dB down, as good as silent. (derived)
- To have it exact, sweep strength and channel volume in a song of your own and read the carrier's
  register from a recording: only the 64 results matter, not the curve. (derived)
- The key scaling bits of the instrument are kept. (read)
- Instrument whose two operators are heard side by side (connection bit set): the first operator is turned
  down too. It gets the quieter of its own step and the carrier's. If its own step is 63 it is left alone. (read)
- Instrument whose first operator bends the second: the first operator's step is always the instrument's own.
  The tone's colour does not change with loudness. (read)
- The music setting, 0 to 15 in the menu and times 8 inside, is a CEILING on a channel's volume, not a
  factor. Turning it down leaves quiet channels as they are until it goes below them. (read)
- When the setting changes, sounding notes change at once. The drum channel then takes the
  setting itself as its volume, whatever the song had asked for. (read)
- A channel volume set by the song is also held under the setting as it was when the song (or its present round)
  began, so turning the music up in mid-song shows fully only from the next round. (read)

## 3

- Pitch counts in 32nds of a semitone. The place on that scale is 64 + 32 times the note + the bend. (read)
- The note is the key plus the instrument voice's signed offset, moved by whole octaves into 0 to 95. (read)
- An instrument with the fixed-note flag sounds its fixed note whatever the key, without the offset. (read)
- Bend uses 128 levels, 64 in the middle: two semitones either way, in 32nds. The song format's bend byte is
  halved. Sounding notes follow at once, without a new attack. (read)
- The pitch number is 513 times 2 to the power (place - 284)/384, rounded down. Up to place 283 it is
  written with octave 0. From 284 on, every 384 places are one octave, and the number repeats from 513
  to 1022 with the octave counting up from 0 to at most 7. (derived) Places 352 and 651, and those octaves
  above, are 1 higher than that rule. (read)
- A fault the original is said to have: the very last place of each octave (667, 1051 and so on) gives 876
  in place of about 1024, nearly three semitones too low for an instant. It can only be met through a bend or a detuned
  second voice. (read)
- The place never goes below 0. (read)

## 4

- A flag in the instrument (bit 2) says it has two voices. Both sound on every note, each with its own
  operators, offset and feedback, at the same strength. (read)
- The second is detuned by half the instrument's fine tuning byte less 64, in 32nds of a semitone. This slow
  beating is a large part of the thick sound. (read)
- Both take a voice of the card, so two-voice instruments use up nine voices quickly. (derived)
- The first voice always sounds. The second is left out silently when no voice is free after the first. (read)

## 5

- Free voices wait in line: a released voice goes to the back, and a new note takes the front one. So a
  released note's tail rings as long as it can. (read)
- A note let go keeps its pitch and fades by its release. A repeated key does not stop the earlier one; each
  lasts until the key is let go, which releases every voice of that channel and key. (read)
- When none is free, one voice gives way before the new one starts. The sounding voices compete from oldest to
  newest. A voice beats the one chosen so far if it is the second voice of an instrument, or if its channel
  number is the same or higher. The last winner is let go. (read)
- In effect: with no second voices about, the newest voice of the highest channel. A second voice is
  taken gladly, but a later voice on its channel or a higher one is taken before it. (derived)
- It goes by channel number, never by loudness or age alone. Drums count as the highest channel, so they give way
  first and the low channels, where the tune usually lies, hold. The new note is never refused, even
  when it is on a higher channel. (read)
- A bend makes that channel's voices the newest. (read)
- Open: A numbers a song's channels by first use, as a by-product of turning the song into another format. The game
  works on the song's own numbers, 0 to 14 and 15 for drums, and those are the ones to use. (guess)
- Earlier releases of the game chose otherwise; this is 1.9's way. (read)

## 6

- Drums are keys 35 to 81 on the drum channel, each with an instrument of its own, 47 in all, standing after
  the 128 others in the bank. Other keys are silent. (read)
- A drum without a fixed note would sound as note 60. (read)

## 7

- Obeyed: note on, note off, bend, instrument, volume, pan, all notes off. A note of strength 0 is
  a note off. (read)
- Ignored: modulation wheel, expression, reverb, chorus, sustain pedal and the rest. (read)
- A change of instrument touches later notes only. (read)
- A song runs at 140 ticks a second. A note without a strength takes the last one given on its channel, 127
  at the start. (read)
- A round starts with instrument 0, volume 100 (under the ceiling), pan in the middle and no bend. (guess)
- A looping song begins again at once when it ends, all channels reset. (read) A waits 5 ms first, its own
  choice. (guess)
- Pause: the tunes' notes are let go and do not come back when it goes on, while drums ring out. The song goes on
  from where it stood. (read)
- Stop: all notes are let go and fade by their release. (read)
- With an FM card the title plays "D_INTROA" in place of "D_INTRO" when the game's file has it. (seen)

## 8

Only with the eighteen voices of question 1. Pan 96 and above sounds on the chip's output A alone,
48 and below on B alone, between them both. As cards are wired, A is left: the sides are the wrong way round
against the song's meaning, and the original is said to do that. (read)

## 9

- The chip makes 49,716 samples a second. (read)
- Wave: one turn is 1,024 places. Quiet and loud are added as logarithms and turned into a number at the end,
  with 256 parts to a halving. For place i of the first quarter, the wave's part is the nearest whole number to -256 times
  log2 of the sine of (i + 0.5)/512 of half a turn. (derived)
- The result for a sum s is 2 times the nearest whole number to 1024 times 2 to the power
  (255 - low 8 bits of s)/256, halved s/256 times (whole part). The loudest is 4,084. (derived)
- Loudness has 512 places of 0.1875 dB, each 8 parts of s. Envelope, 4 times the step, key scaling and
  tremolo are added, and at the far end it is silence. (read)
- Waves 0 to 3: sine; only its upper half; both halves upward; the rising quarter of each half with silence
  between. (read)
- Key scaling at its strongest takes 6 dB off per octave. The settings 1, 2 and 3 are 3, 1.5 and 6 dB, out of
  order. (read)
- Envelope speed: q is 4 times the register's rate plus the key's share, at most 63, with h its whole quarters
  and r the rest. Fading goes (1 + r/4) times 2 to the power (h - 13) places a sample on average. Rate 0
  never moves. (derived)
- The key's share is 2 times the octave plus one bit of the pitch number: bit 8 with the split bit set, as the
  game sets it. Without the instrument's rate scaling flag the share is divided by 4. (read)
- The attack uses the same clock, but each tick takes an eighth of what is left, a quarter or half at
  the fastest speeds. So it is a curve, steep first in dB. Attack rate 15 is instant. (read)
- A new note on a voice still fading attacks from where the loudness is, not from silence, and the
  wave starts at its beginning. (read)
- Sustain level 15 means 93 dB down, not 45. Without the sustain flag a held note goes on fading at its
  release rate. (read)
- Tremolo, shallow: a triangle of about 1 dB, 3.7 times a second. Vibrato, shallow: eight stages, 6.1 turns
  a second, up to 7 cents. (derived)
- Feedback: the mean of the first operator's last two outputs moves its own wave. At setting 7 a full output
  moves it by two whole turns, each setting lower by half that. (derived)
- An operator that bends another moves it by its plain output, as places of the wave: up to four turns. (derived)
- All voices are added and cut off at 16 bits. (read)
- Left out as not audible: single-sample delays between operators and sides, and the exact sample on which an
  envelope ticks. (read)

## 10

Measured on the original and already settled, so not repeated: distance, sides, levels, the map that hears
everything, and who gives way. A agrees on full to 200, silent from 1,200, and on giving way. Its law for
the sides is a plain straight line, which the measurement refutes. (read)

- No pitch change in 1.9. Earlier releases moved every sound a little at random. (read)
- A sound holds its own rate, nearly always 11,025 a second. Its first 16 and last 16 samples are
  padding and are not played. Very short ones, 48 samples or fewer, are not played at all. (read)
- The samples are 8 bits, 128 in the middle. (read)
- How the original fits a sound of another rate, and how it rounds and cuts off a sum of several, is not known
  to either program. Measure it. (open)
- The reference smooths sounds on the way up to a modern rate. That is its own taste: the original sent
  its plain samples to the card. (guess)

## 11

What a recording made with B carries that the card does not. Its version is the one the builders' rig uses.

- The FM sound is made at 44,100 a second, not 49,716, with its envelopes' attack fitted by trial to a
  like length. High overtones of bright sounds fold differently. Pitch, loudness steps, waves, tremolo and
  vibrato agree with 9 to well under what can be heard. (read)
- FM is doubled before it is mixed with the effects, so four voices at full swing can already be cut off.
  Balance between music and effects in the recording is B's choice, not a card's. (read)
- The card's own mixer: B uses 1.3 dB a step for music and for effects where the maker's book says 2, and a straight
  line for the main volume. At full, its starting state, nothing is changed. (read)
- Effects are drawn up to 44,100 by straight lines between samples. No filter of the card is imitated. So
  recordings are a little duller than plain samples and a little brighter than a filtered card. (read)
- On a Sound Blaster 16 the rate asked for is the rate used. On older cards it is a million divided by
  a whole number: 11,025 becomes 10,989 or 11,111, a tenth of a semitone. (derived)
- A recording of the chip's commands has times in whole milliseconds, leaves out a write that changes nothing and
  the timers, and starts at the first key-on with what was set before it. (read)
- The best witness for the music is therefore the command recording, not the sound. (derived)

Round 2. What was measured on the original game by the builder, over round 1.

- To 3: a fixed note is not moved into 0 to 95; 96 is played as 96. The first round's rule holds for other
  notes. (measured)
- To 5: notes let go at the same moment are released oldest first. (measured)

Round 3. This replaces, in answer 5, the three points from "When none is free" to "when it is on a higher
channel". They told the choice step by step; build from these instead.

- When none is free, one voice is let go so that the new note can sound. If no second voice of an instrument
  is sounding, it is the newest voice on the highest channel in use. If some are, everything older than the
  newest of them is safe, and the same rule picks among that one and what began after it. (derived)
- So loudness never counts, and age only parts voices on one channel. Drums are the highest channel and usually
  go first, while the low channels, where the tune mostly lies, hold. The new note is never refused,
  even on a higher channel. (derived)
