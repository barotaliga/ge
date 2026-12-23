---
type: Added
title: A light solve can be told to stop
---

`relight::Spec::stop`: a flag another thread sets when the world the light is worked out for goes away. `build_field` then returns an empty field within a few hundredths of a second, where the caller used to wait seconds for the whole solve.
