---
type: Added
title: Quake III Arena's maps drawn by their materials
---

A Quake III Arena map can be drawn the way the game's own renderer drew it: every material's stages blended in order, with the game's picture detail and light rules, the sky's box and cloud layers, fog volumes, waving and bulging surfaces, sprites that face the eye, doors and lifts wherever a game has moved them, the views in mirrors and through portal cameras, and curved surfaces closed where they meet and drawn with fewer lines from afar. The `q3-look` lab draws a map from the places players start at and, given the game's own frames from the same eyes, scores each view; over two views of each of the game's 36 maps every view holds 96.7% or more of its pixels within 4 levels of the game's frame, 99.9% on average. The game itself does not draw these maps this way yet.
