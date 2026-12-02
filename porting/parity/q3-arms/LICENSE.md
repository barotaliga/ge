# Licence of porting/parity/q3-arms

SPDX-License-Identifier: GPL-2.0-or-later

The weapons' and items' recorder and its module harness (README.md here). `harness.c` is compiled
together with Quake III Arena's own game source into one module and copies the arithmetic of its
server-side routines, and `recorder.cpp` links the GPL-2.0-or-later classic and progs plugins, so
everything under `porting/parity/q3-arms/` is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by the Free Software Foundation,
either version 2 of the License, or (at your option) any later version (`LICENSES/GPL-2.0.txt`).
It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.

Nothing here is built into the engine, a plugin or a game: it is a working tool of the porting
area, run by hand to write one golden table, and goes when `porting/` goes.
