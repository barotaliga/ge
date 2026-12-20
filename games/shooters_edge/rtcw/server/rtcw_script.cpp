// Return to Castle Wolfenstein's entity and cast scripts read into blocks (rtcw_script.hpp).
//
// ge:summary Return to Castle Wolfenstein's level scripts read: the name tables and the block walk
// ge:keywords rtcw script-tables script-walk event-names action-names cast-attributes
// ge:skill shooter progs
// ge:test tests/rtcw_script_test.cpp
#include "shooters_edge/rtcw/server/rtcw_script.hpp"

#include <cstdlib>
#include <utility>

#include "gen3/text.hpp"
#include "gen3/words.hpp"

namespace shooters_edge::server {

namespace {

struct Named {
  std::string_view name;
  uint8_t value;
};

constexpr std::string_view kEntityEvents[] = {"spawn", "trigger",  "pain",
                                              "death", "activate", "stopcam"};

constexpr std::string_view kCastEvents[] = {"spawn",
                                            "playerstart",
                                            "enemysight",
                                            "sight",
                                            "enemydead",
                                            "trigger",
                                            "pain",
                                            "death",
                                            "activate",
                                            "enemysightcorpse",
                                            "friendlysightcorpse",
                                            "avoiddanger",
                                            "blocked",
                                            "statechange",
                                            "bulletimpact",
                                            "inspectbodystart",
                                            "inspectbodyend",
                                            "inspectsoundstart",
                                            "inspectsoundend",
                                            "attacksound",
                                            "fakedeath",
                                            "bulletimpactsound",
                                            "inspectfriendlycombatstart",
                                            "painenemy",
                                            "forced_mg42_unmount"};
static_assert(std::size(kCastEvents) == static_cast<size_t>(RtcwCastEvent::kCount));
static_assert(std::size(kEntityEvents) == static_cast<size_t>(RtcwEntityEvent::kCount));

using EA = RtcwEntityAction;
constexpr Named kEntityActions[] = {
    {"gotomarker", static_cast<uint8_t>(EA::kGotoMarker)},
    {"playsound", static_cast<uint8_t>(EA::kPlaySound)},
    {"playanim", static_cast<uint8_t>(EA::kPlayAnim)},
    {"wait", static_cast<uint8_t>(EA::kWait)},
    {"trigger", static_cast<uint8_t>(EA::kTrigger)},
    {"alertentity", static_cast<uint8_t>(EA::kAlertEntity)},
    {"accum", static_cast<uint8_t>(EA::kAccum)},
    {"missionfailed", static_cast<uint8_t>(EA::kMissionFailed)},
    {"missionsuccess", static_cast<uint8_t>(EA::kMissionSuccess)},
    {"print", static_cast<uint8_t>(EA::kPrint)},
    {"faceangles", static_cast<uint8_t>(EA::kFaceAngles)},
    {"resetscript", static_cast<uint8_t>(EA::kResetScript)},
    {"attachtotag", static_cast<uint8_t>(EA::kAttachToTag)},
    {"halt", static_cast<uint8_t>(EA::kHalt)},
    {"stopsound", static_cast<uint8_t>(EA::kStopSound)},
    {"startcam", static_cast<uint8_t>(EA::kStartCam)},
    {"entityscriptname", static_cast<uint8_t>(EA::kEntityScriptName)},
    {"aiscriptname", static_cast<uint8_t>(EA::kAiScriptName)},
    {"wm_mapdescription", static_cast<uint8_t>(EA::kMapDescription)},
    {"wm_axis_respawntime", static_cast<uint8_t>(EA::kAxisRespawnTime)},
    {"wm_allied_respawntime", static_cast<uint8_t>(EA::kAlliedRespawnTime)},
    {"wm_number_of_objectives", static_cast<uint8_t>(EA::kObjectiveCount)},
    {"wm_objective_axis_desc", static_cast<uint8_t>(EA::kObjectiveAxisText)},
    {"wm_objective_allied_desc", static_cast<uint8_t>(EA::kObjectiveAlliedText)},
    {"wm_setwinner", static_cast<uint8_t>(EA::kSetWinner)},
    {"wm_set_objective_status", static_cast<uint8_t>(EA::kSetObjectiveStatus)},
    {"wm_announce", static_cast<uint8_t>(EA::kAnnounce)},
    {"wm_endround", static_cast<uint8_t>(EA::kEndRound)},
    {"wm_set_round_timelimit", static_cast<uint8_t>(EA::kSetRoundTimeLimit)},
    {"backupscript", static_cast<uint8_t>(EA::kBackupScript)},
    {"restorescript", static_cast<uint8_t>(EA::kRestoreScript)},
    {"sethealth", static_cast<uint8_t>(EA::kSetHealth)},
    {"mu_start", static_cast<uint8_t>(EA::kMusicStart)},
    {"mu_play", static_cast<uint8_t>(EA::kMusicPlay)},
    {"mu_stop", static_cast<uint8_t>(EA::kMusicStop)},
    {"mu_fade", static_cast<uint8_t>(EA::kMusicFade)},
    {"mu_queue", static_cast<uint8_t>(EA::kMusicQueue)},
};
static_assert(std::size(kEntityActions) == static_cast<size_t>(EA::kCount));

using CA = RtcwCastAction;
constexpr Named kCastActions[] = {
    {"gotomarker", static_cast<uint8_t>(CA::kGotoMarker)},
    {"runtomarker", static_cast<uint8_t>(CA::kGotoMarker)},
    {"walktomarker", static_cast<uint8_t>(CA::kWalkToMarker)},
    {"crouchtomarker", static_cast<uint8_t>(CA::kCrouchToMarker)},
    {"gotocast", static_cast<uint8_t>(CA::kGotoCast)},
    {"runtocast", static_cast<uint8_t>(CA::kGotoCast)},
    {"walktocast", static_cast<uint8_t>(CA::kWalkToCast)},
    {"crouchtocast", static_cast<uint8_t>(CA::kCrouchToCast)},
    {"followcast", static_cast<uint8_t>(CA::kFollowCast)},
    {"playsound", static_cast<uint8_t>(CA::kPlaySound)},
    {"playanim", static_cast<uint8_t>(CA::kPlayAnim)},
    {"clearanim", static_cast<uint8_t>(CA::kClearAnim)},
    {"wait", static_cast<uint8_t>(CA::kWait)},
    {"abort_if_loadgame", static_cast<uint8_t>(CA::kAbortIfLoadGame)},
    {"trigger", static_cast<uint8_t>(CA::kTrigger)},
    {"setammo", static_cast<uint8_t>(CA::kSetAmmo)},
    {"setclip", static_cast<uint8_t>(CA::kSetClip)},
    {"selectweapon", static_cast<uint8_t>(CA::kSelectWeapon)},
    {"noattack", static_cast<uint8_t>(CA::kNoAttack)},
    {"suggestweapon", static_cast<uint8_t>(CA::kSuggestWeapon)},
    {"attack", static_cast<uint8_t>(CA::kAttack)},
    {"givearmor", static_cast<uint8_t>(CA::kGiveArmor)},
    {"setarmor", static_cast<uint8_t>(CA::kSetArmor)},
    {"giveinventory", static_cast<uint8_t>(CA::kGiveInventory)},
    {"giveweapon", static_cast<uint8_t>(CA::kGiveWeapon)},
    {"takeweapon", static_cast<uint8_t>(CA::kTakeWeapon)},
    {"movetype", static_cast<uint8_t>(CA::kMoveType)},
    {"alertentity", static_cast<uint8_t>(CA::kAlertEntity)},
    {"savegame", static_cast<uint8_t>(CA::kSaveGame)},
    {"fireattarget", static_cast<uint8_t>(CA::kFireAtTarget)},
    {"godmode", static_cast<uint8_t>(CA::kGodMode)},
    {"accum", static_cast<uint8_t>(CA::kAccum)},
    {"spawncast", static_cast<uint8_t>(CA::kSpawnCast)},
    {"missionfailed", static_cast<uint8_t>(CA::kMissionFailed)},
    {"missionsuccess", static_cast<uint8_t>(CA::kObjectiveMet)},
    {"objectivemet", static_cast<uint8_t>(CA::kObjectiveMet)},
    {"objectivesneeded", static_cast<uint8_t>(CA::kObjectivesNeeded)},
    {"noaidamage", static_cast<uint8_t>(CA::kNoAiDamage)},
    {"print", static_cast<uint8_t>(CA::kPrint)},
    {"facetargetangles", static_cast<uint8_t>(CA::kFaceTargetAngles)},
    {"resetscript", static_cast<uint8_t>(CA::kResetScript)},
    {"mount", static_cast<uint8_t>(CA::kMount)},
    {"unmount", static_cast<uint8_t>(CA::kUnmount)},
    {"savepersistant", static_cast<uint8_t>(CA::kSavePersistant)},
    {"changelevel", static_cast<uint8_t>(CA::kChangeLevel)},
    {"endgame", static_cast<uint8_t>(CA::kEndGame)},
    {"teleport", static_cast<uint8_t>(CA::kTeleport)},
    {"foundsecret", static_cast<uint8_t>(CA::kFoundSecret)},
    {"nosight", static_cast<uint8_t>(CA::kNoSight)},
    {"sight", static_cast<uint8_t>(CA::kSight)},
    {"noavoid", static_cast<uint8_t>(CA::kNoAvoid)},
    {"avoid", static_cast<uint8_t>(CA::kAvoid)},
    {"attrib", static_cast<uint8_t>(CA::kAttrib)},
    {"denyactivate", static_cast<uint8_t>(CA::kDeny)},
    {"lightningdamage", static_cast<uint8_t>(CA::kLightningDamage)},
    {"deny", static_cast<uint8_t>(CA::kDeny)},
    {"headlook", static_cast<uint8_t>(CA::kHeadLook)},
    {"backupscript", static_cast<uint8_t>(CA::kBackupScript)},
    {"restorescript", static_cast<uint8_t>(CA::kRestoreScript)},
    {"statetype", static_cast<uint8_t>(CA::kStateType)},
    {"knockback", static_cast<uint8_t>(CA::kKnockBack)},
    {"zoom", static_cast<uint8_t>(CA::kZoom)},
    {"parachute", static_cast<uint8_t>(CA::kParachute)},
    {"cigarette", static_cast<uint8_t>(CA::kCigarette)},
    {"startcam", static_cast<uint8_t>(CA::kStartCam)},
    {"startcamblack", static_cast<uint8_t>(CA::kStartCamBlack)},
    {"stopcam", static_cast<uint8_t>(CA::kStopCam)},
    {"entityscriptname", static_cast<uint8_t>(CA::kEntityScriptName)},
    {"aiscriptname", static_cast<uint8_t>(CA::kAiScriptName)},
    {"sethealth", static_cast<uint8_t>(CA::kSetHealth)},
    {"notarget", static_cast<uint8_t>(CA::kNoTarget)},
    {"cvar", static_cast<uint8_t>(CA::kCvar)},
    {"mu_start", static_cast<uint8_t>(CA::kMusicStart)},
    {"mu_play", static_cast<uint8_t>(CA::kMusicPlay)},
    {"mu_stop", static_cast<uint8_t>(CA::kMusicStop)},
    {"mu_fade", static_cast<uint8_t>(CA::kMusicFade)},
    {"mu_queue", static_cast<uint8_t>(CA::kMusicQueue)},
    {"explicit_routing", static_cast<uint8_t>(CA::kExplicitRouting)},
    {"lockplayer", static_cast<uint8_t>(CA::kLockPlayer)},
    {"anim_condition", static_cast<uint8_t>(CA::kAnimCondition)},
    {"pushaway", static_cast<uint8_t>(CA::kPushAway)},
    {"catchfire", static_cast<uint8_t>(CA::kCatchFire)},
};
static_assert(std::size(kCastActions) == static_cast<size_t>(CA::kCount) + 4);

constexpr std::string_view kAttributes[] = {"RUNNING_SPEED",
                                            "WALKING_SPEED",
                                            "CROUCHING_SPEED",
                                            "FOV",
                                            "YAW_SPEED",
                                            "LEADER",
                                            "AIM_SKILL",
                                            "AIM_ACCURACY",
                                            "ATTACK_SKILL",
                                            "REACTION_TIME",
                                            "ATTACK_CROUCH",
                                            "IDLE_CROUCH",
                                            "AGGRESSION",
                                            "TACTICAL",
                                            "CAMPER",
                                            "ALERTNESS",
                                            "STARTING_HEALTH",
                                            "HEARING_SCALE",
                                            "HEARING_SCALE_NOT_PVS",
                                            "INNER_DETECTION_RADIUS",
                                            "PAIN_THRESHOLD_SCALE"};
static_assert(std::size(kAttributes) == static_cast<size_t>(kRtcwCastAttributes));

constexpr std::string_view kCastStates[] = {"RELAXED", "QUERY", "ALERT", "COMBAT"};

std::span<const std::string_view> events_of(RtcwScriptKind k) {
  if (k == RtcwScriptKind::kEntity) return kEntityEvents;
  return kCastEvents;
}
std::span<const Named> actions_of(RtcwScriptKind k) {
  if (k == RtcwScriptKind::kEntity) return kEntityActions;
  return kCastActions;
}

// Appends `word` to `text` after a space (when `text` holds any), keeping at most `most` bytes.
void append_cut(std::string& text, std::string_view word, size_t most) {
  if (!text.empty() && text.size() < most) text += ' ';
  if (text.size() < most) text.append(word.substr(0, most - text.size()));
}

// The words of an action's kept text, read as the run reads them.
std::vector<std::string> words_of(const std::string& text) {
  std::vector<std::string> out;
  ge::gen3::WordReader r(text);
  std::string w;
  while (r.next(w, false) && !w.empty()) out.push_back(w);
  return out;
}

// The walk over a file for one name (`name` empty walks every block in the skipping mode and only
// gathers the names and the frame's faults).
class Walk {
 public:
  Walk(RtcwScriptKind kind, const std::string& path, const std::string& text)
      : kind_(kind), path_(path), reader_(text) {}

  RtcwScriptRead run(std::string_view name, std::vector<std::string>* names) {
    RtcwScriptRead out;
    bool want_name = true;
    bool inside = false;
    int bracket = 0;
    std::string w;
    for (;;) {
      if (!next(w)) {
        if (!want_name) fail(out, "the file ends inside a block: a '}' is missing");
        break;
      }
      if (w[0] == '}') {
        if (inside) break;
        if (want_name) {
          fail(out, "a '}' where a block's name was due");
          break;
        }
        want_name = true;
      } else if (w[0] == '{') {
        if (want_name) {
          fail(out, "a '{' where a block's name was due");
          break;
        }
      } else if (want_name) {
        if (names) remember(*names, w);
        if (!name.empty() && ge::gen3::same_text(name, w)) {
          inside = true;
          out.found = true;
          out.block.name = w;
        }
        want_name = false;
      } else if (inside) {
        if (!event(out, w)) break;
      } else {
        bool shut = false;
        while (next(w)) {
          if (w[0] == '{') {
            ++bracket;
          } else if (w[0] == '}' && !--bracket) {
            shut = true;
            break;
          }
        }
        if (!shut) {
          fail(out, "the file ends inside a block: a '}' is missing");
          break;
        }
      }
    }
    return out;
  }

 private:
  // The next word across lines: false at the end (an empty word ends the text too).
  bool next(std::string& w) { return reader_.next(w) && !w.empty(); }

  static void remember(std::vector<std::string>& names, const std::string& w) {
    for (const std::string& n : names) {
      if (ge::gen3::same_text(n, w)) return;
    }
    names.push_back(w);
  }

  void fail(RtcwScriptRead& out, std::string_view what) {
    if (!out.fault.empty()) return;
    out.fault = path_ + " line " + std::to_string(reader_.line()) + ": " + std::string(what);
    if (out.found) out.fault += " (in the block '" + out.block.name + "')";
    out.fault += ". Fix the script there: the map does not load until it reads.";
  }

  // One event of the entity's block (`w` its name): false on a fault.
  bool event(RtcwScriptRead& out, std::string w) {
    RtcwScriptBlock& b = out.block;
    if (kind_ == RtcwScriptKind::kCast && ge::gen3::same_text(w, "attributes")) {
      attributes(b);
      return true;
    }
    const int kind = rtcw_script_event_of(kind_, w);
    if (kind < 0) {
      fail(out, "unknown event '" + w + "'");
      return false;
    }
    if (static_cast<int>(b.events.size()) >= kRtcwScriptEventsMost) {
      fail(out, "more than 64 events in one block");
      return false;
    }
    if (kind_ == RtcwScriptKind::kCast &&
        kind == static_cast<int>(RtcwCastEvent::kFriendlySightCorpse)) {
      b.corpse_sharing_off = true;
    }
    RtcwScriptEvent& e = b.events.emplace_back();
    e.kind = static_cast<uint8_t>(kind);
    e.line = reader_.line();
    const size_t most = rtcw_script_text_most(kind_);
    for (;;) {
      if (!next(w)) {
        fail(out, "the file ends inside an event: a '{' is missing");
        return false;
      }
      if (w[0] == '{') break;
      if (kind_ == RtcwScriptKind::kCast && kind == static_cast<int>(RtcwCastEvent::kStateChange) &&
          w.size() > 1 && !is_state(w)) {
        fail(out, "unknown state '" + w + "' (RELAXED, QUERY, ALERT or COMBAT)");
        return false;
      }
      append_cut(e.params, w, most);
    }
    for (;;) {
      if (!next(w)) {
        fail(out, "the file ends inside an event: a '}' is missing");
        return false;
      }
      if (w[0] == '}') break;
      const int op = rtcw_script_action_of(kind_, w);
      if (op < 0) {
        fail(out, "unknown action '" + w + "'");
        return false;
      }
      if (kind_ == RtcwScriptKind::kCast && op == static_cast<int>(RtcwCastAction::kFoundSecret))
        ++b.secrets;
      RtcwScriptAction& a = e.actions.emplace_back();
      a.op = static_cast<uint8_t>(op);
      a.name = w;
      a.line = reader_.line();
      while (reader_.next(w, false) && !w.empty()) {
        const bool spaced = w.find(' ') != std::string::npos;
        append_cut(a.text, spaced ? "\"" + w : w, most);
        if (spaced && a.text.size() < most) a.text += '"';
      }
      a.words = words_of(a.text);
      if (static_cast<int>(e.actions.size()) > kRtcwScriptActionsMost) {
        fail(out, "more than 63 actions in one event");
        return false;
      }
    }
    return true;
  }

  // A cast block's attributes: name and value pairs up to a lone '}'; unknown names passed over.
  void attributes(RtcwScriptBlock& b) {
    std::string w;
    while (next(w) && w != "}") {
      const int a = rtcw_cast_attribute_of(w);
      if (a < 0) continue;
      if (!next(w)) break;
      b.attribute_set[static_cast<size_t>(a)] = true;
      b.attribute[static_cast<size_t>(a)] = static_cast<float>(std::strtod(w.c_str(), nullptr));
    }
  }

  static bool is_state(std::string_view w) {
    for (std::string_view s : kCastStates) {
      if (ge::gen3::same_text(s, w)) return true;
    }
    return false;
  }

  RtcwScriptKind kind_;
  const std::string& path_;
  ge::gen3::WordReader reader_;
};

}  // namespace

RtcwScriptFile::RtcwScriptFile(RtcwScriptKind kind, std::string path, std::string text)
    : kind_(kind), path_(std::move(path)), text_(std::move(text)) {}

RtcwScriptRead RtcwScriptFile::read(std::string_view name) const {
  Walk walk(kind_, path_, text_);
  return walk.run(name, nullptr);
}

std::vector<std::string> RtcwScriptFile::names() const {
  std::vector<std::string> names;
  Walk walk(kind_, path_, text_);
  walk.run({}, &names);
  return names;
}

std::vector<std::string> RtcwScriptFile::faults() const {
  std::vector<std::string> out;
  auto keep = [&](const std::string& f) {
    if (f.empty()) return;
    for (const std::string& o : out) {
      if (o == f) return;
    }
    out.push_back(f);
  };
  std::vector<std::string> names;
  {
    Walk walk(kind_, path_, text_);
    keep(walk.run({}, &names).fault);
  }
  for (const std::string& n : names) keep(read(n).fault);
  return out;
}

int rtcw_script_event_of(RtcwScriptKind kind, std::string_view name) {
  const auto table = events_of(kind);
  for (size_t i = 0; i < table.size(); ++i) {
    if (ge::gen3::same_text(table[i], name)) return static_cast<int>(i);
  }
  return -1;
}

int rtcw_script_action_of(RtcwScriptKind kind, std::string_view name) {
  for (const Named& n : actions_of(kind)) {
    if (ge::gen3::same_text(n.name, name)) return n.value;
  }
  return -1;
}

std::string_view rtcw_script_event_name(RtcwScriptKind kind, uint8_t event) {
  const auto table = events_of(kind);
  return event < table.size() ? table[event] : std::string_view{};
}

std::string_view rtcw_script_action_name(RtcwScriptKind kind, uint8_t op) {
  for (const Named& n : actions_of(kind)) {
    if (n.value == op) return n.name;
  }
  return {};
}

std::string_view rtcw_cast_attribute_name(RtcwCastAttribute a) {
  const auto i = static_cast<size_t>(a);
  return i < std::size(kAttributes) ? kAttributes[i] : std::string_view{};
}

int rtcw_cast_attribute_of(std::string_view name) {
  for (size_t i = 0; i < std::size(kAttributes); ++i) {
    if (ge::gen3::same_text(kAttributes[i], name)) return static_cast<int>(i);
  }
  return -1;
}

}  // namespace shooters_edge::server
