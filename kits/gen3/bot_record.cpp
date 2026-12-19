// The bot library's bot records (bot_record.hpp): one block's fields read by their kinds.
//
// ge:summary The bot library's bot records: a block's fields read by kind, lists in braces
// ge:keywords bot-record field-list
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "gen3/bot_record.hpp"

#include <algorithm>

namespace ge::gen3 {
namespace {

constexpr int64_t kLeast = -32768, kMost = 32767;

// One value of a number field.
bool read_number(ScriptReader& r, const BotField& f, double& out) {
  ScriptToken t;
  if (!r.next(t)) return r.fail(std::string(f.name) + " wants a number");
  const bool minus = t.kind == ScriptKind::mark && t.text == "-";
  if (t.kind == ScriptKind::mark && !minus)
    return r.fail(std::string(f.name) + " wants a number, found " + t.text);
  if (minus && !r.next(t)) return r.fail(std::string(f.name) + " wants a number after -");
  if (t.kind != ScriptKind::number)
    return r.fail(std::string(f.name) + " wants a number, found " + t.text);
  if (f.kind == BotFieldKind::number) {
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

bool read_text(ScriptReader& r, const BotField& f, std::string& out) {
  ScriptToken t;
  if (!r.next(t) || t.kind != ScriptKind::text)
    return r.fail(std::string(f.name) + " wants a quoted text");
  out = t.text;
  return true;
}

}  // namespace

double BotRecord::number(std::string_view field, size_t i) const {
  const auto it = numbers.find(field);
  return it == numbers.end() || i >= it->second.size() ? 0.0 : it->second[i];
}

sh::Vec3f BotRecord::vec(std::string_view field) const {
  return {static_cast<float>(number(field, 0)), static_cast<float>(number(field, 1)),
          static_cast<float>(number(field, 2))};
}

std::string BotRecord::text(std::string_view field) const {
  const auto it = texts.find(field);
  return it == texts.end() ? std::string() : it->second;
}

bool bot_read_record(ScriptReader& r, std::span<const BotField> fields, BotRecord& out) {
  if (!r.expect("{")) return false;
  ScriptToken t;
  for (;;) {
    if (!r.next(t)) return r.fail("a record without its }");
    if (t.kind == ScriptKind::mark && t.text == "}") return true;
    const auto f = std::find_if(fields.begin(), fields.end(),
                                [&](const BotField& x) { return x.name == t.text; });
    if (t.kind != ScriptKind::name || f == fields.end())
      return r.fail("a record has no field " + t.text);
    if (f->kind == BotFieldKind::text) {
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

}  // namespace ge::gen3
