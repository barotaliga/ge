---
type: Added
title: Demo videos say what they show, and video.cfg sets how they are made
---
A video made with `-demovideo` writes the map, the clock, whose eyes and the score in its upper left, in the packs' own console font when they carry one, with the chat (`say`, `say_team`), the pickups and the deaths the recorded player read under them and the centre prints in the middle. It draws in the newer look (the modern look and every classic-enhance switch at its default) whatever the player plays with, then reads `video.cfg` from the game folder for `demo_video_size` (1080p), `demo_video_fps` (60), `demo_video_codec`, `demo_video_text`, `demo_video_messages` and `demo_video_hud`; the command line still wins.
