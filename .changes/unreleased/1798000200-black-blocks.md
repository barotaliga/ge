---
type: Fixed
title: No black blocks on the walls at the low picture qualities
---
On a software renderer the modern look drew small black blocks along the edges of walls and floors, most of all at r_quality 1. A texture's smaller copies are now measured without asking the driver, so every block has its texture.
