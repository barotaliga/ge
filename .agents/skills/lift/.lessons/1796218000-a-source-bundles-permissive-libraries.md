---
title: A GPL release bundles permissive libraries; exclude them by file, or code written from the same standard fails the audit
date: 2026-12-02
scope: .agents/skills/lift/gpl-sources.json
concepts: [gpl-audit, exclude, vendor-code, zlib, deflate, false-positives, hex-digit]
---

Adding Quake III Arena to the manifest failed `engine/core/deflate.cpp`, `engine/core/inflate.cpp`
and `engine/lab/deflate.cpp`: the release keeps a copy of a zlib-licensed inflate inside one of its
own source directories, and ours follow the same RFC. Vendor code is not always a directory of its
own, so `exclude` takes a single file as well as a directory (`tools/similarity.mjs audit`). Before
running the audit on a new source, list its files by name (`git ls-tree -r --name-only`, which
reads no code) and exclude every third-party library, compiler and editor it ships. A new source
also shifts what counts as an idiom: 10 reviewed entries went stale and 21 small helpers (a hex
digit's value, a base64 character's value) became warns, each reviewed by reading OUR function only.
