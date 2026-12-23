Status: done
Milestone: **A served match's broadcast for any game on the kit**: recorded whole by the server core and watched, off the calls a served match already answers
Exit: `kits/gen3/serve_tv.hpp` takes a match on `serve.hpp` off its rules (`serve_tv_capture`), writes it (`serve_tv_frame`, `serve_tv_keyframe`) and fills the core's watch hooks (`tv_watch_hooks`); Quake III Arena's `q3_serve_tv` is aliases on it and one place to stand
Labs: `se-q3-dedicated` (`tests/gen3_serve_tv_test.cpp`, `tests/shooters_edge_q3_tv_test.cpp`)

**Built (2026-12-22).** A game adds `rules_state(n) const` and where a watched player stands. A
Team Arena match is now broadcast with its players' numbers in the order its clients read them, as
its snapshots always were.

Next: M77bs, a broadcast written as a client's recording.
