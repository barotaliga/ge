// Quake II's defs are in a build only with its module (SE_GAMES, M93g): every header of `q2/defs/`
// includes this one, so code that reads them in a build without Quake II fails to compile here.
// Shared code and another game's remix ask the built games' module rows instead.
//
// ge:summary Quake II's defs refused in a build without its module
// ge:keywords se_games built-games defs-guard q2 m93g
// ge:skill shooter
#pragma once

#if defined(SE_BUILT_Q2) && !SE_BUILT_Q2
#error "Quake II is not in this build (SE_GAMES): read it through its module row, not its defs"
#endif
