// THE MODERN MENU: Audio, and Controls (the mouse; the keys are one page under headings).
//
// ge:summary The modern menu's rows: audio, the mouse and the keys every game has
// ge:keywords modern-menu menu_modern audio volume headphones voice-chat mouse sensitivity invert
// ge:keywords keys binds headings
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr Choice kHeadphones[] = {{"Off", "0"}, {"Auto", "1"}, {"On", "2"}};
constexpr Choice kSounds[] = {{"Original", "0"}, {"Enhanced", "1"}};
constexpr Choice kBackground[] = {{"Play", "0"}, {"Mute Minimised", "1"}, {"Mute", "2"}};
constexpr Choice kChat[] = {{"Off", "0"}, {"All", "1"}, {"Team", "2"}};
constexpr Choice kMicrophone[] = {{"Hold Key", "0"}, {"When Speaking", "1"}, {"Always", "2"}};
constexpr Choice kVoiceFrom[] = {{"All", "0"}, {"Team", "1"}, {"Friends", "2"}, {"Nobody", "3"}};
constexpr Choice kDevice[] = {{"Default", ""}};
constexpr Choice kHold[] = {{"Hold", "0"}, {"Toggle", "1"}};
constexpr Choice kZoom[] = {{"Same", "0"}, {"Matched", "1"}};
constexpr Choice kPointers[] = {{"Original", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}};

constexpr Entry kRows[] = {
    percent("audio", "volume", "Volume", 0, 1, 0.05, "Everything you hear."),
    percent("audio", "s_effectsvolume", "Effects", 0, 1, 0.05, "Shots, steps and voices."),
    percent("audio", "bgmvolume", "Music", 0, 1, 0.05, "The soundtrack."),
    advanced(percent("audio", "s_ambientvolume", "Ambience", 0, 1, 0.05,
                     "Wind, water, fire and machines.")),
    offer("audio", "s_device", "Output", kDevice,
          "Where the sound goes; \"s_device\" in the console lists the others."),
    also(pick("audio", "s_hrtf", "Headphones", kHeadphones,
              "Sound from every side. Auto: when the system says you wear them."),
         "hrtf 3d surround"),
    advanced(pick("audio", "s_upscale", "Sounds", kSounds,
                  "The game's own sounds, or the same ones cleaned and made fuller.")),
    advanced(
        pick("audio", "s_acoustics", "Room Echo", kOffOn, "Big halls ring, small rooms don't.")),
    advanced(
        pick("audio", "s_underwater", "Muffled Underwater", kOffOn, "Dull sound under water.")),
    pick("audio", "s_autofocus", "In Background", kBackground,
         "The sound while another window is in front."),
    advanced(pick("audio", "s_chat", "Chat Sound", kChat, "The beep when a line comes in.")),
    pick("audio", "cl_voip", "Voice Chat", kOffOn, "Hear the others talk, and talk yourself."),
    pick("audio", "cl_voice_from", "Voice From", kVoiceFrom,
         "Whose voice you hear. Muted players stay muted."),
    percent("audio", "voice_volume", "Voice Volume", 0, 2, 0.1, "How loud the others talk."),
    pick("audio", "voice_mode", "Microphone", kMicrophone, "When your voice is sent."),
    also(advanced(dial("audio", "voice_threshold", "Mic Sensitivity", -80, 0, 5,
                       "With When Speaking: how loud you must be. Lower hears more.", "dB")),
         "microphone level"),

    door("mouse", "keys", "Keys", "controls", "The key for every move.", "+forward"),
    dial("mouse", "sensitivity", "Sensitivity", 0.25, 20, 0.25, "How fast the mouse turns you."),
    pick("mouse", "m_autosens", "Zoom Sensitivity", kZoom,
         "Matched: the mouse slows down as you zoom in."),
    also(toggle("mouse", "m_invert", "Invert", "Mouse forward looks down."), "pitch upside"),
    also(toggle("mouse", "cl_run", "Always Run", "Run without a key; the Walk key walks."), "walk"),
    also(pick("mouse", "cl_crouch_toggle", "Crouch Key", kHold,
              "Toggle: one press ducks, the next or a jump stands you up."),
         "duck hold toggle"),
    also(pick("mouse", "cl_walk_toggle", "Walk Key", kHold,
              "Toggle: one press walks, the next runs."),
         "hold toggle slow"),
    also(pick("mouse", "cl_zoom_toggle", "Zoom Key", kHold,
              "Toggle: one press zooms in, the next back out."),
         "hold toggle scope"),
    advanced(toggle("mouse", "m_raw", "Raw Input",
                    "The mouse as it moves, without the system's speed-up.")),
    advanced(toggle("mouse", "m_filter", "Smoothing", "Each turn evened with the one before.")),
    advanced(dial("mouse", "m_accel", "Acceleration", 0, 1, 0.05,
                  "Faster hands turn you further; 0 is off.")),
    advanced(pick("mouse", "m_pointer", "Menu Pointer", kPointers, "The arrow in the menus.")),
};

// The headings; a game's own keys go under the heading they name, after ours.
constexpr std::string_view kMove = "Movement", kWeapons = "Weapons", kItems = "Items",
                           kView = "View", kSaves = "Saves", kChatKeys = "Chat", kMatch = "Match",
                           kDemos = "Demos", kOld = "Old Keys";

// In their order on the page; one with no key in this game does not show.
constexpr std::string_view kHeadings[] = {kMove,     kWeapons, kItems, kView, kSaves,
                                          kChatKeys, kMatch,   kDemos, kOld};

constexpr Control kKeys[] = {
    {"+forward", "Forward", kMove},
    {"+back", "Back", kMove},
    {"+moveleft", "Left", kMove},
    {"+moveright", "Right", kMove},
    {"+jump", "Jump", kMove},
    {"+movedown", "Crouch / Down", kMove},
    {"+speed", "Walk", kMove},
    {"+hook", "Grapple", kMove},
    {"+attack", "Fire", kWeapons},
    {"weapnext", "Next", kWeapons},
    {"weapprev", "Previous", kWeapons},
    {"+use", "Use", kItems},
    {"+zoom", "Zoom", kView},
    {"+showscores", "Scores", kView},
    {"toggle r_flashlight 0 2", "Flashlight", kView},
    {"messagemode", "Say", kChatKeys},
    {"messagemode2", "Say Team", kChatKeys},
    {"+voice", "Talk", kChatKeys},
    {"+voice_team", "Talk Team", kChatKeys},
    {"+voice_near", "Talk Nearby", kChatKeys},
    {"ready", "Ready", kMatch},
    {"vote yes", "Vote Yes", kMatch},
    {"vote no", "Vote No", kMatch},
    {"screenshot", "Screenshot", kMatch},
    {"toggleconsole", "Console", kMatch},
    {"demo_pause", "Play / Pause", kDemos},
    {"demo_skip -10", "Back 10 s", kDemos},
    {"demo_skip 10", "Forward 10 s", kDemos},
    {"+left", "Turn Left", kOld, true},
    {"+right", "Turn Right", kOld, true},
    {"+lookup", "Look Up", kOld, true},
    {"+lookdown", "Look Down", kOld, true},
    {"centerview", "Centre View", kOld, true},
    {"+strafe", "Sidestep", kOld, true},
    {"+mlook", "Mouse Look", kOld, true},
};

}  // namespace

std::span<const Entry> audio_rows() { return kRows; }
std::span<const std::string_view> key_headings() { return kHeadings; }
std::span<const Control> shared_keys() { return kKeys; }

}  // namespace shooters_edge::menu::modern
