---
type: Added
title: Voice chat in Quake III
---

On a Quake III server of ours with `sv_voip 1`, players talk and hear each other with the same keys, targets and mutes as in Quake, QuakeWorld and Quake II, and in a match started from the window when `cl_voip` is on. `voicetarg`, `muteall`, `vignore` and `cl_voice_from` work there, and `record` keeps both sides of the talk. Other programs' clients and servers are sent none of it: the voices ride behind a message's end, and only between two ends that have both said they read them.
