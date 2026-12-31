---
type: Added
title: The recordings library reads a recording again when a file beside it changed
---

`RecordingLibrary::set_beside` takes a function that gives a number for what lies beside a recording, such as its description's time and size. The number is kept in the library's index, and older indexes are still read.
