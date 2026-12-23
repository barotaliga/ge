---
type: Fixed
title: The living light leaves no black patch where no tile was worked out, and no dark dots on figures
---

A pixel that asks its sheet where no face lay is lit as the nearest tile of that sheet (`ge::relight::lent_table`, tiles marked `kLent`). Only a face with no sheet at all takes no light.

A figure's flat face (an ammo box's lid) no longer shades itself in dots, and a soft shadow's thin edge on it is smooth: the shader holds the face against its own slope, and starts its search for a blocker at the pixel itself.

Faces of one plane that do not touch no longer share light: a stair's step does not glow with the light of a room under the floor. The light kept for each map is worked out again once.
