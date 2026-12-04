---
title: A large remote archive is read by its directory alone, and each entry fetched as a range
date: 2026-12-04
scope: games/shooters_edge/client/tv_demo_source.cpp
concepts: [tv, demo-source, archive-org, dzip, zip, http-range, central-directory, playlist, cache]
---

A TV node pointed at an Internet Archive item that is one 1.45 GB Dzip of 9535 demos.

What worked, and what to keep:

- **Never fetch the archive.** A Dzip's head (12 bytes) says where its directory is; a zip's end
  record is in its last 64 KB. Ask for those ranges (`HttpOptions::to`), then the directory's
  range, and every entry's offset and size is known: the whole item lists for a few hundred KB.
- **An entry is its own range.** A Dzip entry unpacks from its bytes alone (`dzip_entry` with
  `data` 0); a zip entry needs its local header first, whose name and extra lengths are not in
  the directory, so ask the entry's range with slack and ask again exactly when the header was
  longer than the slack.
- **The server may ignore the range.** Hold the answer's cap near the range's size and take the
  piece from the offset it came at (`HttpFetch::offset`), so a whole-file answer is cut off rather
  than read whole.
- **Thousands of entries do not fit a message.** Send a long playlist as its count and a key, and
  let the viewer fetch its entries by that key when it is picked; a key built from the source's
  address and the path (not from the bytes, unknown until fetched) keeps links stable across runs.
- **The parse is testable offline.** `engine/net/file_server.hpp` answers ranges on the loopback:
  serve fixture archives (`dzip_write`, `write_stored_zip`) and run the real listing against it.
