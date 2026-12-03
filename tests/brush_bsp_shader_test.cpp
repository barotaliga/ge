// THE BRUSH WORLD'S SHADER, CUT BY LOOK (genres/brush/app/bsp.wgsl, bsp_draw.hpp's
// `world_entries`): every pipeline of the world is compiled from an entry point that reaches only
// its own look's code, so the source a GPU's compiler is handed for one look holds nothing of
// another, and a look added to the shader grows no other look's pipeline. The shader compiler
// emits what an entry reaches and no more, so the walk here (the call graph of the embedded text,
// from each entry) is what each pipeline is made of. Held: every entry exists and its two stages
// pass the same values; no look reaches another's functions; the lit frame reaches no lightmap,
// rebake or weather code; no pipeline is cut by a constant (a constant leaves the folded code in
// the source); and each entry stays inside its budget of bytes.
//
// ge:summary Tests that each of the brush world's pipelines reaches only its own look's shader code
// ge:keywords test brush bsp shader wgsl entry-point call-graph reach look budget world_entries
// ge:keywords world_shader override pipeline-variant
// ge:skill brush testing
#include <cctype>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// A function of the shader: what stands between its name and its body, and its body.
struct Function {
  std::string_view head;
  std::string_view body;
};

// Every function of `text` by name.
std::map<std::string, Function, std::less<>> functions_of(std::string_view text) {
  std::map<std::string, Function, std::less<>> out;
  size_t at = 0;
  while ((at = text.find("fn ", at)) != std::string_view::npos) {
    if (at > 0 && word_char(text[at - 1])) {
      at += 3;
      continue;
    }
    size_t name = at + 3;
    size_t end = name;
    while (end < text.size() && word_char(text[end])) ++end;
    const size_t open = text.find('{', end);
    if (open == std::string_view::npos) break;
    size_t close = open;
    for (int depth = 0; close < text.size(); ++close) {
      if (text[close] == '{') ++depth;
      if (text[close] == '}' && --depth == 0) break;
    }
    out[std::string(text.substr(name, end - name))] = {text.substr(end, open - end),
                                                       text.substr(open, close + 1 - open)};
    at = close;
  }
  return out;
}

// The functions `from` reaches, itself among them.
std::set<std::string, std::less<>> reached(const std::map<std::string, Function, std::less<>>& all,
                                           std::string_view from) {
  std::set<std::string, std::less<>> seen;
  std::vector<std::string> todo{std::string(from)};
  while (!todo.empty()) {
    const std::string name = std::move(todo.back());
    todo.pop_back();
    const auto f = all.find(name);
    if (f == all.end() || !seen.insert(name).second) continue;
    const std::string_view body = f->second.body;
    for (size_t i = 0; i < body.size();) {
      if (!word_char(body[i])) {
        ++i;
        continue;
      }
      size_t end = i;
      while (end < body.size() && word_char(body[end])) ++end;
      size_t next = end;
      while (next < body.size() && body[next] == ' ') ++next;
      if (next < body.size() && body[next] == '(') todo.emplace_back(body.substr(i, end - i));
      i = end;
    }
  }
  return seen;
}

size_t bytes_of(const std::map<std::string, Function, std::less<>>& all,
                const std::set<std::string, std::less<>>& names) {
  size_t n = 0;
  for (const std::string& name : names) n += all.find(name)->second.body.size();
  return n;
}

// The word after `mark` in `head`, e.g. the type after "->" or after the parameter's ':'.
std::string word_after(std::string_view head, std::string_view mark) {
  size_t at = head.rfind(mark);
  if (at == std::string_view::npos) return {};
  at += mark.size();
  while (at < head.size() && head[at] == ' ') ++at;
  size_t end = at;
  while (end < head.size() && word_char(head[end])) ++end;
  return std::string(head.substr(at, end - at));
}

// The code of one look alone: what no pipeline of another look may reach.
const std::set<std::string_view> kSoftOnly = {
    "shade_soft", "soft_blend", "soft_blends", "soft_display_blended", "soft_index",
    "soft_knots", "soft_luxel", "soft_mip",    "soft_ripple",          "soft_ripple_at",
    "soft_scale", "soft_sky",   "soft_span",   "soft_texel",           "soft_frag"};
// (`gl_texel` is not here: the sky every look draws filters through it.)
const std::set<std::string_view> kGlOnly = {"shade_gl", "gl_filtered", "gl_ripple", "gl_frag"};
const std::set<std::string_view> kModernOnly = {
    "shade_lit",      "shade_modern",  "modern_face",   "modern_frag",     "real_time",
    "rebaked",        "lightmapped",   "weathered",     "unweathered",     "teleport",
    "parallax",       "surf_bilinear", "relief_normal", "room_in_face",    "area_fog",
    "area_fogged",    "ggx",           "soft_shadow",   "lightmap_shadow", "capsule_one",
    "sun_casters_lit"};
// What the lit frame leaves out of the modern look: the lightmaps', the rebake's and the weather's.
const std::set<std::string_view> kNotLit = {
    "shade_modern", "rebaked",           "lightmapped",   "weathered",      "ripples",
    "fall_reach",   "directional_scale", "relief_normal", "lightmap_shadow"};

const std::set<std::string_view>& own_of(ba::WorldLook look) {
  if (look == ba::WorldLook::soft) return kSoftOnly;
  if (look == ba::WorldLook::gl) return kGlOnly;
  return kModernOnly;
}

TEST(every_pipeline_has_its_two_entries_and_they_pass_the_same_values) {
  const auto all = functions_of(ba::world_shader());
  CHECK(ba::world_entries().size() == size_t(7));
  for (const ba::WorldEntry& e : ba::world_entries()) {
    const auto vs = all.find(std::string_view(e.vertex));
    const auto fs = all.find(std::string_view(e.fragment));
    CHECK_MSG(vs != all.end(), e.vertex);
    CHECK_MSG(fs != all.end(), e.fragment);
    if (vs == all.end() || fs == all.end()) continue;
    // What the vertex stage writes is the struct the fragment stage reads: no value is written
    // for a pipeline that drops it.
    const std::string wrote = word_after(vs->second.head, "->");
    const std::string read = word_after(fs->second.head, ":");
    CHECK_MSG(!wrote.empty() && wrote == read, e.label);
  }
}

TEST(a_look_s_pipeline_reaches_no_other_look_s_code) {
  const auto all = functions_of(ba::world_shader());
  for (const std::set<std::string_view>* set : {&kSoftOnly, &kGlOnly, &kModernOnly}) {
    for (std::string_view name : *set) CHECK_MSG(all.contains(name), std::string(name).c_str());
  }
  for (const ba::WorldEntry& e : ba::world_entries()) {
    for (const char* entry : {e.vertex, e.fragment}) {
      const auto got = reached(all, entry);
      for (const std::set<std::string_view>* other : {&kSoftOnly, &kGlOnly, &kModernOnly}) {
        if (other == &own_of(e.look)) continue;
        for (std::string_view name : *other) {
          CHECK_MSG(!got.contains(name),
                    (std::string(entry) + " reaches " + std::string(name)).c_str());
        }
      }
    }
  }
}

TEST(each_look_reaches_its_own_code) {
  // The lists above name live code: a look that stopped reaching its own would pass the test
  // before this one for nothing.
  const auto all = functions_of(ba::world_shader());
  CHECK(reached(all, "fs_soft").contains("soft_texel"));
  CHECK(reached(all, "fs_over_soft").contains("soft_blend"));
  CHECK(reached(all, "fs_gl").contains("gl_filtered"));
  CHECK(reached(all, "vs_gl").contains("gl_ripple"));
  CHECK(reached(all, "fs_modern").contains("weathered"));
  CHECK(reached(all, "fs_modern").contains("real_time"));
  CHECK(reached(all, "fs_lit").contains("real_time"));
}

TEST(the_lit_frame_reaches_no_lightmap_rebake_or_weather_code) {
  const auto all = functions_of(ba::world_shader());
  const auto got = reached(all, "fs_lit");
  for (std::string_view name : kNotLit) {
    CHECK_MSG(all.contains(name), std::string(name).c_str());
    CHECK_MSG(!got.contains(name), ("fs_lit reaches " + std::string(name)).c_str());
  }
}

TEST(no_pipeline_is_cut_by_a_constant) {
  // An override folds its branches but leaves them in the source the GPU's compiler gets, and the
  // folded copy is new code to that compiler: a look is an entry point, never a constant.
  const std::string_view text = ba::world_shader();
  size_t at = 0;
  while ((at = text.find("override", at)) != std::string_view::npos) {
    const bool word = (at == 0 || !word_char(text[at - 1])) &&
                      (at + 8 >= text.size() || !word_char(text[at + 8]));
    CHECK_MSG(!word, "bsp.wgsl declares an override");
    at += 8;
  }
}

TEST(each_entry_stays_inside_its_budget) {
  // The bytes of the functions an entry reaches (the embedded text: no comments, no indents), a
  // sixth of headroom over what each measured when the shader was cut. Past it: the look grew;
  // see that the growth is the look's own, then move its line.
  struct Budget {
    const char* entry;
    size_t bytes;
  };
  const Budget budgets[] = {
      {"vs_modern", 1850},  {"vs_gl", 2150},           {"vs_soft", 1950}, {"fs_lit", 34900},
      {"fs_modern", 45900}, {"fs_over_modern", 46300}, {"fs_gl", 14800},  {"fs_over_gl", 15600},
      {"fs_soft", 18500},   {"fs_over_soft", 20100},
  };
  const auto all = functions_of(ba::world_shader());
  for (const Budget& b : budgets) {
    const size_t got = bytes_of(all, reached(all, b.entry));
    CHECK_MSG(got <= b.bytes, (std::string(b.entry) + " reaches " + std::to_string(got) +
                               " bytes, its budget is " + std::to_string(b.bytes))
                                  .c_str());
  }
  // The classic looks are a fraction of the modern one: what the cut is for.
  const size_t modern = bytes_of(all, reached(all, "fs_modern"));
  CHECK(bytes_of(all, reached(all, "fs_gl")) * 2 < modern);
  CHECK(bytes_of(all, reached(all, "fs_soft")) * 2 < modern);
}

}  // namespace
