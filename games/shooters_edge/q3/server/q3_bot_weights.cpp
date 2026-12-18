// Quake III Arena's fuzzy weights (q3_bot_weights.hpp): weight files read into flat switches and
// cases, weighed by walking from a weight's outer switch, kept in a book by file, bred in place.
//
// ge:summary Quake III Arena's fuzzy weights: the reader, the weighing walk, the book, breeding
// ge:keywords q3 fuzzy-weights weight-file switch-case balance weighing
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#include "shooters_edge/q3/server/q3_bot_weights.hpp"

#include <algorithm>
#include <functional>
#include <utility>

namespace shooters_edge::server {
namespace {

constexpr int32_t kAbove = 999999;  // a default case's number: above anything a bot holds
constexpr size_t kMostWeights = 128, kMostFiles = 128;

// A weight file's text read into `w`.
class WeightText {
 public:
  WeightText(ge::gen3::ScriptReader& r, Q3BotWeights& w) : r_(r), w_(w) {}

  bool all() {
    ge::gen3::ScriptToken t;
    while (r_.next(t)) {
      if (t.kind != ge::gen3::ScriptKind::name || t.text != "weight")
        return r_.fail("only weights belong in a weight file, found " + t.text);
      if (w_.weights.size() >= kMostWeights) {
        warnings_.push_back(r_.where() + ": more than " + std::to_string(kMostWeights) +
                            " weights; the rest left out");
        return true;
      }
      Q3BotWeight weight;
      if (!r_.next(t) || t.kind != ge::gen3::ScriptKind::text)
        return r_.fail("a weight wants its name");
      weight.name = t.text;
      const bool braced = r_.take("{");
      if (r_.take("switch")) {
        weight.top = body();
        if (weight.top < 0) return false;
      } else if (r_.take("return")) {
        Q3BotWeightSwitch only;
        only.cases.emplace_back();
        only.cases.back().below = kAbove;
        if (!leaf(only.cases.back())) return false;
        weight.top = keep(std::move(only));
      } else {
        return r_.fail("a weight wants a switch or a return");
      }
      if (braced && !r_.expect("}")) return false;
      w_.weights.push_back(std::move(weight));
    }
    return r_.fault().empty();
  }

 private:
  int32_t keep(Q3BotWeightSwitch s) {
    w_.switches.push_back(std::move(s));
    return static_cast<int32_t>(w_.switches.size()) - 1;
  }

  bool whole(int32_t& out) {
    ge::gen3::ScriptToken t;
    if (!r_.next(t) || t.kind != ge::gen3::ScriptKind::number || t.fraction)
      return r_.fail("a whole number is wanted");
    out = static_cast<int32_t>(t.whole);
    return true;
  }

  bool value(float& out) {
    ge::gen3::ScriptToken t;
    if (!r_.next(t)) return r_.fail("a value is wanted");
    if (t.kind == ge::gen3::ScriptKind::mark && t.text == "-") {
      warnings_.push_back(r_.where() + ": a negative value is read as its size");
      if (!r_.next(t)) return r_.fail("a value is wanted after -");
    }
    if (t.kind != ge::gen3::ScriptKind::number)
      return r_.fail("a value is wanted, found " + t.text);
    out = static_cast<float>(t.value);
    return true;
  }

  bool leaf(Q3BotWeightCase& c) {
    if (r_.take("balance")) {
      c.balance = true;
      if (!r_.expect("(") || !value(c.weight) || !r_.expect(",") || !value(c.least) ||
          !r_.expect(",") || !value(c.most) || !r_.expect(")"))
        return false;
    } else {
      if (!value(c.weight)) return false;
      c.least = c.most = c.weight;
    }
    return r_.expect(";");
  }

  int32_t fault(const std::string& why) {
    r_.fail(why);
    return -1;
  }

  // A switch after its word: its slot, its cases; the switch's number, -1 on a fault.
  int32_t body() {
    Q3BotWeightSwitch s;
    if (!r_.expect("(") || !whole(s.slot) || !r_.expect(")") || !r_.expect("{")) return -1;
    bool fallback = false;
    ge::gen3::ScriptToken t;
    for (;;) {
      if (!r_.next(t)) return fault("a switch without its }");
      if (t.kind == ge::gen3::ScriptKind::mark && t.text == "}") break;
      const bool is_default = t.kind == ge::gen3::ScriptKind::name && t.text == "default";
      if (!is_default && (t.kind != ge::gen3::ScriptKind::name || t.text != "case"))
        return fault("a switch holds cases, found " + t.text);
      Q3BotWeightCase c;
      if (is_default && fallback) return fault("a switch with two defaults");
      fallback = fallback || is_default;
      if (is_default) c.below = kAbove;
      if (!is_default && !whole(c.below)) return -1;
      if (!r_.expect(":")) return -1;
      const bool braced = r_.take("{");
      if (r_.take("return")) {
        if (!leaf(c)) return -1;
      } else if (r_.take("switch")) {
        c.inner = body();
        if (c.inner < 0) return -1;
      } else {
        return fault("a case wants a return or a switch");
      }
      if (braced && !r_.expect("}")) return -1;
      s.cases.push_back(c);
    }
    if (!fallback) {
      warnings_.push_back(r_.where() + ": a switch without a default weighs 0 past its cases");
      s.cases.push_back({kAbove, -1, false, 0, 0, 0});
    }
    return keep(std::move(s));
  }

 public:
  std::vector<std::string> warnings_;

 private:
  ge::gen3::ScriptReader& r_;
  Q3BotWeights& w_;
};

int32_t held(std::span<const int32_t> inventory, int32_t slot) {
  return slot >= 0 && static_cast<size_t>(slot) < inventory.size()
             ? inventory[static_cast<size_t>(slot)]
             : 0;
}

// The case of switch `s` that holds for `inventory`, null past the last.
const Q3BotWeightCase* holding(const Q3BotWeightSwitch& s, std::span<const int32_t> inventory,
                               bool& first) {
  const int32_t have = held(inventory, s.slot);
  for (size_t i = 0; i < s.cases.size(); ++i) {
    if (have < s.cases[i].below) {
      first = i == 0;
      return &s.cases[i];
    }
  }
  return nullptr;
}

float decided(const Q3BotWeights& w, int32_t s, std::span<const int32_t> inventory) {
  const Q3BotWeightSwitch& sw = w.switches[static_cast<size_t>(s)];
  bool first = false;
  const Q3BotWeightCase* c = holding(sw, inventory, first);
  if (c == nullptr) return sw.cases.empty() ? 0 : sw.cases.back().weight;
  return c->inner >= 0 ? decided(w, c->inner, inventory) : c->weight;
}

float drawn(const Q3BotWeights& w, int32_t s, std::span<const int32_t> inventory,
            ge::core::Rng& rng) {
  const Q3BotWeightSwitch& sw = w.switches[static_cast<size_t>(s)];
  bool first = false;
  const Q3BotWeightCase* c = holding(sw, inventory, first);
  if (c == nullptr) return sw.cases.empty() ? 0 : sw.cases.back().weight;
  if (c->inner >= 0)
    return first ? drawn(w, c->inner, inventory, rng) : decided(w, c->inner, inventory);
  return c->least + static_cast<float>(ge::core::next(rng)) * (c->most - c->least);
}

// Every balance case of every switch.
void each_balance(Q3BotWeights& w, const std::function<void(Q3BotWeightCase&)>& f) {
  for (Q3BotWeightSwitch& s : w.switches)
    for (Q3BotWeightCase& c : s.cases)
      if (c.inner < 0 && c.balance) f(c);
}

}  // namespace

std::shared_ptr<Q3BotWeights> q3_bot_read_weights(Q3BotWeightBook& book, const std::string& file) {
  if (!book.read_again) {
    for (const std::shared_ptr<Q3BotWeights>& w : book.kept)
      if (w->file == file) return w;
    if (book.kept.size() >= kMostFiles) {
      book.notes.push_back("too many weight files kept to read " + file);
      return nullptr;
    }
  }
  ge::gen3::ScriptReader r(book.open);
  if (!r.start(file)) {
    book.notes.push_back("can't open the weights " + file);
    return nullptr;
  }
  auto w = std::make_shared<Q3BotWeights>();
  w->file = file;
  WeightText text(r, *w);
  const bool read = text.all();
  book.notes.insert(book.notes.end(), text.warnings_.begin(), text.warnings_.end());
  if (!r.fault().empty()) book.notes.push_back(r.fault());
  if (!read) return nullptr;
  if (!book.read_again) book.kept.push_back(w);
  return w;
}

int32_t q3_bot_weight_index(const Q3BotWeights& w, std::string_view name) {
  const auto it = std::find_if(w.weights.begin(), w.weights.end(),
                               [&](const Q3BotWeight& x) { return x.name == name; });
  return it == w.weights.end() ? -1 : static_cast<int32_t>(it - w.weights.begin());
}

float q3_bot_weight(const Q3BotWeights& w, int32_t n, std::span<const int32_t> inventory) {
  if (n < 0 || static_cast<size_t>(n) >= w.weights.size()) return 0;
  return decided(w, w.weights[static_cast<size_t>(n)].top, inventory);
}

float q3_bot_weight_undecided(const Q3BotWeights& w, int32_t n, std::span<const int32_t> inventory,
                              ge::core::Rng& rng) {
  if (n < 0 || static_cast<size_t>(n) >= w.weights.size()) return 0;
  return drawn(w, w.weights[static_cast<size_t>(n)].top, inventory, rng);
}

void q3_bot_weights_evolve(Q3BotWeights& w, ge::core::Rng& rng) {
  each_balance(w, [&](Q3BotWeightCase& c) {
    const float span = c.most - c.least;
    const bool big = ge::core::next(rng) < 0.01;
    const auto swing = static_cast<float>(2.0 * (ge::core::next(rng) - 0.5));
    c.weight += swing * span * (big ? 1.0f : 0.5f);
    c.least = std::min(c.least, c.weight);
    c.most = std::max(c.most, c.weight);
  });
}

void q3_bot_weights_scale(Q3BotWeights& w, std::string_view name, float share) {
  share = std::clamp(share, 0.0f, 1.0f);
  const int32_t n = q3_bot_weight_index(w, name);
  if (n < 0) return;
  // The switches under the weight's outer one.
  std::vector<int32_t> open{w.weights[static_cast<size_t>(n)].top};
  while (!open.empty()) {
    const int32_t s = open.back();
    open.pop_back();
    for (Q3BotWeightCase& c : w.switches[static_cast<size_t>(s)].cases) {
      if (c.inner >= 0) open.push_back(c.inner);
      if (c.inner < 0 && c.balance)
        c.weight = std::clamp((c.most + c.least) * share, c.least, c.most);
    }
  }
}

void q3_bot_weights_scale_range(Q3BotWeights& w, float scale) {
  scale = std::clamp(scale, 0.0f, 100.0f);
  each_balance(w, [&](Q3BotWeightCase& c) {
    const float mid = (c.least + c.most) * 0.5f;
    c.most = mid + (c.most - mid) * scale;
    c.least = mid + (c.least - mid) * scale;
    c.most = std::max(c.most, c.least);
  });
}

bool q3_bot_weights_interbreed(const Q3BotWeights& a, const Q3BotWeights& b, Q3BotWeights& out) {
  const auto shape = [](const Q3BotWeights& x, const Q3BotWeights& y) {
    if (x.switches.size() != y.switches.size() || x.weights.size() != y.weights.size())
      return false;
    for (size_t s = 0; s < x.switches.size(); ++s) {
      const auto &p = x.switches[s].cases, &q = y.switches[s].cases;
      if (p.size() != q.size()) return false;
      for (size_t c = 0; c < p.size(); ++c)
        if (p[c].inner != q[c].inner || p[c].balance != q[c].balance) return false;
    }
    return true;
  };
  if (!shape(a, b) || !shape(a, out)) return false;
  for (size_t s = 0; s < out.switches.size(); ++s) {
    for (size_t c = 0; c < out.switches[s].cases.size(); ++c) {
      Q3BotWeightCase& o = out.switches[s].cases[c];
      if (o.inner >= 0 || !o.balance) continue;
      o.weight = (a.switches[s].cases[c].weight + b.switches[s].cases[c].weight) / 2;
      o.most = std::max(o.most, o.weight);
      o.least = std::min(o.least, o.weight);
    }
  }
  return true;
}

}  // namespace shooters_edge::server
