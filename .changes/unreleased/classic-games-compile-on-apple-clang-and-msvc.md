---
type: Fixed
title: Quake III Arena's player move compiles on Apple Clang, and Quake II's server under MSVC's warnings
---

Three tests of a speed against nothing in Quake III Arena's move were written as a number used for a yes or no, which Apple Clang refuses under the tree's warnings. They compare with zero now; the move's bits are unchanged. In Quake II's server, a monster's sound passed its reach as a whole number picked by a condition and the guard round a call into the game's library set a jump buffer in a C++ function: MSVC refuses both under its warnings, so the reach is a float and the guard holds that one warning off for itself.
