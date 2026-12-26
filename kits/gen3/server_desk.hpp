// THE SERVER'S CONSOLE, the lines every game's served match answers alike, over its server end
// (server_end.hpp) and nothing of the game but the few answers in `ServerDesk`:
//
//   status                 the map and a row a slot held: number, score, ping (CNCT while it
//                          loads, ZMBI once dropped), name, time since it last sent, address,
//                          channel number, rate
//   serverinfo, systeminfo the level's two info texts, a key a line
//   dumpuser <name>        what one player told the server of himself
//   kick <name|all|allbots>, clientkick <slot>
//                          a client dropped, or a bot let go through the game. The player on this
//                          machine is passed by: named, everyone is told so; by `all`, quietly
//   say <words>            a chat line to everyone
//   heartbeat              the masters told at the next pass (`beat_asked`)
//   killserver             everyone let go; the server stays up on its map for whoever comes next
//
// Names are compared without their colours and their case. A line of another word is the game's
// (`server_line` says false).
//
// THE REMOTE CONSOLE (`server_run_rcons`): each line that passed the password is run as this
// console runs one, and what it said is sent back to who sent it.
//
// ge:summary The console lines every served match answers alike: status, kick, say, info texts
// ge:keywords server-desk console status kick clientkick allbots say serverinfo systeminfo
// ge:keywords dumpuser killserver heartbeat rcon remote-console server_line server_empty
// ge:skill gen3 net console
// ge:test tests/gen3_server_desk_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/server_end.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

// What the game answers. Unset, a game has no bots to let go.
struct ServerDesk {
  std::string_view map;  // the map served, for `status`
  // The bot in `slot` let go; false when none sits there.
  std::function<bool(int slot, const char* why)> drop_bot;
  // The bot's name before its first pass has told the end; unset: the end's own.
  std::function<std::string(int slot)> bot_name;
  const char* kicked = "was kicked";  // why a kicked player is let go, in the game's words
  bool beat_asked = false;            // `heartbeat`: the owner tells the masters and clears it
};

// The level clock is 32 bits of milliseconds: past this (about 21 days) the owner empties the
// server and starts the clock from nothing.
inline constexpr int32_t kServerClockEndMs = 0x70000000;

namespace server_desk_detail {

template <class G>
bool holds_bot(const ServerEnd<G>& end, int slot) {
  return slot >= 0 && slot < 64 && ((end.bots >> slot) & 1U) != 0;
}

inline std::string words_from(const std::vector<std::string>& words, size_t from) {
  std::string out;
  for (size_t i = from; i < words.size(); i++) out += (i > from ? " " : "") + words[i];
  return out;
}

// One row of `status`; `cell` pads each of its columns.
struct StatusRow {
  std::string text;
  void cell(const std::string& value, size_t width, bool right) {
    const std::string pad(width > value.size() ? width - value.size() : 0, ' ');
    if (!text.empty()) text += ' ';
    text += right ? pad + value : value + pad;
  }
};

struct StatusFacts {
  int slot = 0;
  int32_t score = 0;
  std::string ping, name, address;
  int32_t silent_ms = 0, qport = 0, rate = 0;
};

inline std::string status_row(const StatusFacts& f) {
  StatusRow row;
  row.cell(std::to_string(f.slot), 3, true);
  row.cell(std::to_string(f.score), 5, true);
  row.cell(f.ping, 4, true);
  row.cell(f.name, 15, false);
  row.cell(std::to_string(f.silent_ms), 7, true);
  row.cell(f.address, 21, false);
  row.cell(std::to_string(f.qport), 5, true);
  row.cell(std::to_string(f.rate), 5, true);
  return row.text;
}

template <class G>
std::string bot_name(const ServerEnd<G>& end, const ServerDesk& desk, int slot) {
  return desk.bot_name ? desk.bot_name(slot) : end.slots[size_t(slot)].name;
}

template <class G>
void say_status(const ServerEnd<G>& end, const ServerDesk& desk, std::vector<std::string>& said) {
  said.push_back("map: " + std::string(desk.map));
  said.emplace_back("num score ping name            lastmsg address               qport rate");
  said.emplace_back("--- ----- ---- --------------- ------- --------------------- ----- -----");
  for (size_t n = 0; n < end.slots.size(); n++) {
    const ServerSlot<G>& slot = end.slots[n];
    if (slot.state == SlotState::free) continue;
    said.push_back(status_row({int(n), slot.score,
                               slot.state == SlotState::zombie  ? "ZMBI"
                               : slot.state < SlotState::active ? "CNCT"
                                                                : std::to_string(slot.ping),
                               slot.name, ge::net::to_string(slot.address),
                               std::max(0, end.now_ms - slot.last_packet_ms),
                               int32_t(slot.channel.qport), served_rate(end, slot)}));
  }
  for (int n = 0; n < int(end.slots.size()); n++)  // the bots after the people: no address
    if (holds_bot(end, n))
      said.push_back(
          status_row({n, end.slots[size_t(n)].score, "0", bot_name(end, desk, n), "bot", 0, 0, 0}));
}

// An info text, a key and its value a line.
inline void say_info(std::string_view info, std::vector<std::string>& said) {
  constexpr size_t kKeyColumn = 20;
  while (!info.empty()) {
    info.remove_prefix(1);  // the mark before the key
    const size_t mid = std::min(info.find('\\'), info.size());
    std::string row(info.substr(0, mid));
    row.resize(std::max(row.size() + 1, kKeyColumn), ' ');
    info.remove_prefix(std::min(mid + 1, info.size()));
    const size_t stop = std::min(info.find('\\'), info.size());
    said.push_back(row + std::string(info.substr(0, stop)));
    info.remove_prefix(stop);
  }
}

template <class G>
void say_user(const ServerEnd<G>& end, const std::vector<std::string>& words,
              std::vector<std::string>& said) {
  if (words.size() < 2) {
    said.emplace_back("dumpuser shows what a player told the server. Name the player.");
    return;
  }
  const std::string wanted = clean_text(words_from(words, 1));
  const std::string* info = nullptr;
  for (const ServerSlot<G>& slot : end.slots)
    if (slot.state >= SlotState::connected && !slot.info.empty() &&
        same_word(clean_text(slot.name), wanted))
      info = &slot.info;
  if (info == nullptr) {
    said.push_back("No player here is named " + wanted + ".");
    return;
  }
  said.emplace_back("userinfo");
  said.emplace_back("--------");
  say_info(*info, said);
}

// Whether `slot` is the player on this machine, whose window started the server: never kicked.
template <class G>
bool host_kept(ServerEnd<G>& end, int slot, bool quietly) {
  if (!this_machine(end.slots[size_t(slot)].address)) return false;
  if (!quietly) server_command(end, -1, "print \"Cannot kick host player\n\"");
  return true;
}

template <class G>
void kick(ServerEnd<G>& end, const ServerDesk& desk, const std::vector<std::string>& words,
          std::vector<std::string>& said) {
  if (words.size() < 2) {
    said.emplace_back("kick drops a player by name; clientkick drops one by slot number.");
    return;
  }
  const bool all = same_word(words[1], "all"), all_bots = same_word(words[1], "allbots");
  const std::string wanted = clean_text(words_from(words, 1));
  const auto named = [&](std::string_view name) { return same_word(clean_text(name), wanted); };
  bool found = all || all_bots;
  for (int n = 0; n < int(end.slots.size()); n++) {
    const ServerSlot<G>& slot = end.slots[size_t(n)];
    if (slot.state < SlotState::connected || (!all && !named(slot.name))) continue;
    found = true;
    if (!host_kept(end, n, all)) server_drop(end, n, desk.kicked);
  }
  for (int n = 0; n < int(end.slots.size()); n++) {
    if (!holds_bot(end, n) || !desk.drop_bot) continue;
    if (!all && !all_bots && !named(bot_name(end, desk, n))) continue;
    found = true;
    desk.drop_bot(n, desk.kicked);
  }
  if (!found) said.push_back("No player here is named " + wanted + ".");
}

template <class G>
void kick_slot(ServerEnd<G>& end, const ServerDesk& desk, const std::string& number,
               std::vector<std::string>& said) {
  const int n = int(read_int(number));
  const bool client =
      n >= 0 && size_t(n) < end.slots.size() && end.slots[size_t(n)].state >= SlotState::connected;
  if (client) {
    if (!host_kept(end, n, false)) server_drop(end, n, desk.kicked);
  } else if (!holds_bot(end, n) || !desk.drop_bot || !desk.drop_bot(n, desk.kicked)) {
    said.push_back("No client sits in slot " + number + ".");
  }
}

}  // namespace server_desk_detail

// The clients in: connected, loading or playing (no bot).
template <class G>
int server_people(const ServerEnd<G>& end) {
  return int(std::count_if(end.slots.begin(), end.slots.end(), [](const ServerSlot<G>& slot) {
    return slot.state >= SlotState::connected;
  }));
}

// Every client let go with `told` as the last word, and nothing said here (a crash, a quit).
template <class G>
void server_drop_all(ServerEnd<G>& end, std::string_view told) {
  for (size_t n = 0; n < end.slots.size(); n++) server_drop(end, int(n), told);
}

// THE SERVER EMPTIED: every client let go. It stays up on its map for whoever comes next.
template <class G>
void server_empty(ServerEnd<G>& end, const std::string& told, std::vector<std::string>& said) {
  server_drop_all(end, told);
  said.push_back("Everyone was let go: " + told);
}

namespace server_desk_detail {

using Words = std::vector<std::string>;

// One line of the console: its word, how many words it takes to be ours, and what it does.
template <class G>
struct DeskLine {
  std::string_view word;
  size_t least;
  void (*run)(ServerEnd<G>&, ServerDesk&, const Words&, Words& said);
};

template <class G>
void say_told(const ServerEnd<G>& end, std::string_view title, int string, Words& said) {
  said.emplace_back(title);
  say_info(end.game.strings[size_t(string)], said);
}

template <class G>
inline constexpr DeskLine<G> kDeskLines[] = {
    {"say", 1,
     [](ServerEnd<G>& end, ServerDesk&, const Words& words, Words&) {
       if (words.size() < 2) return;  // none said, none sent
       server_command(end, -1, "chat \"console: " + words_from(words, 1) + "\n\"");
     }},
    {"kick", 1,
     [](ServerEnd<G>& end, ServerDesk& desk, const Words& words, Words& said) {
       kick(end, desk, words, said);
     }},
    {"clientkick", 2,
     [](ServerEnd<G>& end, ServerDesk& desk, const Words& words, Words& said) {
       kick_slot(end, desk, words[1], said);
     }},
    {"status", 1,
     [](ServerEnd<G>& end, ServerDesk& desk, const Words&, Words& said) {
       say_status(end, desk, said);
     }},
    {"dumpuser", 1,
     [](ServerEnd<G>& end, ServerDesk&, const Words& words, Words& said) {
       say_user(end, words, said);
     }},
    {"serverinfo", 1,
     [](ServerEnd<G>& end, ServerDesk&, const Words&, Words& said) {
       say_told(end, "Server info settings:", kCsServerInfo, said);
     }},
    {"systeminfo", 1,
     [](ServerEnd<G>& end, ServerDesk&, const Words&, Words& said) {
       say_told(end, "System info settings:", kCsSystemInfo, said);
     }},
    {"heartbeat", 1,
     [](ServerEnd<G>&, ServerDesk& desk, const Words&, Words&) { desk.beat_asked = true; }},
    {"killserver", 1,
     [](ServerEnd<G>& end, ServerDesk&, const Words&, Words& said) {
       server_empty(end, "killserver", said);
     }},
};

}  // namespace server_desk_detail

// The line `words` (a command already cut) answered; false when it is the game's own.
template <class G>
bool server_line(ServerEnd<G>& end, ServerDesk& desk, const std::vector<std::string>& words,
                 std::vector<std::string>& said) {
  if (words.empty()) return false;
  for (const auto& line : server_desk_detail::kDeskLines<G>) {
    if (words.size() < line.least || !same_word(words[0], line.word)) continue;
    line.run(end, desk, words, said);
    return true;
  }
  return false;
}

// What the end kept for this console (`notes`, `rcon_notes`), then each remote line that passed
// the password: `run(line)` runs it, false when nothing knows it.
template <class G, class Run>
void server_run_rcons(ServerEnd<G>& end, std::vector<std::string>& said, Run&& run) {
  for (std::string& note : std::exchange(end.rcon_notes, {})) said.push_back(std::move(note));
  for (std::string& note : std::exchange(end.notes, {})) said.push_back(std::move(note));
  for (const RconAsk& ask : std::exchange(end.rcon_asked, {})) {
    const size_t before = said.size();
    std::vector<std::string> words;
    line_words(ask.line, words);
    if (!words.empty() && !run(ask.line) && said.size() == before)
      said.push_back("Unknown command \"" + words[0] + "\"");
    std::string answer;
    for (size_t i = before; i < said.size(); i++) answer += said[i] + "\n";
    server_rcon_answer(end, ask.from, answer);
  }
}

}  // namespace ge::gen3
