---
type: Added
title: A picked game folder stays readable after a restart in store builds
---

`ge::platform::keep_folder_access` keeps the right to read a folder the player picked: a security-scoped bookmark on the Mac App Store, iOS and iPadOS, the document tree's persisted permission on Android. `restore_folder_access` opens them again at launch. Elsewhere both answer at once and nothing is written.
