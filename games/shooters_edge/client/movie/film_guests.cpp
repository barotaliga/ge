// Other games' casts in a film (film_guests.hpp).
//
// ge:summary Defines add_guest_cast and guest_effect: names prefixed, clips read, landings matched
// ge:keywords film-guests add_guest_cast guest_effect film_word
// ge:skill shooter movie
// ge:test tests/shooters_edge_film_guests_test.cpp
#include "shooters_edge/client/movie/film_guests.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/client/figures/guest_model.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

struct Word {
  std::string_view id, word;
};
constexpr Word kWords[] = {
    {"q1", "quake"}, {"q2", "quake2"}, {"q3", "quake3"}, {"rtcw", "wolfenstein"}};

}  // namespace

std::string_view film_word(std::string_view id) {
  const auto it = std::ranges::find(kWords, id, &Word::id);
  return it != std::end(kWords) ? it->word : id;
}

bool lends_cast(const ClientModule* module) {
  if (module == nullptr || module->film_cast == nullptr) return false;
  FilmCast all;
  module->film_cast(all);
  return all.read == nullptr || all.lend != nullptr;
}

bool add_guest_cast(const ClientModule& module, const SearchPath& files, ReadCast& out) {
  if (!lends_cast(&module)) return false;
  FilmCast all;
  module.film_cast(all);
  std::vector<std::vector<FilmClip>> clips;
  if (all.read != nullptr) {
    all.figures.clear();
    all.lend(files, all.figures, clips);
  }
  const std::string home = module.id;
  const std::string before = std::string(film_word(home)) + ":";
  const size_t had = out.cast.figures.size();
  for (size_t i = 0; i < all.figures.size(); i++) {
    FilmFigure& f = all.figures[i];
    // A monster in the player's own figure: the player is the one a film dresses and arms.
    if (!f.player && std::ranges::any_of(all.figures, [&](const FilmFigure& p) {
          return p.player && p.model == f.model;
        }))
      continue;
    if (i < clips.size()) {
      out.clips.push_back(std::move(clips[i]));
    } else {
      OpenedModel model;
      std::string why;
      if (!open_guest_model(files, guest_model(home, {}, f.model), model, why) ||
          model.form != ge::classic::content::ModelForm::morph)
        continue;
      out.clips.push_back(film_clips(model.morph));
    }
    f.limp =
        (f.player || (module.corpse_marks != nullptr && !module.corpse_marks(f.model).empty())) &&
        std::ranges::any_of(out.clips.back(), [](const FilmClip& c) { return death_clip(c.name); });
    // A lent figure's head is no model of its own here, so its marks find nothing.
    f.face = all.lend == nullptr && module.front_face != nullptr &&
             module.front_face(f.model) != nullptr;
    f.gibs = f.limp || (all.pieces != nullptr && !all.pieces(f, 1).empty());
    f.home = home;
    f.name.insert(0, before);
    out.cast.figures.push_back(std::move(f));
  }
  if (out.cast.figures.size() == had) return false;
  for (FilmShot& s : all.shots) {
    s.home = home;
    s.name.insert(0, before);
    out.cast.shots.push_back(std::move(s));
  }
  for (FilmEffect& e : all.effects) {
    e.home = home;
    e.name.insert(0, before);
    out.cast.effects.push_back(std::move(e));
  }
  out.cast.guests.push_back({.home = home, .pieces = all.pieces});
  return true;
}

const FilmEffect* guest_effect(const FilmCast& cast, const DemoEffect& what) {
  const auto own = [&](std::string_view name) -> const FilmEffect* {
    const FilmEffect* const e = cast.effect(name);
    return e != nullptr && e->home.empty() ? e : nullptr;
  };
  switch (what.kind) {
    case DemoEffectKind::explosion:
      return own("explosion");
    case DemoEffectKind::blood:
      return own("blood");
    case DemoEffectKind::gunshot:
      return own("gunshot");
    case DemoEffectKind::spike:
      return own("sparks");
    case DemoEffectKind::teleport:
      return own("teleport");
    case DemoEffectKind::named:
      return own(what.name == "sq_teleport" ? "teleport"
                 : what.name == "sq_smoke"  ? "smoke"
                                            : "sparks");
    default:
      return nullptr;
  }
}

}  // namespace shooters_edge::client
