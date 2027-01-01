---
title: A page's sound is checked by keeping the buffers it schedules, with nothing drawn
date: 2026-12-31
scope: engine/web, games/shooters_edge/web
concepts: [hub, web-audio, page-audio, playwright, sound, viewer-files, page-files]
---

Nobody listens in the container, and a drawn frame there takes seconds, so the sound would come in
scraps. A Playwright script that wraps `AudioBufferSourceNode.start` before the page loads keeps
every piece with its start time and writes one WAV; with `GPUQueue.submit` made to do nothing the
viewer runs at full speed and half a minute of a match takes half a minute. Judge the WAV by its
seconds, peak, level and a picture of its wave (`showwavespic`): shots and steps stand out as spikes.
A sound the hub does not send is silent without a word, so hold the list each game sends
(`page_files`) in a test instead of listening for what is missing.
