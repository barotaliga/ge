---
type: Fixed
title: The shared compiler cache survives an update of the same compiler version
---

On Linux the compiler cache told compilers apart by their bytes, so when the distribution
repackaged the same GCC version (13.3.0 with one library header fixed) every new container
compiled the whole tree. The compiler is now named by its make, version, distribution and CPU;
the headers a file reads are still compared by content.
