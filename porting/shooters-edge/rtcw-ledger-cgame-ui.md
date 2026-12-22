# Return to Castle Wolfenstein ledger: the client game and the menus

Reference: niclaslindstedt/rtcw, commit e75dabe3d20bc8e9f4fb0093dda381aefa3087a6 (RTCW-SP = id-Software/RTCW-SP 70951bc,
single player 1.41; RTCW-MP = id-Software/RTCW-MP 937b209, multiplayer 1.41b). The SDL port's additions are ignored.

Half read: the client game (RTCW-SP/src/cgame, RTCW-MP/src/cgame) and the menus (RTCW-SP/src/ui, RTCW-MP/src/ui, the
menu definition headers RTCW-SP/main/ui/menudef.h and RTCW-MP/MAIN/ui_mp/menudef.h). Rows marked SP: or MP: exist in one
release only; a row with no prefix is in both (differing defaults are given as SP/MP).

The menus below are the ones the code opens by name; the .menu files in the packs (41 in sp_pak1.pk3 alone) are
listed when the menu step reads them.

Judged against our tree at origin/main 6800740. There is no games/shooters_edge/rtcw/ module, so every `game` row is
`missing`. The few `engine` rows are the menu language's host services our kits/gen3 already gives hosted Team Arena
modules (script tokenizer, 2D stages, fonts, films, key names).

Ranks in `missing` notes: 1 = noticed at once, 2 = sometimes, 3 = rare or cosmetic.


## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2026-12-19, against main `6800740`: 1408 (293 at rank 1, 962 at rank 2, 153 at rank 3). Read with the five-way split of this game's ledger (client, client game and menus, single player rules, multiplayer rules, server); a `game` row is the module's (`games/shooters_edge/rtcw/`), an `engine` row the generation kit's (`kits/gen3/`).

## Client game settings (cg_ cvars and the cvars the client game registers)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.cg_ignore | cg_ignore "0" (none) | debugging switch that ignores client game frames (does nothing visible) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_autoswitch | cg_autoswitch "2" (archive) | switch to a newly picked-up weapon (0 off, 1 always, 2 only if better) | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cvar.cg_drawGun | cg_drawGun "1" (archive) | draw the first-person weapon | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| cvar.cg_drawGamemodels | cg_drawGamemodels "1" (cheat) | draw the map's static game models (cheat) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawFPGun | cg_drawFPGun "1" (archive) | draw the held weapon in first person (separate from the 2D off switch) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_gun_frame | cg_gun_frame "0" (temp) | force the held weapon to one animation frame (testing) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_cursorHints | cg_cursorHints "1" (archive) | style of the use/hint icon under the crosshair: 0 off, 1 size pulse, 2 one-way pulse, 3 alpha pulse, 4+ still | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_hintFadeTime | SP: cg_hintFadeTime "500" (archive) | time in ms a cursor hint takes to fade | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_zoomfov | cg_zoomfov "22.5" (archive) | field of view used when zoomed without a scoped weapon | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_zoomDefaultBinoc | cg_zoomDefaultBinoc "22.5" (archive) | starting zoom fov of the binoculars | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomDefaultSniper | cg_zoomDefaultSniper "15"/"20" (archive) | starting zoom fov of the sniper rifle scope | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomDefaultSnooper | cg_zoomDefaultSnooper "40" (archive) | starting zoom fov of the snooper rifle scope | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomDefaultFG | cg_zoomDefaultFG "55" (archive) | starting zoom fov of the FG42 scope | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomStepBinoc | cg_zoomStepBinoc "3" (archive) | fov step per zoom in/out with binoculars | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomStepSniper | cg_zoomStepSniper "2" (archive) | fov step per zoom in/out with the sniper scope | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomStepSnooper | cg_zoomStepSnooper "5" (archive) | fov step per zoom in/out with the snooper scope | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_zoomStepFG | cg_zoomStepFG "10" (archive) | fov step per zoom in/out with the FG42 scope | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_fov | cg_fov "90" (archive+cheat/archive) | horizontal field of view | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_viewsize | cg_viewsize "100" (archive) | size of the 3D view as a percentage of the screen (sizeup/sizedown) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_letterbox | cg_letterbox "0" (temp) | cinematic letterbox bars (set by cameras) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_stereoSeparation | cg_stereoSeparation "0.4" (archive) | eye separation for stereo rendering | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_shadows | cg_shadows "1" (archive) | player and model shadows (blob or stencil) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_gibs | cg_gibs "1" (archive) | show gibs when a body is blown apart | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_draw2D | cg_draw2D "1" (archive/cheat) | draw the whole 2D HUD | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawSpreadScale | cg_drawSpreadScale "1" (archive) | draw the weapon spread/aim stability bar (1 only for scoped rifles, 2 always) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawFrags | cg_drawFrags "1" (archive) | draw the frag count (non single-player games) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawStatus | cg_drawStatus "1" (archive) | draw the status bar (health, ammo, items) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawTimer | cg_drawTimer "0" (archive) | draw the level timer | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawFPS | cg_drawFPS "0" (archive) | draw frames per second | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawSnapshot | cg_drawSnapshot "0" (archive) | draw the snapshot number and server time | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_draw3dIcons | cg_draw3dIcons "1" (archive) | draw 3D models instead of 2D icons in the status bar | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawIcons | cg_drawIcons "1" (archive) | draw status bar icons | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawAmmoWarning | cg_drawAmmoWarning "1" (archive) | show the low/out of ammo warning | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawAttacker | cg_drawAttacker "1" (archive) | show the head and name of the last attacker | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawCrosshair | cg_drawCrosshair "4"/"1" (archive) | crosshair picture number (0 none) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawCrosshairNames | cg_drawCrosshairNames "1" (archive) | show the name of the player under the crosshair | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawCrosshairPickups | cg_drawCrosshairPickups "1" (archive) | show pickup names/icons under the crosshair | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawRewards | cg_drawRewards "1" (archive) | draw reward medals (also reused as a flame chunk debug threshold) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_hudAlpha | cg_hudAlpha "0.8"/"1" (archive) | opacity of the HUD | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_useWeapsForZoom | cg_useWeapsForZoom "1" (archive) | next/previous weapon keys zoom in and out while scoped | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cvar.cg_weaponCycleDelay | cg_weaponCycleDelay "150" (archive) | ms between weapon cycle steps | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cvar.cg_cycleAllWeaps | cg_cycleAllWeaps "1" (archive) | weapnext/weapprev cycle through every weapon, not only the current bank | game | not-taken | docs/goals/M77j.md: the setting changes nothing in the game |
| cvar.cg_drawAllWeaps | cg_drawAllWeaps "1" (archive) | draw every owned weapon in the weapon selection bar | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_crosshairSize | cg_crosshairSize "24"/"48" (archive) | crosshair size in virtual pixels | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_crosshairAlpha | SP: cg_crosshairAlpha "0.5" (archive) | crosshair opacity | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_crosshairHealth | cg_crosshairHealth "1" (archive) | tint the crosshair by health | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_crosshairX | cg_crosshairX "0" (archive) | horizontal crosshair offset | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_crosshairY | cg_crosshairY "0" (archive) | vertical crosshair offset | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_brassTime | cg_brassTime "1250"/"2500" (archive) | ms spent shell casings stay in the world | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_simpleItems | cg_simpleItems "0" (archive) | draw items as flat sprites instead of models | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_reticles | cg_reticles "1" (cheat) | draw the scope and binocular reticle overlays (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_reticleBrightness | cg_reticleBrightness "0.7" (archive) | brightness of the scope reticle overlay | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_marktime | cg_marktime "20000"/"10000" (archive) | ms spent impact marks stay on walls | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_lagometer | cg_lagometer "1"/"0" (archive) | draw the network lagometer | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_railTrailTime | cg_railTrailTime "400" (archive) | ms a beam trail stays (beams, debug lines) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_gunX | cg_gunX "0" (cheat) | held weapon offset forward (cheat) | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| cvar.cg_gunY | cg_gunY "0" (cheat) | held weapon offset sideways (cheat) | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| cvar.cg_gunZ | cg_gunZ "0" (cheat) | held weapon offset up (cheat) | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| cvar.cg_centertime | cg_centertime "3"/"5" (cheat) | seconds a centre print stays on screen | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_runpitch | cg_runpitch "0.002" (archive) | view pitch change with speed | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not register it yet |
| cvar.cg_runroll | cg_runroll "0.005" (archive) | view roll with sideways speed | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not register it yet |
| cvar.cg_bobup | cg_bobup "0.005" (archive) | vertical view bob | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not register it yet |
| cvar.cg_bobpitch | cg_bobpitch "0.002" (archive) | pitch view bob | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not register it yet |
| cvar.cg_bobroll | cg_bobroll "0.002" (archive) | roll view bob | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not register it yet |
| cvar.cg_autoactivate | cg_autoactivate "1" (archive) | pick up items by walking over them instead of with the use key | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_emptyswitch | SP: cg_emptyswitch "0" (archive) | switch weapons automatically when the current one is empty | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_particleDist | SP: cg_particleDist "1024" (archive) | distance beyond which particles are not drawn | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_particleLOD | SP: cg_particleLOD "0" (archive) | particle level of detail (thins particle effects) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_useSuggestedWeapons | SP: cg_useSuggestedWeapons "1" (archive) | switch to the weapon the game suggests on pickup (EV_SUGGESTWEAP) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_swingSpeed | cg_swingSpeed "0.1" (cheat) | speed at which the torso and legs swing to the view yaw (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_bloodTime | cg_bloodTime "120" (archive) | seconds blood marks stay | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.com_hunkUsed | com_hunkUsed "0" (none) | hunk memory in use, read for the loading bar | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.hunk_soundadjust | hunk_soundadjust "0" (none) | sound memory correction for the loading bar | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_skybox | cg_skybox "1" (cheat) | draw the sky box portal view (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_animspeed | cg_animspeed "1" (cheat) | player animation speed multiplier (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_debuganim | cg_debuganim "0" (cheat) | print animation changes for a client (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_debugposition | cg_debugposition "0" (cheat) | print player positions (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_debugevents | cg_debugevents "0" (cheat) | print every entity event (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_errordecay | cg_errordecay "100" (none) | ms over which prediction errors are smoothed | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_nopredict | cg_nopredict "0" (none) | turn off client movement prediction | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_noplayeranims | cg_noplayeranims "0" (cheat) | freeze player animations (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_showmiss | cg_showmiss "0" (none) | print prediction misses | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_footsteps | cg_footsteps "1" (cheat) | play footstep sounds (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_tracerchance | cg_tracerchance "0.4" (cheat) | chance a bullet draws a tracer (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_tracerwidth | cg_tracerwidth "0.8" (cheat) | tracer width (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_tracerSpeed | cg_tracerSpeed "4500" (cheat) | tracer travel speed (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_tracerlength | cg_tracerlength "160" (cheat) | tracer length (cheat) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_thirdPersonRange | cg_thirdPersonRange "40"/"80" (none/cheat) | third person camera distance | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_thirdPersonAngle | cg_thirdPersonAngle "0" (cheat) | third person camera angle around the player | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_thirdPerson | cg_thirdPerson "0" (none/cheat) | third person view | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_teamChatTime | cg_teamChatTime "3000"/"8000" (archive) | ms a chat line stays in the HUD chat area | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_teamChatHeight | cg_teamChatHeight "8" (archive) | number of chat lines in the HUD chat area | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_forceModel | SP: cg_forceModel "0" (archive) | draw every player with your own model | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_coronafardist | cg_coronafardist "1536" (archive) | distance beyond which coronas are not drawn | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_coronas | cg_coronas "1" (archive) | draw light coronas | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_predictItems | cg_predictItems "1" (archive) | predict item pickups on the client | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_deferPlayers | cg_deferPlayers "1" (archive) | defer loading new player models until a safe moment | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_drawTeamOverlay | cg_drawTeamOverlay "0"/"2" (archive) | team overlay of team mates' health, armour and place (0 off, 1 upper right, 2 lower right) | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_stats | cg_stats "0" (none) | print client frame statistics | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cg_blinktime | cg_blinktime "100" (archive) | ms between eye blinks on player heads | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_enableBreath | g_enableBreath "1" (serverinfo) | server rule (read by the client) for cold breath fog from players | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_cameraOrbit | cg_cameraOrbit "0" (cheat) | orbit the camera around the player (cheat; set by the orbit commands) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_cameraOrbitDelay | cg_cameraOrbitDelay "50" (archive) | ms between camera orbit steps | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_timescaleFadeEnd | cg_timescaleFadeEnd "1" (none) | timescale to fade to | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_timescaleFadeSpeed | cg_timescaleFadeSpeed "0" (none) | speed of the timescale fade | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.timescale | timescale "1" (none) | engine time scale, read for the timescale fade | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.com_cameraMode | com_cameraMode "0" (cheat) | set while a scripted camera plays (hides the HUD) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.pmove_fixed | pmove_fixed "0" (none) | fixed-rate player movement prediction | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.pmove_msec | pmove_msec "8" (none) | step in ms for fixed-rate movement | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.ui_smallFont | ui_smallFont "0.25" (archive) | scale of the small HUD/menu font | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.ui_bigFont | ui_bigFont "0.4" (archive) | scale of the big HUD/menu font | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_hudFiles | cg_hudFiles "ui/hud.txt"/"ui_mp/hud.txt" (archive) | list file of HUD menus loaded by the client game | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_teamChatsOnly | cg_teamChatsOnly "0" (archive) | show only team chat | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.com_buildScript | com_buildScript "0" (none) | build mode: touch every referenced file so it is packed | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.cl_paused | cl_paused "0" (rom) | client paused flag (read only) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.com_blood | SP: com_blood "1" (archive) | blood effects on or off | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_syncronousClients | SP: g_syncronousClients "0" (none) | synchronous clients rule, read for prediction (misspelled in SP) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_currentSelectedPlayer | cg_currentSelectedPlayer "0" (archive) | index of the team mate selected in the team overlay | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_currentSelectedPlayerName | cg_currentSelectedPlayerName "" (archive) | name of the selected team mate | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_wolfparticles | cg_wolfparticles "1" (archive) | draw the game's own particle effects (smoke, sparks, snow) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_gametype | g_gametype "0" (none) | game type copied from the server info | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_norender | cg_norender "0" (none) | stop drawing the world (SP: until the briefing is closed) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_gameskill | g_gameskill "2"/"3" (none) | difficulty level copied for the HUD and menus | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_reloading | SP: g_reloading "0" (none) | set while a saved game reloads | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_medicChargeTime | g_medicChargeTime "10000" (none) | medic power bar recharge time in ms, copied from the server | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_LTChargeTime | g_LTChargeTime "30000" (none) | lieutenant power bar recharge time in ms, copied from the server | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_engineerChargeTime | g_engineerChargeTime "30000" (none) | engineer power bar recharge time in ms, copied from the server | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_soldierChargeTime | g_soldierChargeTime "20000" (none) | soldier power bar recharge time in ms, copied from the server | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_bluelimbotime | SP: g_bluelimbotime "30000" (none) | Allied reinforcement interval copied from the server | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_redlimbotime | SP: g_redlimbotime "30000" (none) | Axis reinforcement interval copied from the server | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cl_notebook | cl_notebook "0" (rom) | notebook open flag (read only) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_notebookpages | cg_notebookpages "0" (rom) | bit mask of notebook pages the player has (read only) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_youGotMail | SP: cg_youGotMail "0" (none) | flag that a new notebook page arrived (shows the new message icon) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_animState | cg_animState "0" (cheat) | force an animation state for testing (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.g_missionStats | g_missionStats "0" (rom) | mission statistics string shown on the loading and exit screens | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cl_waitForFire | cl_waitForFire "0" (rom) | set while the loading screen waits for "press fire to continue" | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_loadWeaponSelect | SP: cg_loadWeaponSelect "0" (rom) | weapon to select after loading a saved game | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cvar.com_expectedhunkusage | com_expectedhunkusage "0" (rom) | expected memory use of the map for the loading bar | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.mp_playerType | mp_playerType "0" (none) | limbo choice: class | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_team | mp_team "0" (none) | limbo choice: team | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_weapon | mp_weapon "0" (none) | limbo choice: primary weapon | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_pistol | mp_pistol "0" (none) | limbo choice: pistol | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_item1 | mp_item1 "0" (none) | limbo choice: grenade/item | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_item2 | SP: mp_item2 "0" (none) | limbo choice: second item | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_mapDesc | SP: mp_mapDesc "" (none) | map description shown in the limbo/briefing screen | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_mapTitle | SP: mp_mapTitle "" (none) | map title shown in the limbo/briefing screen | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_itemDesc | SP: mp_itemDesc "" (none) | description of the item chosen in limbo | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_showAIState | cg_showAIState "0" (cheat) | draw an icon of each AI cast's alertness over its head (cheat) | game | missing | rank 3: no RTCW client game; cvar not registered |
| cvar.model | model "bj2"/"multi" (userinfo+archive) | player model name sent in user info | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.head | head "default" (userinfo+archive) | player head model name sent in user info | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_reticleType | MP: cg_reticleType "1" (archive) | binocular reticle style: 0 picture, 1 drawn lines | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_uselessNostalgia | MP: cg_uselessNostalgia "0" (archive) | draw the old style 2D HUD and hide the held weapon | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_noTaunt | MP: cg_noTaunt "0" (archive) | mute taunt voice chats | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_voiceSpriteTime | MP: cg_voiceSpriteTime "6000" (archive) | ms the voice chat icon stays over a talking player | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_noVoiceChats | MP: cg_noVoiceChats "0" (archive) | mute voice chats | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_noVoiceText | MP: cg_noVoiceText "0" (archive) | hide the text of voice chats | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_showblood | MP: cg_showblood "1" (archive) | show blood effects | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_synchronousClients | MP: g_synchronousClients "0" (none) | synchronous clients rule, read for prediction | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_currentPlayerType | MP: mp_currentPlayerType "0" (none) | class the player currently plays | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.mp_currentTeam | MP: mp_currentTeam "0" (none) | team the player is currently on | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_drawCompass | MP: cg_drawCompass "1" (archive) | draw the compass with objective and team mate markers | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_drawNotifyText | MP: cg_drawNotifyText "1" (archive) | draw the console notify lines on the HUD | game | missing | rank 1: no RTCW client game; cvar not registered |
| cvar.cg_quickMessageAlt | MP: cg_quickMessageAlt "1" (archive) | use the alternative quick message menu (number keys) | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_popupLimboMenu | MP: cg_popupLimboMenu "1" (archive) | open the limbo menu automatically on death or joining | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_descriptiveText | MP: cg_descriptiveText "1" (archive) | show the descriptive spectator/limbo help lines | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.cg_autoReload | MP: cg_autoReload "1" (archive) | reload automatically when the clip runs empty | game | missing | rank 2: no RTCW client game; cvar not registered |
| cvar.g_antilag | MP: g_antilag "0" (none) | server lag compensation flag, copied from the server info | game | missing | rank 2: no RTCW client game; cvar not registered |

## Client game console commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cmd.testgun | testgun | load a weapon model as the held gun for viewing (cheat-free test tool) | game | missing | rank 3: no RTCW client game commands |
| cmd.testmodel | testmodel | place a model in front of the view to inspect it | game | missing | rank 3: no RTCW client game commands |
| cmd.nextframe | nextframe | step the test model forward one frame | game | missing | rank 3: no RTCW client game commands |
| cmd.prevframe | prevframe | step the test model back one frame | game | missing | rank 3: no RTCW client game commands |
| cmd.nextskin | nextskin | next skin of the test model | game | missing | rank 3: no RTCW client game commands |
| cmd.prevskin | prevskin | previous skin of the test model | game | missing | rank 3: no RTCW client game commands |
| cmd.viewpos | viewpos | print the view position and yaw | game | missing | rank 3: no RTCW client game commands |
| cmd.plus_scores | +scores | show the scoreboard while held | game | missing | rank 1: no RTCW client game commands |
| cmd.minus_scores | -scores | hide the scoreboard | game | missing | rank 2: no RTCW client game commands |
| cmd.plus_inventory | +inventory | show the inventory/items list while held | game | missing | rank 2: no RTCW client game commands |
| cmd.minus_inventory | -inventory | hide the inventory | game | missing | rank 2: no RTCW client game commands |
| cmd.zoomin | zoomin | zoom a scoped weapon or binoculars in one step | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cmd.zoomout | zoomout | zoom out one step | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| cmd.sizeup | sizeup | grow the 3D view by 10 percent | game | missing | rank 2: no RTCW client game commands |
| cmd.sizedown | sizedown | shrink the 3D view by 10 percent | game | missing | rank 2: no RTCW client game commands |
| cmd.weaplastused | weaplastused | switch to the previously used weapon | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weapnextinbank | weapnextinbank | next weapon in the current weapon bank | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weapprevinbank | weapprevinbank | previous weapon in the current weapon bank | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weapnext | weapnext | next weapon (all banks with cg_cycleAllWeaps) | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weapprev | weapprev | previous weapon | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weapalt | weapalt | switch to the alternate mode of the weapon (silencer, scope, rifle grenade, akimbo) | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weapon | weapon | select a weapon by number | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.weaponbank | weaponbank | select a weapon bank by number, cycling within it | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.itemnext | itemnext | next holdable item | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.itemprev | itemprev | previous holdable item | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| cmd.item | item | select a holdable item by number | game | missing | rank 2: no RTCW client game commands |
| cmd.tell_target | tell_target | send a private message to the player under the crosshair | game | missing | rank 2: no RTCW client game commands |
| cmd.tell_attacker | tell_attacker | send a private message to the last attacker | game | missing | rank 2: no RTCW client game commands |
| cmd.tcmd | tcmd | send a team order to the player under the crosshair (gc) | game | missing | rank 2: no RTCW client game commands |
| cmd.loadhud | loadhud | reload the HUD menus (MP always from ui_mp/hud.txt) | game | missing | rank 2: no RTCW client game commands |
| cmd.loaddeferred | loaddeferred | load player models whose load was deferred | game | missing | rank 2: no RTCW client game commands |
| cmd.camera | SP: camera | play a scripted spline camera by name | game | missing | rank 2: no RTCW client game commands |
| cmd.fade | fade | fade the screen to a colour: r g b a seconds | game | missing | rank 2: no RTCW client game commands |
| cmd.mp_quickmessage | mp_QuickMessage | open the quick message (voice chat) menu; MP picks the alternative menu with cg_quickMessageAlt; SP only in Wolf game types | game | missing | rank 1: no RTCW client game commands |
| cmd.openlimbomenu | OpenLimboMenu | open the limbo (team, class, weapon) menu | game | missing | rank 1: no RTCW client game commands |
| cmd.closelimbomenu | CloseLimboMenu | close the limbo menu | game | missing | rank 2: no RTCW client game commands |
| cmd.limbomessage | LimboMessage | centre print "You will spawn as ... with a ..." from team, class and weapon words | game | missing | rank 2: no RTCW client game commands |
| cmd.voicechat | MP: VoiceChat | send a voice chat to everyone (refused for spectators: "Can't voice chat as a spectator.") | game | missing | rank 1: no RTCW client game commands |
| cmd.voiceteamchat | MP: VoiceTeamChat | send a voice chat to the team (refused for spectators: "Can't team voice chat as a spectator.") | game | missing | rank 2: no RTCW client game commands |
| cmd.setweaponcrosshair | MP: SetWeaponCrosshair | pick the crosshair shown for the current weapon | game | missing | rank 2: no RTCW client game commands |
| cmd.dumploc | MP: dumploc | append the current place with a name to the map's location file ("Usage: dumploc <locationname>", "Entity dumped to '%s' (%i %i %i).") | game | missing | rank 3: no RTCW client game commands |
| cmd.fwd.kill | kill | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.say | say | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.say_team | say_team | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.say_limbo | say_limbo | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.tell | tell | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.give | give | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.god | god | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.notarget | notarget | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.noclip | noclip | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.team | team | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.follow | follow | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.levelshot | levelshot | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.addbot | addbot | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.setviewpos | setviewpos | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.callvote | callvote | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.vote | vote | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.stats | stats | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.startcamera | SP: startCamera | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.stopcamera | SP: stopCamera | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.setcameraorigin | SP: setCameraOrigin | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.nofatigue | nofatigue | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.setspawnpt | setspawnpt | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.follownext | MP: follownext | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.followprev | MP: followprev | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.start_match | MP: start_match | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.reset_match | MP: reset_match | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |
| cmd.fwd.swap_teams | MP: swap_teams | names the client game declares so the console completes them and forwards them to the server (the server half acts) | game | missing | rank 2: forwarding list; server side is the game half's |

## Server commands the client game reacts to


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| scmd.startcam | SP: startCam | start a scripted spline camera by name (with a black-start flag) | game | partial | rtcw/defs/rtcw_scene_watch.cpp; no window draws it yet |
| scmd.stopcam | SP: stopCam | stop the scripted camera | game | partial | rtcw/defs/rtcw_scene_watch.cpp; no window draws it yet |
| scmd.mvspd | mvspd | server asks the client to measure a model's animation move speeds and send them back | game | missing | rank 3: no RTCW client game to answer it |
| scmd.dp | SP: dp | dynamite countdown centre print: the translated "dynamitetimer" word, seconds, "seconds" | game | missing | rank 2: no RTCW client game to answer it |
| scmd.cp | cp | centre print; MP: with 3+ arguments a translated, prioritised centre print (and an optional prefix), else a localized one | game | missing | rank 1: no RTCW client game to answer it |
| scmd.cs | cs | a config string changed: re-read it and act (table below) | game | missing | rank 1: no RTCW client game to answer it |
| scmd.shake | MP: shake | shake the camera by a strength | game | missing | rank 2: no RTCW client game to answer it |
| scmd.print | print | console print; MP: localized and sent to the HUD notify area | game | missing | rank 1: no RTCW client game to answer it |
| scmd.chat | chat | chat line with the talk sound; ignored when cg_teamChatsOnly; MP: optionally localized, shown in the HUD chat area and limbo chat | game | missing | rank 1: no RTCW client game to answer it |
| scmd.tchat | tchat | team chat line with the talk sound into the HUD team chat; MP: also limbo chat | game | missing | rank 1: no RTCW client game to answer it |
| scmd.lchat | lchat | limbo chat line with the talk sound, shown in the limbo menu's chat | game | missing | rank 2: no RTCW client game to answer it |
| scmd.vchat | vchat | voice chat to all: MP plays the voice line, icon and text; SP ignores it | game | missing | rank 2: no RTCW client game to answer it |
| scmd.vtchat | vtchat | team voice chat (MP only acts) | game | missing | rank 2: no RTCW client game to answer it |
| scmd.vtell | vtell | private voice chat (MP only acts) | game | missing | rank 2: no RTCW client game to answer it |
| scmd.scores | scores | scoreboard data: every client's score, ping, time and more | game | missing | rank 1: no RTCW client game to answer it |
| scmd.tinfo | tinfo | team overlay data: team mates' place, health, armour, weapon | game | missing | rank 2: no RTCW client game to answer it |
| scmd.map_restart | map_restart | map restarted: clear local effects, marks and the HUD state | game | missing | rank 1: no RTCW client game to answer it |
| scmd.remapshader | remapShader | swap one surface shader for another at a time offset | game | missing | rank 2: no RTCW client game to answer it |
| scmd.loaddeferred | loaddeferred | load deferred player models now | game | missing | rank 2: no RTCW client game to answer it |
| scmd.clientlevelshot | clientLevelShot | next frame is a level shot for the menus (hide the HUD) | game | missing | rank 3: no RTCW client game to answer it |
| scmd.oid | oid | objective print: SP centre prints objective text by number; MP prints the objective text | game | missing | rank 1: no RTCW client game to answer it |
| scmd.complaint | MP: complaint | team-kill complaint prompt about a client for 20 s ("File complaint against %s for team-killing?", "Press '%s' for YES, or '%s' for No") | game | missing | rank 2: no RTCW client game to answer it |
| scmd.mu_start | SP: mu_start | start a looping music track with an optional fade-in | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| scmd.mu_play | SP: mu_play | play a music track once, then return to the loop, optional fade-in | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| scmd.mu_stop | SP: mu_stop | stop the music with an optional fade-out | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| scmd.mu_fade | SP: mu_fade | fade the music to a volume over a time | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| scmd.snd_fade | SP: snd_fade | fade all sound to a volume over a time | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| scmd.rockandroll | SP: rockandroll | map loaded: go black, open the "pregame" menu, stop drawing the world, fade sound up | game | missing | rank 1: no RTCW client game to answer it |
| scmd.addtobuild | SP: addToBuild | build mode only: open a file so it gets packed | game | missing | rank 3: no RTCW client game to answer it |
| scmd.unknown | (unknown) | prints "Unknown client game command: %s" | game | missing | rank 3: no RTCW client game to answer it |

## Config strings the client game reads


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cs.serverinfo | CS serverinfo (0) | server info string: the client reads g_gametype, timelimit, sv_maxclients, mapname, the four class charge times, g_redlimbotime, g_bluelimbotime; MP also g_antilag, g_minGameClients, g_voteFlags (copied to cg_ui_voteFlags) | game | missing | rank 2: RTCW layout of the gen3 slot; kits/gen3 keeps configstrings, the game must read them |
| cs.systeminfo | CS systeminfo (1) | system info string: the client reads sv_cheats to show "CHEATS ARE ENABLED" on the loading screen | game | missing | rank 2: RTCW layout of the gen3 slot; kits/gen3 keeps configstrings, the game must read them |
| cs.music | CS music (2) | background music track and loop; started when it changes | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| cs.message | CS message (3) | level name from the worldspawn message, shown on the loading screen | game | missing | rank 2: no RTCW client game |
| cs.motd | CS motd (4) | server message of the day, shown on the loading screen | game | missing | rank 2: no RTCW client game |
| cs.warmup | CS warmup (5) | warmup end time; drives the warmup countdown | game | missing | rank 2: no RTCW client game |
| cs.scores1 | CS scores1 (6) | first team score | game | missing | rank 2: no RTCW client game |
| cs.scores2 | CS scores2 (7) | second team score | game | missing | rank 2: no RTCW client game |
| cs.vote_time | CS vote_time (8) | vote start time (shows the vote line) | game | missing | rank 2: no RTCW client game |
| cs.vote_string | CS vote_string (9) | vote text | game | missing | rank 2: no RTCW client game |
| cs.vote_yes | CS vote_yes (10) | yes count | game | missing | rank 2: no RTCW client game |
| cs.vote_no | CS vote_no (11) | no count | game | missing | rank 2: no RTCW client game |
| cs.game_version | CS game_version (12) | game version; checked against the client's ("Client/Server game mismatch: %s/%s") | game | missing | rank 2: no RTCW client game |
| cs.level_start_time | CS level_start_time (13) | level start time for the timer | game | missing | rank 2: no RTCW client game |
| cs.intermission | CS intermission (14) | intermission started flag | game | missing | rank 2: no RTCW client game |
| cs.multi_info | CS multi_info (15) | MP map info: number of objectives, defender, winner | game | missing | rank 2: no RTCW client game |
| cs.multi_mapwinner | MP: CS multi_mapwinner (16) | MP: last map winner | game | missing | rank 2: no RTCW client game |
| cs.multi_mapdesc | CS multi_mapdesc (16/17) | map description (SP 16, MP 17) | game | missing | rank 2: no RTCW client game |
| cs.multi_objective1-6 | CS multi_objective1-6 (17-22/18-23) | objective texts (SP 17-22, MP 18-23) | game | missing | rank 2: no RTCW client game |
| cs.multi_obj_status1-6 | MP: CS multi_obj_status1-6 (24-29) | MP: objective status per objective, shown in the limbo and compass | game | missing | rank 2: no RTCW client game |
| cs.missionstats | SP: CS missionstats (23) | SP: mission statistics string, copied to g_missionStats for the exit screen | game | missing | rank 2: no RTCW client game |
| cs.shaderstate | CS shaderstate (24/30) | shader remap state; re-applied when it changes (SP 24, MP 30) | game | missing | rank 2: no RTCW client game |
| cs.music_queue | SP: CS music_queue (25) | SP: queued music track played after the current one | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| cs.items | CS items (27/31) | string of 0s and 1s saying which items the level has (precaching) | game | missing | rank 2: no RTCW client game |
| cs.screenfade | CS screenfade (28/32) | screen fade colour, alpha and time | game | missing | rank 2: no RTCW client game |
| cs.fogvars | CS fogvars (29/33) | fog state: start, end, colour, time (also kept in saves) | game | missing | rank 2: no RTCW client game |
| cs.skyboxorg | CS skyboxorg (30/34) | sky box portal camera origin, fov and fog | game | missing | rank 2: no RTCW client game |
| cs.targeteffect | CS targeteffect (31/35) | target effect parameters | game | missing | rank 2: no RTCW client game |
| cs.wolfinfo | MP: CS wolfinfo (36) | MP: g_currentRound, g_nextTimeLimit, gamestate (stopwatch and warmup state) | game | missing | rank 2: no RTCW client game |
| cs.models | CS models (32+/64+) | model names indexed by entities; each registered when it changes | game | missing | rank 2: RTCW layout of the gen3 slot; kits/gen3 keeps configstrings, the game must read them |
| cs.sounds | CS sounds (after models) | sound names; a name without .wav is a sound script, a name starting with * is a player sound | game | missing | rank 2: no RTCW client game |
| cs.players | CS players (after sounds) | per client info string: n name, t team, model, head, c1, hc handicap, w, l, skill; a new client info is built on change | game | missing | rank 2: no RTCW client game |
| cs.locations | CS locations (after players) | location names for the team overlay | game | missing | rank 2: no RTCW client game |
| cs.particles | CS particles (after locations) | particle area definitions (snow, rain, bubbles) | game | done | rtcw/client/rtcw_snow.cpp |
| cs.multi_spawntargets | CS multi_spawntargets (after particles) | spawn point targets offered in limbo | game | missing | rank 2: no RTCW client game |
| cs.oid_triggers | MP: CS oid_triggers (after spawntargets) | MP: objective trigger names for the compass | game | missing | rank 2: no RTCW client game |
| cs.dlights | CS dlights (after) | dynamic light definitions (parsed, nothing done on change) | game | done | rtcw/client/rtcw_lamps.cpp |
| cs.clipboards | CS clipboards (after dlights) | SP: clipboard menu names a popup event opens | game | missing | rank 2: no RTCW client game |
| cs.splines | CS splines (after clipboards) | spline camera paths | game | missing | rank 2: no RTCW client game |
| cs.tagconnects | CS tagconnects (after splines) | entities attached to another entity's tag | game | missing | rank 2: no RTCW client game |

## Entity events and their effects


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| ev.footstep | EV_FOOTSTEP | footstep sound by the player's foot type; SP: heavy AI also shake the camera and may play a sound script | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_metal | EV_FOOTSTEP_METAL | metal footstep (SP: heavy casts shake the camera) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_wood | EV_FOOTSTEP_WOOD | wood footstep | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_grass | EV_FOOTSTEP_GRASS | grass footstep | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_gravel | EV_FOOTSTEP_GRAVEL | gravel footstep | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_roof | EV_FOOTSTEP_ROOF | roof footstep | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_snow | EV_FOOTSTEP_SNOW | snow footstep | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footstep_carpet | EV_FOOTSTEP_CARPET | carpet footstep | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footsplash | EV_FOOTSPLASH | splash footstep in shallow water | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.footwade | EV_FOOTWADE | wading sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.swim | EV_SWIM | swimming sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.step_4 | EV_STEP_4 | stair step of 4 units: smooths the view height | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| ev.step_8 | EV_STEP_8 | stair step of 8 units | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| ev.step_12 | EV_STEP_12 | stair step of 12 units | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| ev.step_16 | EV_STEP_16 | stair step of 16 units | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| ev.fall_short | EV_FALL_SHORT | short fall landing sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fall_medium | MP: EV_FALL_MEDIUM | medium fall: landing sound and the player's fall cry | game | missing | rank 2: no RTCW client game event handling |
| ev.fall_far | MP: EV_FALL_FAR | far fall: landing sound and fall cry | game | missing | rank 2: no RTCW client game event handling |
| ev.fall_ndie | EV_FALL_NDIE | fall that kills without damage handling (SP nothing; MP the hurt landing sound) | game | missing | rank 2: no RTCW client game event handling |
| ev.fall_dmg_10 | EV_FALL_DMG_10 | damaging landing (10): sound, fall cry; SP shakes the camera; MP sound/multiplayer/land_hurt.wav | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fall_dmg_15 | EV_FALL_DMG_15 | damaging landing (15) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fall_dmg_25 | EV_FALL_DMG_25 | damaging landing (25) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fall_dmg_50 | EV_FALL_DMG_50 | damaging landing (50) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.jump_pad | EV_JUMP_PAD | jump pad: the jump sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.jump | EV_JUMP | jump: the player's jump sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.water_touch | EV_WATER_TOUCH | entering water sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.water_leave | EV_WATER_LEAVE | leaving water sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.water_under | EV_WATER_UNDER | head under water: sound and the underwater fog | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.water_clear | EV_WATER_CLEAR | head out of water: gasp sound and the fog back | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.item_pickup | EV_ITEM_PICKUP | item picked up: pickup sound, the pickup line on the HUD, weapon auto-switch | game | missing | rank 1: no RTCW client game event handling |
| ev.item_pickup_quiet | EV_ITEM_PICKUP_QUIET | silent pickup (no sound) with the HUD line | game | missing | rank 1: no RTCW client game event handling |
| ev.global_item_pickup | EV_GLOBAL_ITEM_PICKUP | pickup sound heard by everyone (powerups) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.noitem | EV_NOITEM | a holdable item ran out: switch to the next one | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| ev.noammo | EV_NOAMMO | out of ammo: click sound and a weapon change | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| ev.emptyclip | EV_EMPTYCLIP | clip emptied (no effect) | game | missing | rank 3: no RTCW client game event handling |
| ev.fill_clip | EV_FILL_CLIP | reload sound of the weapon | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.mg42_fixed | MP: EV_MG42_FIXED | the mounted MG42 was repaired: sound | game | missing | rank 2: no RTCW client game event handling |
| ev.weap_overheat | EV_WEAP_OVERHEAT | weapon overheated: its overheat sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.change_weapon | EV_CHANGE_WEAPON | weapon switched (MP: switch sound) | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| ev.fire_weapon | EV_FIRE_WEAPON | weapon fired: muzzle flash, sound, brass, recoil | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fire_weaponb | EV_FIRE_WEAPONB | alternate fire | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fire_weapon_lastshot | EV_FIRE_WEAPON_LASTSHOT | last shot of the clip (its own sound) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fire_quickgren | EV_FIRE_QUICKGREN | quick grenade throw (no effect) | game | missing | rank 3: no RTCW client game event handling |
| ev.nofire_underwater | EV_NOFIRE_UNDERWATER | trying to fire under water: a click | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.fire_weapon_mg42 | EV_FIRE_WEAPON_MG42 | mounted MG42 fired: sound and flash; SP shakes the camera | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.suggestweap | SP: EV_SUGGESTWEAP | the game suggests a weapon after a pickup (cg_useSuggestedWeapons) | game | missing | rank 2: no RTCW client game event handling |
| ev.grenade_suicide | SP: EV_GRENADE_SUICIDE | a grenade held too long goes off in the hand: the explosion effect | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.use_item0-15 | EV_USE_ITEM0-15 | holdable item used: its use sound (wine, stamina, book, ...) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.item_respawn | EV_ITEM_RESPAWN | item respawned: sound and the respawn effect | game | missing | rank 1: no RTCW client game event handling |
| ev.item_pop | EV_ITEM_POP | item appeared: pop sound | game | missing | rank 1: no RTCW client game event handling |
| ev.player_teleport_in | EV_PLAYER_TELEPORT_IN | teleport in: sound and spawn effect | game | missing | rank 2: no RTCW client game event handling |
| ev.player_teleport_out | EV_PLAYER_TELEPORT_OUT | teleport out: sound and spawn effect | game | missing | rank 2: no RTCW client game event handling |
| ev.grenade_bounce | EV_GRENADE_BOUNCE | grenade bounce sound by surface | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.flamebarrel_bounce | EV_FLAMEBARREL_BOUNCE | flame barrel bounce sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.general_sound | EV_GENERAL_SOUND | play a sound (or a sound script) at the entity | game | missing | rank 2: no RTCW client game event handling |
| ev.global_sound | EV_GLOBAL_SOUND | play a sound heard everywhere | game | missing | rank 2: no RTCW client game event handling |
| ev.global_client_sound | MP: EV_GLOBAL_CLIENT_SOUND | play a sound only for one client | game | missing | rank 2: no RTCW client game event handling |
| ev.bullet_hit_flesh | EV_BULLET_HIT_FLESH | bullet hit a body: blood, sound | game | partial | rtcw/client/rtcw_blood.cpp draws it; no sound |
| ev.bullet_hit_wall | EV_BULLET_HIT_WALL | bullet hit a wall: mark, sparks, sound; MP also ejects brass for others' shots | game | partial | rtcw/client/rtcw_hits.cpp; not its sound and the brass of others; the original always asks for more sparks off metal but its own mistake throws them outside the map, so they are left out |
| ev.mg42bullet_hit_flesh | MP: EV_MG42BULLET_HIT_FLESH | mounted MG42 bullet hit a body | game | missing | rank 2: no RTCW client game event handling |
| ev.mg42bullet_hit_wall | MP: EV_MG42BULLET_HIT_WALL | mounted MG42 bullet hit a wall | game | missing | rank 2: no RTCW client game event handling |
| ev.missile_hit | EV_MISSILE_HIT | missile hit a body: explosion on the player | game | partial | rtcw/client/rtcw_hits.cpp; not its sound |
| ev.missile_miss | EV_MISSILE_MISS | missile hit a wall: explosion and mark | game | partial | rtcw/client/rtcw_hits.cpp; not its sound |
| ev.missile_miss_small | EV_MISSILE_MISS_SMALL | small explosion on a wall | game | partial | rtcw/client/rtcw_hits.cpp; not its sound |
| ev.missile_miss_large | EV_MISSILE_MISS_LARGE | large explosion on a wall | game | partial | rtcw/client/rtcw_hits.cpp; not its sound |
| ev.railtrail | EV_RAILTRAIL | beam trail between two points | game | not-taken | the original draws it only for a developer's debug boxes |
| ev.venom | EV_VENOM | Venom gun fired (barrel spin, flash, sound) | game | missing | rank 2: no RTCW client game event handling |
| ev.venomfull | EV_VENOMFULL | Venom full burst | game | missing | rank 2: no RTCW client game event handling |
| ev.bullet | EV_BULLET | generic bullet effect (no case: unused) | game | missing | rank 3: no RTCW client game event handling |
| ev.lose_hat | EV_LOSE_HAT | a helmet flies off a head | game | done | rtcw/client/rtcw_blood.cpp |
| ev.gib_head | EV_GIB_HEAD | head shot off: gib sound and head gibs | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.pain | EV_PAIN | pain sound by health level | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.crouch_pain | EV_CROUCH_PAIN | crouched pain sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.death1 | EV_DEATH1 | death sound 1 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.death2 | EV_DEATH2 | death sound 2 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.death3 | EV_DEATH3 | death sound 3 (SP also stops the cast's streaming speech) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.entdeath | SP: EV_ENTDEATH | an entity died: its explosion of debris | game | missing | rank 2: no RTCW client game event handling |
| ev.obituary | EV_OBITUARY | kill message (table below) and the "You killed"/"You fragged" centre print | game | missing | rank 1: no RTCW client game event handling |
| ev.powerup_quad | EV_POWERUP_QUAD | quad sound (left over) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.powerup_battlesuit | EV_POWERUP_BATTLESUIT | battle suit sound sound/items/protect3.wav (left over) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.powerup_regen | EV_POWERUP_REGEN | regeneration sound sound/items/regen.wav (left over) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.gib_player | EV_GIB_PLAYER | body gibbed: sound and gibs | game | partial | rtcw/client/rtcw_blood.cpp draws it; no sound |
| ev.debug_line | EV_DEBUG_LINE | draw a debug line | game | missing | rank 3: no RTCW client game event handling |
| ev.stoploopingsound | EV_STOPLOOPINGSOUND | stop an entity's looping sound | game | missing | rank 2: no RTCW client game event handling |
| ev.stopstreamingsound | EV_STOPSTREAMINGSOUND | stop an entity's streaming sound | game | missing | rank 2: no RTCW client game event handling |
| ev.taunt | EV_TAUNT | taunt sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.smoke | EV_SMOKE | smoke puff or smoke column particles | game | done | rtcw/client/rtcw_blown.cpp |
| ev.sparks | EV_SPARKS | sparks with tracers | game | missing | rank 2: no RTCW client game event handling |
| ev.sparks_electric | EV_SPARKS_ELECTRIC | electric sparks (no effect) | game | missing | rank 3: no RTCW client game event handling |
| ev.bats | EV_BATS | a swarm of bats | game | missing | rank 2: no RTCW client game event handling |
| ev.bats_updateposition | EV_BATS_UPDATEPOSITION | move the bat swarm | game | missing | rank 2: no RTCW client game event handling |
| ev.bats_death | EV_BATS_DEATH | a bat dies | game | missing | rank 2: no RTCW client game event handling |
| ev.explode | EV_EXPLODE | breakable entity explodes into debris of its material | game | done | rtcw/client/rtcw_debris.cpp: its pieces by stuff and mass, wearing its own picture; no bounce sound, no harm to the player by falling rock |
| ev.effect | EV_EFFECT | scripted effect: explosion, debris, sound | game | done | rtcw/client/rtcw_hits.cpp: blast, fire, smoke, rubble, chips |
| ev.mortarefx | EV_MORTAREFX | mortar firing effect | game | done | rtcw/client/rtcw_hits.cpp (lobbed); told by rtcw/server/rtcw_game_devices.cpp; seen on mp_beach |
| ev.spinup | EV_SPINUP | Venom spin-up sound | game | missing | rank 2: no RTCW client game event handling |
| ev.testid1 | MP: EV_TESTID1 | test event (no effect) | game | missing | rank 3: no RTCW client game event handling |
| ev.testid2 | MP: EV_TESTID2 | test event (no effect) | game | missing | rank 3: no RTCW client game event handling |
| ev.endtest | MP: EV_ENDTEST | test event (no effect) | game | missing | rank 3: no RTCW client game event handling |
| ev.snow_on | EV_SNOW_ON | turn a snow particle area on | game | missing | rank 2: no RTCW client game event handling |
| ev.snow_off | EV_SNOW_OFF | turn a snow particle area off | game | missing | rank 2: no RTCW client game event handling |
| ev.wolfkick_hit_flesh | EV_WOLFKICK_HIT_FLESH | kick hit a body: sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.wolfkick_hit_wall | EV_WOLFKICK_HIT_WALL | kick hit a wall: sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.wolfkick_miss | EV_WOLFKICK_MISS | kick missed: whoosh | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.spit_hit | EV_SPIT_HIT | zombie spit hit: splash | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.spit_miss | EV_SPIT_MISS | zombie spit missed (no effect) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.shard | EV_SHARD | glass, wood, metal or ceramic shards | game | done | rtcw/client/rtcw_debris.cpp |
| ev.junk | EV_JUNK | junk debris | game | missing | rank 2: no RTCW client game event handling |
| ev.emitter | EV_EMITTER | a particle emitter local entity | game | done | rtcw/client/rtcw_blown.cpp |
| ev.oilparticles | EV_OILPARTICLES | oil particles | game | not-taken | the server never tells it |
| ev.oilslick | EV_OILSLICK | oil slick mark | game | done | rtcw/client/rtcw_blown.cpp |
| ev.oilslickremove | EV_OILSLICKREMOVE | remove an oil slick | game | done | rtcw/client/rtcw_blown.cpp |
| ev.mg42efx | EV_MG42EFX | MG42 muzzle flash and smoke | game | missing | rank 2: no RTCW client game event handling |
| ev.flakgun1-4 | EV_FLAKGUN1-4 | flak gun barrel 1 to 4 firing effect | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.exert1 | EV_EXERT1 | exertion grunt 1 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.exert2 | EV_EXERT2 | exertion grunt 2 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.exert3 | EV_EXERT3 | exertion grunt 3 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.snowflurry | EV_SNOWFLURRY | snow flurry particles | game | missing | rank 2: no RTCW client game event handling |
| ev.concussive | EV_CONCUSSIVE | concussion: shake and push the view | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| ev.dust | EV_DUST | dust cloud particles | game | done | rtcw/client/rtcw_blown.cpp |
| ev.rumble_efx | EV_RUMBLE_EFX | rumble: shake the camera by strength | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| ev.gunsparks | EV_GUNSPARKS | bullet impact sparks | game | missing | rank 2: no RTCW client game event handling |
| ev.flamethrower_effect | EV_FLAMETHROWER_EFFECT | flamethrower flame chunks from a non-player | game | missing | rank 2: no RTCW client game event handling |
| ev.sniper_sound | EV_SNIPER_SOUND | sniper shot sound heard by all | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| ev.popup | EV_POPUP | SP: open the clipboard menu named by a config string (also sets cg_clipboardName); MP reads the name only | game | missing | rank 2: no RTCW client game event handling |
| ev.popupbook | EV_POPUPBOOK | SP: open book menu hbook1-3 | game | missing | rank 2: no RTCW client game event handling |
| ev.givepage | EV_GIVEPAGE | SP: add a notebook page (cg_notebookpages) and light the new message icon (cg_youGotMail) | game | missing | rank 2: no RTCW client game event handling |
| ev.closemenu | SP: EV_CLOSEMENU | close every open menu | game | missing | rank 2: no RTCW client game event handling |
| ev.spawn_spirit | SP: EV_SPAWN_SPIRIT | spawn a zombie/Helga spirit effect | game | done | rtcw/client/rtcw_spirits.cpp: the gates of the last fight |

## Obituary and kill messages


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| msg.obit.suicide | obituary: suicide | SP "suicides"; MP "committed suicide" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.falling | obituary: falling | SP "cratered"; MP "fell to his death" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.crush | obituary: crush | SP "was squished"; MP "was crushed" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.water | obituary: water | SP "sank like a rock"; MP "drowned" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.slime | obituary: slime | SP "melted"; MP "died by toxic materials" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.lava | obituary: lava | SP "does a back flip into the lava"; MP none (falls to the generic line) (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.target_laser | obituary: target_laser | SP "saw the light"; MP none (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.trigger_hurt | obituary: trigger_hurt | SP "was in the wrong place"; MP "was killed" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.dynamite | obituary: self-kill by dynamite | SP none; MP "dynamited himself to pieces" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.grenade_splash | obituary: self-kill by grenade_splash | SP "tripped on her/its/his own grenade" (by gender); MP "dove on his own grenade" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.rocket_splash | obituary: self-kill by rocket_splash | SP "blew herself/itself/himself up"; MP "vaporized himself" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.airstrike | obituary: self-kill by airstrike | SP none; MP "obliterated himself" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.bfg_splash | obituary: self-kill by bfg_splash | SP "should have used a smaller gun"; MP none (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.explosive | obituary: self-kill by explosive | SP "died in an explosion"; MP "died in his own explosion" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.self.other | obituary: self-kill by other | SP "killed herself/itself/himself"; MP "killed himself" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.knife | obituary: knife | SP "was knifed by" (knife, stealth knife, knife2); MP "was stabbed by" X "'s knife" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.luger | obituary: luger | SP "was killed (luger) by"; MP "was killed by" X "'s Luger 9mm" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.colt | obituary: colt | SP "was killed (colt) by"; MP "was killed by" X " 's .45ACP 1911" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.mp40 | obituary: mp40 | SP "was killed (mp40) by"; MP "was killed by" X "'s MP40" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.thompson | obituary: thompson | SP "was killed (thompson) by"; MP "was killed by" X "'s Thompson" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.sten | obituary: sten | SP "was killed (sten) by"; MP "was killed by" X "'s Sten" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.mauser | obituary: mauser | SP "was killed (mauser) by"; MP "was killed by" X "'s Mauser" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.sniperrifle | obituary: sniperrifle | SP "was killed (sniper) by"; MP "was killed by" X "'s sniper rifle" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.garand | obituary: garand | SP "was killed (garand) by"; MP falls through to the dynamite line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.snooperscope | obituary: snooperscope | SP "was killed (snooper) by"; MP falls through to the dynamite line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.akimbo | obituary: akimbo | SP "was killed (dual colts) by"; MP falls through to the dynamite line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.dynamite | obituary: dynamite | SP none; MP "was blasted by" X "'s dynamite" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.rocket_launcher | obituary: rocket_launcher | SP "was killed (rl) by"; MP "was blasted by" X "'s Panzerfaust" (also rocket splash) (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.grenade_launcher | obituary: grenade_launcher | SP "was killed (gren - gm) by"; MP "was exploded by" X "'s grenade" (also splash and pineapple) (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.grenade_pineapple | obituary: grenade_pineapple | SP "was killed (gren - am) by"; MP "was exploded by" X "'s grenade" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.venom | obituary: venom | SP "was killed (venom) by"; MP "was ventilated by" X "'s Venom" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.venom_full | obituary: venom_full | SP "was killed (venom shot) by"; MP falls through to the flamethrower line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.flamethrower | obituary: flamethrower | SP "was killed (flamethrower) by"; MP "was cooked by" X "'s flamethrower" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.tesla | obituary: tesla | SP "was killed (tesla) by"; MP falls through to the MG42 line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.speargun | obituary: speargun | SP "was killed (spear) by"; MP falls through to the MG42 line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.speargun_co2 | obituary: speargun_co2 | SP "was killed (co2 spear) by"; MP falls through to the MG42 line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.machinegun | obituary: machinegun | SP "%s was riddled by machinegun fire" when there is no attacker; MP "was perforated by" X "'s crew-served MG42"; no attacker: "%s was riddled by machinegun fire" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.cross | obituary: cross | SP "was killed (cross) by"; MP falls through to the support fire line (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.airstrike | obituary: airstrike | SP "stood under" X "'s air strike"; MP "was blasted by" X "'s support fire" (air strike and artillery) (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.generic | obituary: generic | SP "was killed by" X; MP "was killed by" X (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.teamkill | obituary: teamkill | SP none; MP "^1WAS KILLED BY TEAMMATE^7" (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.died | obituary: died | SP "%s died."; MP "%s died." (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |
| msg.obit.centre.kill | obituary: centre.kill | SP "You fragged %s" (+ "%s place with %i" outside team games); MP "You killed %s" or "You killed ^1TEAMMATE^7 %s" (+ place line) (MP lines go through the translation table and the notify area) | game | missing | rank 1: no RTCW obituaries |

## HUD elements the client game draws


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| hud.health | health | health number with the player's head (ownerdraw 4, 3) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.armor | armor | armour icon and value (ownerdraws 1, 2, 51) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.ammo | ammo | ammo icon, reserve count and clip count, "%d/%d" style (ownerdraws 5, 6, 52, 70) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.weapon_icon | weapon icon | current weapon icon (ownerdraw 71) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.stamina | stamina | stamina (fatigue) bar for sprinting (ownerdraw 73) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.weapon_heat | weapon heat | overheat bar of automatic weapons (ownerdraw 74) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.weapon_stability | weapon stability | aim spread/stability bar while scoped (ownerdraw 81, cg_drawSpreadScale) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.weapon_recharge | MP: weapon recharge | class power bar: medic, engineer, lieutenant, soldier charge (ownerdraw 82) | game | missing | rank 1: no RTCW HUD |
| hud.holdable | holdable | holdable item icon and count (ownerdraws 76, 79) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.inventory | inventory | items list while +inventory is held (ownerdraw 77) | game | missing | rank 2: no RTCW HUD |
| hud.weapon_bar | weapon bar | weapon selection bar across the weapon banks (ownerdraw 78, cg_drawAllWeaps) | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| hud.powerups | powerups | powerup timers (ownerdraws 36, 75) | game | missing | rank 3: no RTCW HUD |
| hud.crosshair | crosshair | crosshair picture, size, alpha, health tint, offset; MP per-weapon crosshair | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.crosshair_names | crosshair names | name (and MP health bar) of the player under the crosshair | game | missing | rank 1: no RTCW HUD |
| hud.cursor_hint | cursor hint | hint icon under the crosshair for usable things (door, locked door, MG42, breakable, ladder, button, health, ammo, armour, weapon, exit, clipboard, alarm, knife, treasure, water, caution, danger, question, exclamation, build; MP disarm, revive, dynamite) with an optional status bar (ownerdraws 72, 80) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.binocular_overlay | binocular overlay | binocular overlay; MP style picture or drawn lines (cg_reticleType) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.scope_overlay | scope overlay | sniper, snooper and FG42 scope reticles with brightness, and the zoom transition flash | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.dynamite_timer | dynamite timer | "Timer: %d" while dynamite counts down | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.pickup_line | pickup line | icon and name of the item just picked up (text/pickupnames.txt) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.ammo_warning | SP: ammo warning | low/out of ammo warning | game | missing | rank 2: no RTCW HUD |
| hud.attacker | SP: attacker | head and name of the last attacker | game | missing | rank 2: no RTCW HUD |
| hud.message_icon | SP: message icon | new notebook message icon (ownerdraw 82, cg_youGotMail) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.keys | SP: keys | keys held, shown as models on the status bar | game | missing | rank 2: no RTCW HUD |
| hud.fps | fps | frames per second "%ifps" | game | missing | rank 2: no RTCW HUD |
| hud.timer | timer | level timer | game | missing | rank 2: no RTCW HUD |
| hud.snapshot | snapshot | snapshot number and server time | game | missing | rank 3: no RTCW HUD |
| hud.lagometer | lagometer | lagometer graph (ownerdraw 37) | game | missing | rank 2: no RTCW HUD |
| hud.disconnect | disconnect | "Connection Interrupted" with the net icon when packets stop | game | missing | rank 1: no RTCW HUD |
| hud.centre_print | centre print | centre prints (cg_centertime); MP priority centre prints | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.objective_print | objective print | objective text print | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.chat_area | chat area | chat lines in the HUD chat area (ownerdraws 46-48, cg_teamChatTime, cg_teamChatHeight) | game | missing | rank 1: no RTCW HUD |
| hud.notify | MP: notify | console notify lines drawn by the client game (cg_drawNotifyText) | game | missing | rank 2: no RTCW HUD |
| hud.team_overlay | team overlay | team overlay of team mates' place, health, armour, weapon (cg_drawTeamOverlay) | game | missing | rank 2: no RTCW HUD |
| hud.vote | vote | vote line: SP "VOTE(%i):%s yes(F1):%i no(F2):%i"; MP "VOTE(%i):%s", "YES(%s):%i, NO(%s):%i" or "Y:%i, N:%i" by key binds | game | missing | rank 1: no RTCW HUD |
| hud.complaint | MP: complaint | team-kill complaint prompt and its answers ("Your complaint has been filed", "Complaint dismissed", "Server Host cannot be complained against", "You were team-killed by the Server Host") | game | missing | rank 2: no RTCW HUD |
| hud.warmup | warmup | warmup lines: SP "Waiting for players", "%s vs %s", "Starts in: %i"; MP "Game Stopped - Waiting for more players", "Waiting for %i players", "or call a vote to start match", "(WARMUP) Match begins in:" | game | missing | rank 1: no RTCW HUD |
| hud.stopwatch | MP: stopwatch | stopwatch round notes: "Stopwatch Round", "You have been switched to the Axis/Allied team", "Try to beat the clock!", "Keep the Allies/Axis from beating the clock!", "You are on the Axis/Allied team" | game | missing | rank 2: no RTCW HUD |
| hud.spectator | spectator | "SPECTATOR", "waiting to play", "use the TEAM menu to play" | game | missing | rank 1: no RTCW HUD |
| hud.spectator_help | MP: spectator help | "- Press %s to open Limbo Menu", "- Press %s to open quick message menu", "- Press %s to follow next player" (cg_descriptiveText) | game | missing | rank 2: no RTCW HUD |
| hud.follow | follow | "following %s" while following a player | game | missing | rank 1: no RTCW HUD |
| hud.limbo_message | MP: limbo message | "You are wounded and waiting for a medic.", "Press JUMP to go into reinforcement queue.", "No more reinforcements this round.", "Reinforcements deploy in %d seconds." | game | missing | rank 1: no RTCW HUD |
| hud.reinforce_timer | MP: reinforce timer | reinforcement and mission time in the upper right ("Mission time:", "Reinforce time:", "Deploying in %d seconds", "No more deployments this round", "Sudden Death", "Clock is now set to %s!") | game | missing | rank 1: no RTCW HUD |
| hud.compass | MP: compass | compass with team mates, objectives and dynamite markers (cg_drawCompass) | game | missing | rank 1: no RTCW HUD |
| hud.objective_icons | MP: objective icons | objective status icons (flags) on the HUD | game | missing | rank 2: no RTCW HUD |
| hud.voice_icon | MP: voice icon | voice chat sprite over talkers and the speaker's head and name (ownerdraws 62, 63; cg_voiceSpriteTime) | game | missing | rank 2: no RTCW HUD |
| hud.flash_damage | flash damage | red damage flash and blood blend on the view | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.flash_fire | flash fire | burning view when on fire (viewFlashFire frames) | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.flash_blend | flash blend | screen colour blends (underwater, drunk/wine, poison) behind and over the HUD | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.screen_fade | screen fade | scripted screen fade and the game's screen fade config string | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| hud.letterbox | letterbox | cinematic letterbox bars during cameras | game | missing | rank 2: no RTCW HUD |
| hud.intermission | intermission | intermission view with the scoreboard | game | missing | rank 1: no RTCW HUD |
| hud.scoreboard | scoreboard | scoreboard (table below) | game | missing | rank 1: no RTCW HUD |
| hud.loading_screen | loading screen | loading screen (table below) | game | missing | rank 1: no RTCW HUD |
| hud.exit_stats | SP: exit stats | end of mission stats: translated "end_title", "end_noexit" ("exit not available"), "end_exit" ("forward to proceed") and the stat lines | game | missing | rank 1: no RTCW HUD |
| hud.mission_stats | SP: mission stats | "MISSION STATS" block from g_missionStats on loading and exit | game | missing | rank 2: no RTCW HUD |
| hud.old_hud | MP: old hud | the older built-in 2D HUD drawn instead of the menu HUD (cg_uselessNostalgia) | game | missing | rank 3: no RTCW HUD |
| hud.timed_menus | timed menus | HUD menus shown for a time (weapon switch bar fades, cg_weaponCycleDelay) | game | missing | rank 2: no RTCW HUD |
| hud.rewards | SP: rewards | reward medal draw (left over from the parent game) | game | missing | rank 3: no RTCW HUD |
| hud.ai_state | SP: ai state | AI alertness sprite over casts (cg_showAIState) | game | missing | rank 3: no RTCW HUD |
| hud.fight | MP: fight | "FIGHT!" announcement at match start | game | missing | rank 2: no RTCW HUD |
| hud.win_lose | SP: win lose | scoreboard end texts "AXIS WIN!", "ALLIES WIN!" and the old "YOU WIN!", "YOU LOSE..." | game | missing | rank 2: no RTCW HUD |
| hud.hud_file | hud file | the whole HUD is menu script loaded from ui/hud.txt (SP) or ui_mp/hud.txt (MP); menus drawn with ownerdraws | game | missing | rank 1: no RTCW HUD |

## Scoreboard and loading screen


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| sb.layout_sp | SP: layout sp | team-arena style scoreboard with columns "SCORE PING TIME NAME", "Red Team"/"Blue Team", "Spectators", team lead lines ("Red leads %i to %i", "Teams are tied at %i"); also the menu scoreboard (feeder 11) | game | missing | rank 2: no RTCW scoreboard |
| sb.layout_mp | MP: layout mp | Wolf scoreboard: map info line, "Goals" with "Objective N" status, "Mission time:", "Reinforce time:", Axis and Allies tables with "Name", "Class", "Score", "Ping" | game | missing | rank 1: no RTCW scoreboard |
| sb.class_abbr | MP: class abbr | class column abbreviations "Soldr", "Medic", "Engr", "Lieut" | game | missing | rank 2: no RTCW scoreboard |
| sb.spectators | MP: spectators | spectators listed as "^3SPECTATOR" | game | missing | rank 2: no RTCW scoreboard |
| sb.treasure | MP: treasure | treasure icon by the player carrying the objective | game | missing | rank 3: no RTCW scoreboard |
| sb.stopwatch | MP: stopwatch | stopwatch result lines "Allies sucessfully beat the clock!", "Allies couldn't beat the clock!", "Axis sucessfully beat the clock!", "Axis couldn't beat the clock!" | game | missing | rank 2: no RTCW scoreboard |
| sb.winner | winner | winner line from the map info (SP "AXIS WIN!"/"ALLIES WIN!") | game | missing | rank 2: no RTCW scoreboard |
| sb.tourney | tourney | tournament scoreboard (left over) | game | missing | rank 3: no RTCW scoreboard |
| ld.levelshot | levelshot | level shot picture of the map (MP prefers levelshots/pre_<map>_stats.tga) with the detail overlay | game | missing | rank 1: no RTCW loading screen |
| ld.progress | progress | loading bar driven by expected memory use (com_expectedhunkusage); "Loading %s", "please wait", "Loading... %s", "Awaiting snapshot..." | game | missing | rank 1: no RTCW loading screen |
| ld.press_fire | press fire | "press fire to continue" / MP "press fire to begin" when loaded; SP opens the "briefing" menu | game | missing | rank 1: no RTCW loading screen |
| ld.mission_stats | mission stats | previous mission stats ("s=" string) drawn while loading | game | missing | rank 2: no RTCW loading screen |
| ld.server_info | server info | server name (non-local), "CHEATS ARE ENABLED", the level message, the MOTD | game | missing | rank 2: no RTCW loading screen |
| ld.gametype | gametype | game type name: "Free For All", "Single Player", "Tournament", "Team Deathmatch", "Capture The Flag", "Wolfenstein Multiplayer", MP also "WolfMP Stopwatch", "WolfMP Checkpoint", "WolfMP Capture & Hold", "Unknown Gametype" | game | missing | rank 2: no RTCW loading screen |
| ld.limits | limits | "timelimit %i", "fraglimit %i", "capturelimit %i" | game | missing | rank 3: no RTCW loading screen |
| ld.icons | icons | loading icons of models and sounds being registered | game | missing | rank 3: no RTCW loading screen |

## Weapon visuals and sounds (client game)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| wv.knife | knife | knife slash sounds knife_slash1/2; MP also knife2 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.luger | luger | Luger: lugerf1 fire, luger_reload, brass; SP removing the silencer plays silencerremove | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.silencer | silencer | silenced Luger: silencerattatch on fitting, silencerf1 fire (SP; MP shares the Luger entry) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.colt | colt | Colt: coltf1 fire, colt_reload, brass | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.akimbo | SP: akimbo | two Colts: coltf1 fire, colt_reload2, brass from both hands (MP registers it with no own sounds) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.mp40 | mp40 | MP40: mp40f1 fire, mp40_reload, mp40_overheat, brass mp40e1 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.thompson | thompson | Thompson: thompson fire, thompson_reload, overheat; MP distant sound/multiplayer/thompson_far.wav | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.sten | sten | Sten: stenf1 fire, sten_reload, sten_overheat (silenced, no tracer flash) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.mauser | mauser | Mauser: mauserf1 fire, mauserf1_last last shot, mauser_reload, mausere1 brass | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.sniperrifle | sniperrifle | scoped Mauser: sniperf1 fire, sniper_reload, scope overlay | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.garand | SP: garand | Garand: garandf1, garand_reload (MP registers no sounds) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.snooperscope | SP: snooperscope | snooper: snooperf1, snooper_reload, night scope overlay | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.fg42 | SP: fg42 | FG42 and its scope: fg42f1, fg42e1 brass, fg42_reload (MP registers no sounds) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.panzerfaust | panzerfaust | Panzerfaust: rocket model, rockfly flight loop, rocklf1a fire, rocklf_reload; MP its own model multi_pf, p_charge1, artillery_exp01 | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.mortar | mortar | mortar: mortarf1 fire, rockfly flight | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.grenades | grenades | stick and pineapple grenades: grenade1/pineapple models, grenlf1a throw, grenlf_reload | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.dynamite | dynamite | dynamite: SP models/ammo/dynamite with the grenade sounds; MP its own model and dynamite_01 sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.venom | venom | Venom: venomsu1 spin up, venomsd1 spin down, venomf1 fire, venom_reload, venom_overheat, spinning barrel; MP venom_far distant sound | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.flamethrower | flamethrower | flamethrower: flame chunks, pilot light, fire sounds (separate flame code below) | game | missing | rank 1: no RTCW weapon visuals or sounds |
| wv.tesla | SP: tesla | Tesla gun: teslaf1, tesla_reload, tesla_overheat, lightning bolts to targets | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.smoke_grenade | MP: smoke grenade | lieutenant smoke grenade: smokegrenade model, artillery_exp01 (air strike marker) | game | partial | rtcw/client/rtcw_trails.cpp; not its sound |
| wv.medkit_ammo | MP: medkit ammo | medic health packs and lieutenant ammo packs thrown: bag_toss sound | game | missing | rank 2: no RTCW weapon visuals or sounds |
| wv.pliers_syringe | MP: pliers syringe | engineer pliers and medic syringe as held items | game | missing | rank 2: no RTCW weapon visuals or sounds |
| wv.binoculars | binoculars | binoculars held with the zoom (SP item, MP weapon slot) | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| wv.mg42 | mg42 | mounted MG42: its own fire sounds, flash, barrel heat; shaken view in SP | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.monster_attacks | SP: monster attacks | AI-only attack weapons (no view model) | game | missing | rank 2: no RTCW weapon visuals or sounds |
| wv.gauntlet | gauntlet | left over fist weapon (fstrun, fstatck) | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.weapon_cfg | weapon cfg | each weapon reads <weapon path>weapon.cfg: optional "newfmt", then first frame, length, fps for the idle 1-2, attack 1-2, last shot, drop, raise, reload 1-3, alt switch from/to animations | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| wv.view_model | view model | first-person model built from the weapon and hand models with tagged parts (barrel, second barrel, hand) and per-weapon skins | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| wv.world_model | world model | third-person weapon on the player's hand tag, and the item model on the ground | game | missing | rank 2: no RTCW weapon visuals |
| wv.muzzle_flash | muzzle flash | muzzle flash model and dynamic light per weapon; none for silenced weapons | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp; the player's own: rtcw/client/rtcw_held.hpp |
| wv.brass | brass | shell casings ejected with physics and sounds (cg_brassTime) | game | partial | rtcw/client/rtcw_spent.hpp: everybody else's; the viewer's own and cg_brassTime are not in yet |
| wv.tracers | tracers | bullet tracers by chance (cg_tracerchance, width, speed, length) | game | partial | rtcw/client/rtcw_hits.cpp; no settings |
| wv.impact_marks | impact marks | bullet and explosion marks by surface type, with sounds and sparks (cg_marktime) | game | partial | rtcw/client/rtcw_hits.cpp, rtcw_mark.cpp; not sounds, no setting |
| wv.recoil_sway | recoil sway | weapon kick on firing, bob and sway with movement, lag behind turns | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| wv.alt_switch | alt switch | animated switch to the alternate weapon (silencer on/off, scope, rifle grenade, akimbo) | game | partial | rtcw/client/rtcw_held.hpp: decided there; the window does not call it yet |
| wv.scope_zoom | scope zoom | scoped weapons zoom by steps (cg_zoomStep*), zoom defaults per scope, zoom transition | game | partial | rtcw/client/rtcw_zoom.hpp: decided there; the window does not call it yet |
| wv.weapon_bank | weapon bank | weapon banks and cycling order used by weaponbank, weapnext, weapprev | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| wv.overheat | overheat | heat build-up on automatics and its HUD bar | game | missing | rank 2: no RTCW weapon visuals |
| wv.reload_sounds | reload sounds | reload sound per weapon and the out-of-ammo click | game | partial | rtcw/client/rtcw_event_sounds.hpp: its sounds decided there; the window does not call it yet |
| wv.select_sounds | select sounds | weapon switch sounds | game | partial | rtcw/client/rtcw_select.hpp: decided there; the window does not call it yet |
| wv.ejection_smoke | ejection smoke | smoke from the barrel after sustained fire | game | missing | rank 2: no RTCW weapon visuals |

## Effects, sounds and the entities the client game draws


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| fx.sound_scripts | sound scripts | sound scripts: sound/scripts/filelist.txt lists .sounds files; each named block has "channel" (local, announcer, body, voice, weapon, item, auto), "global", "streaming", "looping", "shake", and "sound" lines picked at random | game | partial | rtcw/client/rtcw_sound_scripts.hpp: read there; the window does not call it yet |
| fx.particles_weather | particles weather | particle areas from config strings: snow, rain-like weather, bubbles, with ranges by type 0-7, turned on/off by events | game | done | rtcw/client/rtcw_snow.cpp: falling snow, the one kind a map asks for |
| fx.particles_smoke | particles smoke | smoke particles (column, puff, impact smoke, black smoke animation) | game | done | rtcw/client/rtcw_puff.cpp, rtcw_hits.cpp, rtcw_blown.cpp |
| fx.particles_blood | particles blood | blood particles and blood pools | game | done | rtcw/client/rtcw_blood.cpp: spurts, clouds and stains |
| fx.particles_sparks | particles sparks | spark particles, bullet sparks | game | partial | rtcw/client/rtcw_hits.cpp; not the scripts' sparks |
| fx.particles_dust | particles dust | dust clouds | game | done | rtcw/client/rtcw_blown.cpp |
| fx.particles_bats | particles bats | bat swarms (SP crypts) | game | done | rtcw/client/rtcw_scene.cpp |
| fx.particles_oil | particles oil | oil particles and oil slicks | game | done | rtcw/client/rtcw_blown.cpp: slicks and what leaks from pipes |
| fx.particles_explosion | particles explosion | animated sprite explosions (explode1, expblue, blacksmokeanim) | game | done | rtcw/client/rtcw_puff.cpp, rtcw_hits.cpp |
| fx.particle_types | particle types | particle kinds: weather, flat, smoke, rotate, turbulent weather, animated, bat, bleed, flat scale-up (and fade), flurry, impact smoke, bubble, turbulent bubble, sprite; cg_particleDist, cg_particleLOD, cg_wolfparticles | game | missing | rank 2: no RTCW client effects |
| fx.flamethrower | flamethrower | flamethrower flame chunks that travel, merge, stick to surfaces, light and burn; burning players and AI; pilot light; flame sounds | game | partial | rtcw/client/rtcw_flames.cpp: the stream, pilot flame, burning bodies; its sounds, the harm a client tells and the own one in first person are left |
| fx.trails | trails | smoke and spark trails behind rockets, grenades and gibs | game | partial | rtcw/client/rtcw_trails.cpp; not sparks |
| fx.marks | marks | impact and blood marks on surfaces that fade (cg_marktime, cg_bloodTime) | game | partial | rtcw/client/rtcw_mark.cpp, blood too; no setting |
| fx.local_entities | local entities | short-lived local things: marks, explosions, sprite explosions, fragments, rising/falling fades, sparks, debris, blood, fuse sparks, zombie/Helga spirits (SP), zombie bats, moving tracers, emitters, spirit view flash (SP) | game | missing | rank 2: no RTCW client effects |
| fx.gibs | gibs | body gibs from models/players/<model>/gibs.cfg, falling back to old-style gibs | game | done | rtcw/client/rtcw_blood.cpp: the pieces of gibs.cfg from the joints; a body without joints throws none |
| fx.debris | debris | breakable debris by material (wood, glass, metal, ceramic, rubble) and shards | game | done | rtcw/client/rtcw_debris.cpp; pieces go at once instead of thinning out |
| fx.shake | shake | camera shake from explosions, heavy footsteps, rumble and concussion | game | partial | rtcw/client/rtcw_eye.cpp: decided there; the window does not call it yet |
| fx.coronas | coronas | light coronas on lights (cg_coronas, cg_coronafardist) | game | done | rtcw/client/rtcw_glow.cpp, gpu_rtcw_things.cpp |
| fx.dlights | dlights | dynamic lights from muzzle flashes, explosions, flames and entities | game | partial | rtcw/client/rtcw_trails.cpp, rtcw_lamps.cpp, gpu_rtcw_things.cpp; not flames |
| fx.skybox_portal | skybox portal | sky box portal camera drawn behind the world (CS skyboxorg, cg_skybox) | game | missing | rank 2: no RTCW client effects |
| fx.fog | fog | fog state from config strings and underwater fog | game | missing | rank 2: no RTCW client effects |
| fx.breath | breath | cold breath puffs from players (g_enableBreath) | game | partial | rtcw/client/rtcw_wisps.cpp; the server rule g_enableBreath is not read |
| fx.spawn_effect | spawn effect | teleport/spawn effect | game | missing | rank 3: no RTCW client effects |
| fx.tesla | tesla | tesla bolts, spotlight beams, alarm boxes, fire columns, ramjets and other special entities drawn by type | game | done | rtcw/client/rtcw_bolts.cpp: the gun, the loper and coils; rtcw_beams.cpp: spotlight beams; rtcw_hits.cpp: alarm box sparks, scorch marks |
| fx.cameras | SP: cameras | scripted spline cameras (cameras/<name>.camera) with letterbox and fades | game | partial | rtcw/defs/rtcw_camera_path.cpp, rtcw/defs/rtcw_scene_watch.cpp; no window draws it yet |
| fx.music | music | map music and its changes from config strings; SP scripted music commands | game | partial | rtcw/client/rtcw_music.hpp: decided there; the window does not call it yet |
| fx.mp_sounds | MP: mp sounds | two-minute and thirty-second warnings per team, with worldspawn keys twoMinuteSound_axis, twoMinuteSound_allied, thirtySecondSound_axis, thirtySecondSound_allied (client-side worldspawn parse) | game | missing | rank 2: no RTCW client effects |
| fx.voice_chats | MP: voice chats | voice chat lists scripts/wm_axis_chat.voice and scripts/wm_allies_chat.voice (and male/female voice files); vchat plays the line, the icon and text (cg_noVoiceChats, cg_noVoiceText, cg_noTaunt) | game | missing | rank 1: no RTCW client effects |
| fx.translation | translation | text/strings.txt translation table and text/pickupnames.txt pickup names | game | missing | rank 2: no RTCW client effects |
| ent.draw.general | entity type general | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.player | entity type player | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp, rtcw_figure_motion |
| ent.draw.corpse | MP: entity type corpse (MP) | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp, rtcw_figure_motion |
| ent.draw.item | entity type item | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.missile | entity type missile | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.mover | entity type mover | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.beam | entity type beam | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.portal | entity type portal | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.speaker | entity type speaker | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.push_trigger | entity type push trigger | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.teleport_trigger | entity type teleport trigger | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.invisible | entity type invisible | how the client game draws this entity type | game | done | not drawn: rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.game_model | entity type game model | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.fp_parts | entity type fp parts | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.explosive | entity type explosive | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.explosive_indicator | MP: entity type explosive indicator (MP) | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.explo_part | entity type explo part | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.prop | entity type prop | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.trap | entity type trap | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.alarm_box | entity type alarm box | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.camera | entity type camera | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.corona | entity type corona | how the client game draws this entity type | game | done | rtcw/client/rtcw_glow.cpp, gpu_rtcw_things.cpp |
| ent.draw.fire_column | entity type fire column | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, rtcw_trails.cpp |
| ent.draw.fire_column_smoke | entity type fire column smoke | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, rtcw_trails.cpp |
| ent.draw.flamebarrel | entity type flamebarrel | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.ramjet | entity type ramjet | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, rtcw_trails.cpp |
| ent.draw.smoker | MP: entity type smoker (MP) | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.oid_trigger | MP: entity type oid trigger (MP) | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.concussive_trigger | MP: entity type concussive trigger (MP) | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.footlocker | entity type footlocker | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.mg42_barrel | entity type mg42 barrel (MP) / mg42 (SP) | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp, gpu_rtcw_things.cpp |
| ent.draw.tesla_effect | entity type tesla effect | how the client game draws this entity type | game | done | rtcw/client/rtcw_bolts.cpp, rtcw_scene.cpp |
| ent.draw.spotlight_effect | entity type spotlight effect | how the client game draws this entity type | game | done | rtcw/client/rtcw_beams.cpp |
| ent.draw.leaky | SP: entity type leaky (SP) | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.crowbar | SP: entity type crowbar (SP) | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.flamethrower_prop | SP: entity type flamethrower prop (SP) | how the client game draws this entity type | game | done | rtcw/client/rtcw_flames.cpp, rtcw_scene.cpp |
| ent.draw.rumble | SP: entity type rumble (SP) | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.zombie_spit | SP: entity type zombie spit (SP) | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |
| ent.draw.spirit_spawner | SP: entity type spirit spawner (SP) | how the client game draws this entity type | game | done | rtcw/client/rtcw_spirits.cpp: seen only by the spirits it sends |
| ent.draw.bat | entity type bat | how the client game draws this entity type | game | done | rtcw/client/rtcw_scene.cpp |
| ent.draw.ai_effect | entity type ai effect | how the client game draws this entity type | game | done | nothing is drawn for it, as in the original (rtcw/client/rtcw_scene.cpp) |
| ent.draw.effect3 | entity type effect3 | how the client game draws this entity type | game | missing | rank 2: no RTCW entity drawing |

## The player figure and its animation on the client


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| pl.models | models | player figure: skeletal body.mds with body skin, or md3 head/upper/lower parts with skins, from models/players/<model>/ | game | done | rtcw/defs/rtcw_figure_files.hpp, rtcw_figure_load.hpp; drawn by rtcw/client/gpu_rtcw_things.cpp |
| pl.animcfg | animcfg | wolfanim.cfg animation list per model, read through the shared animation parser | game | done | games/shooters_edge/rtcw/defs/rtcw_anim_table.hpp (all 34 shipped tables match the original's reader) |
| pl.animscript | animscript | wolfanim.script (default models/players/default.script) chooses animations by state, conditions and events, as the shared animation script does on the server | game | done | games/shooters_edge/rtcw/defs/rtcw_anim_script.hpp (read and looked up; all 34 shipped scripts match the original's reader) |
| pl.conditions | conditions | client-side animation conditions updated each frame (weapon, movement, firing, crouch, underwater) | game | done | rtcw/client/rtcw_figure_motion.cpp: feet_of, for the one clip the client picks itself (the feet on a turn); the rest is the server's |
| pl.head | head | separate head model with skins, eye blinks (cg_blinktime) and talking | game | missing | rank 2: head, hat and mouths loaded and hung on tag_head and tag_mouth, the h_blink surface shown only while blinking (rtcw_figure_pose.hpp); no blink clock, no talking frames |
| pl.torso_legs | torso legs | torso and legs swing to the view yaw (cg_swingSpeed) | game | done | rtcw/client/rtcw_figure_motion.cpp: turn, feet_of, flinch; the speed is fixed (cg_swingSpeed is a cheat) |
| pl.helmets | helmets | helmet (hat) that can be shot off and falls | game | done | rtcw/client/rtcw_blood.cpp, defs/rtcw_figure_pose.cpp |
| pl.armor_parts | SP: armor parts | armour plates of heavy casts (protosoldier, supersoldier, heinrich, dark) drawn and shot off | game | done | rtcw/defs/rtcw_figure_pose.cpp, rtcw/client/gpu_rtcw_things.cpp |
| pl.ghost | SP: ghost | ghost overlays for the beast and supersoldier | game | missing | rank 3: no RTCW player figure |
| pl.weapon_on_hand | weapon on hand | third-person weapon at the hand tag, akimbo second weapon | game | missing | rank 1: no RTCW player figure |
| pl.shadows | shadows | blob or stencil shadows (cg_shadows) | game | missing | rank 2: no RTCW player figure |
| pl.deferred | deferred | deferred loading of player models (cg_deferPlayers, loaddeferred) | game | missing | rank 3: no RTCW player figure |
| pl.movespeeds | movespeeds | the client measures animation move speeds on request (mvspd) | game | missing | rank 3: no RTCW player figure |
| pl.tag_connects | tag connects | entities attached to another entity's tag | game | missing | rank 2: no RTCW player figure |
| pl.pain_death_sounds | pain death sounds | pain, death and other per-model sounds (*death%i.wav) | game | missing | rank 1: no RTCW player figure |
| pl.footstep_types | footstep types | footstep sound sets by the model's foot type | game | missing | rank 2: no RTCW player figure |
| pl.on_fire | on fire | burning players and casts | game | done | rtcw/client/gpu_rtcw_things.cpp: two fires over the body |
| pl.class_skins | MP: class skins | team and class skins on the multi model | game | missing | rank 1: no RTCW player figure |
| pl.prediction | prediction | movement prediction with the shared player move (pmove_fixed, pmove_msec, cg_nopredict, cg_errordecay) | game | missing | rank 1: no RTCW player figure |

## The menu language (ui_shared): global assets, menu and item keywords, script commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| menu.asset.font | asset keyword font | default font | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.smallfont | asset keyword smallFont | small font | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.bigfont | asset keyword bigFont | big font | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.handwritingfont | SP: asset keyword handwritingFont | handwriting font (notebook) | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.asset.gradientbar | asset keyword gradientbar | gradient bar picture | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.menuentersound | asset keyword menuEnterSound | sound when a menu opens | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.menuexitsound | asset keyword menuExitSound | sound when a menu closes | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.itemfocussound | asset keyword itemFocusSound | sound when an item gains focus | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.menubuzzsound | asset keyword menuBuzzSound | error buzz | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.cursor | asset keyword cursor | pointer picture | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.fadeclamp | asset keyword fadeClamp | fade limit | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.fadecycle | asset keyword fadeCycle | fade step time | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.fadeamount | asset keyword fadeAmount | fade step | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.shadowx | asset keyword shadowX | text shadow x offset | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.shadowy | asset keyword shadowY | text shadow y offset | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.asset.shadowcolor | asset keyword shadowColor | text shadow colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.font | menu keyword font | menu font | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.name | menu keyword name | menu name | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.fullscreen | menu keyword fullscreen | covers the whole screen | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.rect | menu keyword rect | menu rectangle | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.style | menu keyword style | window style | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.visible | menu keyword visible | visible on load | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.onopen | menu keyword onOpen | script when opened | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.onclose | menu keyword onClose | script when closed | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.onesc | menu keyword onESC | script on Escape | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.onroqdone | SP: menu keyword onROQDone | script when the menu film ends | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.menu.border | menu keyword border | border kind | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.bordersize | menu keyword borderSize | border width | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.backcolor | menu keyword backcolor | background colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.forecolor | menu keyword forecolor | text colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.bordercolor | menu keyword bordercolor | border colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.focuscolor | menu keyword focuscolor | focused item colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.disablecolor | menu keyword disablecolor | disabled item colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.outlinecolor | menu keyword outlinecolor | outline colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.background | menu keyword background | background picture | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.ownerdraw | menu keyword ownerdraw | menu drawn by the game | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.ownerdrawflag | menu keyword ownerdrawFlag | show only when a game condition holds | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.outofboundsclick | menu keyword outOfBoundsClick | close when clicking outside | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.soundloop | menu keyword soundLoop | looping sound while open | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.itemdef | menu keyword itemDef | an item block | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.cinematic | menu keyword cinematic | film behind the menu | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.popup | menu keyword popup | popup menu | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.fadeclamp | menu keyword fadeClamp | fade limit | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.fadecycle | menu keyword fadeCycle | fade step time | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.fadeamount | menu keyword fadeAmount | fade step | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.menu.execkey | menu keyword execKey | script run when a key is pressed in the menu | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.menu.execkeyint | menu keyword execKeyInt | script run by key number | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.menu.modal | MP: menu keyword modal | modal menu that blocks the others | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.name | item keyword name | item name | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.text | item keyword text | item text | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textfile | item keyword textfile | text taken from a file | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.textsavegame | SP: item keyword textsavegame | text from the selected save game | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.group | item keyword group | group name for show/hide | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.asset_model | item keyword asset_model | model shown in a model item | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.asset_shader | item keyword asset_shader | picture of the item | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.model_origin | item keyword model_origin | model offset | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.model_fovx | item keyword model_fovx | model view fov x | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.model_fovy | item keyword model_fovy | model view fov y | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.model_rotation | item keyword model_rotation | model spin speed | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.model_angle | item keyword model_angle | model angle | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.model_animplay | item keyword model_animplay | play an animation range on the model item | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.rect | item keyword rect | item rectangle x y w h | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.style | item keyword style | window style (empty, filled, gradient, shader, team colour, cinematic) | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.decoration | item keyword decoration | not focusable decoration | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.notselectable | item keyword notselectable | list rows cannot be selected | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.wrapped | item keyword wrapped | wrap text at the rect | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.autowrapped | item keyword autowrapped | wrap text automatically | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.horizontalscroll | item keyword horizontalscroll | list scrolls sideways | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.type | item keyword type | item type (table below) | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.elementwidth | item keyword elementwidth | list row width | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.elementheight | item keyword elementheight | list row height | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.feeder | item keyword feeder | list data source (table below) | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.elementtype | item keyword elementtype | list of text or images | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.columns | item keyword columns | list columns | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.border | item keyword border | border kind | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.bordersize | item keyword bordersize | border width | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.visible | item keyword visible | visible at start | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.ownerdraw | item keyword ownerdraw | drawn by the game (ownerdraw number) | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.align | item keyword align | item alignment | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textalign | item keyword textalign | text alignment | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textalignx | item keyword textalignx | text x offset | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textaligny | item keyword textaligny | text y offset | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textscale | item keyword textscale | text scale | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textstyle | item keyword textstyle | text style (normal, blink, pulse, shadowed, outlined, outline shadowed, more shadowed) | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.textfont | item keyword textfont | font of the item (default, normal, big, small, SP handwriting) | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.backcolor | item keyword backcolor | background colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.forecolor | item keyword forecolor | text colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.bordercolor | item keyword bordercolor | border colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.outlinecolor | item keyword outlinecolor | outline colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.background | item keyword background | background picture | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.onfocus | item keyword onFocus | script on focus | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.leavefocus | item keyword leaveFocus | script on losing focus | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.mouseenter | item keyword mouseEnter | script when the pointer enters | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.mouseexit | item keyword mouseExit | script when the pointer leaves | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.mouseentertext | item keyword mouseEnterText | script when the pointer enters the text | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.mouseexittext | item keyword mouseExitText | script when the pointer leaves the text | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.action | item keyword action | script on click | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.accept | item keyword accept | script on Enter in an edit field | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.special | item keyword special | number for special items | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.cvar | item keyword cvar | cvar the item edits | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.maxchars | item keyword maxChars | edit field length | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.maxpaintchars | item keyword maxPaintChars | edit field visible length | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.focussound | item keyword focusSound | sound on focus | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.cvarfloat | item keyword cvarFloat | slider cvar with default, min, max | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.cvarstrlist | item keyword cvarStrList | multi item: text/value pairs | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.cvarfloatlist | item keyword cvarFloatList | multi item: text/number pairs | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.addcolorrange | item keyword addColorRange | colour by value range for ownerdraw numbers | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.addcolorrangerel | item keyword addColorRangeRel | colour by range relative to a maximum | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.ownerdrawflag | item keyword ownerdrawFlag | show only when a game condition holds (flags below) | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.enablecvar | item keyword enableCvar | enable when cvar test matches | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.cvartest | item keyword cvarTest | cvar for show/enable tests | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.disablecvar | item keyword disableCvar | disable when cvar test matches | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.showcvar | item keyword showCvar | show when cvar test matches | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.hidecvar | item keyword hideCvar | hide when cvar test matches | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.cinematic | item keyword cinematic | film shown in the item | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.doubleclick | item keyword doubleclick | script on double click in a list | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.item.origin | MP: item keyword origin | offset added to the rect | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.item.notoggle | MP: item keyword noToggle | yes/no items do not toggle on click | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.script.fadein | script keyword fadein | fade a named item in | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.fadeout | script keyword fadeout | fade a named item out | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.show | script keyword show | show a named item or group | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.hide | script keyword hide | hide a named item or group | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setcolor | script keyword setcolor | set the menu or item back/fore/border colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.open | script keyword open | open a menu by name | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.close | script keyword close | close a menu by name | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.clipboard | script keyword clipboard | show a clipboard page; MP: kept, does nothing useful | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.script.showpage | script keyword showpage | show a notebook/book page | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.script.setasset | script keyword setasset | set an item's picture | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setbackground | script keyword setbackground | set the menu background picture | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setitemcolor | script keyword setitemcolor | set a named item's colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setteamcolor | script keyword setteamcolor | set the team colour | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setfocus | script keyword setfocus | focus a named item | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setplayermodel | script keyword setplayermodel | set the preview player model | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setplayerhead | script keyword setplayerhead | set the preview head | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.transition | script keyword transition | move and resize an item over time | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.setcvar | script keyword setcvar | set a cvar | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.exec | script keyword exec | run console text | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.play | script keyword play | play a sound | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.playlooped | script keyword playlooped | loop a sound | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.orbit | script keyword orbit | orbit a model item | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.addlistitem | script keyword addlistitem | add an entry to a list item | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.script.conditionalopen | MP: script keyword conditionalopen | open one of two menus by a cvar's value | engine | missing | rank 2: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.script.clearcvar | MP: script keyword clearcvar | clear a cvar | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.script.checkautoupdate | MP: script keyword checkautoupdate | ask id's update server for a new version | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.script.getautoupdate | MP: script keyword getautoupdate | download id's update | game | missing | rank 2: RTCW addition to the menu language; no interpreter |
| menu.file.loadmenu | file word loadmenu | menus.txt line naming a .menu file to load | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.file.menudef | file word menudef | a menu block | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.file.assetglobaldef | file word assetGlobalDef | the global assets block | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.file.include | file word #include menudef.h | menu files include the game's menu definitions header and use its numbers | engine | missing | rank 1: no native menu interpreter in kits/gen3; Team Arena's runs inside its own module (games/shooters_edge/q3/client/q3_hosted_menus.cpp) |
| menu.host.preprocessor | menu file preprocessor and tokens (#define, #include, $evalint, $evalfloat) | the menu files pass through the engine's script preprocessor before the menu parser reads tokens | engine | done | kits/gen3/script_reader.cpp |
| menu.host.fonts | fonts registered by name and point size for menu text | the engine turns a font name into glyph pictures for the menus | engine | done | kits/gen3/screen_module.cpp |
| menu.host.stages | menu pictures with multi-stage shaders | menu backgrounds and pictures are shader-scripted 2D materials | engine | done | kits/gen3/stages.cpp |
| menu.host.films | menu films (cinematic keyword, cinematic window style) | RoQ films played in a menu or item rectangle | engine | done | kits/gen3/films.cpp |
| menu.host.keynames | key names for bind items and execKey | key numbers and names as configs and bind items use them | engine | done | kits/gen3/keys.cpp |

## Menu definition numbers (menudef.h): item types, styles, feeders, show flags, ownerdraws, limbo numbers


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| md.item_type_text | ITEM_TYPE_TEXT = 0 | menu language value: text | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_button | ITEM_TYPE_BUTTON = 1 | menu language value: button | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_radiobutton | ITEM_TYPE_RADIOBUTTON = 2 | menu language value: radiobutton | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_checkbox | ITEM_TYPE_CHECKBOX = 3 | menu language value: checkbox | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_editfield | ITEM_TYPE_EDITFIELD = 4 | menu language value: editfield | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_combo | ITEM_TYPE_COMBO = 5 | menu language value: combo | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_listbox | ITEM_TYPE_LISTBOX = 6 | menu language value: listbox | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_model | ITEM_TYPE_MODEL = 7 | menu language value: model | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_ownerdraw | ITEM_TYPE_OWNERDRAW = 8 | menu language value: ownerdraw | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_numericfield | ITEM_TYPE_NUMERICFIELD = 9 | menu language value: numericfield | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_slider | ITEM_TYPE_SLIDER = 10 | menu language value: slider | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_yesno | ITEM_TYPE_YESNO = 11 | menu language value: yesno | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_multi | ITEM_TYPE_MULTI = 12 | menu language value: multi | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_bind | ITEM_TYPE_BIND = 13 | menu language value: bind | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_menumodel | ITEM_TYPE_MENUMODEL = 14 | menu language value: menumodel | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_type_validfilefield | SP: ITEM_TYPE_VALIDFILEFIELD = 15 | menu language value: validfilefield | game | missing | rank 3: RTCW addition; no interpreter |
| md.item_align_left | ITEM_ALIGN_LEFT = 0 | menu language value: left | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_align_center | ITEM_ALIGN_CENTER = 1 | menu language value: center | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_align_right | ITEM_ALIGN_RIGHT = 2 | menu language value: right | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_normal | ITEM_TEXTSTYLE_NORMAL = 0 | menu language value: normal | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_blink | ITEM_TEXTSTYLE_BLINK = 1 | menu language value: blink | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_pulse | ITEM_TEXTSTYLE_PULSE = 2 | menu language value: pulse | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_shadowed | ITEM_TEXTSTYLE_SHADOWED = 3 | menu language value: shadowed | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_outlined | ITEM_TEXTSTYLE_OUTLINED = 4 | menu language value: outlined | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_outlineshadowed | ITEM_TEXTSTYLE_OUTLINESHADOWED = 5 | menu language value: outlineshadowed | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.item_textstyle_shadowedmore | ITEM_TEXTSTYLE_SHADOWEDMORE = 6 | menu language value: shadowedmore | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_border_none | WINDOW_BORDER_NONE = 0 | menu language value: none | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_border_full | WINDOW_BORDER_FULL = 1 | menu language value: full | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_border_horz | WINDOW_BORDER_HORZ = 2 | menu language value: horz | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_border_vert | WINDOW_BORDER_VERT = 3 | menu language value: vert | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_border_kcgradient | WINDOW_BORDER_KCGRADIENT = 4 | menu language value: kcgradient | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_style_empty | WINDOW_STYLE_EMPTY = 0 | menu language value: empty | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_style_filled | WINDOW_STYLE_FILLED = 1 | menu language value: filled | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_style_gradient | WINDOW_STYLE_GRADIENT = 2 | menu language value: gradient | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_style_shader | WINDOW_STYLE_SHADER = 3 | menu language value: shader | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_style_teamcolor | WINDOW_STYLE_TEAMCOLOR = 4 | menu language value: teamcolor | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.window_style_cinematic | WINDOW_STYLE_CINEMATIC = 5 | menu language value: cinematic | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.menu_true | MENU_TRUE = 1 | boolean word for menu files | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.menu_false | MENU_FALSE = 0 | boolean word for menu files | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.hud_vertical | HUD_VERTICAL = 0x00 | menu language value: vertical | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.hud_horizontal | HUD_HORIZONTAL = 0x01 | menu language value: horizontal | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.rangetype_absolute | RANGETYPE_ABSOLUTE = 0 | menu language value: absolute | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.rangetype_relative | RANGETYPE_RELATIVE = 1 | menu language value: relative | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.listbox_text | LISTBOX_TEXT = 0x00 | menu language value: text | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.listbox_image | LISTBOX_IMAGE = 0x01 | menu language value: image | engine | missing | rank 2: no native menu interpreter in kits/gen3 |
| md.feeder_heads | FEEDER_HEADS = 0x00 | list data source: heads | game | missing | rank 2: no RTCW menu module |
| md.feeder_maps | FEEDER_MAPS = 0x01 | list data source: maps | game | missing | rank 2: no RTCW menu module |
| md.feeder_servers | FEEDER_SERVERS = 0x02 | list data source: servers | game | missing | rank 2: no RTCW menu module |
| md.feeder_clans | FEEDER_CLANS = 0x03 | list data source: clans | game | missing | rank 2: no RTCW menu module |
| md.feeder_allmaps | FEEDER_ALLMAPS = 0x04 | list data source: allmaps | game | missing | rank 2: no RTCW menu module |
| md.feeder_redteam_list | FEEDER_REDTEAM_LIST = 0x05 | list data source: redteam list | game | missing | rank 2: no RTCW menu module |
| md.feeder_blueteam_list | FEEDER_BLUETEAM_LIST = 0x06 | list data source: blueteam list | game | missing | rank 2: no RTCW menu module |
| md.feeder_player_list | FEEDER_PLAYER_LIST = 0x07 | list data source: player list | game | missing | rank 2: no RTCW menu module |
| md.feeder_team_list | FEEDER_TEAM_LIST = 0x08 | list data source: team list | game | missing | rank 2: no RTCW menu module |
| md.feeder_mods | FEEDER_MODS = 0x09 | list data source: mods | game | missing | rank 2: no RTCW menu module |
| md.feeder_demos | FEEDER_DEMOS = 0x0a | list data source: demos | game | missing | rank 2: no RTCW menu module |
| md.feeder_scoreboard | FEEDER_SCOREBOARD = 0x0b | list data source: scoreboard | game | missing | rank 2: no RTCW menu module |
| md.feeder_q3heads | FEEDER_Q3HEADS = 0x0c | list data source: q3heads | game | missing | rank 2: no RTCW menu module |
| md.feeder_serverstatus | FEEDER_SERVERSTATUS = 0x0d | list data source: serverstatus | game | missing | rank 2: no RTCW menu module |
| md.feeder_findplayer | FEEDER_FINDPLAYER = 0x0e | list data source: findplayer | game | missing | rank 2: no RTCW menu module |
| md.feeder_cinematics | FEEDER_CINEMATICS = 0x0f | list data source: cinematics | game | missing | rank 2: no RTCW menu module |
| md.feeder_savegames | FEEDER_SAVEGAMES = 0x10 | list data source: savegames | game | missing | rank 2: no RTCW menu module |
| md.feeder_pickspawn | FEEDER_PICKSPAWN = 0x11 | list data source: pickspawn | game | missing | rank 2: no RTCW menu module |
| md.cg_show_blue_team_has_redflag | CG_SHOW_BLUE_TEAM_HAS_REDFLAG = 0x00000001 | ownerdrawFlag condition: blue team has redflag | game | missing | rank 2: no RTCW menu module |
| md.cg_show_red_team_has_blueflag | CG_SHOW_RED_TEAM_HAS_BLUEFLAG = 0x00000002 | ownerdrawFlag condition: red team has blueflag | game | missing | rank 2: no RTCW menu module |
| md.cg_show_anyteamgame | CG_SHOW_ANYTEAMGAME = 0x00000004 | ownerdrawFlag condition: anyteamgame | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_harvester | CG_SHOW_HARVESTER = 0x00000008 | ownerdrawFlag condition: harvester | game | missing | rank 2: no RTCW menu module |
| md.cg_show_oneflag | CG_SHOW_ONEFLAG = 0x00000010 | ownerdrawFlag condition: oneflag | game | missing | rank 2: no RTCW menu module |
| md.cg_show_ctf | CG_SHOW_CTF = 0x00000020 | ownerdrawFlag condition: ctf | game | missing | rank 2: no RTCW menu module |
| md.cg_show_obelisk | CG_SHOW_OBELISK = 0x00000040 | ownerdrawFlag condition: obelisk | game | missing | rank 2: no RTCW menu module |
| md.cg_show_healthcritical | CG_SHOW_HEALTHCRITICAL = 0x00000080 | ownerdrawFlag condition: healthcritical | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_singleplayer | CG_SHOW_SINGLEPLAYER = 0x00000100 | ownerdrawFlag condition: singleplayer | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_tournament | CG_SHOW_TOURNAMENT = 0x00000200 | ownerdrawFlag condition: tournament | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_duringincomingvoice | CG_SHOW_DURINGINCOMINGVOICE = 0x00000400 | ownerdrawFlag condition: duringincomingvoice | game | missing | rank 2: no RTCW menu module |
| md.cg_show_if_player_has_flag | CG_SHOW_IF_PLAYER_HAS_FLAG = 0x00000800 | ownerdrawFlag condition: if player has flag | game | missing | rank 2: no RTCW menu module |
| md.cg_show_lanplayonly | CG_SHOW_LANPLAYONLY = 0x00001000 | ownerdrawFlag condition: lanplayonly | game | missing | rank 2: no RTCW menu module |
| md.cg_show_mined | CG_SHOW_MINED = 0x00002000 | ownerdrawFlag condition: mined | game | missing | rank 2: no RTCW menu module |
| md.cg_show_healthok | CG_SHOW_HEALTHOK = 0x00004000 | ownerdrawFlag condition: healthok | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_teaminfo | CG_SHOW_TEAMINFO = 0x00008000 | ownerdrawFlag condition: teaminfo | game | missing | rank 2: no RTCW menu module |
| md.cg_show_noteaminfo | CG_SHOW_NOTEAMINFO = 0x00010000 | ownerdrawFlag condition: noteaminfo | game | missing | rank 2: no RTCW menu module |
| md.cg_show_otherteamhasflag | CG_SHOW_OTHERTEAMHASFLAG = 0x00020000 | ownerdrawFlag condition: otherteamhasflag | game | missing | rank 2: no RTCW menu module |
| md.cg_show_yourteamhasenemyflag | CG_SHOW_YOURTEAMHASENEMYFLAG = 0x00040000 | ownerdrawFlag condition: yourteamhasenemyflag | game | missing | rank 2: no RTCW menu module |
| md.cg_show_anynonteamgame | CG_SHOW_ANYNONTEAMGAME = 0x00080000 | ownerdrawFlag condition: anynonteamgame | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_textasint | CG_SHOW_TEXTASINT = 0x00200000 | ownerdrawFlag condition: textasint (shares its bit with NOT_V_BINOC) | game | missing | rank 2: no RTCW menu module |
| md.cg_show_highlighted | CG_SHOW_HIGHLIGHTED = 0x00100000 | ownerdrawFlag condition: highlighted | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_not_v_binoc | CG_SHOW_NOT_V_BINOC = 0x00200000 | ownerdrawFlag condition: not v binoc | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_not_v_sniper | CG_SHOW_NOT_V_SNIPER = 0x00400000 | ownerdrawFlag condition: not v sniper | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_not_v_snooper | CG_SHOW_NOT_V_SNOOPER = 0x00800000 | ownerdrawFlag condition: not v snooper | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_not_v_fgscope | CG_SHOW_NOT_V_FGSCOPE = 0x01000000 | ownerdrawFlag condition: not v fgscope | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_not_v_clear | CG_SHOW_NOT_V_CLEAR = 0x02000000 | ownerdrawFlag condition: not v clear | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_show_2donly | CG_SHOW_2DONLY = 0x10000000 | ownerdrawFlag condition: 2donly | game | missing | rank 2: no RTCW menu module |
| md.ui_show_leader | UI_SHOW_LEADER = 0x00000001 | ownerdrawFlag condition: leader | game | missing | rank 2: no RTCW menu module |
| md.ui_show_notleader | UI_SHOW_NOTLEADER = 0x00000002 | ownerdrawFlag condition: notleader | game | missing | rank 2: no RTCW menu module |
| md.ui_show_favoriteservers | UI_SHOW_FAVORITESERVERS = 0x00000004 | ownerdrawFlag condition: favoriteservers | game | missing | rank 2: no RTCW menu module |
| md.ui_show_anynonteamgame | UI_SHOW_ANYNONTEAMGAME = 0x00000008 | ownerdrawFlag condition: anynonteamgame | game | missing | rank 2: no RTCW menu module |
| md.ui_show_anyteamgame | UI_SHOW_ANYTEAMGAME = 0x00000010 | ownerdrawFlag condition: anyteamgame | game | missing | rank 2: no RTCW menu module |
| md.ui_show_newhighscore | UI_SHOW_NEWHIGHSCORE = 0x00000020 | ownerdrawFlag condition: newhighscore | game | missing | rank 2: no RTCW menu module |
| md.ui_show_demoavailable | UI_SHOW_DEMOAVAILABLE = 0x00000040 | ownerdrawFlag condition: demoavailable | game | missing | rank 2: no RTCW menu module |
| md.ui_show_newbesttime | UI_SHOW_NEWBESTTIME = 0x00000080 | ownerdrawFlag condition: newbesttime | game | missing | rank 2: no RTCW menu module |
| md.ui_show_ffa | UI_SHOW_FFA = 0x00000100 | ownerdrawFlag condition: ffa | game | missing | rank 2: no RTCW menu module |
| md.ui_show_notffa | UI_SHOW_NOTFFA = 0x00000200 | ownerdrawFlag condition: notffa | game | missing | rank 2: no RTCW menu module |
| md.ui_show_netanynonteamgame | UI_SHOW_NETANYNONTEAMGAME = 0x00000400 | ownerdrawFlag condition: netanynonteamgame | game | missing | rank 2: no RTCW menu module |
| md.ui_show_netanyteamgame | UI_SHOW_NETANYTEAMGAME = 0x00000800 | ownerdrawFlag condition: netanyteamgame | game | missing | rank 2: no RTCW menu module |
| md.ui_show_notfavoriteservers | UI_SHOW_NOTFAVORITESERVERS = 0x00001000 | ownerdrawFlag condition: notfavoriteservers | game | missing | rank 2: no RTCW menu module |
| md.ui_font_default | UI_FONT_DEFAULT = 0 | font choice default | game | missing | rank 2: no RTCW menu module |
| md.ui_font_normal | UI_FONT_NORMAL = 1 | font choice normal | game | missing | rank 2: no RTCW menu module |
| md.ui_font_big | UI_FONT_BIG = 2 | font choice big | game | missing | rank 2: no RTCW menu module |
| md.ui_font_small | UI_FONT_SMALL = 3 | font choice small | game | missing | rank 2: no RTCW menu module |
| md.ui_font_handwriting | UI_FONT_HANDWRITING = 4 | font choice handwriting | game | missing | rank 2: no RTCW menu module |
| md.cg_player_armor_icon | CG_PLAYER_ARMOR_ICON = 1 | client game ownerdraw: player armor icon | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_armor_value | CG_PLAYER_ARMOR_VALUE = 2 | client game ownerdraw: player armor value | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_head | CG_PLAYER_HEAD = 3 | client game ownerdraw: player head | game | missing | rank 1: no RTCW HUD ownerdraws |
| md.cg_player_health | CG_PLAYER_HEALTH = 4 | client game ownerdraw: player health | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_ammo_icon | CG_PLAYER_AMMO_ICON = 5 | client game ownerdraw: player ammo icon | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_ammo_value | CG_PLAYER_AMMO_VALUE = 6 | client game ownerdraw: player ammo value | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_selectedplayer_head | CG_SELECTEDPLAYER_HEAD = 7 | client game ownerdraw: selectedplayer head | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_name | CG_SELECTEDPLAYER_NAME = 8 | client game ownerdraw: selectedplayer name | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_location | CG_SELECTEDPLAYER_LOCATION = 9 | client game ownerdraw: selectedplayer location | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_status | CG_SELECTEDPLAYER_STATUS = 10 | client game ownerdraw: selectedplayer status | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_weapon | CG_SELECTEDPLAYER_WEAPON = 11 | client game ownerdraw: selectedplayer weapon | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_powerup | CG_SELECTEDPLAYER_POWERUP = 12 | client game ownerdraw: selectedplayer powerup | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_flagcarrier_head | CG_FLAGCARRIER_HEAD = 13 | client game ownerdraw: flagcarrier head (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_flagcarrier_name | CG_FLAGCARRIER_NAME = 14 | client game ownerdraw: flagcarrier name (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_flagcarrier_location | CG_FLAGCARRIER_LOCATION = 15 | client game ownerdraw: flagcarrier location (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_flagcarrier_status | CG_FLAGCARRIER_STATUS = 16 | client game ownerdraw: flagcarrier status (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_flagcarrier_weapon | CG_FLAGCARRIER_WEAPON = 17 | client game ownerdraw: flagcarrier weapon (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_flagcarrier_powerup | CG_FLAGCARRIER_POWERUP = 18 | client game ownerdraw: flagcarrier powerup (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_item | CG_PLAYER_ITEM = 19 | client game ownerdraw: player item | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_score | CG_PLAYER_SCORE = 20 | client game ownerdraw: player score | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_blue_flaghead | CG_BLUE_FLAGHEAD = 21 | client game ownerdraw: blue flaghead | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_blue_flagstatus | CG_BLUE_FLAGSTATUS = 22 | client game ownerdraw: blue flagstatus | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_blue_flagname | CG_BLUE_FLAGNAME = 23 | client game ownerdraw: blue flagname | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_red_flaghead | CG_RED_FLAGHEAD = 24 | client game ownerdraw: red flaghead | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_red_flagstatus | CG_RED_FLAGSTATUS = 25 | client game ownerdraw: red flagstatus | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_red_flagname | CG_RED_FLAGNAME = 26 | client game ownerdraw: red flagname | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_blue_score | CG_BLUE_SCORE = 27 | client game ownerdraw: blue score | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_red_score | CG_RED_SCORE = 28 | client game ownerdraw: red score | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_red_name | CG_RED_NAME = 29 | client game ownerdraw: red name | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_blue_name | CG_BLUE_NAME = 30 | client game ownerdraw: blue name | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_harvester_skulls | CG_HARVESTER_SKULLS = 31 | client game ownerdraw: harvester skulls | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_oneflag_status | CG_ONEFLAG_STATUS = 32 | client game ownerdraw: oneflag status | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_location | CG_PLAYER_LOCATION = 33 | client game ownerdraw: player location | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_team_color | CG_TEAM_COLOR = 34 | client game ownerdraw: team color | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_ctf_powerup | CG_CTF_POWERUP = 35 | client game ownerdraw: ctf powerup | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_powerup | CG_AREA_POWERUP = 36 | client game ownerdraw: area powerup | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_lagometer | CG_AREA_LAGOMETER = 37 | client game ownerdraw: area lagometer (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_hasflag | CG_PLAYER_HASFLAG = 38 | client game ownerdraw: player hasflag | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_game_type | CG_GAME_TYPE = 39 | client game ownerdraw: game type | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_armor | CG_SELECTEDPLAYER_ARMOR = 40 | client game ownerdraw: selectedplayer armor | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_selectedplayer_health | CG_SELECTEDPLAYER_HEALTH = 41 | client game ownerdraw: selectedplayer health | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_status | CG_PLAYER_STATUS = 42 | client game ownerdraw: player status | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_fragged_msg | CG_FRAGGED_MSG = 43 | client game ownerdraw: fragged msg (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_proxmined_msg | CG_PROXMINED_MSG = 44 | client game ownerdraw: proxmined msg (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_fpsinfo | CG_AREA_FPSINFO = 45 | client game ownerdraw: area fpsinfo (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_systemchat | CG_AREA_SYSTEMCHAT = 46 | client game ownerdraw: area systemchat | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_teamchat | CG_AREA_TEAMCHAT = 47 | client game ownerdraw: area teamchat | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_chat | CG_AREA_CHAT = 48 | client game ownerdraw: area chat | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_game_status | CG_GAME_STATUS = 49 | client game ownerdraw: game status | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_killer | CG_KILLER = 50 | client game ownerdraw: killer | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_armor_icon2d | CG_PLAYER_ARMOR_ICON2D = 51 | client game ownerdraw: player armor icon2d | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_ammo_icon2d | CG_PLAYER_AMMO_ICON2D = 52 | client game ownerdraw: player ammo icon2d | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_accuracy | CG_ACCURACY = 53 | client game ownerdraw: accuracy | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_assists | CG_ASSISTS = 54 | client game ownerdraw: assists | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_defend | CG_DEFEND = 55 | client game ownerdraw: defend | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_excellent | CG_EXCELLENT = 56 | client game ownerdraw: excellent | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_impressive | CG_IMPRESSIVE = 57 | client game ownerdraw: impressive | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_perfect | CG_PERFECT = 58 | client game ownerdraw: perfect | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_gauntlet | CG_GAUNTLET = 59 | client game ownerdraw: gauntlet | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_spectators | CG_SPECTATORS = 60 | client game ownerdraw: spectators | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_teaminfo | CG_TEAMINFO = 61 | client game ownerdraw: teaminfo | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_voice_head | CG_VOICE_HEAD = 62 | client game ownerdraw: voice head | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_voice_name | CG_VOICE_NAME = 63 | client game ownerdraw: voice name | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_hasflag2d | CG_PLAYER_HASFLAG2D = 64 | client game ownerdraw: player hasflag2d | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_harvester_skulls2d | CG_HARVESTER_SKULLS2D = 65 | client game ownerdraw: harvester skulls2d | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_capfraglimit | CG_CAPFRAGLIMIT = 66 | client game ownerdraw: capfraglimit | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_1stplace | CG_1STPLACE = 67 | client game ownerdraw: 1stplace | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_2ndplace | CG_2NDPLACE = 68 | client game ownerdraw: 2ndplace | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_captures | CG_CAPTURES = 69 | client game ownerdraw: captures | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_ammoclip_value | CG_PLAYER_AMMOCLIP_VALUE = 70 | client game ownerdraw: player ammoclip value | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_weapon_icon2d | CG_PLAYER_WEAPON_ICON2D = 71 | client game ownerdraw: player weapon icon2d | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_cursorhint | CG_CURSORHINT = 72 | client game ownerdraw: cursorhint | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_stamina | CG_STAMINA = 73 | client game ownerdraw: stamina | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_weapon_heat | CG_PLAYER_WEAPON_HEAT = 74 | client game ownerdraw: player weapon heat | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_powerup | CG_PLAYER_POWERUP = 75 | client game ownerdraw: player powerup (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_holdable | CG_PLAYER_HOLDABLE = 76 | client game ownerdraw: player holdable | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_player_inventory | CG_PLAYER_INVENTORY = 77 | client game ownerdraw: player inventory (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_weapon | CG_AREA_WEAPON = 78 | client game ownerdraw: area weapon | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_area_holdable | CG_AREA_HOLDABLE = 79 | client game ownerdraw: area holdable | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_cursorhint_status | CG_CURSORHINT_STATUS = 80 | client game ownerdraw: cursorhint status (number defined, not drawn) | game | missing | rank 2: no RTCW HUD ownerdraws |
| md.cg_player_weapon_stability | CG_PLAYER_WEAPON_STABILITY = 81 | client game ownerdraw: player weapon stability | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.cg_newmessage | SP: CG_NEWMESSAGE = 82 | client game ownerdraw: newmessage | game | partial | worked out in rtcw/hud/rtcw_hud; not drawn in the window yet |
| md.ui_handicap | UI_HANDICAP = 200 | menu ownerdraw: handicap | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_effects | UI_EFFECTS = 201 | menu ownerdraw: effects | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_playermodel | UI_PLAYERMODEL = 202 | menu ownerdraw: playermodel | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_clanname | UI_CLANNAME = 203 | menu ownerdraw: clanname | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_clanlogo | UI_CLANLOGO = 204 | menu ownerdraw: clanlogo | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_gametype | UI_GAMETYPE = 205 | menu ownerdraw: gametype | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_mappreview | UI_MAPPREVIEW = 206 | menu ownerdraw: mappreview | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_skill | UI_SKILL = 207 | menu ownerdraw: skill | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_blueteamname | UI_BLUETEAMNAME = 208 | menu ownerdraw: blueteamname | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redteamname | UI_REDTEAMNAME = 209 | menu ownerdraw: redteamname | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_blueteam1 | UI_BLUETEAM1 = 210 | menu ownerdraw: blueteam1 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_blueteam2 | UI_BLUETEAM2 = 211 | menu ownerdraw: blueteam2 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_blueteam3 | UI_BLUETEAM3 = 212 | menu ownerdraw: blueteam3 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_blueteam4 | UI_BLUETEAM4 = 213 | menu ownerdraw: blueteam4 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_blueteam5 | UI_BLUETEAM5 = 214 | menu ownerdraw: blueteam5 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redteam1 | UI_REDTEAM1 = 215 | menu ownerdraw: redteam1 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redteam2 | UI_REDTEAM2 = 216 | menu ownerdraw: redteam2 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redteam3 | UI_REDTEAM3 = 217 | menu ownerdraw: redteam3 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redteam4 | UI_REDTEAM4 = 218 | menu ownerdraw: redteam4 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redteam5 | UI_REDTEAM5 = 219 | menu ownerdraw: redteam5 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_netsource | UI_NETSOURCE = 220 | menu ownerdraw: netsource | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_netmappreview | UI_NETMAPPREVIEW = 221 | menu ownerdraw: netmappreview | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_netfilter | UI_NETFILTER = 222 | menu ownerdraw: netfilter | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_tier | UI_TIER = 223 | menu ownerdraw: tier | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_opponentmodel | UI_OPPONENTMODEL = 224 | menu ownerdraw: opponentmodel | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_tiermap1 | UI_TIERMAP1 = 225 | menu ownerdraw: tiermap1 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_tiermap2 | UI_TIERMAP2 = 226 | menu ownerdraw: tiermap2 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_tiermap3 | UI_TIERMAP3 = 227 | menu ownerdraw: tiermap3 | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_playerlogo | UI_PLAYERLOGO = 228 | menu ownerdraw: playerlogo | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_opponentlogo | UI_OPPONENTLOGO = 229 | menu ownerdraw: opponentlogo | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_playerlogo_metal | UI_PLAYERLOGO_METAL = 230 | menu ownerdraw: playerlogo metal | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_opponentlogo_metal | UI_OPPONENTLOGO_METAL = 231 | menu ownerdraw: opponentlogo metal | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_playerlogo_name | UI_PLAYERLOGO_NAME = 232 | menu ownerdraw: playerlogo name | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_opponentlogo_name | UI_OPPONENTLOGO_NAME = 233 | menu ownerdraw: opponentlogo name | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_tier_mapname | UI_TIER_MAPNAME = 234 | menu ownerdraw: tier mapname | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_tier_gametype | UI_TIER_GAMETYPE = 235 | menu ownerdraw: tier gametype | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_allmaps_selection | UI_ALLMAPS_SELECTION = 236 | menu ownerdraw: allmaps selection | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_opponent_name | UI_OPPONENT_NAME = 237 | menu ownerdraw: opponent name | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_vote_kick | UI_VOTE_KICK = 238 | menu ownerdraw: vote kick (number defined, not drawn) | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_botname | UI_BOTNAME = 239 | menu ownerdraw: botname | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_botskill | UI_BOTSKILL = 240 | menu ownerdraw: botskill | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_redblue | UI_REDBLUE = 241 | menu ownerdraw: redblue | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_crosshair | UI_CROSSHAIR = 242 | menu ownerdraw: crosshair | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_selectedplayer | UI_SELECTEDPLAYER = 243 | menu ownerdraw: selectedplayer | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_mapcinematic | UI_MAPCINEMATIC = 244 | menu ownerdraw: mapcinematic | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_netgametype | UI_NETGAMETYPE = 245 | menu ownerdraw: netgametype | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_netmapcinematic | UI_NETMAPCINEMATIC = 246 | menu ownerdraw: netmapcinematic | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_serverrefreshdate | UI_SERVERREFRESHDATE = 247 | menu ownerdraw: serverrefreshdate | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_servermotd | UI_SERVERMOTD = 248 | menu ownerdraw: servermotd | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_glinfo | UI_GLINFO = 249 | menu ownerdraw: glinfo | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_keybindstatus | UI_KEYBINDSTATUS = 250 | menu ownerdraw: keybindstatus | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_clancinematic | UI_CLANCINEMATIC = 251 | menu ownerdraw: clancinematic | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_map_timetobeat | UI_MAP_TIMETOBEAT = 252 | menu ownerdraw: map timetobeat | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_joingametype | UI_JOINGAMETYPE = 253 | menu ownerdraw: joingametype | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_previewcinematic | UI_PREVIEWCINEMATIC = 254 | menu ownerdraw: previewcinematic | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_startmapcinematic | UI_STARTMAPCINEMATIC = 255 | menu ownerdraw: startmapcinematic | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_maps_selection | UI_MAPS_SELECTION = 256 | menu ownerdraw: maps selection | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_menumodel | UI_MENUMODEL = 257 | menu ownerdraw: menumodel (number defined, not drawn) | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_savegame_shot | UI_SAVEGAME_SHOT = 258 | menu ownerdraw: savegame shot | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_limbochat | UI_LIMBOCHAT = 259 | menu ownerdraw: limbochat | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_levelshot | SP: UI_LEVELSHOT = 260 | menu ownerdraw: levelshot | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_loadstatusbar | SP: UI_LOADSTATUSBAR = 261 | menu ownerdraw: loadstatusbar | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_savegamename | SP: UI_SAVEGAMENAME = 262 | menu ownerdraw: savegamename | game | missing | rank 2: no RTCW menu ownerdraws |
| md.ui_savegameinfo | SP: UI_SAVEGAMEINFO = 263 | menu ownerdraw: savegameinfo | game | missing | rank 2: no RTCW menu ownerdraws |
| md.voicechat_getflag | VOICECHAT_GETFLAG = "getflag" | voice chat name "getflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_offense | VOICECHAT_OFFENSE = "offense" | voice chat name "offense" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_defend | VOICECHAT_DEFEND = "defend" | voice chat name "defend" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_defendflag | VOICECHAT_DEFENDFLAG = "defendflag" | voice chat name "defendflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_patrol | VOICECHAT_PATROL = "patrol" | voice chat name "patrol" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_camp | VOICECHAT_CAMP = "camp" | voice chat name "camp" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_followme | VOICECHAT_FOLLOWME = "followme" | voice chat name "followme" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_returnflag | VOICECHAT_RETURNFLAG = "returnflag" | voice chat name "returnflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_followflagcarrier | VOICECHAT_FOLLOWFLAGCARRIER = "followflagcarrier" | voice chat name "followflagcarrier" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_yes | VOICECHAT_YES = "yes" | voice chat name "yes" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_no | VOICECHAT_NO = "no" | voice chat name "no" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_ongetflag | VOICECHAT_ONGETFLAG = "ongetflag" | voice chat name "ongetflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_onoffense | VOICECHAT_ONOFFENSE = "onoffense" | voice chat name "onoffense" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_ondefense | VOICECHAT_ONDEFENSE = "ondefense" | voice chat name "ondefense" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_onpatrol | VOICECHAT_ONPATROL = "onpatrol" | voice chat name "onpatrol" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_oncamping | VOICECHAT_ONCAMPING = "oncamp" | voice chat name "oncamp" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_onfollow | VOICECHAT_ONFOLLOW = "onfollow" | voice chat name "onfollow" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_onfollowcarrier | VOICECHAT_ONFOLLOWCARRIER = "onfollowcarrier" | voice chat name "onfollowcarrier" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_onreturnflag | VOICECHAT_ONRETURNFLAG = "onreturnflag" | voice chat name "onreturnflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_inposition | VOICECHAT_INPOSITION = "inposition" | voice chat name "inposition" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_ihaveflag | VOICECHAT_IHAVEFLAG = "ihaveflag" | voice chat name "ihaveflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_baseattack | VOICECHAT_BASEATTACK = "baseattack" | voice chat name "baseattack" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_enemyhasflag | VOICECHAT_ENEMYHASFLAG = "enemyhasflag" | voice chat name "enemyhasflag" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_startleader | VOICECHAT_STARTLEADER = "startleader" | voice chat name "startleader" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_stopleader | VOICECHAT_STOPLEADER = "stopleader" | voice chat name "stopleader" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_whoisleader | VOICECHAT_WHOISLEADER = "whoisleader" | voice chat name "whoisleader" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_wantondefense | VOICECHAT_WANTONDEFENSE = "wantondefense" | voice chat name "wantondefense" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_wantonoffense | VOICECHAT_WANTONOFFENSE = "wantonoffense" | voice chat name "wantonoffense" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_killinsult | VOICECHAT_KILLINSULT = "kill_insult" | voice chat name "kill_insult" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_taunt | VOICECHAT_TAUNT = "taunt" | voice chat name "taunt" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_deathinsult | VOICECHAT_DEATHINSULT = "death_insult" | voice chat name "death_insult" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_killgauntlet | VOICECHAT_KILLGAUNTLET = "kill_gauntlet" | voice chat name "kill_gauntlet" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.voicechat_praise | VOICECHAT_PRAISE = "praise" | voice chat name "praise" used by the menus | game | missing | rank 3: left-over team voice chat names; no RTCW menus |
| md.wm_start_select | WM_START_SELECT = 0 | limbo menu number: start select | game | missing | rank 1: no RTCW limbo menu |
| md.wm_select_team | WM_SELECT_TEAM = 1 | limbo menu number: select team | game | missing | rank 1: no RTCW limbo menu |
| md.wm_select_class | WM_SELECT_CLASS = 2 | limbo menu number: select class | game | missing | rank 1: no RTCW limbo menu |
| md.wm_select_weapon | WM_SELECT_WEAPON = 3 | limbo menu number: select weapon | game | missing | rank 1: no RTCW limbo menu |
| md.wm_select_pistol | WM_SELECT_PISTOL = 4 | limbo menu number: select pistol | game | missing | rank 1: no RTCW limbo menu |
| md.wm_select_grenade | WM_SELECT_GRENADE = 5 | limbo menu number: select grenade | game | missing | rank 1: no RTCW limbo menu |
| md.wm_select_item1 | WM_SELECT_ITEM1 = 6 | limbo menu number: select item1 | game | missing | rank 1: no RTCW limbo menu |
| md.wm_axis | WM_AXIS = 1 | limbo menu number: axis | game | missing | rank 1: no RTCW limbo menu |
| md.wm_allies | WM_ALLIES = 2 | limbo menu number: allies | game | missing | rank 1: no RTCW limbo menu |
| md.wm_spectator | WM_SPECTATOR = 3 | limbo menu number: spectator | game | missing | rank 1: no RTCW limbo menu |
| md.wm_soldier | WM_SOLDIER = 1 | limbo menu number: soldier | game | missing | rank 1: no RTCW limbo menu |
| md.wm_medic | WM_MEDIC = 2 | limbo menu number: medic | game | missing | rank 1: no RTCW limbo menu |
| md.wm_lieutenant | WM_LIEUTENANT = 3 | limbo menu number: lieutenant | game | missing | rank 1: no RTCW limbo menu |
| md.wm_engineer | WM_ENGINEER = 4 | limbo menu number: engineer | game | missing | rank 1: no RTCW limbo menu |
| md.wm_pistol_1911 | WM_PISTOL_1911 = 1 | limbo menu number: pistol 1911 | game | missing | rank 1: no RTCW limbo menu |
| md.wm_pistol_luger | WM_PISTOL_LUGER = 2 | limbo menu number: pistol luger | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_mp40 | WM_WEAPON_MP40 = 3 | limbo menu number: weapon mp40 | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_thompson | WM_WEAPON_THOMPSON = 4 | limbo menu number: weapon thompson | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_sten | WM_WEAPON_STEN = 5 | limbo menu number: weapon sten | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_mauser | WM_WEAPON_MAUSER = 6 | limbo menu number: weapon mauser | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_garand | SP: WM_WEAPON_GARAND = 7 | limbo menu number: weapon garand | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_panzerfaust | WM_WEAPON_PANZERFAUST = 8 | limbo menu number: weapon panzerfaust | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_venom | WM_WEAPON_VENOM = 9 | limbo menu number: weapon venom | game | missing | rank 1: no RTCW limbo menu |
| md.wm_weapon_flamethrower | WM_WEAPON_FLAMETHROWER = 10 | limbo menu number: weapon flamethrower | game | missing | rank 1: no RTCW limbo menu |
| md.wm_pineapple_grenade | WM_PINEAPPLE_GRENADE = 11 | limbo menu number: pineapple grenade | game | missing | rank 1: no RTCW limbo menu |
| md.wm_stick_grenade | WM_STICK_GRENADE = 12 | limbo menu number: stick grenade | game | missing | rank 1: no RTCW limbo menu |
| md.item_align_center2 | MP: ITEM_ALIGN_CENTER2 = 3 | menu language value: center2 | game | missing | rank 3: RTCW addition; no interpreter |
| md.feeder_soldierweap | MP: FEEDER_SOLDIERWEAP = 0x12 | list data source: soldierweap | game | missing | rank 2: no RTCW menu module |
| md.feeder_lieutweap | MP: FEEDER_LIEUTWEAP = 0x13 | list data source: lieutweap | game | missing | rank 2: no RTCW menu module |
| md.cg_player_weapon_recharge | MP: CG_PLAYER_WEAPON_RECHARGE = 82 | client game ownerdraw: player weapon recharge | game | missing | rank 1: no RTCW HUD ownerdraws |

## Menu settings (ui cvars) and the cvars the modules write


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| cvar.ui_ffa_fraglimit | ui_ffa_fraglimit "20" (archive) | skirmish/create server: free for all frag limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_ffa_timelimit | ui_ffa_timelimit "0" (archive) | free for all time limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_tourney_fraglimit | ui_tourney_fraglimit "0" (archive) | tournament frag limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_tourney_timelimit | ui_tourney_timelimit "15" (archive) | tournament time limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_team_fraglimit | ui_team_fraglimit "0" (archive) | team game frag limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_team_timelimit | ui_team_timelimit "20" (archive) | team game time limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_team_friendly | ui_team_friendly "1" (archive) | team game friendly fire | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_ctf_capturelimit | ui_ctf_capturelimit "8" (archive) | capture limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_ctf_timelimit | ui_ctf_timelimit "30" (archive) | capture game time limit | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_ctf_friendly | ui_ctf_friendly "0" (archive) | capture game friendly fire | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_arenasFile | g_arenasFile "" (init+rom) | extra arenas file | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.g_botsFile | g_botsFile "" (init+rom) | extra bots file | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.g_spScores1 | g_spScores1 "" (archive+rom) | single player scores, skill 1 (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spScores2 | g_spScores2 "" (archive+rom) | scores skill 2 (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spScores3 | g_spScores3 "" (archive+rom) | scores skill 3 (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spScores4 | g_spScores4 "" (archive+rom) | scores skill 4 (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spScores5 | g_spScores5 "" (archive+rom) | scores skill 5 (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spAwards | g_spAwards "" (archive+rom) | awards (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spVideos | g_spVideos "" (archive+rom) | unlocked videos (left over) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.g_spSkill | g_spSkill "2" (archive+latch) | skill for the skirmish menu | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_spSelection | ui_spSelection "" (rom) | selected single player entry | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_master | ui_master "0" (archive) | master server index | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_browserMaster | ui_browserMaster "0" (archive) | server browser master choice | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserGameType | ui_browserGameType "0" (archive) | server browser game type filter | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserSortKey | ui_browserSortKey "4" (archive) | server browser sort column (0 host, 1 map, 2 clients, 3 game, 4 ping, MP 5 PunkBuster) | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserShowFull | ui_browserShowFull "1" (archive) | show full servers | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserShowEmpty | ui_browserShowEmpty "1" (archive) | show empty servers | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui.cg_brassTime | cg_brassTime "1250"/"2500" (archive) | options menu copy: shell casing time | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_drawCrosshair | cg_drawCrosshair "4" (archive) | options menu copy: crosshair (MP menu default 4, client game default 1) | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_drawCrosshairNames | cg_drawCrosshairNames "1" (archive) | options menu copy: crosshair names | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_drawCrosshairPickups | cg_drawCrosshairPickups "1" (archive) | options menu copy: crosshair pickups | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_marktime | cg_marktime "20000" (archive) | options menu copy: mark time | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_autoactivate | cg_autoactivate "1" (archive) | options menu copy: auto pickup | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_useSuggestedWeapons | SP: cg_useSuggestedWeapons "1" (archive) | options menu copy: suggested weapons | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_emptyswitch | SP: cg_emptyswitch "0" (archive) | options menu copy: switch on empty | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.server1 | server1 .. server16 "" (archive) | favourite server address slot | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_dedicated | ui_dedicated "0" (archive) | create server: dedicated mode | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.ui_smallFont | ui_smallFont "0.25" (archive) | small font scale | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.ui_bigFont | ui_bigFont "0.4" (archive) | big font scale | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_cdkeychecked | ui_cdkeychecked "0" (rom) | the CD key has been checked | game | not-taken | our design: no CD keys (the player's own packs are the licence) |
| cvar.cg_selectedPlayer | cg_selectedPlayer "0" (archive) | selected team mate for orders | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.cg_selectedPlayerName | cg_selectedPlayerName "" (archive) | selected team mate's name | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_netSource | ui_netSource "0" (archive) | server browser source (SP: Local, Mplayer, Internet, Favorites; MP: Local, Internet, Favorites) | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_menuFiles | ui_menuFiles "ui/menus.txt"/"ui_mp/menus.txt" (archive) | list file of menus loaded by the menu module (SP demo build ui/demomenus.txt) | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_gametype | ui_gametype "3" (archive) | skirmish game type | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_joinGametype | ui_joinGametype "0" (archive) | join menu game type filter | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_netGametype | ui_netGametype "3"/"0" (archive) | create server game type | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_actualNetGametype | ui_actualNetGametype "0"/"5" (archive) | game type actually started | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_notebookCurrentPage | ui_notebookCurrentPage "1" (rom) | SP notebook page shown | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.cg_clipboardName | cg_clipboardName "" (rom) | clipboard menu to show | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_mapIndex | ui_mapIndex "0" (archive) | selected map index | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_currentMap | ui_currentMap "0" (archive) | current map in the skirmish list | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_currentNetMap | ui_currentNetMap "0" (archive) | current map in the create server list | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_initialized | SP: ui_initialized "0" (temp) | set once the menus are loaded | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_debug | SP: ui_debug "0" (temp) | menu debug drawing | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_WolfFirstRun | SP: ui_WolfFirstRun "0" (archive) | first run flag (opens the setup menu) | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_serverStatusTimeOut | ui_serverStatusTimeOut "7000" (archive) | ms to wait for a server status answer | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_limboOptions | ui_limboOptions "0" (none) | limbo options page shown | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_cmd | ui_cmd "" (none) | command the menus pass along | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_prevTeam | ui_prevTeam "-1" (none) | team before limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_prevClass | ui_prevClass "-1" (none) | class before limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_prevWeapon | ui_prevWeapon "-1" (none) | weapon before limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_limboMode | ui_limboMode "0" (none) | limbo menu open flag | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.cg_hudAlpha | cg_hudAlpha "0.8"/"1.0" (archive) | HUD opacity (options menu) | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.com_hunkused | SP: com_hunkused "0" (none) | hunk in use (loading bar) | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui.com_cameraMode | SP: com_cameraMode "0" (none) | camera playing flag | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_savegameName | SP: ui_savegameName "" (rom) | name of the selected save game | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.debug_protocol | debug_protocol "" (none) | protocol shown on the menus for debugging | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_glCustom | MP: ui_glCustom "4" (archive) | graphics preset choice (MP options) | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.g_friendlyFire | MP: g_friendlyFire "1" (archive) | create server: friendly fire | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.g_allowvote | MP: g_allowvote "1" (archive) | create server: allow votes | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_userTimeLimit | MP: ui_userTimeLimit "0" (none) | create server: time limit | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_userAlliedRespawnTime | MP: ui_userAlliedRespawnTime "0" (none) | create server: Allied respawn time | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_userAxisRespawnTime | MP: ui_userAxisRespawnTime "0" (none) | create server: Axis respawn time | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_teamArenaFirstRun | MP: ui_teamArenaFirstRun "0" (archive) | first run flag (left over name) | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.ui_browserShowFriendlyFire | MP: ui_browserShowFriendlyFire "0" (archive) | browser filter: friendly fire servers | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserShowMaxlives | MP: ui_browserShowMaxlives "1" (archive) | browser filter: limited lives servers | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserShowTourney | MP: ui_browserShowTourney "1" (archive) | browser filter: tournament servers | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_browserShowPunkBuster | MP: ui_browserShowPunkBuster "0" (archive) | browser filter: PunkBuster servers | game | not-taken | our design: no PunkBuster; servers carry no PunkBuster flag |
| cvar.ui_browserShowAntilag | MP: ui_browserShowAntilag "0" (archive) | browser filter: antilag servers | game | missing | rank 1: no RTCW menu module; cvar not registered |
| cvar.ui_Q3Model | MP: ui_Q3Model "1" (none) | player model preview mode | game | missing | rank 3: no RTCW menu module; cvar not registered |
| cvar.headModel | MP: headModel "" (none) | head model preview | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_limboPrevOptions | MP: ui_limboPrevOptions "0" (none) | previous limbo options page | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_limboObjective | MP: ui_limboObjective "0" (none) | objective shown in limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_objective | MP: ui_objective "" (none) | objective text shown in limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_team | MP: ui_team "Axis" (none) | team word shown in limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_class | MP: ui_class "Soldier" (none) | class word shown in limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_weapon | MP: ui_weapon "MP 40" (none) | weapon word shown in limbo | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.ui_isSpectator | MP: ui_isSpectator "1" (none) | player is a spectator (limbo) | game | missing | rank 2: no RTCW menu module; cvar not registered |
| cvar.cg_ui_voteflags | MP: cg_ui_voteFlags (written, not registered here) | set by the client game from g_voteFlags so the call-vote menu greys out disallowed votes | game | missing | rank 2: no RTCW modules |
| cvar.gamestate | MP: gamestate (written, not registered here) | set by the client game from the Wolf info string (warmup, playing, intermission) | game | missing | rank 2: no RTCW modules |
| cvar.ui_matchstarttime | ui_matchStartTime (written, not registered here) | set by the client game when a match starts | game | missing | rank 2: no RTCW modules |
| cvar.cl_conxoffset | cl_conXOffset (written, not registered here) | console x offset the HUD moves while the notebook/limbo is open | game | missing | rank 2: no RTCW modules |
| cvar.r_savegamefogcolor | SP: r_savegameFogColor (written, not registered here) | cleared by the client game after a loaded save's fog is applied | game | missing | rank 2: no RTCW modules |
| cvar.ui_lastserverrefresh_n | ui_lastServerRefresh_N (written, not registered here) | last refresh time per browser source, shown in the join menu | game | missing | rank 2: no RTCW modules |

## Menu scripts (uiScript words) and the menu module's console commands


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| uiscript.startserver | uiScript StartServer | start a server from the create-server menu settings | game | missing | rank 1: no RTCW menu module |
| uiscript.updatespmenu | uiScript updateSPMenu | refresh the single player list (left over) | game | missing | rank 3: no RTCW menu module |
| uiscript.resetdefaults | uiScript resetDefaults | reset all settings to defaults and restart video | game | missing | rank 2: no RTCW menu module |
| uiscript.getcdkey | uiScript getCDKey | read the CD key into the menu | game | not-taken | our design: no CD keys |
| uiscript.verifycdkey | uiScript verifyCDKey | check the typed CD key | game | not-taken | our design: no CD keys |
| uiscript.loadarenas | uiScript loadArenas | load the map list | game | missing | rank 2: no RTCW menu module |
| uiscript.savecontrols | uiScript saveControls | write the bindings | game | missing | rank 2: no RTCW menu module |
| uiscript.loadcontrols | uiScript loadControls | read the bindings | game | missing | rank 2: no RTCW menu module |
| uiscript.clearerror | uiScript clearError | clear com_errorMessage | game | missing | rank 2: no RTCW menu module |
| uiscript.loadgameinfo | uiScript loadGameInfo | load the game info file | game | missing | rank 2: no RTCW menu module |
| uiscript.resetscores | uiScript resetScores | clear saved scores | game | missing | rank 3: no RTCW menu module |
| uiscript.refreshservers | uiScript RefreshServers | refresh the server list | game | missing | rank 1: no RTCW menu module |
| uiscript.refreshfilter | uiScript RefreshFilter | refresh with the current filter | game | missing | rank 2: no RTCW menu module |
| uiscript.runspdemo | uiScript RunSPDemo | start the demo map (left over) | game | missing | rank 3: no RTCW menu module |
| uiscript.loaddemos | uiScript LoadDemos | list recorded demos | game | missing | rank 2: no RTCW menu module |
| uiscript.loadmovies | uiScript LoadMovies | list films | game | missing | rank 2: no RTCW menu module |
| uiscript.loadsavegames | uiScript LoadSaveGames | list save games | game | missing | rank 2: no RTCW menu module |
| uiscript.loadgame | uiScript Loadgame | load the selected save game (developer mode only prints) | game | missing | rank 1: no RTCW menu module |
| uiscript.savegame | uiScript Savegame | save to the typed name; asks to overwrite (save_overwrite_popmenu) or for a name (save_name_popmenu) | game | missing | rank 1: no RTCW menu module |
| uiscript.savegame2 | SP: uiScript Savegame2 | save after the overwrite question | game | missing | rank 2: no RTCW menu module |
| uiscript.delsavegame | uiScript DelSavegame | delete the selected save game | game | missing | rank 2: no RTCW menu module |
| uiscript.savegamesort | SP: uiScript SavegameSort | sort the save list by a column, flipping direction | game | missing | rank 2: no RTCW menu module |
| uiscript.playerstart | SP: uiScript playerstart | close the briefing: fade up and set g_playerstart so the level script starts | game | missing | rank 1: no RTCW menu module |
| uiscript.loadmods | uiScript LoadMods | list mods | game | missing | rank 2: no RTCW menu module |
| uiscript.playmovie | uiScript playMovie | play the selected film | game | missing | rank 2: no RTCW menu module |
| uiscript.runmod | uiScript RunMod | switch fs_game to the selected mod | game | missing | rank 2: no RTCW menu module |
| uiscript.rundemo | uiScript RunDemo | play the selected demo | game | missing | rank 2: no RTCW menu module |
| uiscript.wolf | SP: uiScript Wolf | back to the base game (fs_game cleared, vid_restart) | game | missing | rank 2: no RTCW menu module |
| uiscript.closejoin | uiScript closeJoin | close the join menu, stopping a refresh | game | missing | rank 2: no RTCW menu module |
| uiscript.stoprefresh | uiScript StopRefresh | stop the server refresh | game | missing | rank 2: no RTCW menu module |
| uiscript.updatefilter | uiScript UpdateFilter | apply the browser filters | game | missing | rank 1: no RTCW menu module |
| uiscript.serverstatus | uiScript ServerStatus | query the selected server's status | game | missing | rank 2: no RTCW menu module |
| uiscript.foundplayerserverstatus | uiScript FoundPlayerServerStatus | status of the server where a searched player is | game | missing | rank 2: no RTCW menu module |
| uiscript.findplayer | uiScript FindPlayer | search servers for a player name | game | missing | rank 2: no RTCW menu module |
| uiscript.joinserver | uiScript JoinServer | connect to the selected server | game | missing | rank 1: no RTCW menu module |
| uiscript.foundplayerjoinserver | uiScript FoundPlayerJoinServer | join the server where the searched player is | game | missing | rank 2: no RTCW menu module |
| uiscript.quit | uiScript Quit | quit the game | game | missing | rank 1: no RTCW menu module |
| uiscript.controls | uiScript Controls | open the controls menu in game | game | missing | rank 2: no RTCW menu module |
| uiscript.leave | uiScript Leave | disconnect and return to the main menu | game | missing | rank 1: no RTCW menu module |
| uiscript.serversort | uiScript ServerSort | sort the server list by a column | game | missing | rank 1: no RTCW menu module |
| uiscript.nextskirmish | uiScript nextSkirmish | next skirmish map (left over) | game | missing | rank 3: no RTCW menu module |
| uiscript.skirmishstart | uiScript SkirmishStart | start a skirmish (left over) | game | missing | rank 3: no RTCW menu module |
| uiscript.closeingame | uiScript closeingame | close the in-game menu | game | missing | rank 2: no RTCW menu module |
| uiscript.votemap | uiScript voteMap | call a map vote | game | missing | rank 2: no RTCW menu module |
| uiscript.votekick | uiScript voteKick | call a kick vote | game | missing | rank 2: no RTCW menu module |
| uiscript.votegame | uiScript voteGame | call a game type vote | game | missing | rank 2: no RTCW menu module |
| uiscript.voteleader | uiScript voteLeader | call a leader vote | game | missing | rank 3: no RTCW menu module |
| uiscript.addbot | uiScript addBot | add a bot | game | missing | rank 3: no RTCW menu module |
| uiscript.addfavorite | uiScript addFavorite | add the selected server to favourites | game | missing | rank 2: no RTCW menu module |
| uiscript.deletefavorite | uiScript deleteFavorite | remove a favourite | game | missing | rank 2: no RTCW menu module |
| uiscript.createfavorite | uiScript createFavorite | add a typed address to favourites | game | missing | rank 2: no RTCW menu module |
| uiscript.orders | uiScript orders | send a team order | game | missing | rank 3: no RTCW menu module |
| uiscript.voiceordersteam | uiScript voiceOrdersTeam | send a team voice order | game | missing | rank 3: no RTCW menu module |
| uiscript.voiceorders | uiScript voiceOrders | send a voice order to the selected player | game | missing | rank 3: no RTCW menu module |
| uiscript.glcustom | uiScript glCustom | mark graphics settings as custom | game | missing | rank 2: no RTCW menu module |
| uiscript.update | uiScript update | apply a settings group by name (graphics presets and others) | game | missing | rank 2: no RTCW menu module |
| uiscript.startsingleplayer | uiScript startSingleplayer | start the single player program | game | missing | rank 2: no RTCW menu module |
| uiscript.startmultiplayer | uiScript startMultiplayer | SP: start the multiplayer program; MP: join with the limbo choices (team, class, weapon) and print the spawn message | game | missing | rank 1: no RTCW menu module |
| uiscript.wm_showpickplayer | uiScript wm_showPickPlayer | open the class pick menu | game | missing | rank 2: no RTCW menu module |
| uiscript.wm_showpickteam | uiScript wm_showPickTeam | open the team pick menu | game | missing | rank 2: no RTCW menu module |
| uiscript.changeplayertype | uiScript changePlayerType | change class in limbo | game | missing | rank 2: no RTCW menu module |
| uiscript.getspawnpoints | uiScript getSpawnPoints | list spawn points for limbo | game | missing | rank 2: no RTCW menu module |
| uiscript.wm_pickitem2 | uiScript wm_pickitem2 | pick a limbo item: kind and index | game | missing | rank 1: no RTCW menu module |
| uiscript.limbochat | uiScript limboChat | send the typed limbo chat line | game | missing | rank 2: no RTCW menu module |
| uiscript.activatelimbochat | uiScript activateLimboChat | focus the limbo chat field | game | missing | rank 2: no RTCW menu module |
| uiscript.setrecommended | SP: uiScript setrecommended | apply recommended graphics settings (setRecommended 1) | game | missing | rank 2: no RTCW menu module |
| uiscript.quake3 | MP: uiScript Quake3 | back to the base game (fs_game cleared, vid_restart) | game | missing | rank 2: no RTCW menu module |
| uiscript.check_serverstatus | MP: uiScript check_ServerStatus | show the server info button in game options when connected to a remote server | game | missing | rank 2: no RTCW menu module |
| uiscript.serverstatus_diagnose | MP: uiScript ServerStatus_diagnose | after a connection error, query that server to show its links | game | missing | rank 2: no RTCW menu module |
| uiscript.setweaponpics | MP: uiScript setWeaponPics | show the weapon pictures for the class | game | missing | rank 2: no RTCW menu module |
| uiscript.showspecscores | MP: uiScript showSpecScores | spectators see the scores in limbo | game | missing | rank 2: no RTCW menu module |
| uiscript.wm_sayplayerclass | MP: uiScript wm_sayPlayerClass | voice chat the class ("IamMedic" and others) | game | missing | rank 2: no RTCW menu module |
| uiscript.showobjectiveview | MP: uiScript showObjectiveView | show the objective view tab (spectators lose a tab) | game | missing | rank 2: no RTCW menu module |
| uiscript.setlimbooptionmenu | MP: uiScript setLimboOptionMenu | set which limbo options page shows | game | missing | rank 2: no RTCW menu module |
| uiscript.showspawnwindow | MP: uiScript showSpawnWindow | toggle the spawn point window in limbo | game | missing | rank 2: no RTCW menu module |
| uiscript.setobjective | MP: uiScript setObjective | show an objective's description in limbo | game | missing | rank 2: no RTCW menu module |
| uiscript.setpbclstatus | MP: uiScript setPbClStatus | turn the PunkBuster client on/off | game | not-taken | our design: no PunkBuster |
| uiscript.togglepbsvstatus | MP: uiScript togglePbSvStatus | turn the server's PunkBuster on/off | game | not-taken | our design: no PunkBuster |
| uiscript.openmodurl | MP: uiScript openModURL | stage the mod's web link | game | missing | rank 2: no RTCW menu module |
| uiscript.openserverurl | MP: uiScript openServerURL | stage the server's web link | game | missing | rank 2: no RTCW menu module |
| uiscript.validate_openurl | MP: uiScript validate_openURL | open the staged web link after the disclaimer | game | missing | rank 2: no RTCW menu module |
| uiscript.update_voteflags | MP: uiScript update_voteFlags | set g_voteFlags from g_allowvote (255 or 0) | game | missing | rank 2: no RTCW menu module |
| uiscript.voteflags | MP: uiScript voteFlags | update the vote flags from the create-server menu | game | missing | rank 2: no RTCW menu module |
| uiscript.open | MP: uiScript open | (misnamed branch of the vote flags handler) | game | missing | rank 3: no RTCW menu module |
| uiscript.clientshowvote | MP: uiScript clientShowVote | show only the votes the server allows in the call-vote menu (cg_ui_voteFlags) | game | missing | rank 2: no RTCW menu module |
| uiscript.clientcheckvote | MP: uiScript clientCheckVote | set cg_ui_novote when no vote is allowed | game | missing | rank 2: no RTCW menu module |
| uiscript.reconnect | MP: uiScript reconnect | reconnect to the last server | game | missing | rank 2: no RTCW menu module |
| uiscript.unknown | uiScript (unknown) | prints "unknown UI script %s" | game | missing | rank 3: no RTCW menu module |
| uicmd.ui_test | ui_test (console command the menu module answers) | test command (does nothing visible) | game | missing | rank 3: no RTCW menu module |
| uicmd.ui_report | ui_report (console command the menu module answers) | print a memory report of the menus | game | missing | rank 3: no RTCW menu module |
| uicmd.ui_load | ui_load (console command the menu module answers) | reload the menu files | game | missing | rank 2: no RTCW menu module |
| uicmd.remapshader | remapShader (console command the menu module answers) | swap one shader for another | game | missing | rank 2: no RTCW menu module |
| uicmd.postgame | postgame (console command the menu module answers) | open the postgame menu after a match | game | missing | rank 3: no RTCW menu module |
| uicmd.ui_cache | ui_cache (console command the menu module answers) | precache every menu asset | game | missing | rank 3: no RTCW menu module |
| uicmd.ui_teamorders | ui_teamOrders (console command the menu module answers) | open the team orders menu | game | missing | rank 3: no RTCW menu module |
| uicmd.ui_cdkey | ui_cdkey | open the CD key menu | game | not-taken | our design: no CD keys |

## Menus the code knows by name (the .menu files were not available to list)


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| menu.name.main | menu "main" | main menu (UIMENU_MAIN); MP via menus.txt, with the 1.0-paks fallback the port notes | game | missing | rank 1: no RTCW menus |
| menu.name.ingame | menu "ingame" | in-game menu on Escape (UIMENU_INGAME); SP pauses | game | missing | rank 1: no RTCW menus |
| menu.name.error_popmenu | SP: menu "error_popmenu" | error popup showing com_errorMessage on return to the main menu | game | missing | rank 1: no RTCW menus |
| menu.name.error_popmenu_diagnose | MP: menu "error_popmenu_diagnose" | error popup with the translated error, the missing files and the server's links after a failed connection | game | missing | rank 1: no RTCW menus |
| menu.name.team | menu "team" | team menu (UIMENU_TEAM) | game | missing | rank 2: no RTCW menus |
| menu.name.credit | SP: menu "credit" | end of game credits (UIMENU_ENDGAME) | game | missing | rank 2: no RTCW menus |
| menu.name.needcd | menu "needcd" | "insert the CD" menu (UIMENU_NEED_CD) | game | not-taken | our design: no CD keys |
| menu.name.badcd | menu "badcd" | bad CD key menu (UIMENU_BAD_CD_KEY) | game | not-taken | our design: no CD keys |
| menu.name.endofgame | SP: menu "endofgame" | postgame menu (UIMENU_POSTGAME) | game | missing | rank 3: no RTCW menus |
| menu.name.pregame | SP: menu "pregame" | pregame menu after the map loads (rockandroll); pauses | game | missing | rank 1: no RTCW menus |
| menu.name.briefing | SP: menu "briefing" | mission briefing opened from the loading screen; its button runs playerstart | game | missing | rank 1: no RTCW menus |
| menu.name.notebook | SP: menu "notebook" | notebook (UIMENU_NOTEBOOK) with the pages the player holds (cg_notebookpages, ui_notebookCurrentPage); pauses | game | missing | rank 1: no RTCW menus |
| menu.name.clipboard | SP: menu "clipboard" | clipboard reading menu (UIMENU_CLIPBOARD, the name from cg_clipboardName); pauses | game | missing | rank 2: no RTCW menus |
| menu.name.hbook1-3 | SP: menu "hbook1-3" | book menus hbook1, hbook2, hbook3 (UIMENU_BOOK1-3, EV_POPUPBOOK) | game | missing | rank 2: no RTCW menus |
| menu.name.help | SP: menu "help" | help menu (UIMENU_HELP; its case is commented out) | game | missing | rank 3: no RTCW menus |
| menu.name.save_name_popmenu | SP: menu "save_name_popmenu" | asks for a save name | game | missing | rank 1: no RTCW menus |
| menu.name.save_overwrite_popmenu | SP: menu "save_overwrite_popmenu" | asks to overwrite an existing save | game | missing | rank 1: no RTCW menus |
| menu.name.wm_pickteam | menu "wm_pickteam" | team pick (UIMENU_WM_PICKTEAM) | game | missing | rank 1: no RTCW menus |
| menu.name.wm_pickplayer | menu "wm_pickplayer" | class pick (UIMENU_WM_PICKPLAYER) | game | missing | rank 1: no RTCW menus |
| menu.name.wm_quickmessage | menu "wm_quickmessage" | quick message (voice chat) menu | game | missing | rank 1: no RTCW menus |
| menu.name.wm_quickmessagealt | MP: menu "wm_quickmessageAlt" | alternative quick message menu (cg_quickMessageAlt) | game | missing | rank 2: no RTCW menus |
| menu.name.wm_limboview | menu "wm_limboView" | limbo view; SP also opens wm_limboChat, wm_limboModel, wm_limboOptions, wm_limboButtonBar | game | missing | rank 1: no RTCW menus |
| menu.name.wm_limbochat | menu "wm_limboChat" | limbo chat panel | game | missing | rank 2: no RTCW menus |
| menu.name.wm_limbomodel | SP: menu "wm_limboModel" | limbo player model panel | game | missing | rank 3: no RTCW menus |
| menu.name.wm_limbooptions | SP: menu "wm_limboOptions" | limbo options panel | game | missing | rank 3: no RTCW menus |
| menu.name.wm_limbobuttonbar | SP: menu "wm_limboButtonBar" | limbo button bar | game | missing | rank 3: no RTCW menus |
| menu.name.wm_autoupdate_modal | MP: menu "wm_autoupdate_modal" | id's auto-update question (UIMENU_WM_AUTOUPDATE) | game | not-taken | our design: no id auto-update; releases are ours |
| menu.name.ingame_options | MP: menu "ingame_options" | in-game options; shows the server info button when on a remote server | game | missing | rank 2: no RTCW menus |
| menu.name.ingame_callvote | MP: menu "ingame_callvote" | call-vote menu; items misc_resetmatch, misc_startmatch and the others shown by cg_ui_voteFlags | game | missing | rank 1: no RTCW menus |
| menu.name.serverinfo_popmenu | MP: menu "serverinfo_popmenu" | server info popup | game | missing | rank 2: no RTCW menus |
| menu.name.joinserver | menu "joinserver" | join server (browser) menu closed by name | game | missing | rank 1: no RTCW menus |
| menu.name.voicemenu | menu "voiceMenu" | voice orders menu | game | missing | rank 3: no RTCW menus |
| menu.name.teammenu | menu "teamMenu" | team orders menu | game | missing | rank 3: no RTCW menus |
| menu.name.getmenu | menu "getMenu" | CD key entry menu closed by name | game | not-taken | our design: no CD keys |
| menu.name.setup_menu2 | menu "setup_menu2" | first-run setup menu | game | missing | rank 2: no RTCW menus |
| menu.name.connect | menu "Connect" | connecting screen menu (drawn while connecting) | game | missing | rank 1: no RTCW menus |
| menu.name.hud | menu "hud" | the HUD menus from ui/hud.txt or ui_mp/hud.txt (and ui/testhud.menu as a fallback) | game | missing | rank 1: no RTCW menus |
| menu.name.menus_txt | menu "menus_txt" | menu lists: ui/menus.txt (SP demo ui/demomenus.txt), ui/ingame.txt, ui_mp/menus.txt, ui_mp/ingame.txt | game | missing | rank 1: no RTCW menus |

## Save and load pages, the server browser, limbo and other menu features


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| save.list | SP: list | save game list (feeder 16) from main/save/*.svg, skipping current.svg; ui_savegameListAutosave lists save/autosave/ | game | missing | rank 1: no RTCW menu module |
| save.columns | SP: columns | list shows the save name and its date "Mon d, yyyy   hh:mm"; old saves show "(old savegame ver: %d)" | game | missing | rank 1: no RTCW menu module |
| save.sort | SP: sort | sort by name or by time, clicking the same column flips the order (SavegameSort) | game | missing | rank 2: no RTCW menu module |
| save.shot | SP: shot | episode picture of the save (levelshots/episodeshots/e<N>.tga, else e_unknown.tga) (ownerdraw 258) | game | missing | rank 2: no RTCW menu module |
| save.info | SP: info | info text read from the save header: map, game time, health and more; "(no savegames)" when the list is empty (ownerdraws 262, 263; ui_savegameInfo) | game | missing | rank 1: no RTCW menu module |
| save.save | SP: save | save with the typed name (ui_savegame); asks for a name if empty, asks to overwrite an existing one | game | missing | rank 1: no RTCW menu module |
| save.load | SP: load | load the selected save (loadgame); developer mode only prints "would load game" | game | missing | rank 1: no RTCW menu module |
| save.delete | SP: delete | delete the selected save: "Deleted savegame: %s.svg" / "Unable to delete savegame: %s.svg"; developer mode only prints | game | missing | rank 2: no RTCW menu module |
| save.levelshot | SP: levelshot | level shot and loading bar ownerdraws used by the load screen (260, 261) | game | missing | rank 2: no RTCW menu module |
| save.mp | MP: mp | MP keeps the save list scripts (LoadSaveGames, Loadgame, Savegame, DelSavegame) from the shared code but has no save games | game | missing | rank 3: no RTCW menu module |
| browser.sources | sources | server list sources: SP "Local", "Mplayer", "Internet", "Favorites"; MP "Local", "Internet", "Favorites" (ui_netSource) | game | missing | rank 1: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.columns | columns | server rows: host name, map, players/max, game type, ping; MP also PunkBuster, antilag, friendly fire, lives, tourney marks | game | missing | rank 1: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.sort | sort | sort by host, map, clients, game, ping (MP also PunkBuster), clicking again flips | game | missing | rank 1: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.filters | filters | filters: show full, show empty (MP also friendly fire, max lives, tourney, antilag); SP game filter "All", "Quake 3 Arena", "Team Arena", "Rocket Arena", "Alliance"; MP only "All" | game | missing | rank 2: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.gametypes | gametypes | game type names: SP "FFA", "TOURNAMENT", "SP", "TEAM DM", "CTF", "1FCTF", "OVERLOAD", "HARVESTER", "TEAMTOURNAMENT"; MP "FFA", "TOURNAMENT", "SP", "TEAM DM", "CTF", "WOLF MP", "WOLF SW", "WOLF CP", "TEAMTOURNAMENT" | game | missing | rank 2: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.refresh | refresh | refresh with "Getting info for %d servers (ESC to cancel)" and the last refresh time per source | game | missing | rank 1: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.favorites | favorites | add, delete and type in favourite servers (server1..server16 cvars) | game | missing | rank 2: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.status | status | server status window with rules and players (feeder 13, ui_serverStatusTimeOut) | game | missing | rank 2: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.findplayer | findplayer | find a player by name across servers and join them (feeder 14) | game | missing | rank 3: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.mapshot | mapshot | map preview and map film of the selected server (ownerdraws 221, 246) | game | missing | rank 2: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.motd | motd | server message of the day and refresh date (ownerdraws 247, 248) | game | missing | rank 3: no RTCW browser pages; engine/browser has the generic JOIN A GAME page to fill with these columns and filters |
| browser.punkbuster | MP: punkbuster | PunkBuster filter and column | game | not-taken | our design: no PunkBuster |
| create.server | server | create server menu: map list (feeder 1/4), game type, dedicated, limits; MP friendly fire, allow vote, time limit, respawn times per team; StartServer | game | missing | rank 2: no RTCW menu module |
| limbo.team | MP: team | limbo team pick: Axis, Allies, Spectator | game | missing | rank 1: no RTCW menu module |
| limbo.class | MP: class | limbo class pick: Soldier, Medic, Engineer, Lieutenant; class pictures | game | missing | rank 1: no RTCW menu module |
| limbo.weapon | MP: weapon | limbo weapon pick by class (feeders soldier and lieutenant weapons): MP40, Thompson, Sten, Mauser, Panzerfaust, Venom, Flamethrower; pistol and grenade follow the team | game | missing | rank 1: no RTCW menu module |
| limbo.spawn | spawn | spawn point pick from the map's spawn targets (feeder 17) | game | missing | rank 2: no RTCW menu module |
| limbo.objectives | MP: objectives | objective list with descriptions and status (ui_limboObjective, ui_objective) | game | missing | rank 2: no RTCW menu module |
| limbo.chat | chat | limbo chat window (lchat, ownerdraw 259) | game | missing | rank 2: no RTCW menu module |
| limbo.model | model | limbo player model of the chosen team and class | game | missing | rank 2: no RTCW menu module |
| limbo.message | message | "You will spawn as ..." centre print after choosing | game | missing | rank 1: no RTCW menu module |
| limbo.spectator | MP: spectator | spectators see scores and an objective view tab | game | missing | rank 2: no RTCW menu module |
| quickmsg.menu | menu | quick message menu of voice chats by key, the alternative numbered menu in MP | game | missing | rank 1: no RTCW menu module |
| quickmsg.class | MP: class | say the class ("IamMedic" and the others) | game | missing | rank 2: no RTCW menu module |
| vote.menu | MP: menu | call-vote menu showing only what the server allows; vote map, kick, game type | game | missing | rank 2: no RTCW menu module |
| menus.loading | loading | menus loaded from the list file with "loadmenu"; "menu file not found: %s, using default", "default menu file not found: ui/hud.txt, unable to continue!" (HUD; the menus say ui/menus.txt or ui_mp/menus.txt), "menu file too large: %s is %i, max allowed is %i" | game | missing | rank 2: no RTCW menu module |
| menus.connect | connect | connecting screen: server name, state, download progress drawn by the menu module | game | missing | rank 1: no RTCW menu module |
| menus.models | models | player model preview (feeder heads) and menu models (ownerdraw 257, item type menumodel) | game | missing | rank 3: no RTCW menu module |
| menus.demos | demos | demo list (feeder 10) and RunDemo | game | missing | rank 2: no RTCW menu module |
| menus.mods | mods | mod list (feeder 9) and RunMod | game | missing | rank 3: no RTCW menu module |
| menus.movies | movies | film list (feeder 15) and playMovie | game | missing | rank 3: no RTCW menu module |
| menus.controls | controls | bindings menu with bind items, key bind status line (ownerdraw 250) | game | missing | rank 1: no RTCW menu module |
| menus.glinfo | glinfo | graphics driver info (ownerdraw 249) | game | missing | rank 3: no RTCW menu module |
| menus.crosshair | crosshair | crosshair picker (ownerdraw 242) | game | missing | rank 2: no RTCW menu module |
| menus.skill | skill | skill names "I Can Win", "Bring It On", "Hurt Me Plenty", "Hardcore", "Nightmare" | game | missing | rank 2: no RTCW menu module |
| menus.translate | MP: translate | menu texts pass through the engine's translation table | game | missing | rank 3: no RTCW menu module |
| menus.urls | MP: urls | open a mod or server web link after a disclaimer | game | missing | rank 3: no RTCW menu module (open link needs a platform call) |

## Other messages the client game prints


| id | thing | what it is / does (one line, our words) | layer | status | ours / note |
|---|---|---|---|---|---|
| msg.unknown_scmd | unknown scmd | "Unknown client game command: %s" | game | missing | rank 3: no RTCW client game |
| msg.version_mismatch | version mismatch | "Client/Server game mismatch: %s/%s" error when the game versions differ | game | missing | rank 2: no RTCW client game |
| msg.cheats | cheats | "CHEATS ARE ENABLED" on the loading screen when sv_cheats is set | game | missing | rank 2: no RTCW client game |
| msg.no_item | MP: no item | "No item to use" | game | missing | rank 2: no RTCW client game |
| msg.wine | MP: wine | "You drank the wine" (left over item text) | game | missing | rank 3: no RTCW client game |
| msg.use_item | use item | "Use %s" pickup prompt | game | missing | rank 2: no RTCW client game |
| msg.dynamite | SP: dynamite | "dynamitetimer" N "seconds" centre print (translated words) | game | missing | rank 2: no RTCW client game |
| msg.translations_missing | translations missing | "WARNING: string translation file (strings.txt not found in main/text)" (SP; MP uses the engine's table) | game | missing | rank 3: no RTCW client game |
| msg.pickupnames_missing | SP: pickupnames missing | "WARNING: pickup name file (pickupnames.txt not found in main/text)" | game | missing | rank 3: no RTCW client game |
| msg.sound_scripts | sound scripts | sound script errors: "WARNING: no sound files found (filelist.txt not found in sound/scripts)", "no concluding '}' in sound %s, file %s", "'{' found but not expected, after %s, file %s", "'}' unexpected after sound %s, file %s", "'%s' unexpected after sound %s, file %s", "MAX_SOUND_SCRIPTS exceeded.", "MAX_SOUND_SCRIPT_SOUNDS exceeded.", "Unable to locate a valid sound for soundScript: %s", "CG_SoundPlaySoundScript: cannot find sound script '%s'" | game | missing | rank 3: no RTCW client game |
| msg.weapon_cfg | weapon cfg | "Couldn't register weapon %i (%s) (failed to parse weapon.cfg)", "Couldn't register weapon model %i (unable to load view model)", "Couldn't find weapon %i", "unknown token in weapon cfg '%s' is %s", "File %s too long" | game | missing | rank 3: no RTCW client game |
| msg.player_models | player models | "CG_RegisterClientModelname( %s, %s ) failed", "DEFAULT_MODEL (%s/default) failed to register", "head model/skin (%s/default) failed to register", "Memory is low.  Using deferred model.", "unable to find a free modelinfo slot, cannot continue", "Mis-match in %s, loaded skeletal model, but file does not specify SKELETAL" | game | missing | rank 3: no RTCW client game |
| msg.camera | SP: camera | "Unable to load camera %s" | game | missing | rank 3: no RTCW client game |
| msg.flame | flame | "Out of flame chunks" | game | missing | rank 3: no RTCW client game |
| msg.worldspawn | MP: worldspawn | "SP_worldspawn: The first entity isn't 'worldspawn'" and the client spawn parse errors | game | missing | rank 3: no RTCW client game |
| msg.notify_tags | MP: notify tags | console lines tagged [cgnotify] go to the HUD notify area, [skipnotify] only to the console | game | missing | rank 2: no RTCW client game |
| msg.snapshot_errors | snapshot errors | client game errors on broken snapshots ("CG_ProcessSnapshots: Server time went backwards" and others) | game | missing | rank 3: no RTCW client game |
| msg.debug_prints | debug prints | debug prints under cg_debuganim, cg_debugposition, cg_debugevents, cg_showmiss ("Prediction miss: %f", "ent:%3i  event:%3i ") | game | missing | rank 3: no RTCW client game |
| msg.loading | loading | "LOADING... %s" console progress lines and "Initializing Sound Scripts" | game | missing | rank 3: no RTCW client game |
