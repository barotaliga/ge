// Text with colour codes drawn as runs (marked_text.hpp).
//
// ge:summary Measures, fits and draws text with colour codes as runs
// ge:keywords ui marked-text colour-codes runs
// ge:skill ui
// ge:test tests/ui_marked_text_test.cpp
#include "ui/marked_text.hpp"

#include <algorithm>

namespace ge::ui {

namespace con = ge::console;

Color tint_ink(const con::Tint& tint, Color own) {
  if (tint.own) return own;
  return {static_cast<float>(tint.r) / 255.0f, static_cast<float>(tint.g) / 255.0f,
          static_cast<float>(tint.b) / 255.0f, own.a};
}

float marked_advance(const Font& f, float size, std::string_view text,
                     const con::CodeRules& rules) {
  float w = 0;
  con::MarkupScan scan(text, rules);
  for (con::MarkedRun run; scan.next(run);) w += f.advance(run.text, size);
  return w;
}

size_t marked_fit(const Font& f, float size, std::string_view text, float width,
                  const con::CodeRules& rules) {
  float used = 0;
  con::MarkupScan scan(text, rules);
  for (con::MarkedRun run; scan.next(run);) {
    const size_t n = f.fit(run.text, size, std::max(0.0f, width - used));
    const auto at = static_cast<size_t>(run.text.data() - text.data());
    if (n < run.text.size()) return at + n;
    used += f.advance(run.text, size);
  }
  return text.size();
}

float draw_marked(DrawList& list, const Font& font, float size, float x, float baseline,
                  std::string_view text, Color own, const con::CodeRules& rules, con::Tint start) {
  const float x0 = x;
  con::MarkupScan scan(text, rules, start);
  for (con::MarkedRun run; scan.next(run);)
    x += list.text(font, size, x, baseline, run.text, tint_ink(run.tint, own));
  return x - x0;
}

}  // namespace ge::ui
