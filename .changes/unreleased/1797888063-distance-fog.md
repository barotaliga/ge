---
type: Added
title: Distance fog in the classic picture of a 46 map
---

The classic picture of a map drawn by its materials takes a fog that grows with distance (`MaterialView::distance`, `brush/app/distance_fog.hpp`): linear or exponential, measured from the eye or straight ahead, over every pass but those whose material asks for none, with the sky hidden or in a fog of its own. A game's module hands it in with a frame (`FrameThings::distance_fog`), and the `q3-look` lab draws it with `--fog`.
