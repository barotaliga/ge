---
type: Added
title: pictures of palette numbers, lit in steps
---

A palette frame (`render/palette_frame.hpp`) draws faces and sprites as palette numbers, each pixel
through a light table's row by its light and its distance (`render/palette_light.hpp`), and shows
them in a palette chosen each frame. The sprite pass takes frames of numbers too.
