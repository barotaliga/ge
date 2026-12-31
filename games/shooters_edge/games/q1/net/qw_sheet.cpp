// Quake's server's own parts of the settings sheet (qw_sheet.hpp): each player's aids, and the
// sheet sent over svc `ge_sheet`.
//
// ge:summary QuakeWorld's sheet rows for each player's aids, and the sheet sent by svc ge_sheet
// ge:keywords qw_sheet_aids qw_send_sheet qw_sheet_pump settings-sheet ge_sheet
// ge:skill net shooter
// ge:test tests/shooters_edge_sheet_test.cpp
#include "shooters_edge/games/q1/net/qw_sheet.hpp"

#include <cctype>

#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_ext.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"

namespace shooters_edge::net {

namespace gs = ge::server;

namespace {

constexpr size_t kRowBytes = 700;  // a row's text at most: two fit a reliable message
// The channel's waiting messages below which a sheet's next parts are sent (of kBackBuffers).
constexpr int kSheetQueue = 3;

}  // namespace

void qw_sheet_aids(const QwServer& s, const gs::VoteSettings* vote, gs::SettingsSheet& out) {
  const gs::VoteSettings votes = vote != nullptr ? *vote : gs::VoteSettings{};
  // A row a player and an aid.
  for (const gs::AidKind& kind : qw_aids()) {
    if (gs::sheet_how_by_vote(votes, kind.name) != gs::SheetHow::vote) continue;
    for (int i = 0; i < sh::kMaxClients; i++) {
      const QwClient& c = s.clients[i];
      if (c.state != ConnState::spawned || c.spectator ||
          !ge::classic::protocol::info_get(c.userinfo, "*bot").empty())
        continue;
      gs::SheetRow row;
      row.name = gs::aid_vote_key(kind, c.userid);
      std::string words = kind.words;
      if (!words.empty())
        words[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(words[0])));
      row.words = words + " for " + c.name;
      row.group = std::string(kSheetHelp);
      row.value = gs::aid_vote_word(kind, qw_aid_granted(s, i, kind));
      row.values = "off: not granted; on: granted";
      row.line = "vote " + std::string(kind.name) + " " + std::to_string(c.userid) + " %v";
      row.how = gs::SheetHow::vote;
      gs::sheet_put(out, std::move(row));
    }
  }
}

void qw_send_sheet(QwServer& s, int slot, const gs::SettingsSheet& sheet, QwSheetOut& out) {
  out = QwSheetOut{};
  if (slot < 0 || slot >= sh::kMaxClients || s.clients[slot].local ||
      !s.clients[slot].ext.has(ExtFamily::ge, kGeSettings))
    return;  // a client that did not agree the bit would not read the message
  out.parts.emplace_back(gs::SheetPart::begin, std::string());
  for (const gs::SheetRow& r : sheet.rows)
    out.parts.emplace_back(gs::SheetPart::row, gs::sheet_row_text(r, kRowBytes));
  out.parts.emplace_back(gs::SheetPart::end, std::string());
  qw_sheet_pump(s, slot, out);
}

void qw_sheet_pump(QwServer& s, int slot, QwSheetOut& out) {
  if (out.next >= out.parts.size() || slot < 0 || slot >= sh::kMaxClients) return;
  QwClient& c = s.clients[slot];
  if (c.state == ConnState::free || c.local) {
    out = QwSheetOut{};
    return;
  }
  // A message's worth at a time, while the channel keeps at most half its queue waiting.
  while (out.next < out.parts.size() && c.ch.pending_count < kSheetQueue) {
    SvcMsg m;
    m.id = svc::ge_sheet;
    m.ints = {static_cast<int>(out.parts[out.next].first)};
    m.strings = {out.parts[out.next].second};
    reliable_svc(s, slot, m);
    out.next++;
  }
}

}  // namespace shooters_edge::net
