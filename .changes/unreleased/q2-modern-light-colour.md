---
type: Fixed
title: Quake II's modern look no longer washes red under the rebaked light
---

With classic enhance's rebaked light, Quake II's modern look (r_quality 1 and up) came out red, far too bright and blotchy, its lamps blown out to white. A map whose own light is coloured now keeps its lightmap's colour and brightness, the rebake giving only the light's direction, so q2dm1 and base1 are lit like r_quality 0 again. `classicenhance run --maps` also limits Quake II's lightmaps stage to those maps.
