---
type: Fixed
title: JPEG pictures, wasm mods and console logs on Windows
---

On Windows a JPEG with a JFIF header was refused (its segment's length was read before its start), a mod's wasm32 module built by a newer clang was refused (a table index padded to five bytes), console and packet logs were written with CRLF line ends, and an unpacked disc image was left behind after a take-in. All four now behave as on Linux and macOS.
