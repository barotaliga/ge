---
title: A recording's bytes are unwrapped by unwrap_recording, never by unpack_one alone
date: 2026-12-31
scope: games/shooters_edge/client/demos, games/shooters_edge/cli
concepts: [demo, packing, mvdz, unwrap-recording, wrapping]
---

`vfs::unpack_one` knows archives and compressors; a game's own packing (`ClientModule::packings`, QuakeWorld's
`.mvdz` and `.qwz`) is not one. Code that takes a recording's bytes and does not go through `open_demo` calls
`client::unwrap_recording`, which undoes both. A lab that called `unpack_one` measured an `.mvdz` as
"bytes" at ratio 1.00 and passed.
