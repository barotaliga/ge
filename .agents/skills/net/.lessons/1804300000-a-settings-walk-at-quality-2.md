---
title: Walk a page that draws at r_quality 2, and take one picture at 9
scope: games/shooters_edge/web
concepts: [settings-page, preview, chromium, swiftshader, trial, firefox, webkit]
date: 2027-01-01
---
On the software adapter the preview's first picture takes 5 minutes at the shipped quality 9 and 70
seconds at 2 with the upscaled graphics off, 11 seconds a change after it. So set the config in
`localStorage` (`ge-config`, `finer`) before the page opens, walk every control at 2, and take one
picture at 9 at the end. The device is lost when Chromium presents the canvas there ("A valid
external Instance reference no longer exists"): hand the page a texture of your own from
`getCurrentTexture`, copy it out, and lay it over the canvas before the screenshot. Firefox
(`-headless`, geckodriver) and WebKit (`webkit2gtk-driver` under `xvfb-run -a`) have no WebGPU in
the container: they show the page's stand-in picture, which is the check they are for. A window that
is open leaves the rest of the page inert, so close it (Escape) before the next control.
