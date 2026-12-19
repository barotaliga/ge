// Return to Castle Wolfenstein's defs are in a build only with its module (SE_GAMES, M93g): every
// header of `rtcw/defs/` includes this one, so code that reads them in a build without the game
// fails to compile here. Shared code asks the built games' module rows instead.
//
// ge:summary Return to Castle Wolfenstein's defs refused in a build without its module
// ge:keywords se_games built-games defs-guard rtcw wolfenstein m93g
// ge:skill classic
#pragma once

#if defined(SE_BUILT_RTCW) && !SE_BUILT_RTCW
#error \
    "Return to Castle Wolfenstein is not in this build (SE_GAMES): read it through its module row, not its defs"
#endif
