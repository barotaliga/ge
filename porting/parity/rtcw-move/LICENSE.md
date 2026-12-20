# Licence of porting/parity/rtcw-move

SPDX-License-Identifier: GPL-3.0-or-later

The move's recorder and its harness (README.md here). `harness.c` is compiled together with Return
to Castle Wolfenstein's own game source into one library, and `recorder.cpp` links the
GPL-3.0-or-later game module's records and scenarios, so everything under
`porting/parity/rtcw-move/` is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software Foundation, either
version 3 of the License, or (at your option) any later version (`LICENSES/GPL-3.0.txt`). It is
distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.

Nothing here is built into the engine, a plugin or a game: it is a working tool of the porting
area, run by hand to write two golden tables, and goes when `porting/` goes.
