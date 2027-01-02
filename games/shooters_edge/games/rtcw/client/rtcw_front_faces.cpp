// Read off each head drawn alone from straight in front, its lips together, in the file's units.
// Their mouths are open already, with teeth behind the lips, so none is cut (`shut`).
//
// ge:summary Return to Castle Wolfenstein's heads' eyes, brows, mouths and chins as marks
// ge:keywords rtcw front-face rtcw_front_face face-marks head film expression
// ge:skill shooter assets movie
// ge:test tests/rtcw_moved_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_front_faces.hpp"

#include <algorithm>
#include <iterator>

namespace shooters_edge::client {

namespace {

constexpr std::string_view kFolder = "models/players/";

constexpr FrontFace kFaces[] = {
    {"bj2/head", 0,
     "face bj2 eyes 1.28 4.3 -1.42 4.3 mouth 1.27 1.52 -1.17 1.52 chin 0.05 0.2 "
     "eye 0.17 0.07 brow 0.2 lip 0.01 shut"},
    {"blackguard/head", 0,
     "face blackguard eyes 1.35 5.12 -1.28 5.12 mouth 0.98 2.27 -1.05 2.27 chin 0 0.95 "
     "eye 0.17 0.08 brow 0.14 lip 0.04 shut"},
    {"deathshead1/head", 0,
     "face deathshead1 eyes 1.5 4.63 -1.38 4.6 mouth 0.99 1.49 -0.99 1.49 chin 0 0.2 "
     "eye 0.17 0.08 brow 0.17 lip 0.045 shut"},
    {"director/head", 0,
     "face director eyes 1.35 5.5 -1.35 5.5 mouth 0.95 2.85 -1.05 2.85 chin 0 1.5 "
     "eye 0.17 0.08 brow 0.35 lip 0.02 shut"},
    {"doc/head2", 0,
     "face doc2 eyes 1.4 3.8 -1.4 3.8 mouth 1.05 1.05 -1.12 1.05 chin 0 -0.3 "
     "eye 0.17 0.08 brow 0.3 lip 0.02 shut"},
    {"drz/head", 0,
     "face drz eyes 1.28 3.9 -1.28 3.9 mouth 0.99 1.03 -1.08 1.03 chin 0 -0.3 "
     "eye 0.18 0.08 brow 0.17 lip 0.03 shut"},
    {"drz/head2", 0,
     "face drz2 eyes 1.4 3.8 -1.4 3.8 mouth 1.05 1.05 -1.12 1.05 chin 0 -0.3 "
     "eye 0.17 0.08 brow 0.3 lip 0.02 shut"},
    {"drz/head3", 0,
     "face drz3 eyes 1.34 4 -1.34 4 mouth 1.03 1.08 -1.14 1.08 chin 0 -0.3 "
     "eye 0.18 0.08 brow 0.22 shut"},
    {"eliteguard/head", 0,
     "face eliteguard eyes 1.14 3.74 -1.25 3.74 mouth 0.95 1.08 -1 1.08 chin 0 0.1 "
     "eye 0.22 0.09 brow 0.25 lip 0.045 shut"},
    {"eliteguard/head2", 0,
     "face eliteguard2 eyes 1.28 3.74 -1.14 3.74 mouth 1 1.08 -0.93 1.08 chin 0 0 "
     "eye 0.2 0.09 brow 0.28 lip 0.02 shut"},
    {"eliteguard/head3", 0,
     "face eliteguard3 eyes 1.2 3.79 -1.28 3.79 mouth 0.95 1.22 -1.01 1.22 chin 0 0 "
     "eye 0.23 0.1 brow 0.26 shut"},
    {"eliteguard/head4", 0,
     "face eliteguard4 eyes 1.18 3.77 -1.3 3.77 mouth 0.84 1.14 -0.96 1.14 chin 0 0 "
     "eye 0.22 0.1 brow 0.19 lip 0.01 shut"},
    {"eva/head", 0,
     "face eva eyes 1.28 3.71 -1.14 3.71 mouth 0.95 1.08 -0.96 1.08 chin 0 0 "
     "eye 0.22 0.1 brow 0.27 lip 0.01 shut"},
    {"hans/head", 0,
     "face hans eyes 1.4 5.02 -1.55 5.02 mouth 1.03 2.2 -1.09 2.2 chin 0 0.9 "
     "eye 0.17 0.07 brow 0.22 lip 0.05 shut"},
    {"helga/head", 0,
     "face helga eyes 1.34 5.31 -1.47 5.31 mouth 0.93 2.55 -1.1 2.55 chin 0 1.2 "
     "eye 0.18 0.08 brow 0.21 lip 0.02 shut"},
    {"higgs/head", 0,
     "face higgs eyes 1.1 4.56 -1.42 4.56 mouth 0.81 1.97 -1.1 1.97 chin 0 0.7 "
     "eye 0.2 0.08 brow 0.22 lip 0.01 shut"},
    {"himmler/head", 0,
     "face himmler eyes 1.34 3.6 -1.28 3.6 mouth 0.9 0.97 -0.87 0.97 chin 0 -0.3 "
     "eye 0.18 0.08 brow 0.3 shut"},
    {"infantryss/head", 0,
     "face infantryss eyes 1.25 3.65 -1.37 3.65 mouth 1.08 0.95 -1.08 0.95 chin 0 -0.4 "
     "eye 0.17 0.07 brow 0.16 shut"},
    {"inge/head", 0,
     "face inge eyes 1.25 3.37 -1.3 3.37 mouth 0.99 0.77 -1.01 0.77 chin 0 -0.4 "
     "eye 0.22 0.1 brow 0.29 lip 0.01 shut"},
    {"inge/head2", 0,
     "face inge2 eyes 1.25 3.43 -1.3 3.43 mouth 1.05 0.73 -1.05 0.73 chin 0 -0.4 "
     "eye 0.22 0.1 brow 0.28 lip 0.03 shut"},
    {"jack/head", 0,
     "face jack eyes 1.18 3.73 -1.34 3.73 mouth 1.07 1.29 -1.1 1.29 chin 0 0 "
     "eye 0.18 0.08 brow 0.25 shut"},
    {"mechanic/head", 0,
     "face mechanic eyes 1.31 5.23 -1.3 5.23 mouth 0.87 2.52 -1.01 2.52 chin 0 1.2 "
     "eye 0.17 0.08 brow 0.17 shut"},
    {"multi/head", 0,
     "face multi eyes 1.28 4.28 -1.34 4.28 mouth 1.27 1.52 -1.17 1.52 chin 0.05 0.2 "
     "eye 0.18 0.08 brow 0.25 lip 0.01 shut"},
    {"multi_axis/head", 0,
     "face multi_axis eyes 1.33 4.28 -1.36 4.28 mouth 1.27 1.52 -1.17 1.52 chin 0.05 0.2 "
     "eye 0.18 0.08 brow 0.19 lip 0.01 shut"},
    {"murphy/head", 0,
     "face murphy eyes 1.2 4.6 -1.22 4.6 mouth 0.87 1.98 -0.99 1.98 chin 0 0.65 "
     "eye 0.18 0.08 brow 0.2 lip 0.01 shut"},
    {"officerss/head", 0,
     "face officerss eyes 1.31 3.72 -1.34 3.72 mouth 1.08 0.95 -1.08 0.95 chin 0 -0.4 "
     "eye 0.17 0.07 brow 0.17 shut"},
    {"partisan/head", 0,
     "face partisan eyes 1.34 4.23 -1.28 4.23 mouth 0.99 1.48 -0.99 1.48 chin 0 0.1 "
     "eye 0.17 0.07 brow 0.16 shut"},
    {"priestess/head", 0,
     "face priestess eyes 1.28 3.38 -1.22 3.38 mouth 0.99 0.78 -0.93 0.78 chin 0 -0.4 "
     "eye 0.2 0.09 brow 0.23 shut"},
    {"trench/head", 0,
     "face trench eyes 1.3 3.69 -1.34 3.69 mouth 1.08 0.95 -1.08 0.95 chin 0 -0.4 "
     "eye 0.18 0.08 brow 0.2 shut"},
    {"zemph/head", 0,
     "face zemph eyes 1.22 3.9 -1.22 3.9 mouth 0.99 1.05 -1.1 1.05 chin 0 -0.3 "
     "eye 0.18 0.08 brow 0.17 lip 0.03 shut"},
};

}  // namespace

const FrontFace* rtcw_front_face(std::string_view model) {
  if (model.starts_with(kFolder)) model.remove_prefix(kFolder.size());
  if (model.ends_with(".mdc") || model.ends_with(".md3")) model.remove_suffix(4);
  const auto it = std::ranges::find(kFaces, model, &FrontFace::model);
  return it != std::end(kFaces) ? it : nullptr;
}

bool rtcw_has_front_face(std::string_view folder) {
  return std::ranges::any_of(
      kFaces, [&](const FrontFace& f) { return f.model.substr(0, f.model.find('/')) == folder; });
}

}  // namespace shooters_edge::client
