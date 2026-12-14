# replay-export-clock: questions

The engine's capture (engine/capture, with engine/replay) gains the run that turns any game's
recording into a video: a fixed frame clock over the recording, a clip of it, every sound placed on
the sample its frame falls on, and an animated GIF as the other output. A game hands the engine a
step that reads its next recorded frame (and whether it started a level or ended), a call that
draws one picture at a time, and a call that starts a frame's sounds into the engine's synth; the
game keeps its world, HUD, words and sounds. Every lab digest of an exported recording must stay
unchanged.

1. What does the run take, and which of it is checked before it starts?
2. What is the recording's timeline, and how does each frame read move it?
3. Which picture times are drawn, and which recorded frames are read before each?
4. At what time inside the recorded frames is each picture drawn?
5. How is a clip chosen: by a start and length, and by a highlight?
6. How are a frame's sounds placed in the video, and which are left out?
7. How is an animated GIF made instead of a video?
8. What does the run report, and when does it fail?
