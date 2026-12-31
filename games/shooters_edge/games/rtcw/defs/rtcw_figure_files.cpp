// Opens a character's skins and models (rtcw_figure_files.hpp).
//
// ge:summary Opens Return to Castle Wolfenstein's character files in the game's order
// ge:keywords rtcw figure character skin md3-part skeletal accessory playerscale gibs fallback
// ge:skill classic morph
// ge:test tests/rtcw_figure_files_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_figure_files.hpp"

#include <cstdio>
#include <cstdlib>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

namespace ge::classic {

namespace {

using rtcw_anim::same;

constexpr size_t kLongestPath = 63;  // a path's bytes, past which it is cut
constexpr int kGibModels = 16;
constexpr int kScriptParts = 8;

std::string path(std::string s) {
  if (s.size() > kLongestPath) s.resize(kLongestPath);
  return s;
}

std::string under(std::string_view model, std::string_view rest) {
  return path("models/players/" + std::string(model) + "/" + std::string(rest));
}

bool contains(std::string_view s, std::string_view part) {
  return s.find(part) != std::string_view::npos;
}

// The scale passes through text as two decimals and is read back.
float two_decimals(float v) {
  char text[64];
  std::snprintf(text, sizeof text, "%.2f", static_cast<double>(v));
  return static_cast<float>(std::strtod(text, nullptr));
}

class Opener {
 public:
  Opener(const RtcwFigureLookup& look, RtcwFigureFiles* out) : look_(look), out_(*out) {}

  // A skin by path: registered, its view in `view`.
  bool skin(const std::string& p, RtcwSkinView* view) {
    *view = {};
    return look_.skin && look_.skin(p, view) && rtcw_skin_registers(p, *view);
  }
  bool model(const std::string& p) { return look_.model && look_.model(p); }

  // An accessory named by a skin's value.
  RtcwPiece piece(std::string_view model_name, const std::string& value) {
    RtcwPiece got;
    const std::string dir = path("models/players/" + std::string(model_name));
    std::string file;
    if (!contains(value, ".md3")) {
      const std::string skin_path = path(dir + "/" + value + ".skin");
      RtcwSkinView view;
      const std::string* part = nullptr;
      if (skin(skin_path, &view)) {
        got.skin = skin_path;
        part = rtcw_skin_model(view, "md3_part");
      }
      file = part ? path(dir + "/acc/" + *part) : path(dir + "/" + value + ".md3");
    } else {
      file = path(dir + "/" + value);
    }
    if (model(file)) got.model = file;
    return got;
  }

  bool head(std::string_view model_name, std::string_view head_skin) {
    const std::string skin_path = under(model_name, "head_" + std::string(head_skin) + ".skin");
    RtcwSkinView view;
    if (!skin(skin_path, &view)) return false;
    out_.head_skin_path = skin_path;
    const std::string* part = rtcw_skin_model(view, "md3_part");
    const std::string mesh = part ? under(model_name, *part) : under(model_name, "head.md3");
    if (!model(mesh)) return false;
    out_.head_mesh = mesh;
    out_.head_model = std::string(model_name);
    out_.head_skin = std::string(head_skin);
    if (const std::string* hat = rtcw_skin_model(view, "md3_hat")) {
      out_.acc[static_cast<int>(RtcwAcc::kHat)] = piece(model_name, *hat);
    }
    static constexpr std::string_view kMouths[] = {"md3_hat2", "md3_hat3"};
    for (int i = 0; i < 2; ++i) {
      if (const std::string* mouth = rtcw_skin_model(view, kMouths[i])) {
        out_.acc[static_cast<int>(RtcwAcc::kMouth2) + i] = piece(model_name, *mouth);
      }
    }
    return true;
  }

  bool body(std::string_view model_name, std::string_view skin_name) {
    RtcwSkinView legs, torso;
    const std::string body_skin = under(model_name, "body_" + std::string(skin_name) + ".skin");
    if (skin(body_skin, &legs)) {
      torso = legs;
      out_.legs_skin = out_.torso_skin = body_skin;
    } else {
      const std::string lower = under(model_name, "lower_" + std::string(skin_name) + ".skin");
      const std::string upper = under(model_name, "upper_" + std::string(skin_name) + ".skin");
      const bool has_lower = skin(lower, &legs);
      const bool has_upper = skin(upper, &torso);
      if (!has_lower || !has_upper) return false;
      out_.legs_skin = lower;
      out_.torso_skin = upper;
    }

    if (const std::string* part = rtcw_skin_model(legs, "md3_part")) {
      out_.legs_model = under(model_name, *part);
      if (!model(out_.legs_model)) out_.legs_model.clear();
    } else if (model(under(model_name, "body.mds"))) {
      out_.skeletal = true;
      out_.legs_model = out_.torso_model = under(model_name, "body.mds");
    } else {
      out_.legs_model = under(model_name, "lower.md3");
      if (!model(out_.legs_model)) out_.legs_model.clear();
    }
    if (!out_.skeletal) {
      if (out_.legs_model.empty()) return false;
      const std::string* part = rtcw_skin_model(torso, "md3_part");
      out_.torso_model = part ? under(model_name, *part) : under(model_name, "upper.md3");
      if (!model(out_.torso_model)) {
        out_.torso_model.clear();
        return false;
      }
    }

    const float scale = two_decimals(legs.scale);
    out_.scale = {scale, scale, scale};

    struct Slot {
      const RtcwSkinView* skin;
      std::string_view key;
      RtcwAcc acc;
    };
    const Slot slots[] = {
        {&legs, "md3_beltr", RtcwAcc::kBeltLeft}, {&legs, "md3_beltl", RtcwAcc::kBeltRight},
        {&torso, "md3_belt", RtcwAcc::kBelt},     {&torso, "md3_back", RtcwAcc::kBack},
        {&torso, "md3_weapon", RtcwAcc::kWeapon}, {&torso, "md3_weapon2", RtcwAcc::kWeapon2},
    };
    for (const Slot& s : slots) {
      if (const std::string* value = rtcw_skin_model(*s.skin, s.key)) {
        out_.acc[static_cast<int>(s.acc)] = piece(model_name, *value);
      }
    }
    for (int i = 0; i < kScriptParts; ++i) {
      const std::string key = "md3_animscript" + std::to_string(i);
      if (const std::string* value = rtcw_skin_model(torso, key)) {
        out_.script_part = piece(model_name, *value);
      }
    }
    out_.model = std::string(model_name);
    out_.skin = std::string(skin_name);
    return true;
  }

 private:
  const RtcwFigureLookup& look_;
  RtcwFigureFiles& out_;
};

}  // namespace

std::string_view rtcw_default_model(RtcwRelease release) {
  return release == RtcwRelease::kMulti ? "multi" : "bj2";
}

bool rtcw_skin_registers(std::string_view p, const RtcwSkinView& view) {
  return view.surfaces > 0 || (contains(p, "loper") && contains(p, "upper"));
}

const std::string* rtcw_skin_model(const RtcwSkinView& view, std::string_view key) {
  for (const auto& [name, value] : view.models) {
    if (same(name, key)) return &value;
  }
  return nullptr;
}

bool open_rtcw_figure(const RtcwFigureLookup& look, std::string_view model, std::string_view skin,
                      std::string_view head_skin, RtcwFigureFallback fallback, RtcwRelease release,
                      RtcwFigureFiles* out, std::string* why) {
  *out = {};
  Opener open(look, out);
  const std::string_view fallback_model = rtcw_default_model(release);
  const auto fail = [&](std::string_view what, std::string_view m, std::string_view s) {
    if (why) {
      *why = std::string(what) + " '" + std::string(m) + "/" + std::string(s) +
             "' would not open, nor the fallbacks before it; check the character's skins and "
             "models under models/players/";
    }
    return false;
  };

  bool head_failed = false;
  if (!open.head(model, head_skin) && !open.head(model, "default")) head_failed = true;

  if (head_failed || !open.body(model, skin)) {
    switch (fallback) {
      case RtcwFigureFallback::kTeam:
        if (!open.body(fallback_model, skin)) return fail("body", fallback_model, skin);
        break;
      case RtcwFigureFallback::kSinglePlayer:
        if (!head_failed) {
          if (!open.body(model, "default")) return fail("body", model, "default");
          break;
        }
        [[fallthrough]];
      case RtcwFigureFallback::kOther:
        if (!open.body(fallback_model, "default")) return fail("body", fallback_model, "default");
        if (!open.head(fallback_model, "default")) return fail("head", fallback_model, "default");
        break;
    }
  }

  out->anim_table = under(model, "wolfanim.cfg");
  out->anim_script = under(model, "wolfanim.script");
  out->gibs = under(model, "gibs.cfg");
  return true;
}

std::vector<std::string> rtcw_gib_models(std::string_view text) {
  std::vector<std::string> models;
  rtcw_anim::Words words(text);
  for (int i = 0; i < kGibModels; ++i) {
    const std::string_view w = words.word();
    if (w.empty() && !words.quoted()) break;
    models.emplace_back(w);
  }
  return models;
}

}  // namespace ge::classic
