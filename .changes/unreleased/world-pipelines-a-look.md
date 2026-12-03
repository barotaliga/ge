---
type: Changed
title: Each look's world pipeline is compiled from its own shader code
---

The map's draw was one shader every look paid for. It is now a pipeline a look (modern, OpenGL, software), each compiled from the code its look runs: the OpenGL look's is a quarter of the size it was, the software look's a third. The pictures are the same.
