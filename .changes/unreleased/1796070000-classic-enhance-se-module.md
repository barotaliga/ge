---
type: Changed
title: Classic enhance is a Shooter's Edge module, picked by SE_MODULES
---

Classic enhance moved from the genre modules (`genres/`) into Shooter's Edge (`games/shooters_edge/classicenhance/`) and is picked by `SE_MODULES`, a list in the style of `SE_GAMES`: every module when it is not set, and `-DSE_MODULES=` builds Shooter's Edge without classic enhance. The plugins' switch that left it out before is gone; genre modules are always built. Its tool is still `classicenhance`.
