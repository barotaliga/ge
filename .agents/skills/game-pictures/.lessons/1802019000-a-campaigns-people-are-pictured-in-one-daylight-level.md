---
title: Return to Castle Wolfenstein's characters are pictured in one daylight level, woken by hand
date: 2026-12-25
severity: medium
scope: games/shooters_edge/rtcw
concepts: rtcw campaign picture monster trigger-spawn briefing scene timescale quality
---

- Nearly every character of a level sleeps (spawn flag 1) until the level's script calls it, so a
  player stood at its place in the map file looks at an empty room. A private build with a cheat that
  sets `RtcwCampaign::waking` and stands the player where a trace is clear finds each in a second.
- Most levels open on a briefing or a filmed scene. `forest` has no scene, daylight, and a score of
  soldiers; give each soldier another guest (`rtcw_guest_for`) and one start shows them all. Its
  alarm fails the mission and loads the level again: leave `missionfailed` out of that build.
- `timescale` is no setting of this game's client. Below ten frames a second a flame that lives 50 ms
  is seen late and dark: compare it with the same game at home at the same frame rate first.
- A missile that is nothing but a ball of light is easy to miss missing: look for the bolt itself, not
  for the light it throws on the ground.
