Status: done
Milestone: **A new game module draws its running level with no line of the shell changed**: a frame carries any game's own sorted scene, and a module's GPU client files are built by their names
Exit: `GameScene` and `FrameThings::scene` / `FxFrame::scene`; `games/<id>/client/<id>_world_fx.cpp` and `games/<id>/client/gpu_*.cpp` of every built module in `shooters_edge_client_gpu`
Labs: none new (each game's world lab)

**Built (2026-12-22).** `FrameThings` and `FxFrame` carried only Quake III Arena's scene. A module
now derives its own from `GameScene` (`client/module/client_module.hpp`), hands it over from
`frame_things`, and its things (`make_things`) read it back while the frame is drawn; with one, the
map's doors and lifts stand where the game's frame has them. The files a module needs the GPU for
follow a naming rule in `games/shooters_edge/CMakeLists.txt`, so a new module lists none there.

Next: Return to Castle Wolfenstein's things on both (the port's side).
