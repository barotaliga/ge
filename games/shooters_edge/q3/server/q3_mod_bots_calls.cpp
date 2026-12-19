// Quake III Arena's bot library for a hosted game module, its words and the first calls
// (q3_mod_bots.hpp): chat lines and their variables, the script sources, and the setup, area,
// hand, character and chat calls.
//
// ge:summary Quake III Arena's bot library for a hosted module: chat, script sources and the first
// ge:summary call groups
// ge:keywords q3 botlib chat console-lines match-variable script-source read-token setup-calls
// ge:keywords area-calls
// ge:skill bots progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#include "shooters_edge/q3/server/q3_mod_bots_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_mod_bots;

namespace detail::q3_mod_bots {

// CHAT.

std::array<std::string, kQ3ChatVariables> chat_vars(gp::Qvm& vm, const int32_t* a, int first) {
  std::array<std::string, kQ3ChatVariables> vars;
  for (int i = 0; i < kQ3ChatVariables; ++i)
    vars[static_cast<size_t>(i)] = text_arg(vm, a[first + i]);
  return vars;
}
std::array<std::string_view, kQ3ChatVariables> views(
    const std::array<std::string, kQ3ChatVariables>& vars) {
  std::array<std::string_view, kQ3ChatVariables> out;
  for (size_t i = 0; i < vars.size(); ++i) out[i] = vars[i];
  return out;
}

int32_t next_console(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  Q3BotChatState* cs = slot(b.chats, n);
  if (cs == nullptr || cs->console.empty()) return 0;
  const Q3ConsoleLine& line = cs->console.front();
  if (uint8_t* p = at(vm, addr, ConsoleAt::kSize, "a console line")) {
    put(p + ConsoleAt::kHandle, line.handle);
    put(p + ConsoleAt::kTime, line.time);
    put(p + ConsoleAt::kType, line.type);
    put_field(p + ConsoleAt::kText, kMessage, line.text);
  }
  return line.handle;
}

int32_t find_match(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* p = at(vm, a[2], MatchAt::kSize, "a matched line");
  if (p == nullptr) return 0;
  Q3ChatMatch m;
  const bool found =
      ge::gen3::bot_find_match(b.chat, text_arg(vm, a[1]), static_cast<uint32_t>(a[3]), m);
  put_field(p + MatchAt::kText, kMessage, m.text);
  if (found) {
    put(p + MatchAt::kType, m.type);
    put(p + MatchAt::kSubtype, m.subtype);
  }
  for (int i = 0; i < kQ3ChatVariables; ++i) {
    uint8_t* v = p + MatchAt::kVariables + static_cast<ptrdiff_t>(i) * MatchAt::kVariableSize;
    // The place is one signed byte: a place past 127 reads as no place, as the module reads it.
    put(v, static_cast<int8_t>(m.at[static_cast<size_t>(i)]));
    put(v + 4, m.length[static_cast<size_t>(i)]);
  }
  return found ? 1 : 0;
}

// A variable of a matched line, read back from the module's own record of it.
void match_variable(gp::Qvm& vm, const int32_t* a) {
  const int32_t n = a[2], size = a[4];
  const uint8_t* p = at(vm, a[1], MatchAt::kSize, "a matched line");
  if (p == nullptr || size <= 0) return;
  if (n < 0 || n >= kQ3ChatVariables) {
    hand_text(vm, a[3], size, "");
    return;
  }
  const uint8_t* v = p + MatchAt::kVariables + static_cast<ptrdiff_t>(n) * MatchAt::kVariableSize;
  const int32_t place = signed_byte(take<uint8_t>(v)), length = take<int32_t>(v + 4);
  if (place < 0) {
    hand_text(vm, a[3], size, "");
    return;
  }
  const auto* text = reinterpret_cast<const char*>(p + MatchAt::kText);
  const std::string_view whole(text, strnlen(text, kMessage));
  const std::string_view from = whole.substr(std::min(static_cast<size_t>(place), whole.size()));
  const int32_t room = length < size ? length + 1 : size;
  hand_text(vm, a[3], room, from);
}

// Rewrites a module's text in place, at most a chat line long.
template <typename F>
void rewrite(gp::Qvm& vm, int32_t addr, F f) {
  if (addr == 0) return;
  std::string text = std::string(gp::qvm_string(vm, addr, "a chat line"));
  const size_t had = text.size();
  f(text);
  hand_text(vm, addr, static_cast<int32_t>(std::max(had, std::min(text.size(), size_t{255})) + 1),
            text);
}

// SCRIPT SOURCES.

int32_t load_source(Q3ModBots& b, const std::string& path) {
  auto reader = std::make_unique<ge::gen3::ScriptReader>(
      [&b](const std::string& p, std::string& text) { return b.read && b.read(p, text); });
  for (const std::string& d : b.defines) reader->define(d);
  if (!reader->start(path)) return 0;
  for (size_t n = 1; n < b.sources.size(); ++n)
    if (!b.sources[n]) {
      b.sources[n] = std::move(reader);
      return static_cast<int32_t>(n);
    }
  return 0;
}

ge::gen3::ScriptReader* source(Q3ModBots& b, int32_t n) {
  if (n <= 0 || n >= static_cast<int32_t>(b.sources.size())) return nullptr;
  return b.sources[static_cast<size_t>(n)].get();
}

int32_t read_token(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  ge::gen3::ScriptReader* r = source(b, n);
  uint8_t* p = at(vm, addr, TokenAt::kSize, "a script token");
  if (r == nullptr || p == nullptr) return 0;
  std::memset(p, 0, TokenAt::kSize);
  ge::gen3::ScriptToken t;
  if (!r->next(t)) {
    if (!r->fault().empty()) say(b, r->fault());
    return 0;
  }
  int32_t kind = kTokenMark, sub = 0;
  switch (t.kind) {
    case ge::gen3::ScriptKind::text:
      kind = kTokenText;
      sub = static_cast<int32_t>(t.text.size());
      break;
    case ge::gen3::ScriptKind::letter:
      kind = kTokenLetter;
      break;
    case ge::gen3::ScriptKind::number:
      kind = kTokenNumber;
      sub = kNumberDecimal | (t.fraction ? kNumberFraction : kNumberWhole);
      put(p + TokenAt::kWhole, static_cast<int32_t>(t.whole));
      put(p + TokenAt::kFraction, static_cast<float>(t.value));
      break;
    case ge::gen3::ScriptKind::name:
      kind = kTokenName;
      sub = static_cast<int32_t>(t.text.size());
      break;
    case ge::gen3::ScriptKind::mark:
      break;
  }
  put(p + TokenAt::kKind, kind);
  put(p + TokenAt::kSubkind, sub);
  put_field(p + TokenAt::kText, TokenAt::kTextSize, t.text);
  return 1;
}

int32_t source_place(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  ge::gen3::ScriptReader* r = source(b, a[1]);
  if (r == nullptr) return 0;
  const std::string where = r->where();  // "file:line"
  const size_t colon = where.rfind(':');
  hand_text(vm, a[2], 128, where.substr(0, colon));
  if (uint8_t* line = at(vm, a[3], 4, "a line number"))
    put<int32_t>(line, colon == std::string::npos ? 0 : std::atoi(where.c_str() + colon + 1));
  return 1;
}

// THE CALLS.

int32_t setup_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 200:
      return set_up(b);
    case 201:
      if (!b.set_up) return kNotSetUp;
      shut_down(b);
      return kOk;
    case 202:
      ge::gen3::bot_setting_set(b.settings, text_arg(vm, a[1]), text_arg(vm, a[2]));
      return kOk;
    case 203:
      hand_text(vm, a[2], a[3], ge::gen3::bot_setting(b.settings, text_arg(vm, a[1])));
      return kOk;
    case 204:
      b.defines.push_back(text_arg(vm, a[1]));
      return 1;
    case 205:
      if (!b.set_up) return kNotSetUp;
      ge::gen3::bot_start_frame(*b.lib, as_float(a[1]));
      b.ready = b.loaded;
      return kOk;
    case 206:
      return a[1] == 0 ? kOk : load_map(b, text_arg(vm, a[1]));
    case 207:
      return update_entity(b, vm, a[1], a[2]);
    default:  // 208: the library's test call
      return 0;
  }
}

int32_t area_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 300:
      return open_area(b, a[1], a[2]);
    case 301:
      return box_areas(b, vm, a);
    case 302:
      return area_info(b, vm, a[1], a[2]);
    case 303:
      entity_info(b, vm, a[1], a[2]);
      return 0;
    case 304:
      return b.ready ? 1 : 0;
    case 305: {
      sh::Vec3f mins, maxs;
      ge::gen3::aas_presence_box(a[1], mins, maxs);
      if (uint8_t* p = at(vm, a[2], 12, "a box corner")) put_vec(p, mins);
      if (uint8_t* p = at(vm, a[3], 12, "a box corner")) put_vec(p, maxs);
      return 0;
    }
    case 306:
      return float_bits(b.lib ? b.lib->time : 0);
    case 307:
      return b.ready ? ge::gen3::aas_area_at(*b.aas, vec_arg(vm, a[1])) : 0;
    case 308:
      return line_areas(b, vm, a);
    case 309:
      return b.world.contents ? b.world.contents(b.world.context, vec_arg(vm, a[1])) : 0;
    case 310: {
      const int32_t next = a[1] + 1;
      return map_entity(b, next) != nullptr ? next : 0;
    }
    case 311: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      hand_text(vm, a[3], a[4], value);
      return found ? 1 : 0;
    }
    case 312: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      double v[3] = {0, 0, 0};
      if (found) std::sscanf(value.c_str(), "%lf %lf %lf", &v[0], &v[1], &v[2]);
      if (uint8_t* p = at(vm, a[3], 12, "a vector"))
        put_vec(p, {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])});
      return found ? 1 : 0;
    }
    case 313: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      if (uint8_t* p = at(vm, a[3], 4, "a number"))
        put(p, found ? static_cast<float>(std::atof(value.c_str())) : 0.0f);
      return found ? 1 : 0;
    }
    case 314: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      if (uint8_t* p = at(vm, a[3], 4, "a number"))
        put<int32_t>(p, found ? std::atoi(value.c_str()) : 0);
      return found ? 1 : 0;
    }
    case 315:
      return area_ok(b, a[1]) ? b.aas->settings[static_cast<size_t>(a[1])].way_count : 0;
    case 316: {
      const sh::Vec3f origin = vec_arg(vm, a[2]);
      return travel_time(b, a[1], a[2] != 0 ? &origin : nullptr, a[3], a[4]);
    }
    case 317:
      return ge::gen3::aas_swimming(b.world, vec_arg(vm, a[1])) ? 1 : 0;
    default:  // 318
      return foresee(b, vm, a);
  }
}

int32_t hand_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const int32_t client = a[1];
  switch (a[0]) {
    case 400:
      bot_command(b, client, ge::gen3::bot_say(text_arg(vm, a[2])));
      return 0;
    case 401:
      bot_command(b, client, ge::gen3::bot_say_team(text_arg(vm, a[2])));
      return 0;
    case 402:
      bot_command(b, client, text_arg(vm, a[2]));
      return 0;
    case 403:
      if (Q3BotHands* h = hands_of(b, client)) h->actions |= a[2];
      return 0;
    case 404:
      act(b, client, q3act::kGesture);
      return 0;
    case 405:
      act(b, client, q3act::kTalk);
      return 0;
    case 406:
      act(b, client, q3act::kAttack);
      return 0;
    case 407:
      act(b, client, q3act::kUse);
      return 0;
    case 408:
      act(b, client, q3act::kRespawn);
      return 0;
    case 409:
      act(b, client, q3act::kCrouch);
      return 0;
    case 410:
      act(b, client, q3act::kUp);
      return 0;
    case 411:
      act(b, client, q3act::kDown);
      return 0;
    case 412:
      act(b, client, q3act::kForward);
      return 0;
    case 413:
      act(b, client, q3act::kBack);
      return 0;
    case 414:
      act(b, client, q3act::kLeft);
      return 0;
    case 415:
      act(b, client, q3act::kRight);
      return 0;
    case 416:
      if (Q3BotHands* h = hands_of(b, client)) h->weapon = a[2];
      return 0;
    case 417:
      act(b, client, q3act::kJump);
      return 0;
    case 418:
      act(b, client, q3act::kDelayedJump);
      return 0;
    case 419:
      if (Q3BotHands* h = hands_of(b, client))
        ge::gen3::bot_move(*h, vec_arg(vm, a[2]), as_float(a[3]));
      return 0;
    case 420:
      if (Q3BotHands* h = hands_of(b, client)) h->view = vec_arg(vm, a[2]);
      return 0;
    case 421:
      return 0;
    case 422:
      hands_in(b, vm, client, as_float(a[2]), a[3]);
      return 0;
    default:  // 423
      if (Q3BotHands* h = hands_of(b, client)) ge::gen3::bot_hands_reset(*h);
      return 0;
  }
}

int32_t character_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  Q3BotCharacters& c = b.characters;
  int32_t answer = 0;
  switch (a[0]) {
    case 500:
      answer = ge::gen3::bot_load_character(c, text_arg(vm, a[1]), as_float(a[2]));
      break;
    case 501:
      ge::gen3::bot_free_character(c, a[1]);
      break;
    case 502:
      answer = float_bits(ge::gen3::bot_trait_fraction(c, a[1], a[2]));
      break;
    case 503:
      answer =
          float_bits(ge::gen3::bot_trait_fraction(c, a[1], a[2], as_float(a[3]), as_float(a[4])));
      break;
    case 504:
      answer = ge::gen3::bot_trait_whole(c, a[1], a[2]);
      break;
    case 505:
      answer = ge::gen3::bot_trait_whole(c, a[1], a[2], a[3], a[4]);
      break;
    default: {  // 506: only a text trait is handed over
      const Q3BotCharacter* ch = ge::gen3::bot_character(c, a[1]);
      if (ch != nullptr && a[2] >= 0 && a[2] < kQ3BotTraits &&
          ch->traits[static_cast<size_t>(a[2])].kind == Q3BotTrait::Kind::text)
        hand_text(vm, a[3], a[4], ch->traits[static_cast<size_t>(a[2])].text);
      else
        say(b, "A bot's character has no text trait " + std::to_string(a[2]) + ".");
      break;
    }
  }
  print_notes(b, c.notes);
  return answer;
}

// The chat calls, counted from the first; the last two came later, past the goal calls.
constexpr int32_t kChatFirst = 507;
enum ChatCall : uint8_t {
  kChatNew,
  kChatGone,
  kHear,
  kForget,
  kNextHeard,
  kHeardCount,
  kSay,
  kAnswer,
  kSaidLength,
  kSayOut,
  kContains,
  kMatch,
  kMatchVariable,
  kUnify,
  kSynonyms,
  kLoadChat,
  kGender,
  kName,
  kSayCount = kName + 45,
  kTakeSaid,
};

int32_t chat_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const float now = b.lib ? b.lib->time : 0;
  ge::core::Rng& rng = b.lib->rng;
  const int32_t call = a[0] - kChatFirst;
  Q3BotChatState* cs = call >= kChatGone && call <= kSayOut ? slot(b.chats, a[1]) : nullptr;
  switch (call) {
    case kChatNew:
      return take_slot(b.chats, Q3BotChatState{});
    case kChatGone:
      if (cs != nullptr) ge::gen3::bot_clear_console(b.chat, *cs);
      free_slot(b.chats, a[1]);
      return 0;
    case kHear:
      if (cs != nullptr) ge::gen3::bot_queue_console(b.chat, *cs, a[2], text_arg(vm, a[3]), now);
      return 0;
    case kForget:
      if (cs != nullptr) ge::gen3::bot_remove_console(b.chat, *cs, a[2]);
      return 0;
    case kNextHeard:
      return next_console(b, vm, a[1], a[2]);
    case kHeardCount:
      return cs != nullptr ? static_cast<int32_t>(cs->console.size()) : 0;
    case kSay:
      if (cs != nullptr) {
        const auto vars = chat_vars(vm, a, 4);
        const auto v = views(vars);
        ge::gen3::bot_initial_chat(b.chat, *cs, text_arg(vm, a[2]), static_cast<uint32_t>(a[3]), v,
                                   now, rng);
      }
      break;
    case kAnswer: {
      if (cs == nullptr) return 0;
      const auto vars = chat_vars(vm, a, 5);
      const auto v = views(vars);
      const bool replied =
          ge::gen3::bot_reply_chat(b.chat, *cs, text_arg(vm, a[2]), static_cast<uint32_t>(a[3]),
                                   static_cast<uint32_t>(a[4]), v, now, rng);
      print_notes(b, b.chat.notes);
      return replied ? 1 : 0;
    }
    case kSaidLength:
      return cs != nullptr ? static_cast<int32_t>(cs->said.size()) : 0;
    case kSayOut:
      if (cs != nullptr) {
        const std::string line = ge::gen3::bot_enter_chat(*cs, a[2], a[3]);
        if (!line.empty()) bot_command(b, cs->client, line);
      }
      return 0;
    case kContains:
      return ge::gen3::bot_text_contains(text_arg(vm, a[1]), text_arg(vm, a[2]), a[3] != 0);
    case kMatch:
      return find_match(b, vm, a);
    case kMatchVariable:
      match_variable(vm, a);
      return 0;
    case kUnify:
      rewrite(vm, a[1], [](std::string& t) { ge::gen3::bot_unify_spaces(t); });
      return 0;
    case kSynonyms:
      rewrite(vm, a[1], [&](std::string& t) {
        ge::gen3::bot_replace_synonyms(b.chat, t, static_cast<uint32_t>(a[2]));
      });
      return 0;
    case kLoadChat: {
      Q3BotChatState* state = slot(b.chats, a[1]);
      if (state == nullptr) return kNoChat;
      const bool loaded =
          ge::gen3::bot_load_chat(b.chat, *state, text_arg(vm, a[2]), text_arg(vm, a[3]));
      print_notes(b, b.chat.notes);
      return loaded ? kOk : kNoChat;
    }
    case kGender:
      if (Q3BotChatState* state = slot(b.chats, a[1])) state->gender = a[2];
      return 0;
    case kName:
      if (Q3BotChatState* state = slot(b.chats, a[1])) {
        state->name = text_arg(vm, a[2]);
        state->client = a[3];
      }
      return 0;
    case kSayCount:
      if (Q3BotChatState* state = slot(b.chats, a[1]))
        return ge::gen3::bot_initial_chat_count(*state, text_arg(vm, a[2]));
      return 0;
    default:  // kTakeSaid
      if (Q3BotChatState* state = slot(b.chats, a[1]))
        hand_text(vm, a[2], a[3], ge::gen3::bot_take_chat(*state));
      return 0;
  }
  print_notes(b, b.chat.notes);
  return 0;
}

}  // namespace detail::q3_mod_bots

}  // namespace shooters_edge::server
