// CONSOLE VARIABLES: every setting a player, a server's owner or a developer can change without a
// rebuild is a cvar, named and typed once here and set from a cfg file, the console, the command
// line or the server. A setting that only code may change is not a cvar: it stays a constant.
//
// NAMES are short, lower case and prefixed by who owns the setting (docs/console.md § Names):
// `sv_` the server's rules, `cl_` the client, `r_` the picture, `s_` sound, `in_` input, `m_` the
// mouse, `vid_` the window, `net_` the network's plumbing, `con_` the console, `hud_` the HUD,
// and a few bare classics (`name`, `rate`, `sensitivity`). Long words are abbreviated.
//
// THE THREE TIERS, by flag:
//   - a PLAYER'S setting carries `kArchive`: `cfg_save` writes it to the player's config, and any
//     cfg the player execs may change it;
//   - a SERVER'S setting carries `kServer`: only the server's own console or cfg (or a listen
//     host) changes it, and with `kServerInfo` every client gets its value in the server info and
//     follows it; a client's own `set` of it is refused with the reason;
//   - everything else a game reads stays code (a constant), never a cvar.
// `kCheat` cvars change only while the server's `sv_cheats` is 1 (turning it off puts each back to
// its default) and no joined game holds them off (`hold_cheats`); `kLatch` holds a new value until
// the game calls `apply_latched` (a new map, a restart); `kReadOnly` only code sets; `kUserInfo`
// cvars ride in the user info a client sends the server.
//
// BINDING: a cvar owns its value or is BOUND to a field of a subsystem's struct (`bind`): a set
// parses, clamps and writes into the field, read each frame with no lookup and no console.
// `revision` counts the changes, for a reader that re-derives only when its input moved.
//
// DETERMINISM: a value is text first, read as decimal by `strtod` (correctly rounded, in the C
// locale) and written back by `core::num::to_string` (shortest round trip): the same bits anywhere.
//
// SYNONYMS: another name for a setting (`add_synonym`): a game's own name for one of the engine's,
// such as a classic mod's `maxclients` for the server's `sv_maxclients`. A WHOLE synonym is the
// cvar under a second name: `find` answers the target, so a cfg line, the console and a program's
// reads and writes all reach it. A PART synonym is one word of a target that holds several ("N S
// T"): `set` by its name replaces that word and `synonym_value` reads it. A MAPPED synonym is a
// game's spelling with its own values (`add_mapped_synonym`), a SCALED one in its own unit
// (`add_scaled_synonym`: `fixedtime` ms; `add_inverse_synonym`: one over ours), a SPLIT one
// several as one value of words (`add_split_synonym`). Synonyms are not listed by `sorted`.
//
// META-CVARS (`add_meta`, docs/servers.md § Meta-cvars): a cvar whose value names a LEVEL that
// sets a group of others, declared as data beside the feature that owns it (`sv_modern 1`: the
// network's modern settings). EXPLICIT BEATS IMPLIED: a member set from outside code (a cfg, the
// console, the command line, the server) keeps its value whatever order the two ran in; a level
// fills only what nothing set. Each cvar keeps `below`, the value the layers under every meta give
// it, so turning a meta off (a level that leaves a member out) RESTORES the member to it. A level
// may INCLUDE another meta's level by naming it as a member (`sv_modern 1`), its own level too; a
// loop of includes is refused when the meta is declared, naming the loop. A latched member waits
// for `apply_latched` like any set.
//
// LAYERS AND ONE NAME, ONE MEANING: below, beside `Overlap`.
//
// ge:summary Console variables: named, typed, flagged settings, owned or bound to a struct field
// ge:keywords cvar cvars console-variable setting config cfg flag archive server-info user-info
// ge:keywords cheat latch read-only bind tier sv_ cl_ r_ info-string apply_info revision sv_cheats
// ge:keywords on_change change-callback add_inverse_synonym inverse-synonym per-game game-specific
// ge:keywords set_watch watch synonym add_synonym other-name setting-alias add_mapped_synonym
// ge:keywords mapped-synonym value-map add_split_synonym split-synonym meta-cvar meta add_meta
// ge:keywords level implied explicit restore include cycle meta_members cvar-layer layer drop_layer
// ge:keywords overlap clash same-name one-name-one-meaning own same game-scope per-game-cvar shadow
// ge:keywords set-aside retired lock unlock locked held-value clamp clamp-range ruleset
// ge:keywords competition-lock begin_defaults keep_defaults shipped-default default-cfg
// ge:skill console
// ge:test tests/console_cvar_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ge::console {

enum CvarFlag : uint16_t {
  kArchive = 1u << 0,       // a player's setting: cfg_save writes it (`seta`)
  kUserInfo = 1u << 1,      // sent to the server in the client's user info
  kServerInfo = 1u << 2,    // sent to every client in the server info
  kServer = 1u << 3,        // the server's: set only on the server (or a listen host)
  kCheat = 1u << 4,         // set only while sv_cheats is 1
  kLatch = 1u << 5,         // a new value waits for apply_latched (a new map, a restart)
  kReadOnly = 1u << 6,      // only code sets it (a version)
  kCreated = 1u << 7,       // made by `set` at run time: no code reads it, but it is kept
  kPerGame = 1u << 8,       // each game keeps its own, never the config games share (PER GAME)
  kProgramWide = 1u << 10,  // about the program, not one game: never in a game's own config
  kOldToAll = 1u << 9,      // with kPerGame: a value saved while games shared it goes to them all
};

// How a value is read: text as it is; a number (clamped to the range); an integer (rounded
// half away from zero, then clamped); a boolean (0 or 1: "0", "" and "false" are 0).
enum class CvarKind : uint8_t { text, number, integer, boolean };

// Who is setting a value. Each tier refuses some (`Cvars::set`).
enum class Source : uint8_t {
  code,    // the game itself: always allowed
  local,   // this machine's console or a cfg it execs
  server,  // the server's info or a command it stuffed (on a client)
};

// LAYERS AND ONE NAME, ONE MEANING (docs/console.md § Layers): a program registers its cvars in
// LAYERS, the engine's first, then a genre plugin's, then the game's (`CvarLayer`, a name such as
// "engine", "shooter" or "game:q2"); each cvar keeps the layer that registered it. A name
// meeting one an earlier layer registered says what it is (`CvarSpec::overlap`):
//   - `same`: the same setting (same effect, units and direction): the later layer's default,
//     help, values and range replace the earlier's, its field is written too, and a value the
//     player set is kept;
//   - `own`: the game's own setting under that name (another meaning): the earlier one is set
//     aside, unreachable while the layer lasts, and the name means the game's;
//   - `none` (the default): a CLASH. Nothing is merged: the earlier cvar stays, the later field is
//     never written, and the clash is recorded (`clashes`, `clash_text`) for a test to fail on.
// `drop_layer` takes a layer away (another game loaded): its own cvars are retired (hidden, their
// addresses kept; registering the name again revives it) and what it set aside or replaced comes
// back with its value. The same layer registering a name twice gets the first, as before.

// How a cvar meets a name an earlier layer registered (LAYERS).
enum class Overlap : uint8_t {
  none,  // a name of its own: meeting an earlier layer's is a clash, recorded, nothing merged
  same,  // the same setting: this layer's default, help, values and range; both fields written
  own,   // this layer's own meaning: the earlier setting is set aside while the layer lasts
};

struct CvarSpec {
  std::string_view name = {};
  std::string_view fallback = {};  // the default, as text
  uint32_t flags = 0;
  std::string_view help = {};  // what it does: one sentence (console/words.hpp)
  CvarKind kind = CvarKind::number;
  double min = -std::numeric_limits<double>::infinity();
  double max = std::numeric_limits<double>::infinity();
  std::string_view values = {};     // what each value does (console/words.hpp)
  Overlap overlap = Overlap::none;  // meeting an earlier layer's cvar of the name (LAYERS above)
  std::string_view related = {};    // the related settings and commands, names split by spaces
};

// The field a bound cvar writes, or none (the cvar owns its value).
using CvarTarget =
    std::variant<std::monostate, double*, float*, int32_t*, uint32_t*, bool*, std::string*>;

// LOCKS (`lock`, `unlock`; console/ruleset.hpp builds rulesets on them): an owner (a competition
// ruleset, a game in progress) HOLDS a cvar at one value or KEEPS it inside a range while the lock
// lasts. A set from any source while it holds is refused (`SetResult::locked`, the lock's own
// words say why), and a set into a range is clamped into it; either way the value asked for is
// remembered as the player's, so `unlock` gives it back and `cfg_save` writes it, never the
// locked one. Locking a name no layer registers yet does nothing (the owner locks again when the
// game's settings arrive).
// A LOCK on a cvar (LOCKS above): held at `value` when `fixed`, else kept inside [min, max].
struct CvarLock {
  std::string owner;  // who holds it ("ruleset smackdown"): `unlock` takes an owner's locks away
  std::string why;    // the refusal a player reads ("cl_hud is locked by the smackdown ruleset.")
  bool fixed = true;
  std::string value;  // the held value, when fixed
  double min = -std::numeric_limits<double>::infinity();
  double max = std::numeric_limits<double>::infinity();
  std::string wanted;  // the player's own value, given back by `unlock` and saved by cfg_save
};

struct Cvar;
// A definition a later layer replaced (`same`) or set aside (`own`), kept to come back with it.
struct CvarEarlier {
  std::string layer;  // the layer that replaced it
  std::shared_ptr<Cvar> was;
  Overlap how = Overlap::own;  // `same`: one setting, its value the player's; `own`: set aside
};

struct Cvar {
  std::string name;
  std::string value;     // as text, after clamping
  std::string fallback;  // the default
  std::string help;
  std::string values;   // what each value does (console/words.hpp)
  std::string related;  // the related settings and commands, names split by spaces
  std::string latched;  // a value waiting for apply_latched; empty when none
  double number = 0;    // the value read as a number (0 when it is not one)
  uint32_t flags = 0;
  CvarKind kind = CvarKind::number;
  double min = 0, max = 0;
  uint32_t revision = 0;  // bumped by every change of value
  bool has_latched = false;
  // `kArchive` given by a `seta` on a setting the code did not archive: cfg_save writes it with
  // `seta` so it stays archived (a setting the code archives is written by its name alone).
  bool archived_by_seta = false;
  // The other name (a whole synonym) the player last set it by, "" when by its own: what a save
  // writes it as while synonyms are at level 1 (THE SYNONYMS' LEVEL, Cvars).
  std::string spelled;
  CvarTarget target;
  // META-CVARS (above): the value the layers under every meta give it; the meta whose level set
  // the value now ("" none); and whether anything but code and a meta has set it (explicit).
  std::string below;
  std::string implied_by;
  bool explicit_set = false;
  // The player chose the default of the setting's home layer while a game with a default of its
  // own (`same`) was loaded: the save keeps saying it, as `set <name> <value>`, whatever game is
  // loaded then, or that game would come back with its own default.
  bool default_chosen = false;
  // THE GAME'S OWN DEFAULTS (Cvars): the value the loaded game's own files gave it, its default
  // while that game is loaded, and the value a config read since gave it, the player's.
  std::optional<std::string> shipped;
  // A SETTINGS PACK over the game's own files (Cvars::defaults_from): who gave `shipped`, and the
  // default it stands over; "" when no pack changed it.
  std::string shipped_by;
  std::string shipped_under;
  std::optional<std::string> said;
  // LAYERS (above): who registered it, the fields a `same` layer added, what it replaced, and
  // whether its layer was dropped (hidden from every lookup until registered again).
  std::string layer;
  std::vector<CvarTarget> also;
  std::vector<CvarEarlier> earlier;
  bool retired = false;
  // SCOPES (below): a value per game scope over the common one ("" and empty when none), and the
  // common value while the loaded scope overrides it.
  std::map<std::string, std::string> scoped;
  std::set<std::string> scoped_chosen;  // the scopes whose value the player chose (LEFTOVERS)
  std::string common;
  // PER GAME (below): the games given a value while they were not loaded, whose own file has not
  // got it yet; and a value typed before any game loaded, for the one that loads next.
  std::set<std::string> scoped_waiting;
  bool for_next_game = false;
  // LOCKS (above): the lock holding it, or null.
  std::shared_ptr<CvarLock> lock;
  // The last word a set asked for that its closed list lacks (`SetResult::unlisted`), for the line
  // that refuses it.
  std::string unlisted;
  // What the info says in place of the value, for a setting that names where a server started and
  // not where it is now (the map); empty: the value.
  std::function<std::string()> info_now;
  // Run after each change of its value, whoever set it (`Cvars::on_change`); empty: none.
  std::function<void(const Cvar&)> on_change;

  bool on() const { return number != 0; }
  int32_t integer() const;
  // Its default now: what the loaded game's own files gave it, else the registered one.
  const std::string& game_default() const { return shipped ? *shipped : fallback; }
  bool is_default() const { return value == game_default(); }
  // Its default with no settings pack over it.
  const std::string& own_default() const {
    return shipped_by.empty() ? game_default() : shipped_under;
  }
};

// Another name for a cvar (SYNONYMS above).
// One of a mapped synonym's values and the target's value it stands for.
struct SynonymValue {
  std::string theirs;  // the synonym's value, as its game writes it
  std::string ours;    // the target's value it sets
};

// One word of a split synonym (SYNONYMS above): the cvar it sets and its value's scale.
struct SynonymPart {
  Cvar* target = nullptr;
  double scale = 1;  // the word is the target's value times this (-1: the sign turned over)
};

struct Synonym {
  std::string name;  // lower case
  Cvar* target = nullptr;
  int part = -1;      // -1: the whole value; else the index of the word it names
  std::string layer;  // the layer that named it: `drop_layer` takes it away (LAYERS above)
  std::vector<SynonymValue> values;  // a mapped synonym's values (SYNONYMS above); empty: none
  double scale = 0;      // a scaled synonym: its value is the target's times this; 0: not scaled
  bool inverse = false;  // a scaled synonym whose value is `scale` over the target's instead
  bool cheat = false;    // set by this name only while cheats are on; the target reset with them
  std::vector<SynonymPart> parts;  // a split synonym's words, one cvar each; empty: not split
  // Its values differ from the target's (mapped, scaled or split): `set` and the console translate.
  bool mapped() const { return !values.empty() || scale != 0 || !parts.empty(); }
  // The target under another name, its values its own: what `find` answers.
  bool whole() const { return part < 0 && !mapped(); }
};

// One member of a meta-cvar's level: a cvar and the value the level gives it, or another meta's
// level included (the name of a meta and that level's value).
struct MetaSet {
  std::string name;
  std::string value;
};
struct MetaLevel {
  std::string value;  // the meta's value that picks this level ("1")
  std::vector<MetaSet> sets;
};
struct Meta {
  std::string name;
  std::vector<MetaLevel> levels;
};

// A name two layers registered without saying how they meet (LAYERS above).
struct CvarClash {
  std::string name;
  std::string earlier_layer, layer;  // who registered it first, and who met it
  std::string earlier_help, help;
  std::string why;  // what kept them apart ("no overlap declared", "another kind")
};
// Every field `c` writes (its own and a `same` layer's), from its value.
void write_fields(const Cvar& c);

// The value the player gave `c`, whatever holds the live one now: a scope's own value (`scope` the
// loaded one), a lock, a meta's level or a wait for a latch.
const std::string& player_value(const Cvar& c, const std::string& scope);
// Whether `value` is on `c` only because the loaded game's own files set it (THE GAME'S OWN
// DEFAULTS, Cvars): what they gave it, and no config of the player's said the same.
bool left_by_files(const Cvar& c, std::string_view value);

// One line naming the clash and the next action.
std::string clash_text(const CvarClash& c);

// What `Cvars::set` did.
enum class SetResult : uint8_t {
  changed,
  same,       // the value was already that
  latched,    // stored, waiting for apply_latched
  unknown,    // no cvar by that name (only `set` and `seta` create one)
  read_only,  // kReadOnly, from anything but code
  server,     // kServer, from a client's own console or cfg
  cheat,      // kCheat while sv_cheats is 0
  refused,    // the server may not set a player's own cvar
  bad_name,   // a name with a character outside [a-z0-9_+.-]
  locked,     // held by a lock, or kept inside its range (LOCKS above): its `why` says by whom
  unlisted,   // a word its closed list of values lacks (console/words.hpp § CLOSED LISTS)
  unmapped,   // a mapped synonym's value its map lacks, a scaled one's not a number (SYNONYMS)
};

// One line saying why `r` refused `name`, with the next action; empty for changed, same and
// latched.
std::string set_result_text(SetResult r, std::string_view name);
// The same for a cvar in hand: a locked one answers its lock's own words, one with a closed list
// the word it lacks and the words it takes.
std::string set_result_text(SetResult r, const Cvar& cvar);

// A value that moved while changes were noted (`Cvars::note_changes`): the cvar, its value before
// and after. Undo puts `was` back (console.hpp § UNDO).
struct CvarChange {
  std::string name;
  std::string was, now;
};

// What the trace is told for a saved value held until its setting was registered (SAVED VALUES
// HELD), when the setting takes it.
inline constexpr std::string_view kHeldGiven = "held";

// A value put back as it was when the scope ends.
template <class T>
class Kept {
 public:
  explicit Kept(T& at) : at_(at), was_(at) {}
  ~Kept() { at_ = std::move(was_); }
  Kept(const Kept&) = delete;
  Kept& operator=(const Kept&) = delete;

 private:
  T& at_;
  T was_;
};

// The registry. Addresses are stable: a `Cvar&` held at startup stays valid.
class Cvars {
 public:
  // Whether this registry is the server's (a dedicated server or a listen host): then kServer
  // cvars are set locally; on a client they follow the server info alone.
  explicit Cvars(bool is_server = true);

  // A cvar owning its value, at its fallback. Registering a name twice returns the first,
  // except a cvar `set` created at run time, which takes the spec (keeping the value set).
  Cvar& add(const CvarSpec& spec);
  // A cvar writing `field` on every change; the field is written with the fallback now.
  Cvar& bind(const CvarSpec& spec, double* field);
  Cvar& bind(const CvarSpec& spec, float* field);
  Cvar& bind(const CvarSpec& spec, int32_t* field);
  Cvar& bind(const CvarSpec& spec, uint32_t* field);
  Cvar& bind(const CvarSpec& spec, bool* field);
  Cvar& bind(const CvarSpec& spec, std::string* field);

  // By name, case-insensitive; null when none.
  Cvar* find(std::string_view name);
  const Cvar* find(std::string_view name) const;

  // Set by name from `source`. `create` (the `set` and `seta` commands) makes an unknown name a
  // kCreated cvar (with `extra_flags`, kArchive for seta) instead of refusing it.
  SetResult set(std::string_view name, std::string_view value, Source source, bool create = false,
                uint32_t extra_flags = 0);
  // The same on a cvar in hand.
  SetResult set(Cvar& cvar, std::string_view value, Source source);
  // Back to its default: what the loaded game's own files gave it, else the fallback.
  SetResult reset(Cvar& cvar, Source source);
  // The same by any name a line may set: a synonym puts back what it names (a split one each of
  // its settings, a part one its word alone).
  SetResult reset(std::string_view name, Source source);
  // What `name` reads as: a cvar's value, or a synonym's in its own values; none for neither.
  std::optional<std::string> value_of(std::string_view name) const;
  // A cvar `set` made (kCreated) taken away, as if never set; false when `name` is none or code
  // registered it.
  bool remove_created(std::string_view name);

  // LOCKS (above): `name` held or kept by `lock` (its `wanted` is filled from the value now). A
  // second lock replaces the first, keeping the player's value. False when no live cvar has the
  // name.
  bool lock(std::string_view name, CvarLock lock);
  // Every lock `owner` holds taken away, each cvar back to the player's own value; returns how
  // many.
  int unlock(std::string_view owner);

  // Every latched value takes effect; returns how many moved.
  int apply_latched();

  // `\key\value` pairs of every cvar carrying `flag` (kUserInfo or kServerInfo), sorted by name;
  // `empties` false leaves out the ones with no value (a person reads it, not a client that must
  // hear a value was emptied).
  std::string info_string(uint32_t flag, bool empties = true) const;
  // Each pair of an info string set from `source`; unknown keys are created (kCreated plus
  // kServerInfo when the server sent them). Returns how many values moved.
  int apply_info(std::string_view info, Source source);

  // A host's watch on every set from outside code that the tier allowed (changed, the same value
  // again, or latched), with the value as given: a server keeps where each of its values came from
  // (engine/server/config.hpp). One watch; null removes it.
  using Watch = std::function<void(const Cvar&, std::string_view value, Source source)>;
  void set_watch(Watch watch) { watch_ = std::move(watch); }
  // THE TRACE (console/trace.hpp): told of every set that reached a cvar, taken or refused, and of
  // a value put back with no set of its own (`why` says when). `as` is the name the line used
  // where it was not the cvar's own, `scope` the one game it was for (SCOPES). A set of the
  // program's own (`Source::code`) that moved nothing is not told. One; null removes it.
  struct SetNote {
    const Cvar& cvar;
    std::string_view as;
    std::string_view scope;
    std::string_view value;  // as asked
    Source source;
    SetResult result;
    std::string_view why;  // "" for a set
  };
  using Trace = std::function<void(const SetNote&)>;
  void set_trace(Trace trace) { trace_ = std::move(trace); }
  // `fn` run after each change of `name`'s value, from any source (a set, a meta's level, a reset,
  // a lock), with the cvar as it now stands: a game's setting that writes others when it moves (a
  // video mode's number writing the window's size). One per cvar; null removes it. It lives on the
  // cvar, so a game's own cvar takes it away with the game's layer; one put on a lower layer's cvar
  // is the game's to remove when it goes. Settings it sets that change run their own in turn, 4
  // deep at most. False when no cvar has the name.
  bool on_change(std::string_view name, std::function<void(const Cvar&)> fn);

  bool is_server() const { return is_server_; }
  bool cheats() const;  // sv_cheats is on, and no game holds cheats off (`hold_cheats`)
  // A game the client joined whose rules allow no cheats (Quake II's with more than one player
  // slot): `held` true puts every cheat back to its default and refuses each set of one, whatever
  // the local sv_cheats says, until it is let go (false: the game left).
  void hold_cheats(bool held);
  bool cheats_held() const { return cheats_held_; }

  // `name` as another name for the cvar `target` (`part` -1: its whole value; k: its word k).
  // False when `name` is not a valid name or is a live cvar of its own (a retired one's name is
  // free), when `target` is unknown, or when `name` already names something else; true again for
  // the same synonym.
  bool add_synonym(std::string_view name, std::string_view target, int part = -1);
  // A game's spelling whose values differ from the target's: each of `values` one of its values
  // and the target's it names (QuakeWorld's `r_drawhud 1` is `scr_draw2d 2`). `set` by its name
  // writes the mapped value, refusing one the map lacks (`SetResult::unmapped`); `synonym_value`
  // maps the target's back; `find` does not answer it. False as add_synonym, or for no values.
  bool add_mapped_synonym(std::string_view name, std::string_view target,
                          std::vector<SynonymValue> values);
  // A game's spelling in another unit: its value is the target's times `scale` (`fixedtime` 50 is
  // `host_framerate` 0.05 at 1000). `cheat`: set by this name only while cheats are on (refused as
  // `SetResult::cheat`), and the target back to its default when they go off, as a cheat's is.
  // `set` refuses a value that is not a number (`SetResult::unmapped`). False as add_synonym, or
  // for a scale that is 0 or not finite.
  bool add_scaled_synonym(std::string_view name, std::string_view target, double scale,
                          bool cheat = false);
  // A game's spelling that runs the other way: its value is `scale` over the target's (a game's
  // brightness where higher is brighter, read as 1 over ours where lower is). `set` refuses a
  // value that is not a number or is 0 (`SetResult::unmapped`), and the synonym reads a target of
  // 0 as the target's own value. False as add_scaled_synonym.
  bool add_inverse_synonym(std::string_view name, std::string_view target, double scale = 1);
  // A game's spelling of several settings as one value of words ("N N N"): word k sets
  // `targets[k]` to the word times its scale (missing words 0, extra ones ignored), and the
  // synonym reads back as the targets' values over their scales. `target` is the first. `set`
  // refuses a word that is not a number (`SetResult::unmapped`). False as add_synonym, or for
  // fewer than two targets, an unknown one or a scale that is 0 or not finite.
  bool add_split_synonym(std::string_view name,
                         const std::vector<std::pair<std::string_view, double>>& targets);
  // A mapped or scaled synonym's value as the target's ("" when its map lacks it).
  std::string mapped_value(const Synonym& s, std::string_view theirs) const;
  // The words a mapped synonym's help shows: "1 (scr_draw2d 2); 0 (scr_draw2d 0)"; a scaled one's
  // "a number (host_framerate's times 1000)".
  static std::string mapped_words(const Synonym& s);
  // The synonym `name` (whole or part), or null.
  const Synonym* synonym(std::string_view name) const;
  // A synonym's value: the target's, or its word `part` ("" past its last word).
  std::string synonym_value(const Synonym& s) const;
  const std::vector<Synonym>& synonyms() const { return synonyms_; }
  // THE SYNONYMS' LEVEL (`con_synonyms`, SYNONYMS above): 0, a setting is reached by the game's
  // own name alone and every other spelling is unknown; 1 (the default), the other spellings work
  // and a save writes each setting by the name the player last set it by (`Cvar::spelled`); 2,
  // they still work, typed and in configs, but are hidden from completion and listings and a save
  // writes the game's own names, so a player's configs move over to them.
  void set_synonym_level(int level) { synonym_level_ = level; }
  int synonym_level() const { return synonym_level_; }
  bool synonyms_on() const { return synonym_level_ != 0; }
  bool synonyms_shown() const { return synonym_level_ == 1; }

  // `name` as a meta-cvar with these levels (META-CVARS above): the cvar is made (text, "0",
  // kCreated) when no one registered it, and its current level applied now. Declaring a name
  // again replaces its levels. False, with the loop named in `error`, when a level includes
  // itself through others, or names a level another meta does not have; nothing changes then.
  bool add_meta(std::string_view name, std::vector<MetaLevel> levels, std::string& error);
  // The meta-cvar `name`, or null.
  const Meta* meta(std::string_view name) const;
  const std::vector<Meta>& metas() const { return metas_; }
  // What level `value` of `meta` sets, its includes opened in place, each cvar once (the last
  // word on it wins); empty for a level it does not have.
  std::vector<MetaSet> meta_members(const Meta& meta, std::string_view value) const;

  // LAYERS (above): the layer cvars registered from now on belong to ("engine" until another is
  // named).
  void set_layer(std::string_view layer);
  const std::string& layer() const { return layer_; }
  // `layer` taken away: its own cvars and synonyms retired, what it replaced or set aside back.
  // Returns how many cvars and synonyms it touched.
  int drop_layer(std::string_view layer);
  // Every clash met so far, in the order met.
  const std::vector<CvarClash>& clashes() const { return clashes_; }

  // SCOPES: a setting may hold a value per game scope over its common one (`<scope>:<name>`,
  // `game:<name>` for the loaded scope). The loaded scope's value is the live one; the common
  // value waits under it and comes back when another scope loads (`set_scope`).
  //   - `set_scoped` (or `set("<scope>:<name>", ...)`): the scope's own value;
  //   - while a config runs (`set_reading_config`): a game's spelling of a setting (a synonym)
  //     sets the loaded scope's value (in the game's own files it is a default as our name is,
  //     THE GAME'S OWN DEFAULTS), and our name under a scope's value sets the common one,
  //     so `gamma 1` with `vid_gamma 0.9` gives 0.9 in that game in any order;
  //   - typed (no config; the program's command line and what a typed alias runs too): either
  //     name sets the common value and clears the loaded scope's.
  // LEFTOVERS: a scope's value the player chose (typed, or in a config of his own) is saved with
  // `set <scope>:<name>`; `seta` is every older save's, which wrote what the game's own files or a
  // settings pack gave as if it were his. So a `seta` one that only says what those files give is
  // no choice: it is dropped and the common value shows. `drop_leftover` is for a pack that is off:
  // the value it would give taken away where it was left; false when the player's stands.
  bool drop_leftover(std::string_view scope, std::string_view name, std::string_view value);
  // PER GAME (`kPerGame`): a setting that says something of one game (the folders its demos are
  // in) has no common value a player sets. Typed, picked in a menu or set by a program's own
  // command under its plain name, it is the loaded game's own value (typed before any game, the
  // next one's). In a config the plain name is that too while the game's own file runs
  // (`set_reading_own_config`), and `<game>:<name>` anywhere. `SaveScope::per_game` keeps it out
  // of a config games share. A shared config saved before the setting was per game has a common
  // value: every game shows it until `give_shared_to` makes it the own value of `scope`, or with
  // `kOldToAll` of each of `all` too (favourite servers: which game's each is cannot be told), a
  // game's own value standing if it has one. Returns how many settings it moved; asked again, none.
  void set_reading_own_config(bool on) { own_config_ = on; }
  int give_shared_to(std::string_view scope, std::span<const std::string_view> all = {});
  void set_scope(std::string_view scope);
  const std::string& scope() const { return scope_; }
  // THE NAMES A GAME GOES BY in a file's `scope` (console/scope.hpp): more of them for the one
  // loaded (its id, "q2", beside the scope "baseq2"; a server's own, which loads no game), and
  // the scope a name means for the others, so their values are kept for them.
  void set_scope_names(const std::vector<std::string>& names);
  void know_scope(std::string_view name, std::string_view scope);
  bool in_scope(std::string_view name) const;  // the loaded game's, or `game`
  // The scope `name` means; "" when it is no name known here and some are.
  std::string scope_named(std::string_view name) const;
  SetResult set_scoped(std::string_view scope, std::string_view name, std::string_view value,
                       Source source, bool chosen = true);
  // The scope's own value taken away (the common one comes back if it is loaded); false when it
  // had none.
  bool unset_scoped(std::string_view scope, std::string_view name);
  // `<scope>:<name>` split (`game` the loaded scope); false when `name` has no scope.
  bool split_scoped(std::string_view name, std::string& scope, std::string& base) const;
  void set_reading_config(bool on) { config_ = on; }
  // UNDO: while a list is given, every value that moves is noted in it, a cvar once (its first
  // `was`, its last `now`); null stops noting.
  void note_changes(std::vector<CvarChange>* list) { changes_ = list; }
  std::vector<CvarChange>* noting() const { return changes_; }
  bool reading_config() const { return config_; }
  // THE GAME'S OWN DEFAULTS: whether the line being run is remembered as the player's word on a
  // setting (`Cvar::said`); a config's always is.
  void set_noting_said(bool on) { noting_said_ = on; }
  bool noting_said() const { return noting_said_; }

  // SAVED VALUES HELD (Console's read of a saved config): a value the saved config gives a name
  // no code has registered yet is held, not dropped, and given to the setting when the code
  // registers it (as the player's own value, set by the config), so a setting a game registers
  // after its configs ran keeps its saved value. A later hold of the name replaces the earlier;
  // a name never registered is never made, so the next save leaves it out. `chosen`: the saved
  // line said a default the player chose (`Cvar::default_chosen`).
  void hold_saved(std::string_view name, std::string_view value, bool chosen = false);
  // Whether a saved value waits for `name` to be registered.
  bool holds_saved(std::string_view name) const;

  // THE GAME'S OWN DEFAULTS: a game's own files (its default.cfg) may set a value other than the
  // registered default. Between `begin_defaults` and `keep_defaults` every value set from outside
  // code is the loaded game's default (`Cvar::shipped`) and not the player's: a save leaves it out
  // while it stands, unless a config of the player's says the same value, and writes the player's
  // own choice even where that is the registered default. `begin_defaults` first puts back what
  // the last game's files left and the player never changed, so no game inherits another's.
  // A game that is loaded calls `begin_defaults`, runs its own files, calls `keep_defaults`, and
  // then reads the player's; `console::start` does so itself for an order with a `keep_defaults`
  // step.
  void begin_defaults();
  void keep_defaults();
  // A SETTINGS PACK the player turned on is a layer of defaults over the game's: between the two
  // calls above, every value set from here on is the default `pack` ("nQuake") gives, and an answer
  // about the setting says both defaults. "" goes back to the game's own files.
  void defaults_from(std::string_view pack) { pack_ = std::string(pack); }

  // Every cvar, sorted by name (a fresh vector: for listing, not for a frame).
  std::vector<const Cvar*> sorted() const;
  std::vector<Cvar*> sorted();
  size_t size() const;  // the live cvars (a dropped layer's are not counted)

 private:
  Cvar& make(const CvarSpec& spec, CvarTarget target);
  Cvar& meet(Cvar& c, const CvarSpec& spec, CvarTarget target);   // an earlier layer's name
  void define(Cvar& c, const CvarSpec& spec, CvarTarget target);  // the spec, at its default
  Cvar* find_any(std::string_view name);                          // retired ones too
  void reset_cheats();  // every cheat, and what a cheat synonym reaches, back to its default
  std::string layer_ = "engine";
  std::vector<CvarClash> clashes_;
  std::string scope_;
  std::vector<std::string> scope_names_;
  std::map<std::string, std::string> known_scopes_;
  bool config_ = false;
  bool defaults_ = false;  // the game's own files are running (THE GAME'S OWN DEFAULTS)
  std::string pack_;       // whose defaults they are (defaults_from)
  static void forget_shipped(Cvar& cvar);
  void mark_said(Cvar& cvar, std::string_view text);  // by the game's files or the player's
  void settle_scopes(Cvar& cvar, std::string_view value, Source source);  // SCOPES, after a set
  bool noting_said_ = false;
  bool goes_to_game(const Cvar& c, Source source) const;  // PER GAME: a set by the plain name
  bool own_config_ = false;
  bool applying_ = false;  // a scope's value going live: not the player's common value
  bool locking_ = false;   // a lock putting its value in place (LOCKS)
  SetResult set_now(Cvar& cvar, std::string_view value, Source source);  // `set`, untraced
  void traced(const Cvar& c, std::string_view value, Source source, SetResult r,
              std::string_view why = {}) const {
    if (trace_ && !untraced_) trace_({c, trace_as_, trace_scope_, value, source, r, why});
  }
  Trace trace_;
  std::string trace_as_, trace_scope_;  // THE TRACE: the name and the game of the set running
  bool untraced_ = false;               // a lock put on or taken off: no one's set
  void store(Cvar& cvar, std::string_view text);
  void note(const Cvar& cvar, const std::string& now);  // UNDO: a move noted in changes_
  void put_back(Cvar& cvar);  // the player's value given up for the registered default
  void put(Cvar& cvar, std::string_view text);  // a meta's value: latched when the cvar is
  void apply_meta(const Meta& meta);
  std::vector<std::unique_ptr<Cvar>> all_;
  std::vector<Meta> metas_;
  int meta_depth_ = 0;
  int change_depth_ = 0;  // on_change calls running inside each other (bounded)
  std::vector<Synonym> synonyms_;
  int synonym_level_ = 1;
  bool is_server_;
  Cvar* sv_cheats_ = nullptr;
  bool cheats_held_ = false;
  Watch watch_;
  std::vector<CvarChange>* changes_ = nullptr;  // UNDO: where moved values are noted, or null
  struct Held {
    std::string value;
    bool chosen = false;
  };
  std::map<std::string, Held, std::less<>> held_;  // SAVED VALUES HELD, by name
};

// Registers into `layer` while it lives, then gives the registry back its layer before.
class CvarLayer {
 public:
  CvarLayer(Cvars& cvars, std::string_view layer) : cvars_(cvars), was_(cvars.layer()) {
    cvars.set_layer(layer);
  }
  ~CvarLayer() { cvars_.set_layer(was_); }
  CvarLayer(const CvarLayer&) = delete;
  CvarLayer& operator=(const CvarLayer&) = delete;

 private:
  Cvars& cvars_;
  std::string was_;
};

// A valid cvar or command name: 1–63 characters of [a-z0-9_+.-], no leading digit.
bool valid_name(std::string_view name);
// `s` read as a plain decimal number (a leading '+' allowed, surrounding blanks ignored; no hex,
// inf or nan); false when it is not wholly one.
bool parse_number(std::string_view s, double& out);
// A number as a cvar writes it: an integer without a point, else the shortest round trip.
std::string number_text(double x);
// Lower case ASCII.
std::string lower(std::string_view s);

}  // namespace ge::console
