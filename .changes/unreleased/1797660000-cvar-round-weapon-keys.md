---
type: Removed
title: Weapon keys lose their micro-options (cvar round)
---

`cl_quickweapon_prio2` is gone: +attack2 fires the hitscan guns, best first (lightning, super shotgun, shotgun). `cl_quickweapon_preview` folds into `cl_quickweapon_hide`: 0 shows the weapon +attack would fire see-through in hand, 1 shows none. `cl_weaponhide_axe` and `cl_weaponforgetorder` are gone (letting go of the attack puts the weapon away for the shotgun, the axe without one; a weapon key keeps its list as typed), and so is `cl_c2sImpulseBackup` (the last three moves are always checked for a weapon key before a packet is held back).
