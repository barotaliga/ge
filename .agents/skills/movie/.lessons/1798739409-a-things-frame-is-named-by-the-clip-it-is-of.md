---
title: In a trace, a frame is named by the clip it is of, and what is new says so
date: 2026-12-31
scope: games/shooters_edge/client/movie/movie_trace.cpp
concepts: [movie-trace, false-alarm, skips, slides, leaps, clip, saved-film-synth]
---

`movie_trace` first cried wolf ten times on one Quake III Arena film. A part goes on showing the last
frame of its old clip for a moment after the new one is asked for, so naming the frame by the clip asked for gave
"skips 45 frames in land_back": name it by the clip whose frames hold it. A figure new to the picture
starts as the drawer starts it, and everything after a cut is `moved`. Look at such a line in the trace
file before touching the film: a fault in the numbers handed in looks like one in the film.

A film being saved plays on a synth of its own that is gone when the save is, so its sounds are let go
without a word to it (`MovieReel::saved_`); telling them to stop at the game's close read freed memory.
