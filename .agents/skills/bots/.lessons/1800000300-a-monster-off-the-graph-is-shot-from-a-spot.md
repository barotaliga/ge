---
title: A monster on no reached node is shot from a spot that sees it, but never a flyer
date: 2026-11-29
scope: plugins/shooterbots/way_parts.cpp, plugins/shooterbots/way_through.cpp, plugins/shooterbots/bot_arsenal.cpp
concepts: [way-shot-spot, prey-spot, flyer, range-fall, weapon-score, campaign-kills]
---

- The 100% run skipped every monster whose nearest node he did not reach. Shooting it from the
  nearest reached node within 900 units whose eye sees its middle (`way_shot_spot`, cached for
  3 s per monster) is right only once the map is walked: from the first plan on, hipend lost its
  finish (Armagon fought from a spot with the shotgun from 1 s) and r2m5 lost 15 kills. It is
  gated by `WayThrough::spots_on`, set when there is nothing to explore for kWayIdle_s. The first
  plan's search is empty, so gating on `far < 0` alone is not enough.
- Keep the old `continue` for an unreached monster when the gate is shut. A build that let the
  gate skip the `continue` chased every unreached monster, and that is how e1m3 showed 2 to 43
  kills: its zombies' nodes count as unreached but are not. That is the next lead.
- Flyers get no spot. jail1's flyer, hovering over the cell block, got a new spot every 3 s, and
  he followed it off the edge for minutes: 34 to 5 kills. A monster with the fly or swim flag, or
  with no floor 48 units under its feet (Quake II's view has no flags), gets no spot.
- Judge a change to who is chased on the packs too (hipend, hip2m4, r2m5, jail1), not only the
  15 base maps: the base maps hid all three losses above.
- Owner's ask (weapon by range): `weapon_score` already chose by range. `Fighter::range_fall`
  (campaign only) makes the slow nailguns, the plain scatter and the machine guns fall off past
  600 to 1000 units. On 22 maps it changed only r2m5 (75 to 87 kills). The matches keep their
  tuned curves.
