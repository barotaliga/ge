// The classic games' rulesets as data, and the fairness answer (rulesets.hpp).
//
// ge:summary The classic rulesets' books as data; f_ruleset's question and answer
// ge:keywords ruleset smackdown smackdrive qcon thunderdome mtfl duel f_ruleset rsn
// ge:skill classic console
// ge:test tests/classic_rulesets_test.cpp
#include "shooters_edge/classic/rulesets.hpp"

#include <array>
#include <cstdio>
#include <map>
#include <vector>

namespace ge::classic {

namespace {

using console::RuleLock;
using console::RuleRefusal;
using console::Ruleset;

// THE SHARED LIST: everything this engine adds to a classic game that shows or does more for a
// player than the original did. EVERY ruleset but `default`, in every game, holds all of it (each
// is `kOurs` joined with the game's own locks), so a new setting that helps a player is locked in
// every competition by one line here. A name the loaded game does not register locks nothing.
constexpr std::array kOurs{
    // Another game's things. (The modern picture itself stays the player's: what of it helps him
    // is held below, piece by piece.)
    RuleLock{.name = "cr_enabled", .value = "0"},
    // Nothing shows a player what is not in their view: no far side of a teleporter, no player,
    // item or shot in a reflection or casting a shadow (the level's own reflections and shadows
    // show nothing he does not see), no shot's light reaching further than the game's, no liquid
    // thinner than the game's own, no view from elsewhere.
    RuleLock{.name = "r_teleports_view", .value = "0"},
    RuleLock{.name = "r_mirrors", .value = "2"},
    RuleLock{.name = "r_water_clear", .value = "2"},
    RuleLock{.name = "r_water_under", .value = "0"},
    RuleLock{.name = "r_shadows_live", .value = "0"},
    RuleLock{.name = "r_raytrace", .value = "0"},
    RuleLock{.name = "r_fx_lights", .min = 0, .max = 1},
    RuleLock{.name = "r_fx_lights_reach", .value = "0"},
    RuleLock{.name = "r_fx_lights_bold", .value = "0"},
    RuleLock{.name = "r_wateralpha", .value = "1"},
    RuleLock{.name = "r_viewfrom", .value = "0"},
    // No lamp of his own in a dark corner.
    RuleLock{.name = "r_flashlight", .value = "0"},
    // Nothing points at a thing the game leaves to be noticed.
    RuleLock{.name = "r_light_accents", .value = "0"},
    RuleLock{.name = "r_fog_density", .value = "1"},
    RuleLock{.name = "r_carrier_mark", .value = "0"},
    RuleLock{.name = "r_powerups", .value = "0"},
    RuleLock{.name = "r_player_signs", .value = "0"},
    // Nor does an effect of ours say what the game does not: an item about to come back, where a
    // player waded, shot or burned a moment ago, his arrival, the room a sound comes from.
    RuleLock{.name = "r_respawns", .value = "0"},
    RuleLock{.name = "r_wade", .value = "0"},
    RuleLock{.name = "r_shells", .value = "0"},
    RuleLock{.name = "r_explosions_bend", .min = 0, .max = 1},  // not round a player by the blast
    RuleLock{.name = "r_burning", .value = "0"},
    RuleLock{.name = "r_warps", .value = "0"},
    RuleLock{.name = "s_acoustics", .value = "0"},
    RuleLock{.name = "loc_draw", .value = "0"},
    // The dead die as the game made them: its own animations and its own pieces, no body of ours
    // that falls limp or tears, and no more blood of a burst than the game throws.
    RuleLock{.name = "v_ragdoll", .value = "0"},
    RuleLock{.name = "r_blood_gibs", .value = "0"},
    // Nothing plays for the player.
    RuleLock{.name = "cl_speedjump", .value = "0"},
    RuleLock{.name = "cl_quickweapon", .value = "0"},
    RuleLock{.name = "cl_aimhelp_turn", .value = "0"},
};
// The mark and the sound of a hit (shooter/hit_marks.hpp).
constexpr RuleLock kNoHitMarks{.name = "cl_hit_markers", .value = "0"};
// What more of ours Quake lets go of: its original has one figure for every player, no shadow under
// a figure and no shell or pulse of light on a player or an item. (Quake II and Quake III Arena
// have some of these of their own: there they are the game.)
constexpr std::array kOursInQuake{
    RuleLock{.name = "r_player_model", .value = "classic"},
    RuleLock{.name = "r_shadows", .value = "0"},
    RuleLock{.name = "r_powershells", .value = "0"},
    RuleLock{.name = "r_itempulse", .value = "0"},
    // Its leagues never had a mark for a hit: what a shot did is the player's to read.
    kNoHitMarks,
};

// Lists of locks as one, at compile time.
template <size_t... N>
constexpr auto join(const std::array<RuleLock, N>&... lists) {
  std::array<RuleLock, (N + ...)> all{};
  size_t at = 0;
  const auto put = [&](const auto& list) {
    for (const RuleLock& l : list) all[at++] = l;
  };
  (put(lists), ...);
  return all;
}

// What `competition` holds more in a game with no league of its own here: the aids the games'
// community clients added over the years. Quake's leagues leave both to the player, and its servers
// say how bright a skin may be (`fbskins`, look.hpp's fullbright_allowed); no server of another
// game does.
constexpr std::array kCommunityAids{
    RuleLock{.name = "v_viewheight", .value = "0"},
    RuleLock{.name = "r_fullbrightskins", .value = "0"},
};
constexpr auto kCompetitionLocks = join(kOurs, std::array{kNoHitMarks}, kCommunityAids);

// WHAT A STRICT RULESET IS ABOUT, whoever's league wrote it: how the game looks is the player's
// (the picture, skins and their colours, the crosshair, the view, no bodies or gibs); what plays,
// times or counts for him is not (scripts that move him, aids to a strafe, commands and timers run
// from files in a match, free text on the screen that reads what he holds, more moves a second than
// the others). `competition` in Quake is this same list.
constexpr auto kSmackdownLocks = join(kOurs, kOursInQuake,
                                      std::array{
                                          RuleLock{.name = "allow_scripts", .value = "0"},
                                          RuleLock{.name = "cl_idrive", .value = "0"},
                                          RuleLock{.name = "cl_safestrafe", .value = "0"},
                                          RuleLock{.name = "cl_hud", .value = "0"},
                                          RuleLock{.name = "cl_rollalpha", .value = "20"},
                                          RuleLock{.name = "v_rollangle", .min = 0, .max = 5},
                                          RuleLock{.name = "r_shiftbeam", .value = "0"},
                                          RuleLock{.name = "scr_allowsnap", .value = "1"},
                                          RuleLock{.name = "cl_c2spps", .value = "0"},
                                          RuleLock{.name = "cl_physfps", .min = 0, .max = 77},
                                          RuleLock{.name = "r_drawparticles", .value = "1"},
                                      });
constexpr auto kSmackdriveLocks = join(kOurs, kOursInQuake,
                                       std::array{
                                           RuleLock{.name = "allow_scripts", .value = "0"},
                                           RuleLock{.name = "cl_hud", .value = "0"},
                                           RuleLock{.name = "cl_rollalpha", .value = "20"},
                                           RuleLock{.name = "v_rollangle", .min = 0, .max = 5},
                                           RuleLock{.name = "r_shiftbeam", .value = "0"},
                                           RuleLock{.name = "scr_allowsnap", .value = "1"},
                                           RuleLock{.name = "cl_c2spps", .value = "0"},
                                           RuleLock{.name = "cl_physfps", .min = 0, .max = 77},
                                           RuleLock{.name = "r_drawparticles", .value = "1"},
                                       });
constexpr auto kQconLocks = join(kOurs, kOursInQuake,
                                 std::array{
                                     RuleLock{.name = "allow_scripts", .value = "0"},
                                     RuleLock{.name = "cl_idrive", .value = "0"},
                                     RuleLock{.name = "cl_hud", .value = "0"},
                                     RuleLock{.name = "cl_rollalpha", .value = "20"},
                                     RuleLock{.name = "v_rollangle", .min = 0, .max = 5},
                                     RuleLock{.name = "r_shiftbeam", .value = "0"},
                                     RuleLock{.name = "cl_c2spps", .value = "0"},
                                     RuleLock{.name = "cl_physfps", .min = 0, .max = 77},
                                     RuleLock{.name = "r_drawparticles", .value = "1"},
                                     RuleLock{.name = "gl_outline", .value = "0"},
                                 });
constexpr auto kThunderdomeLocks = join(kOurs, kOursInQuake,
                                        std::array{
                                            RuleLock{.name = "allow_scripts", .value = "0"},
                                            RuleLock{.name = "cl_idrive", .value = "0"},
                                            RuleLock{.name = "cl_hud", .value = "0"},
                                            RuleLock{.name = "v_rollangle", .min = 0, .max = 5},
                                            RuleLock{.name = "r_shiftbeam", .value = "0"},
                                            RuleLock{.name = "cl_c2spps", .value = "0"},
                                            RuleLock{.name = "cl_physfps", .min = 0, .max = 77},
                                        });
constexpr auto kMtflLocks = join(kOurs, kOursInQuake,
                                 std::array{
                                     RuleLock{.name = "gl_detpacklights", .value = "0"},
                                     RuleLock{.name = "gl_textureless", .value = "0"},
                                     RuleLock{.name = "r_fullbrightskins", .value = "0"},
                                     RuleLock{.name = "vid_software_palette", .value = "1"},
                                     RuleLock{.name = "cl_c2spps", .value = "0"},
                                     RuleLock{.name = "r_picmip", .min = 0, .max = 3},
                                     RuleLock{.name = "gl_max_size", .min = 512},
                                 });

// What every strict ruleset and `competition` refuse while a match is played, and our aids and the
// recipe commands at all times.
constexpr std::array kStrictRefused{
    RuleRefusal{.command = "+rjump"},
    RuleRefusal{.command = "+rrjump"},
    // His own hands played back from a recording.
    RuleRefusal{.command = "controls_play"},
    RuleRefusal{.command = "controls_play_here"},
    // The recipe commands (a window started with -recipes drives itself with them): never a hand
    // that plays for the player, whatever the ruleset.
    RuleRefusal{.command = "sleep"},
    RuleRefusal{.command = "menu_press"},
    RuleRefusal{.command = "menu_select"},
    RuleRefusal{.command = "menu_bind"},
    RuleRefusal{.command = "menu_list"},
    RuleRefusal{.command = "entlist"},
    RuleRefusal{.command = "enthide"},
    RuleRefusal{.command = "entshow"},
    RuleRefusal{.command = "exec", .match_only = true},
    RuleRefusal{.command = "packet", .match_only = true},
    RuleRefusal{.command = "play", .match_only = true},
    RuleRefusal{.command = "set_calc", .match_only = true},
    RuleRefusal{.command = "set_eval", .match_only = true},
    RuleRefusal{.command = "set_ex", .match_only = true},
    RuleRefusal{.command = "set_ex2", .match_only = true},
    RuleRefusal{.command = "timerefresh", .match_only = true},
};
// What a line that expanded a team macro may still run under the strict rulesets: talk to the team
// and report, never act on what the player holds.
constexpr std::array<std::string_view, 30> kTeamMacroCommands{"if",
                                                              "wait",
                                                              "echo",
                                                              "say",
                                                              "say_team",
                                                              "set_tp",
                                                              "tp_point",
                                                              "tp_pickup",
                                                              "tp_took",
                                                              "tp_msgreport",
                                                              "tp_msglost",
                                                              "tp_msgenemypwr",
                                                              "tp_msgquaddead",
                                                              "tp_msggetquad",
                                                              "tp_msggetpent",
                                                              "tp_msgtook",
                                                              "tp_msgpoint",
                                                              "tp_msgneed",
                                                              "tp_msgsafe",
                                                              "tp_msgkillme",
                                                              "tp_msgutake",
                                                              "tp_msghelp",
                                                              "tp_msgyesok",
                                                              "tp_msgnocancel",
                                                              "tp_msgitemsoon",
                                                              "tp_msgwaiting",
                                                              "tp_msgslipped",
                                                              "tp_msgreplace",
                                                              "tp_msgtrick",
                                                              "tp_msgcoming"};

constexpr std::array kAidsRefused{
    RuleRefusal{.command = "+rjump"},
    RuleRefusal{.command = "+rrjump"},
    // His own hands played back from a recording.
    RuleRefusal{.command = "controls_play"},
    RuleRefusal{.command = "controls_play_here"},
    // The recipe commands (a window started with -recipes drives itself with them): never a hand
    // that plays for the player, whatever the ruleset.
    RuleRefusal{.command = "sleep"},
    RuleRefusal{.command = "menu_press"},
    RuleRefusal{.command = "menu_select"},
    RuleRefusal{.command = "menu_bind"},
    RuleRefusal{.command = "menu_list"},
    RuleRefusal{.command = "entlist"},
    RuleRefusal{.command = "enthide"},
    RuleRefusal{.command = "entshow"},
};

constexpr std::string_view kCompetition = "competition";
constexpr std::string_view kCompetitionTitle =
    "Fair play in any game: nothing that helps and that the original game did not have.";

// The book of a game with no rulesets of its own.
constexpr std::array kAny{
    Ruleset{.name = "default", .title = "No rules: every setting as you like it."},
    Ruleset{.name = kCompetition,
            .title = kCompetitionTitle,
            .locks = kCompetitionLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true},
};

constexpr std::array kQw{
    Ruleset{.name = "default", .title = "No rules: every setting as you like it."},
    Ruleset{.name = kCompetition,
            .title = kCompetitionTitle,
            .locks = kSmackdownLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true},
    Ruleset{.name = "smackdown",
            .title = "The league rules for duels and team games: no movement scripts or aids, "
                     "the game as it was made.",
            .locks = kSmackdownLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true},
    Ruleset{.name = "smackdrive",
            .title = "The league rules as smackdown, with the side-step aid allowed.",
            .locks = kSmackdriveLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true},
    Ruleset{.name = "qcon",
            .title = "The QuakeCon rules: as smackdown, with no outlines.",
            .locks = kQconLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true,
            .wait_limit = 10},
    Ruleset{
        .name = "thunderdome",
        .title = "The Thunderdome rules: no movement scripts or aids, effects as you like them.",
        .locks = kThunderdomeLocks,
        .refused = kStrictRefused,
        .team_macro_commands = kTeamMacroCommands,
        .quiet_triggers = true},
    Ruleset{.name = "mtfl",
            .title = "The team fortress league rules: the world drawn as it is, no hidden walls.",
            .locks = kMtflLocks,
            .refused = kAidsRefused},
};

constexpr auto kDuelLocks = join(kOurs, std::array{
                                            RuleLock{.name = "timescale", .value = "1"},
                                            RuleLock{.name = "gl_lightmap", .value = "0"},
                                            RuleLock{.name = "r_fullbright", .value = "0"},
                                            RuleLock{.name = "gl_showtris", .value = "0"},
                                            RuleLock{.name = "cam_chase", .value = "0"},
                                            RuleLock{.name = "cl_maxfps", .min = 10, .max = 125},
                                        });

constexpr std::array kQ2{
    Ruleset{.name = "default", .title = "No rules: every setting as you like it."},
    Ruleset{.name = kCompetition,
            .title = kCompetitionTitle,
            .locks = kCompetitionLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true},
    Ruleset{.name = "duel",
            .title = "The rules of Quake II duels: the game as it was made, nothing that helps.",
            .locks = kDuelLocks,
            .refused = kStrictRefused,
            .team_macro_commands = kTeamMacroCommands,
            .quiet_triggers = true},
};

// The charset's coloured letters (the high half) as plain ones.
char plain(char c) { return static_cast<char>(static_cast<unsigned char>(c) & 0x7f); }

bool is_query_after(std::string_view text, std::string_view word) {
  while (text.size() >= 2 && text[0] == '^') text.remove_prefix(2);  // a chat's colour code
  if (text.size() < word.size()) return false;
  for (size_t i = 0; i < word.size(); ++i)
    if (plain(text[i]) != word[i]) return false;
  size_t i = word.size();
  while (i < text.size() && plain(text[i]) == ' ') ++i;
  if (i == word.size() && i < text.size() && text[i] != '\n') return false;  // "f_rulesets"
  while (i < text.size() && plain(text[i]) >= '0' && plain(text[i]) <= '9') ++i;
  while (i < text.size() && (plain(text[i]) == ' ' || text[i] == '\n')) ++i;
  return i == text.size();
}

}  // namespace

std::span<const Ruleset> competition_rulesets() { return kAny; }
std::span<const Ruleset> qw_rulesets() { return kQw; }
std::span<const Ruleset> q2_rulesets() { return kQ2; }

std::span<const Ruleset> watching_rulesets(std::span<const Ruleset> book) {
  static std::map<const Ruleset*, std::vector<Ruleset>> made;  // a book lasts as long as we do
  std::vector<Ruleset>& watched = made[book.data()];
  if (watched.size() == book.size()) return watched;
  watched.assign(book.begin(), book.end());
  for (Ruleset& r : watched) {
    if (r.locks.empty()) continue;
    r.locks = {};
    r.title = "Its limits rest while you watch a recording or TV, and hold again when you play.";
  }
  return watched;
}

std::string_view ruleset_info_key(bool q2) { return q2 ? "rsn" : "*rsn"; }

bool fair_query(std::string_view line, std::string_view word) {
  // The speaker's name may hold ": " itself: try after each.
  for (size_t at = line.find(": "); at != std::string_view::npos; at = line.find(": ", at + 1))
    if (is_query_after(line.substr(at + 2), word)) return true;
  return false;
}

std::string ruleset_reply(const FairFacts& f) {
  std::string on, off;
  const auto letter = [&](bool is_on, char c) { (is_on ? on : off) += c; };
  letter(f.modified, 'm');
  letter(f.scripts, 's');
  letter(f.forced_skins, 'f');
  letter(f.side_step, 'i');
  std::string out = f.server + " " + f.version + " " + f.ruleset;
  if (!on.empty()) out += "+" + on;
  if (!off.empty()) out += "-" + off;
  return out;
}

std::string fair_help() {
  return "f_ruleset: every player's client answers a chat line f_ruleset with its server, its "
         "version and its ruleset.\n"
         "f_ruleset check: ask everyone now.\n"
         "The answer ends with + and the aids on, then - and the aids off:\n"
         "m models or sounds changed, s movement scripts, f enemy skins forced, i side-step aid.";
}

std::string fakeshaft_words(double value) {
  if (value >= 0.999) return "fakeshaft on";
  if (value < 0.001) return "fakeshaft off";
  char line[32];
  std::snprintf(line, sizeof line, "fakeshaft %.1f%%", value * 100);
  return line;
}

bool FairReplies::may_answer(double now_s) {
  if (now_s - ruleset_at_s < kFairEveryS) return false;
  ruleset_at_s = now_s;
  return true;
}

}  // namespace ge::classic
