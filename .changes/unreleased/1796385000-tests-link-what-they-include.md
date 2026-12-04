---
type: Changed
title: A test links only the libraries it includes
---

Each test executable now links the libraries of the directories its includes reach (`cmake/TestLinks.cmake`) and no others. One test builds from an empty tree in as few as 18 steps where every test took 2,345, `make test T=core_` no longer builds the games, no test links both games, and a change to one library relinks only the tests that use it (Fall Line's simulation: 43 tests, not 1,185). `build/<preset>/test-links.txt` lists what each test got; a library a test uses through none of its headers is named in the test with `// test-links: <target>`.
