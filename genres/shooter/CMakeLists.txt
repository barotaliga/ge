# The first-person shooter's simulation half: the classic player move in 32-bit floats over clip
# hulls (the box hull, point contents, the hull trace), and the recorded scenarios it is held to.
# Any first-person shooter on the engine links it (skill: shooter).
# Its labs also draw (APP: the `gpu-plunge` lab's pond, its water and the view through it); the
# simulation target links core, move and water (the engine mover's classic row), and the brush
# plugin
# (bsp_world: a read map's clip hulls as the server's brush models). What only an imported classic
# game needs (its files, protocol, tables, Quake II's move, the classic look) is games/shooters_edge/classic;
# the bots that play through the kit are kits/shooterbots. The HUD pieces every shooter shows (the
# frag feed, the team overlay) are cut into the HUD kit's strip cells here (hud: no GPU).
ge_add_genre(shooter ENGINE core assets audio console hud input lab water net particles replay save ui vfs PLUGINS brush move
  APP gpu render water wind console)
if(TARGET ge_shooter_app)
  ge_embed_wgsl(ge_shooter_app app/power_skins.wgsl)
  ge_embed_wgsl(ge_shooter_app app/power_room.wgsl)
endif()
