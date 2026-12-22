// The contents bits and surface flags the games of this generation share (gen3/contents.hpp) are
// what a material script's words give a surface, and the words no game's rules read still set
// their own bit, so a map keeps them.
//
// ge:summary Test: a material script's surface words give the kit's contents and surface bits
// ge:keywords test contents surface-flags surfaceparm slick ladder nodraw detail structural
// ge:keywords cluster-portal nomarks metalsteps
// ge:skill gen3 brush testing
#include "gen3/contents.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "brush/material.hpp"
#include "check.hpp"

namespace gb = ge::brush;
namespace gn = ge::gen3;

TEST(each_surface_word_gives_its_bit_and_no_other) {
  struct Word {
    const char* word;
    int32_t surface = 0;
    uint32_t contents = 0;
  };
  const Word table[] = {
      {"nodamage", gn::kSurfNoDamage},
      {"slick", gn::kSurfSlick},
      {"sky", gn::kSurfSky},
      {"ladder", gn::kSurfLadder},
      {"noimpact", gn::kSurfNoImpact},
      {"nomarks", gn::kSurfNoMarks},
      {"metalsteps", gn::kSurfMetalSteps},
      {"nosteps", gn::kSurfNoSteps},
      {"nodraw", 0x80},
      {"hint", 0x100},
      {"nolightmap", 0x400},
      {"pointlight", 0x800},
      {"nonsolid", 0x4000},
      {"lightfilter", 0x8000},
      {"alphashadow", 0x10000},
      {"nodlight", 0x20000},
      {"lava", 0, gn::kContentsLava},
      {"slime", 0, gn::kContentsSlime},
      {"water", 0, gn::kContentsWater},
      {"fog", 0, gn::kContentsFog},
      {"playerclip", 0, gn::kContentsPlayerClip},
      {"monsterclip", 0, gn::kContentsMonsterClip},
      {"clusterportal", 0, 0x100000},
      {"origin", 0, 0x1000000},
      {"detail", 0, 0x8000000},
      {"structural", 0, 0x10000000},
      {"trans", 0, 0x20000000},
      {"nodrop", 0, gn::kContentsNoDrop},
  };
  std::string script;
  for (const Word& w : table)
    script.append("w/")
        .append(w.word)
        .append("\n{\nsurfaceparm ")
        .append(w.word)
        .append("\n{\nmap w/a.tga\n}\n}\n");
  const std::vector<gb::ScriptFile> files = {{"scripts/words.shader", script}};
  const gb::MaterialBook book = gb::read_materials(files, {}, {});
  for (const Word& w : table) {
    const gb::Material* m = book.find("w/" + std::string(w.word));
    CHECK_MSG(m != nullptr, w.word);
    if (m == nullptr) continue;
    CHECK_MSG(uint32_t(m->surface_flags) == uint32_t(w.surface), w.word);
    CHECK_MSG(uint32_t(m->contents) == w.contents, w.word);
  }
}
