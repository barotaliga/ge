# replay-between-frames: questions

The engine's replays (engine/replay) gain drawing a recording between its frames, so a recording
plays smoothly whatever rate it was recorded and drawn at. Any game's recording player hands the
engine each frame's moving parts (a time, the view, the players and other things, each with a place,
angles and a few flags) and asks for the picture at a time; the game keeps its recording format, its
own extra scene (a hook drawn between and past the frames) and which of its flags mean a respawn or a
gib. Every lab digest of a recording played must stay unchanged, so every number must match.

1. Which frames are held, and when may two of them be drawn between?
2. What fraction does a picture at a time stand at?
3. How are two angles drawn between?
4. When is a player drawn between two frames, and when at the newer one?
5. When is any other thing drawn between, and when at the newer one?
6. What is the curve through the frames either side, when is it used, and how is it built?
7. What is the steady clock, and how does each frame's time on it follow the recording's stamps?
8. What is a player's own clock, how is it worked out, and how is a player drawn on it?
9. What is a stride, when does it start and end, and how is a thing drawn on it?
10. How is the view (eye, angles, field of view, velocity) drawn between?
11. What does a picture count, and what does the game's extra scene get?
