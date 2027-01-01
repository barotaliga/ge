---
title: Whether a light lays a pattern is measured on what it adds, never on the whole picture's contrast
date: 2027-01-01
scope: engine/lab/labs/gpu_underwater_lab.cpp
concepts: [contrast, limit, off-on, threshold, metal, light-shafts, pattern]
---

`gpu-underwater` asked that the picture's contrast rise by 15% with the shafts on. Turning the shafts
from orange to blue left them plain to the eye, yet the rise fell to 15.5% here (passed) and 12.5% on
Apple's adapter (main red for hours): the bright surface decides that number. Measure on less off, less
its local mean, and set the limit between the real value and a control: the same light spread evenly
(edit the shader for one run). A check that passes within a few percent of its limit is red elsewhere.
