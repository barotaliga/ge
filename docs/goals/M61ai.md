Status: done
Milestone: **Whole-number arithmetic**: fixed-point numbers and whole-number angles that give the same bits everywhere
Exit: `engine/core` holds both with tests at every edge (largest, smallest, wrap, division by zero) and a golden table, equal on every platform CI runs
Labs: none
Priority: 25
Phase: 1.5

**Done**: `engine/core/fixed_point.hpp` (`Fixed`, `Turn`), held by `tests/core_fixed_point_test.cpp` and
`tests/golden/core_fixed_point.txt`. A caller names the overflow rule at each product, quotient and conversion
(`Over::wrap`, `Over::hold`); a game whose own quotient gives up earlier tests for that before it calls.

Asked for by the owner on 2027-01-02: what another game needs goes in the engine, and sprite drawing is the
engine's. The games it is for are a sprite shooter in rooms (Doom, later Duke Nukem 3D) and an original
2D game. This file says all there is to build; the thread opens no game's source, no GPL directory of this tree
and not the game's ledger in `porting/`.

- **Fixed point**: a 32-bit number with 16 bits of fraction: sums that wrap, a product through 64 bits, and a
  quotient. What each does when the result does not fit is a rule picked by the caller and written down. To and from
  whole numbers and doubles; print and read without loss.
- **Angles**: a full turn is 2 to the 32nd and wraps; to and from radians and degrees; the smaller turn
  between two.
- No sine table: a game that needs one exactly hands its own in.

`engine/hops/forward/fixed.hpp` is something else (look before naming). A small row: about one file and its test.

- **Written in:** engine; the thread works under MPL-2.0.
- **Starts after:** nothing.
- **Can run beside:** every other row.
