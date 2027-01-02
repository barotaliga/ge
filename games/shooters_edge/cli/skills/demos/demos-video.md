---
name: demos-video
part-of: demos
description: "Saving a demo, or a moment of it, as a video file with sound from the command line: finding the moment, whose eyes, size, quality, and a file that plays on a phone."
---

# A demo as a video

One command, and no window opens:

```
secli demos moments 1                                 the best moments, when and whose
secli demos video 1 kill.mp4 --from=4:31 --to=4:50 --player=ann
```

The demo is a number of the last `secli demos find`, a demo's name or a file.

1. **Which part.** He named a time: use it. He said "the best part" or "his quad run": `secli demos moments
   <demo>` lists them, the best first, with `from` and `to` ready for the command, `at` the moment itself, and
   whose it is. `--player=<name>` lists one player's alone: use it whenever he asked for somebody's. A change of
   the lead is a team's (`side`) and little to look at; a kill, a streak or a power run films better
   (an air kill is a rocket or grenade that hits a player in the air: rare, so it ranks high). Ask the demo the
   player recorded: one converted from it may list none. For a
   shorter video keep `at` inside: two seconds before it, two after. Times are minutes and seconds from the start
   of the demo you named, also when `--player` is seen in another's demo. No `--from` and no `--to` is the whole
   demo, which takes long and makes a big file: ask first.
2. **Whose eyes.** `--player=<name or slot>`. In a demo of everybody: anybody; without it the picture follows
   the action. In one player's demo: he himself, or another who recorded the same match beside it. In players'
   demos joined (`.geds`): any of them; without it the first.
3. **Make a short one first**: `--size=480p --fps=30` and five seconds. Look at it, then make the real one.
4. **Tell him** the file's whole path, its length and its size.

| Flag | What it does |
| --- | --- |
| `--size=720p` | `480p`, `720p`, `1080p` (without it), `1440p`, `4k`, or `upright` for a phone held upright |
| `--fov=110` | how wide it shows the game, 60 to 140, counted as his own `fov` is: a higher number shows more round him and everything smaller. Without it 90, and 110 when upright |
| `--fps=30` | pictures a second; 60 without it |
| `--clean` | the picture alone: no status bar, no words, no chat |
| `--classic` | the original game's look |
| `--dry-run` | prints the command it would run, makes nothing |

- **How long it takes.** With a graphics card less than the moment's own length, and about a minute to start. On
  a machine without one, many times longer: a few seconds at 480p take minutes. It says on stderr how far it
  is; give the command the time, or run it in the background.
- **A file that is there already is refused**: name another.
- **Quality** follows the size: the file is made for uploading at any of them, so a better picture is a larger
  `--size`. What he always wants can stand in `video.cfg` in the game's folder (`demo_video_size 1440p`,
  `demo_video_fov 100`, `demo_video_fps 60`, `demo_video_hud 0`, `demo_video_messages 0`); a flag wins over it.

## It must play on his phone

The `.mp4` is H.264 with AAC sound, which phones, browsers, chats and video sites all play. The answer's
`plays_anywhere` says whether that came true.

- macOS and Windows make it themselves.
- On Linux the game has no H.264 of its own: the command uses `ffmpeg` when it is installed. Without it the
  file holds AV1 and Opus: computers and video sites play it, many phones do not. Say so, and name the remedy:
  install `ffmpeg` and run the command again.
- Another ending is another kind: `.webm` for the web, `.mkv`, `.gif` (short, small, no sound).

## For Instagram, TikTok or YouTube Shorts

```
secli demos video 1 kill.mp4 --from=4:31 --to=4:50 --size=upright
```

1080x1920, drawn for it: the chat and the score stand where those sites put no buttons, the status bar at the foot
from side to side (their own caption may lie over it once it is published). Look
for a moment in which what matters is in the middle: the sides of the wide picture are gone, though the view is made
wider for it (`--fov=90` brings people closer, `--fov=120` shows still more). `--clean` when he
writes his own words over it. A YouTube Short may last 3 minutes, TikTok 3 for every account, Instagram 15;
the answer says when it is too long. Watching a demo in the game, U saves the moment upright.

Several moments in one video, slow motion, cameras of his own, titles or music: that is a film, the
`movie.md` topic.
