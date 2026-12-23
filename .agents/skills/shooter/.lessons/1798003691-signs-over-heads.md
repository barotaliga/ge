---
title: A client file that names Placed or SpriteFrame is a GPU file, a header ClientModule includes is not
date: 2026-12-23
scope: games/shooters_edge/client/signs.hpp, games/shooters_edge/CMakeLists.txt
concepts: [signs, client-module, gpu-files, headless]
---

- `client/client_module.hpp` is read by every module's net client, which has no Dawn. A header it
  includes forward-declares `render::SpriteFrame` and `Placed` and never includes
  `render/sprites.hpp` or `world_models.hpp`.
- Split such a feature: the facts in a headless file (`signs.cpp`, which `chat_ignore.cpp` calls),
  the placing and the pictures in files listed twice in CMakeLists.txt (the EXCLUDE regex and
  `se_client_gpu_files`).
- A feature lifted for every game is a setting each game chooses to offer: a switch struct and
  `add_<name>_cvar` in `classic/` (`sign_switches.hpp`), called in the game's own `add_cvars`,
  never registered for all in `look_cvars*.cpp`; it starts off.
- A sign needs a fact on the wire: look first at what the protocol already carries (QuakeWorld's
  player state has the age of his last command; `chat` in the user info says he types).
