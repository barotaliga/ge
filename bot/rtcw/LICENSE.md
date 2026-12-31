# Licence of bot/rtcw

SPDX-License-Identifier: GPL-3.0-or-later

Return to Castle Wolfenstein's module of the standalone bots (docs/sebot.md, docs/goals/M77gz.md).
Everything under `bot/rtcw/` is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software Foundation, either version
3 of the License, or (at your option) any later version (`LICENSES/GPL-3.0.txt`), with the
additional terms named in `games/shooters_edge/games/rtcw/LICENSE.md`, whose network client and tables it
links. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
or FITNESS FOR A PARTICULAR PURPOSE.

A `sebot` that includes it goes out as GPL-3.0-or-later as a whole; one built without the game
(`SE_GAMES` naming others) keeps the tier of the rest of `bot/`. No other directory includes its
files but the table of games the build writes (`bot/CMakeLists.txt`).
