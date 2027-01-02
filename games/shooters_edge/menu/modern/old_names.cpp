// The older games' names, a line a setting, in the order the pages have them.
//
// ge:summary The table of older games' console names the menu's search finds a row by
// ge:keywords modern-menu menu_modern search old-names r_gamma vid_gamma r_picmip gl_picmip cg_fov
// ge:keywords com_maxfps r_swapinterval s_volume cl_gun cg_drawgun cl_nopred
// ge:skill ui console
// ge:test tests/shooters_edge_menu_search_test.cpp
#include "shooters_edge/menu/modern/old_names.hpp"

#include <algorithm>

namespace shooters_edge::menu::modern {

namespace {

struct OldNames {
  std::string_view setting, names;
};

constexpr OldNames kOldNames[] = {
    // Video
    {"r_quality", "r_detail r_lodbias r_subdivisions"},
    {"vid_ref", "gl_driver r_gldriver"},
    {"vid_fullscreen", "r_fullscreen"},
    {"vid_resolution",
     "r_mode gl_mode sw_mode vid_mode vid_width vid_height r_customwidth r_customheight"},
    {"vid_refresh", "r_displayrefresh vid_displayfrequency"},
    {"vid_noborder", "win_noborder win_notitle"},
    {"vid_display", "vid_displaynumber monitor"},
    {"gamma", "r_gamma vid_gamma gl_gamma r_overbrightbits intensity gl_modulate gl_contrast"},
    {"fov", "cg_fov default_fov"},
    {"vid_vsync", "r_swapinterval gl_swapinterval"},
    {"cl_maxfps", "com_maxfps r_maxfps"},
    {"r_maxfps", "com_maxfps cl_maxfps"},
    {"scr_showfps", "cg_drawfps show_fps cl_showfps scr_fps"},
    // Graphics and Effects
    {"r_scale", "viewsize cg_viewsize"},
    {"r_scale_smooth", "gl_multisamples gl_msaa r_ext_multisample vid_multisample"},
    {"r_textures_upscale", "r_picmip gl_picmip gl_max_size r_texturebits gl_round_down"},
    {"r_texturemode", "gl_texturemode r_ext_texture_filter_anisotropic gl_anisotropy"},
    {"r_living", "r_dynamiclight gl_dynamic gl_flashblend r_vertexlight cl_lights"},
    {"r_shadows_live", "cg_shadows gl_shadows cl_shadows"},
    {"r_reflections", "r_fastsky r_mirroralpha"},
    {"r_water", "r_wateralpha gl_waterwarp r_waterwarp r_novis"},
    {"r_skies", "r_fastsky r_drawsky r_skycolor gl_sky"},
    {"r_fog", "gl_fog gl_fogenable"},
    {"r_bloom", "gl_bloom r_flares"},
    {"r_blood", "com_blood cg_gibs cl_gibs violence"},
    {"cl_deadbodyfilter", "cl_gibfilter cg_gibs cl_gibs com_blood violence"},
    {"r_explosions", "r_explosiontype r_rockettrail cg_oldrocket cl_explosions"},
    {"r_hits", "cg_marks r_decal_bullets"},
    {"r_shells", "cg_brasstime"},
    {"r_particles_scale", "r_particles cl_particles r_drawparticles gl_particle_size"},
    // Audio
    {"volume", "s_volume"},
    {"bgmvolume", "s_musicvolume ogg_volume cd_volume"},
    {"s_ambientvolume", "ambient_level"},
    {"s_device", "al_device"},
    {"s_hrtf", "al_hrtf"},
    {"s_upscale", "s_khz s_loadas8bit loadas8bit snd_samplespeed s_compression"},
    {"s_acoustics", "al_reverb s_reverb"},
    {"s_autofocus", "s_auto_focus sys_inactivesound s_muteunfocused"},
    {"s_chat", "cg_teamchatbeep cg_nochatbeep cl_chatsound cl_chat_sound"},
    {"cl_voip", "voip"},
    {"voice_mode", "cl_voip_send cl_voipsend"},
    {"cl_footsteps", "cg_footsteps"},
    // Controls
    {"sensitivity", "m_yaw m_pitch"},
    {"m_autosens", "cg_zoomfov autosens"},
    {"m_invert", "m_pitch"},
    {"cl_run", "cl_forwardspeed cl_backspeed"},
    {"m_raw", "in_raw in_mouse in_dgamouse in_dinput"},
    {"m_accel", "cl_mouseaccel"},
    // Game
    {"cl_weapongroups", "w_rank"},
    {"r_viewmodel", "r_drawviewmodel cg_drawgun cl_gun"},
    {"r_viewmodel_center", "cl_hand hand r_viewmodeloffset cg_guny cl_righthand"},
    {"r_viewmodel_y", "cg_gunz cl_gun_z r_viewmodeloffset"},
    {"r_viewmodel_sway", "cg_gunbob"},
    {"r_viewmodel_fov", "cl_gunfov"},
    {"w_switch", "cg_autoswitch cl_autoswitch"},
    {"cg_autoswitch", "w_switch cl_autoswitch"},
    {"v_motion",
     "cl_bob v_bob cg_bobup cg_bobpitch cg_bobroll cg_runpitch cg_runroll "
     "cl_rollangle v_rollangle bob_up run_roll v_idlescale v_kicktime"},
    {"v_blend", "gl_polyblend gl_cshiftpercent v_cshiftpercent cl_blend cl_bonusflash"},
    {"r_fullbrightskins", "gl_fullbrightskins cg_enemymodel"},
    {"match_auto_record", "cl_autorecord g_synchronousclients"},
    {"screenshots", "sshot_format gl_screenshot_format"},
    {"scr_format", "sshot_format gl_screenshot_format screenshotjpeg"},
    {"menu_scale", "ui_scale"},
    {"cfg_save_auto", "writeconfig cfg_save"},
    // HUD and Crosshair
    {"scr_draw2d", "cg_draw2d cg_drawstatus r_drawhud viewsize scr_sbar cl_sbar"},
    {"hud_style", "cg_drawstatusbar cl_sbar cl_hud scr_newhud"},
    {"hud_scale", "scr_scale scr_sbarscale"},
    {"hud_alpha", "scr_alpha scr_sbaralpha"},
    {"scr_showspeed", "show_speed cg_drawspeed"},
    {"scr_clock", "cg_drawtimer cl_clock cl_gameclock"},
    {"scr_netgraph", "cg_lagometer r_netgraph netgraph scr_lag"},
    {"hud_fragfeed_lines", "r_tracker cg_obituary"},
    {"scr_chathud", "con_notifylines con_notifytime cg_teamchatheight cg_teamchattime"},
    {"crosshair", "cg_drawcrosshair"},
    {"cg_drawcrosshair", "crosshair"},
    {"crosshair_color", "crosshaircolor cg_crosshaircolor ch_red ch_green ch_blue"},
    {"crosshair_size", "crosshairsize cg_crosshairsize ch_scale"},
    {"crosshair_alpha", "crosshairalpha cg_crosshairalpha ch_alpha"},
    {"crosshair_image", "crosshairimage"},
    {"crosshair_gap", "cl_crosshairgap"},
    {"crosshair_thickness", "cl_crosshairthickness"},
    {"crosshair_outline", "cl_crosshair_outlinethickness cl_crosshair_drawoutline"},
    {"ch_health", "cg_crosshairhealth"},
    {"cg_crosshairhealth", "ch_health"},
    {"cg_drawcrosshairnames", "scr_autoid"},
    // Online
    {"sb_maxping", "ui_maxping"},
    {"rate", "cl_rate snaps cl_maxpackets cl_packetdup"},
    {"cl_http", "cl_http_downloads cl_allowdownload allow_download"},
    {"allow_download", "cl_allowdownload"},
    {"cl_allowdownload", "allow_download"},
    {"msg_filter", "ignore_spec cl_nochat cg_teamchatsonly"},
    {"cl_predict", "cl_nopred cg_nopredict"},
    {"scr_allowsnap", "snap"},
    // Player
    {"name", "_cl_name"},
    {"topcolor", "_cl_color color"},
    {"bottomcolor", "_cl_color color"},
    {"color1", "cg_railtrailtime cl_railcore_color"},
    {"cg_forcemodel", "enemyskin teamskin cl_noskins"},
    {"enemyskin", "cg_forcemodel"},
    {"teamskin", "cg_forcemodel"},
    // Keys
    {"+jump", "+moveup"},
    {"+movedown", "+crouch +duck"},
    {"+speed", "run"},
    {"+showscores", "+scores scoreboard"},
    {"+zoom", "cg_zoomfov"},
    {"+use", "+button2 invuse"},
    {"messagemode", "chat talk"},
    {"messagemode2", "chat team"},
    {"+voice", "voice microphone +voiprecord"},
};

}  // namespace

std::string_view old_names(std::string_view setting) {
  const auto at = std::ranges::find(kOldNames, setting, &OldNames::setting);
  return at != std::end(kOldNames) ? at->names : std::string_view();
}

}  // namespace shooters_edge::menu::modern
