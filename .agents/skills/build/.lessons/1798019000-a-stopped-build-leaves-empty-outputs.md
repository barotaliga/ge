---
title: A build stopped half way leaves empty generated headers and objects without their headers' list
date: 2026-12-23
scope: build
concepts: [ninja, interrupted-build, undefined-symbol, generated-header, deps, wgsl]
---

After ninja is killed, the next build can fail with "'x' is not a member of 'ge::wgsl'" (an embed
header of 0 bytes under `build/debug/gen/`) or an undefined symbol at the link (an object ninja
holds as built but knows no headers of). Neither is your change. Stop ninja with `pkill -INT -x
ninja`, never `-9`, and before you build again delete what it left:
`find build/debug/gen -name '*.hpp' -size 0 -delete`, and the objects
`ninja -C build/debug -t deps | grep '#deps 0,'` names.
