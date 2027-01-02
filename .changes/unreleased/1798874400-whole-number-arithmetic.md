---
type: Added
title: Fixed-point numbers and whole-number angles
---

`core/fixed_point.hpp` has a 16.16 fixed-point number and an angle that wraps at a full turn, each one 32-bit integer with the same bits on every platform. Each product and quotient names what happens when the result does not fit: wrap, or hold at the largest or smallest value.
