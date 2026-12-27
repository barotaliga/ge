---
type: Added
title: A match can be streamed live to a video service (the engine's half)
---

`engine/broadcast` (`ge::broadcast`) sends a live capture to Twitch, YouTube or any RTMP server over TLS: the bitrate follows a slow connection without losing pictures, a lost connection is made again, and the stream key is kept in the system's own password store and shown nowhere.
