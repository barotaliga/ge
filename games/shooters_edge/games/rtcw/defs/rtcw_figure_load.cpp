// Loads a character's files through the kit's readers (rtcw_figure_load.hpp).
// voice: agent (a figure's files that do not read: whoever checks the packs reads them in the
// log and the labs; docs/architecture.md § Player text).
//
// ge:summary Loads a Return to Castle Wolfenstein character's skins, models and table
// ge:keywords rtcw figure load skin model mds mdc table
// ge:skill classic morph gen3
// ge:test tests/rtcw_figure_pose_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"

#include <algorithm>

#include <cstdint>
#include <span>
#include <utility>

namespace ge::classic {

namespace {

bool ends_with(std::string_view s, std::string_view end) {
  return s.size() >= end.size() && s.substr(s.size() - end.size()) == end;
}

std::string_view text_of(std::span<const uint8_t> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

bool has_file(const gen3::LodFind& find, const std::string& name) {
  std::vector<uint8_t> store;
  return !find(name, store).empty();
}

// A skin file's text read with its models and scale; false when the files lack it.
bool read_skin(const gen3::LodFind& find, std::string_view path, morph::SkinFile* out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find(std::string(path), store);
  if (bytes.empty()) return false;
  *out = morph::read_skin_file(text_of(bytes), {.models = true});
  return true;
}

// A `.md3` path at every level the files hold, the compressed form first.
bool read_lod(const gen3::LodFind& find, const std::string& path, gen3::LodModel* out,
              std::string* why) {
  std::string error;
  if (gen3::open_lod_model(find, path, *out, error, {.compressed_first = true})) return true;
  *why = error.empty() ? path + ": neither it nor its compressed form is in the packs" : error;
  return false;
}

bool read_body(const gen3::LodFind& find, const std::string& path, morph::BoneModel* out,
               std::string* why) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find(path, store);
  if (bytes.empty()) {
    *why = path + ": not in the packs";
    return false;
  }
  return morph::read_bone_model(bytes, path, out, why);
}

// The skin the opener named for a part (empty: none), into `out`; false when it names one the
// files no longer give.
bool part_skin(const gen3::LodFind& find, const std::string& path, morph::SkinFile* out,
               bool* has) {
  *has = !path.empty();
  return path.empty() || read_skin(find, path, out);
}

// The folders whose figures carry a spinner, named in any case.
bool spins(std::string_view model) {
  const auto same = [model](std::string_view name) {
    if (model.size() != name.size()) return false;
    for (size_t i = 0; i < name.size(); ++i) {
      const char c = model[i];
      if ((c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c) != name[i]) return false;
    }
    return true;
  };
  return same("loper") || same("sealoper");
}

}  // namespace

RtcwFigureLookup rtcw_figure_lookup(const gen3::LodFind& find) {
  RtcwFigureLookup look;
  look.skin = [find](std::string_view path, RtcwSkinView* out) {
    morph::SkinFile skin;
    if (!read_skin(find, path, &skin)) return false;
    out->surfaces = static_cast<int>(skin.pairs.size());
    out->scale = skin.scale;
    out->models.clear();
    for (morph::SkinFile::Hung& hung : skin.models)
      out->models.emplace_back(std::move(hung.kind), std::move(hung.path));
    return true;
  };
  look.model = [find](std::string_view path) {
    const std::string name(path);
    if (ends_with(name, ".md3") && has_file(find, name.substr(0, name.size() - 4) + ".mdc"))
      return true;
    return has_file(find, name);
  };
  return look;
}

bool load_rtcw_figure(const gen3::LodFind& find, std::string_view model, std::string_view skin,
                      std::string_view head_skin, RtcwFigureFallback fallback, RtcwRelease release,
                      RtcwFigure* out, std::string* why) {
  *out = RtcwFigure{};
  out->release = release;
  RtcwFigureFiles& files = out->files;
  if (!open_rtcw_figure(rtcw_figure_lookup(find), model, skin, head_skin, fallback, release, &files,
                        why))
    return false;

  bool has = false;
  if (!part_skin(find, files.legs_skin, &out->legs_skin, &has) ||
      !part_skin(find, files.torso_skin, &out->torso_skin, &has) ||
      !part_skin(find, files.head_skin_path, &out->head.skin, &out->head.has_skin)) {
    *why = files.model + ": a skin the opener chose is no longer in the packs";
    return false;
  }
  if (files.skeletal) {
    if (!read_body(find, files.legs_model, &out->body, why)) return false;
  } else if (!read_lod(find, files.legs_model, &out->legs, why) ||
             !read_lod(find, files.torso_model, &out->torso, why)) {
    return false;
  }
  if (!read_lod(find, files.head_mesh, &out->head.model, why)) return false;

  for (size_t i = 0; i < out->acc.size(); ++i) {
    const RtcwPiece& piece = files.acc[i];
    if (piece.model.empty()) continue;
    RtcwHung& hung = out->acc[i];
    std::string note;
    if (!part_skin(find, piece.skin, &hung.skin, &hung.has_skin)) {
      out->notes.push_back(piece.skin + ": skin gone, accessory left off");
      continue;
    }
    if (!read_lod(find, piece.model, &hung.model, &note)) {
      hung = RtcwHung{};
      out->notes.push_back(note + " (accessory left off)");
    }
  }

  if (spins(files.model)) {
    std::string note, path = "models/players/";
    path.append(files.model).append("/spinner.md3");
    if (!read_lod(find, path, &out->spinner, &note)) {
      out->spinner = gen3::LodModel{};
      out->notes.push_back(note + " (spinner left off)");
    }
  }

  if (!files.anim_table.empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find(files.anim_table, store);
    if (!bytes.empty()) {
      std::string fault;
      if (!read_rtcw_anim_table(text_of(bytes), release, &out->table, &fault)) {
        *why = files.anim_table + ": " + fault;
        return false;
      }
      out->has_table = true;
    }
  }
  if (out->has_table && !files.anim_script.empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find(files.anim_script, store);
    std::string fault;
    if (!bytes.empty() &&
        !read_rtcw_anim_script(text_of(bytes), release, out->table, &out->script, &fault)) {
      out->notes.push_back(files.anim_script + ": " + fault);
      out->script = {};
    }
  }
  return true;
}

namespace {

// `path` cut at its first dot, then `tail` (`.md3` included), as the game names a model's parts.
std::string with_tail(std::string_view path, std::string_view tail) {
  return std::string(path.substr(0, std::min(path.find('.'), path.size()))) + std::string(tail);
}

}  // namespace

bool load_rtcw_weapon(const gen3::LodFind& find, const RtcwWeaponNames& names, bool skeletal_figure,
                      RtcwHeldWeapon* out, std::string* why) {
  *out = RtcwHeldWeapon{};
  std::string unused;
  if (skeletal_figure && !names.skeletal.empty() &&
      read_lod(find, names.skeletal, &out->gun, &unused)) {
    out->gun_path = names.skeletal;
  } else {
    out->gun = gen3::LodModel{};
    if (names.third_person.empty()) {
      *why = "the weapon names no third-person model";
      return false;
    }
    if (!read_lod(find, names.third_person, &out->gun, why)) return false;
    out->gun_path = names.third_person;
  }
  if (!read_lod(find, with_tail(names.third_person, "_flash.md3"), &out->flash, &unused))
    out->flash = gen3::LodModel{};
  if (names.spun_barrel &&
      !read_lod(find, with_tail(names.third_person, "_barrel.md3"), &out->barrel, &unused))
    out->barrel = gen3::LodModel{};
  return true;
}

}  // namespace ge::classic
