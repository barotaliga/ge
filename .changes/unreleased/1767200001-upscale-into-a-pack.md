---
type: Added
title: Upscaled graphics for ezQuake, or for a friend
---

`secli upscale quake --out=quake-upscaled.pak` upscales everything of a game and puts it in one file (`.pak`, `.pk3`, `.pk4`, `.pkz` or `.zip`, or a folder) that ezQuake loads by itself. `--map=dm3 --out=dm3.pk3` takes one map's textures alone. It goes on where it was when it is stopped, and takes what is upscaled already. The upscaled files are now also kept under the names ezQuake looks for; what you have is moved over, not made again.
