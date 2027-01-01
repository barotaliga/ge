---
title: An echo filter's size does not prove an echo: ask whether what it expects comes
date: 2027-01-01
scope: engine/audio/echo.cpp, engine/net/mic_trial.cpp
concepts: [echo-cancellation, headphones, adaptive-filter, correlation]
---

With headphones, game sound in the ear and a voice over it, the canceller still learnt a filter at -25 dB
off chance agreement and cost the voice 10 dB of SNR. A bound on the filter's power cannot tell that
from a quiet speaker. What can: the echo expected, multiplied sample by sample with the next hop of the
microphone, over the expected echo's own power. A real echo gives 1, an imagined one 0, whatever the
levels. Test the canceller with a sound that is unrelated to the voice and as loud as it, not only with
silence played.
