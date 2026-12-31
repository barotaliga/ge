# Licence of games/shooters_edge/games/rtcw

SPDX-License-Identifier: GPL-3.0-or-later

Return to Castle Wolfenstein's game module of Shooter's Edge (`SE_GAMES`, docs/goals/M77.md).
Everything under `games/shooters_edge/games/rtcw/` is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by the Free Software Foundation,
either version 3 of the License, or (at your option) any later version (`LICENSES/GPL-3.0.txt`),
with the additional terms the game's own source release carries under section 7 of that licence
(its warranty and liability disclaimers, notices and trademarks). It is distributed WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

A build that includes it goes out as GPL-3.0-or-later as a whole (`cmake/Licence.cmake`); a build
without it (`SE_GAMES` naming other games) keeps its own tier. No other game module includes its
files, and no GPL-2.0-or-later or MPL-2.0 directory depends on it (`tools/check-plugins.mjs`). It
links the third generation's kit (`kits/gen3`, GPL-2.0-or-later) and never Quake III Arena's module.
The shared code reaches it through the module tables (`server/game_module.hpp`,
`net/net_module.hpp`, `client/module/client_module.hpp`, `bots/bot_module.hpp`) as each lands.

Its source is read directly only for this module, by a session that writes nowhere else
(AGENTS.md § THREE LICENCE TIERS; the `lift` skill § One licence per session).
