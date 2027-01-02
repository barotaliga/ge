---
title: A plain 0 for a Fixed field builds under GCC and is refused by Clang
date: 2027-01-02
scope: kits/gen1
concepts: [fixed-point, clang, missing-braces]
---

`core::Fixed` is a struct, so `Side{0, 0, "-"}` fills its `raw` by brace elision: GCC builds it, Clang
stops at `-Wmissing-braces`, which only `make clang-syntax` or the precheck shows, late. Write `{}` for
zero and `from_units(n)` for the rest. A field compared with 0 is compared by `.raw`.
