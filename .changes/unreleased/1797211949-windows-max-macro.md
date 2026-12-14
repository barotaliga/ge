---
type: Fixed
title: The Windows build compiles again
---
The size checks call `(std::numeric_limits<size_t>::max)()` in brackets, so Windows' `max` macro
no longer breaks the build where `windows.h` is included first.
