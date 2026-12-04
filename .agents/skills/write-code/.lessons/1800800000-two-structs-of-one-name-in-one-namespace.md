---
title: Two structs of one name in one namespace, in two headers no file includes together, build and pass their tests, then crash in the one program that links both
date: 2026-12-04
scope: games/shooters_edge/client
concepts: [odr, one-definition-rule, duplicate-struct, same-name, labs-executable, asan, segv, grep-before-naming]
---

A reader's result type was named as a struct already in the same namespace in another header.
No file included both, so nothing failed to compile; each test linked one of them and passed.
The `labs` executable links everything: the linker kept one struct's implicit move assignment
for both, and the first lab that used the new type died in a string's assignment with a wild
address (ASan reports a plain SEGV, no overflow, since no access was out of bounds).

Before naming a type in a shared namespace, grep for the name:
`grep -rnE "struct <Name>\b" games engine genres`. A crash inside an implicit `operator=` or a
destructor of a small plain struct, only in a program that links more, is this until shown
otherwise.
