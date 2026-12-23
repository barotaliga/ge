---
type: Fixed
title: Texture and light settings change the picture at once
---

`r_upscaler`, `r_textures_upscale`, `r_models_upscale`, `r_rebake`, the bloom and the other settings a level is read with now change the picture as soon as they are typed, bound or set, in your own game, on a server and while watching a recording. Before, only closing the menu in your own Quake or Quake II game did it, and Quake III needed the level loaded again. Several typed in a row load the level again once. `r_reload`, `sky` and `timerefresh` work in Quake III, on a server and in a recording too.
