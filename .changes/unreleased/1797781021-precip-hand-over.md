---
type: Added
title: The precip flight flown on the side device reaches the frame
---

`render::hand_precip_side` puts the particles flown on the native side device's compute queue into the frame's own buffer, and `Precip::flown_aside` keeps the frame's flight from running too, so a frame can draw what the async queue flew. The particles match the frame's own flight bit for bit.
