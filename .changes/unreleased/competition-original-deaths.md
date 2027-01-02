---
type: Changed
title: The competition ruleset follows smackdown, and shows only each game's own deaths
---

`competition` now works the way Quake's `smackdown` does: how the game looks is yours, and what plays, times or counts for you is refused. In a match it refuses `exec`, `play`, `packet`, `timerefresh` and the sums of `set_calc` and `set_eval`, in every game and under Quake II's `duel`. In Quake it holds the same settings as `smackdown`, so bright skins and the eye's height are your own again; a server still says how bright with `fbskins`, which is now kept to.

Under `competition` and the leagues' rulesets the dead play the game's own animation or burst into its own pieces (`v_ragdoll` and `r_blood_gibs` are held at 0). Hiding dead bodies and gibs is allowed under all of them. Your own settings come back when you leave the ruleset.
