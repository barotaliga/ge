---
type: Changed
title: Wall marks stay whole in crowded places, and a gen3 game may light models by the map alone
---
A mark's surface limit counts only the surfaces its box meets. `ModelOnFrame::least_light` scales
the small even light added to a model (0: none).
