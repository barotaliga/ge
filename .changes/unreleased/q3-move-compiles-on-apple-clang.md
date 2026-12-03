---
type: Fixed
title: Quake III Arena's player move compiles on Apple Clang
---

Three tests of a speed against nothing were written as a number used for a yes or no, which Apple Clang refuses under the tree's warnings. They compare with zero now; the move's bits are unchanged.
