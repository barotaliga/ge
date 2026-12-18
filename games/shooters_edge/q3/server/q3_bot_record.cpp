// Quake III Arena's bot records (q3_bot_record.hpp): one block's fields read by their kinds.
//
// ge:summary Quake III Arena's bot records: a block's fields read by kind, lists in braces
// ge:keywords q3 bot-record field-list
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "shooters_edge/q3/server/q3_bot_record.hpp"

#include <algorithm>

namespace shooters_edge::server {
namespace {

constexpr int64_t kLeast = -32768, kMost = 32767;

// One value of a number field.
bool read_number(ge::gen3::ScriptReader& r, const Q3BotField& f, double& out) {
  ge::gen3::ScriptToken t;
  if (!r.next(t)) return r.fail(std::string(f.name) + " wants a number");
  const bool minus = t.kind == ge::gen3::ScriptKind::mark && t.text == "-";
  if (t.kind == ge::gen3::ScriptKind::mark && !minus)
    return r.fail(std::string(f.name) + " wants a number, found " + t.text);
  if (minus && !r.next(t)) return r.fail(std::string(f.name) + " wants a number after -");
  if (t.kind != ge::gen3::ScriptKind::number)
    return r.fail(std::string(f.name) + " wants a number, found " + t.text);
  if (f.kind == Q3BotFieldKind::number) {
    out = minus ? -t.value : t.value;
    return true;
  }
  if (t.fraction) return r.fail(std::string(f.name) + " wants a whole number, found " + t.text);
  const int64_t v = minus ? -t.whole : t.whole;
  if (v < kLeast || v > kMost)
    return r.fail(std::string(f.name) + " " + std::to_string(v) + " is out of range");
  out = static_cast<double>(v);
  return true;
}

bool read_text(ge::gen3::ScriptReader& r, const Q3BotField& f, std::string& out) {
  ge::gen3::ScriptToken t;
  if (!r.next(t) || t.kind != ge::gen3::ScriptKind::text)
    return r.fail(std::string(f.name) + " wants a quoted text");
  out = t.text;
  return true;
}

}  // namespace

double Q3BotRecord::number(std::string_view field, size_t i) const {
  const auto it = numbers.find(field);
  return it == numbers.end() || i >= it->second.size() ? 0.0 : it->second[i];
}

sh::Vec3f Q3BotRecord::vec(std::string_view field) const {
  return {static_cast<float>(number(field, 0)), static_cast<float>(number(field, 1)),
          static_cast<float>(number(field, 2))};
}

std::string Q3BotRecord::text(std::string_view field) const {
  const auto it = texts.find(field);
  return it == texts.end() ? std::string() : it->second;
}

bool q3_bot_read_record(ge::gen3::ScriptReader& r, std::span<const Q3BotField> fields,
                        Q3BotRecord& out) {
  if (!r.expect("{")) return false;
  ge::gen3::ScriptToken t;
  for (;;) {
    if (!r.next(t)) return r.fail("a record without its }");
    if (t.kind == ge::gen3::ScriptKind::mark && t.text == "}") return true;
    const auto f = std::find_if(fields.begin(), fields.end(),
                                [&](const Q3BotField& x) { return x.name == t.text; });
    if (t.kind != ge::gen3::ScriptKind::name || f == fields.end())
      return r.fail("a record has no field " + t.text);
    if (f->kind == Q3BotFieldKind::text) {
      if (!read_text(r, *f, out.texts[std::string(f->name)])) return false;
      continue;
    }
    std::vector<double>& values = out.numbers[std::string(f->name)];
    values.clear();
    if (f->count <= 1) {
      values.emplace_back();
      if (!read_number(r, *f, values.back())) return false;
      continue;
    }
    if (!r.expect("{")) return false;
    if (r.take("}")) continue;
    for (;;) {
      values.emplace_back();
      if (!read_number(r, *f, values.back())) return false;
      if (r.take("}")) break;
      if (static_cast<int32_t>(values.size()) >= f->count)
        return r.fail(std::string(f->name) + " holds at most " + std::to_string(f->count));
      if (!r.expect(",")) return false;
    }
  }
}

}  // namespace shooters_edge::server
