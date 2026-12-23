---
type: Fixed
title: Return to Castle Wolfenstein builds again with Clang and on arm64 Linux
---

Some of its files used the standard library's copy and compare helpers without naming the header they
are in, and one list was built in a way that GCC on arm64 refused.
