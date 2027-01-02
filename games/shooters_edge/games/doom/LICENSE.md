# Licence of games/shooters_edge/games/doom

SPDX-License-Identifier: GPL-2.0-or-later

The game module of Doom and Doom II in Shooter's Edge (`SE_GAMES`, docs/goals/M61.md). Everything under
`games/shooters_edge/games/doom/` is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software Foundation, either
version 2 of the License, or (at your option) any later version (`LICENSES/GPL-2.0.txt`). It is
distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.

A build picks it by `SE_GAMES` and goes out under its tier (`cmake/Licence.cmake`). No other game
module includes its files (`tools/check-plugins.mjs`); the shared code reaches it through the
module tables (`server/game_module.hpp`, `net/net_module.hpp`, `client/module/client_module.hpp`,
`bots/bot_module.hpp`).
