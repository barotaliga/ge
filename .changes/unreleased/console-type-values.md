---
type: Changed
title: type on a setting lists its values; meta is now macro
---

`type <setting>` now also says what the setting takes and lists each value with what it does, the one it holds now marked, as `help` does. The console command that builds a setting whose levels set others is now `macro` (it was `meta`): `macro race 0 "r_bloom 0" 1 "r_bloom 1"`, and `cvarlist` marks one `[macro]`.
