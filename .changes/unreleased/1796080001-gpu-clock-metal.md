---
type: Fixed
title: The GPU clock calibrates on Metal
---

The GPU clock's calibration writes its timestamps from a render pass that clears one texel, since Metal writes none for an empty compute pass. On a Mac, the calibration used to read 0 and the load monitor's GPU lane stayed empty.
