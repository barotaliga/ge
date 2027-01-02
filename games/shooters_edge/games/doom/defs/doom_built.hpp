// Doom's defs are in a build only with its module (SE_GAMES, M93g): every header of
// `doom/defs/` includes this one, so code that reads them in a build without Doom fails to
// compile here. Shared code and another game's remix ask the built games' module rows instead.
//
// ge:summary Doom's defs refused in a build without its module
// ge:keywords se_games built-games defs-guard doom m93g
// ge:skill shooter
#pragma once

#if defined(SE_BUILT_DOOM) && !SE_BUILT_DOOM
#error "Doom is not in this build (SE_GAMES): read it through its module row, not its defs"
#endif
