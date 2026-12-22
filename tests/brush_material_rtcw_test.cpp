// tests/brush_material_rtcw_test.cpp: material scripts read by the second third-family
// generation's rules (MaterialRules::rtcw_single and rtcw_multi): which word a name finds in the
// index (the first recorded, then the latest), a winner with no block refused, brace faults that
// hide nothing, the general and stage words the rules add, a game's own surface words.
//
// ge:summary Tests for the material reader's second rule set: the index lookup and the added words
// ge:keywords test brush material shader script read_materials material_rules rtcw index
// ge:keywords nofog fogvars skyfogvars waterfogvars sunshader map16 mapcomp normalzfade swap
// ge:skill brush testing
#include <string>
#include <vector>

#include "brush/material.hpp"
#include "check.hpp"

namespace {

namespace gb = ge::brush;

gb::MaterialOptions rules(gb::MaterialRules r) {
  gb::MaterialOptions o;
  o.rules = r;
  return o;
}
const gb::MaterialOptions kSingle = rules(gb::MaterialRules::rtcw_single);
const gb::MaterialOptions kMulti = rules(gb::MaterialRules::rtcw_multi);

gb::MaterialBook book_of(const std::string& text, const gb::MaterialOptions& options) {
  const std::vector<gb::ScriptFile> scripts = {{"scripts/t.shader", text}};
  return gb::read_materials(scripts, {}, options);
}

// The one material `words` define under the name "m".
gb::Material material_of(const std::string& words, const gb::MaterialOptions& options) {
  const gb::MaterialBook book = book_of("m\n{\n" + words + "\n}\n", options);
  const gb::Material* m = book.find("m");
  CHECK(m != nullptr);
  return m != nullptr ? *m : gb::Material{};
}

bool has_note(const gb::Material& m, const std::string& part) {
  for (const std::string& note : m.notes)
    if (note.find(part) != std::string::npos) return true;
  return false;
}

gb::PictureKind first_picture(const gb::Material* m) {
  if (m == nullptr || m->stages.empty() || m->stages[0].layers[0].frames.empty())
    return gb::PictureKind::stand_in;
  return m->stages[0].layers[0].frames[0].kind;
}
gb::PictureKind first_picture(const gb::Material& m) { return first_picture(&m); }

TEST(the_first_word_of_a_bucket_wins_else_the_latest) {
  // Two copies of `x`, the first drawn white, the second by the lightmap. Alone in their bucket,
  // the earliest copy is its first word and wins.
  const std::string copies = "x\n{\n{\nmap $whiteimage\n}\n}\nx\n{\n{\nmap $lightmap\n}\n}\n";
  const gb::MaterialBook alone = book_of(copies, kSingle);
  CHECK(first_picture(alone.find("x")) == gb::PictureKind::white);
  CHECK(alone.definitions == 2 && alone.shadowed == 1);
  // `x.tga` counts as `x` for the bucket (the sum stops at the dot) but is not the name: read
  // first, it heads the bucket, and the latest copy wins.
  const gb::MaterialBook headed =
      book_of("first\n{\nqer_editorimage x.tga\n{\nmap $whiteimage\n}\n}\n" + copies, kSingle);
  CHECK(first_picture(headed.find("x")) == gb::PictureKind::lightmap);
  // The first rules take the first copy either way.
  const gb::MaterialBook first =
      book_of("first\n{\nqer_editorimage x.tga\n{\nmap $whiteimage\n}\n}\n" + copies, {});
  CHECK(first_picture(first.find("x")) == gb::PictureKind::white);
}

TEST(a_winning_word_with_no_block_is_refused) {
  // The sky's near pictures are named before the definition of the same name: that word wins
  // and is not followed by `{`.
  const gb::MaterialBook book = book_of(
      "sky1\n{\nskyparms - 128 textures/env/n\nnopicmip\n{\nmap $whiteimage\n}\n}\n"
      "textures/env/n\n{\n{\nmap $whiteimage\n}\n}\n",
      kSingle);
  const gb::Material* n = book.find("textures/env/n");
  CHECK(n != nullptr && n->refused());
  if (n != nullptr) CHECK(n->fault.find("expected '{'") != std::string::npos);
  // A path the index holds that no definition carries is refused the same way.
  const gb::MaterialBook named = book_of("sky1\n{\nskyparms env/far 128 -\n}\n", kSingle);
  const gb::Material* far = named.find("env/far");
  CHECK(far != nullptr && far->refused());
  CHECK(named.definitions == 1);
}

TEST(a_brace_fault_hides_no_later_name) {
  // `bad`'s stage closes only in a comment: its own closing brace closes the stage, it reads
  // `good` as a general word and is refused, and `good` is still found. The first rules' walk
  // loses `good` inside `bad`'s block.
  const std::string broken =
      "bad\n{\nqer_editorimage x.tga\n{\nmap $whiteimage\n// }\n}\n"
      "good\n{\n{\nmap $lightmap\n}\n}\n";
  const gb::MaterialBook wolf = book_of(broken, kSingle);
  const gb::Material* bad = wolf.find("bad");
  CHECK(bad != nullptr && bad->refused());
  const gb::Material* good = wolf.find("good");
  CHECK(good != nullptr && good->scripted && first_picture(good) == gb::PictureKind::lightmap);
  CHECK(book_of(broken, {}).find("good") == nullptr);
}

TEST(a_name_written_with_backslashes_is_found_as_it_is_written) {
  const std::string text =
      "a\\b\\c\n{\n{\nmap $whiteimage\n}\n}\na/b/d\n{\n{\nmap $lightmap\n}\n}\n";
  for (const gb::MaterialOptions& o : {kSingle, kMulti}) {
    const gb::MaterialBook book = book_of(text, o);
    CHECK(first_picture(book.find("a\\b\\C.tga")) == gb::PictureKind::white);
    CHECK(first_picture(book.find("A/b/d")) == gb::PictureKind::lightmap);
    CHECK(book.find("a/b/c") == nullptr && book.find("a\\b\\d") == nullptr);
    CHECK(book.definitions == 2 && book.unreachable == 0);
  }
  // Both ways of writing one path share a bucket and stay two materials.
  const gb::MaterialBook both =
      book_of("a\\b\n{\n{\nmap $whiteimage\n}\n}\na/b\n{\n{\nmap $lightmap\n}\n}\n", kSingle);
  CHECK(first_picture(both.find("a\\b")) == gb::PictureKind::white);
  CHECK(first_picture(both.find("a/b")) == gb::PictureKind::lightmap);
}

TEST(fog_words_set_the_map_and_the_stages) {
  // `nofog` draws the stages unfogged but those that say `fog on`; any other word is off.
  const gb::Material m = material_of(
      "nofog\n{\nmap $whiteimage\nfog on\n}\n{\nmap $lightmap\nfog maybe\n}\n", kSingle);
  CHECK(m.scripted && m.no_fog && m.stages.size() == 2);
  if (m.stages.size() == 2) CHECK(m.stages[0].fog_on && !m.stages[1].fog_on);
  // The map's fog: from 1 a far distance in single player, above 1 in multiplayer.
  const std::string one = "fogvars ( 0.5 0.25 1 ) 1\n{\nmap $whiteimage\n}";
  const gb::Material single = material_of(one, kSingle), multi = material_of(one, kMulti);
  CHECK(single.map_fog.set && single.map_fog.linear && single.map_fog.colour[1] == 0.25f);
  CHECK(multi.map_fog.set && !multi.map_fog.linear && multi.map_fog.value == 1.0f);
  // The fog under water: 0 is none; the sky's: a density above 1 is set aside with a note.
  const gb::Material water = material_of(
      "waterfogvars ( 1 1 1 ) 0\nskyfogvars ( 1 1 1 ) 2\n{\nmap $whiteimage\n}", kSingle);
  CHECK(!water.water_fog.set && !water.sky_fog.set && has_note(water, "density is above 1"));
  const gb::Material sky = material_of(
      "skyfogvars ( 0 0 1 ) 0.5\nwaterfogvars ( 0 1 0 ) 300\n{\nmap $whiteimage\n}", kMulti);
  CHECK(sky.sky_fog.set && sky.sky_fog.value == 0.5f && !sky.sky_fog.linear);
  CHECK(sky.water_fog.set && sky.water_fog.linear && sky.water_fog.value == 300.0f);
}

TEST(the_suns_material_the_light_grid_and_compression) {
  const gb::Material m = material_of(
      "sunshader textures/sun/s1\nlightgridmulamb 2\nlightgridmuldir 0\nnocompress\n"
      "{\nmap $whiteimage\n}",
      kMulti);
  CHECK(m.scripted && m.sun_material == "textures/sun/s1");
  CHECK(m.light_grid_ambient == 2.0f && m.light_grid_directed == 0.0f);
  CHECK(m.compress == gb::Compress::never);
  CHECK(material_of("allowcompress\n{\nmap $whiteimage\n}", kSingle).compress ==
        gb::Compress::allow);
  CHECK(has_note(material_of("sunshader\n{\nmap $whiteimage\n}", kSingle), "names no material"));
}

TEST(each_program_takes_its_own_words) {
  // `picmip2` is single player's, `nomipmap` multiplayer's; the other refuses the material, and
  // so do the first rules for every added word.
  const gb::Material picmip2 = material_of("picmip2\n{\nmap $whiteimage\n}", kSingle);
  CHECK(picmip2.scripted && picmip2.picmip2);
  CHECK(material_of("picmip2\n{\nmap $whiteimage\n}", kMulti).refused());
  const gb::Material nomip = material_of("nomipmap\n{\nmap $whiteimage\n}", kMulti);
  CHECK(nomip.scripted && nomip.no_mipmaps);
  CHECK(material_of("nomipmap\n{\nmap $whiteimage\n}", kSingle).refused());
  CHECK(material_of("nofog\n{\nmap $whiteimage\n}", {}).refused());
  CHECK(material_of("{\nmap $whiteimage\nfog on\n}", {}).refused());
  // Words neither program takes.
  for (const char* word : {"cloudparms", "lightning", "sky", "fogonly"})
    CHECK(material_of(std::string(word) + "\n{\nmap $whiteimage\n}", kSingle).refused());
}

TEST(maps_chosen_by_colour_depth_and_compression) {
  // At 32 bits `map32` is the picture and `map16` is set aside; at 16 the other way round.
  const std::string both = "{\nmap16 $lightmap\nmap32 $whiteimage\n}";
  CHECK(first_picture(material_of(both, kSingle)) == gb::PictureKind::white);
  gb::MaterialOptions sixteen = kSingle;
  sixteen.colour_bits = 16;
  CHECK(first_picture(material_of(both, sixteen)) == gb::PictureKind::lightmap);
  // `mapcomp` only with compression offered and asked for; `mapnocomp` only when not offered.
  const std::string comp = "{\nmapcomp $lightmap\nmapnocomp $whiteimage\n}";
  CHECK(first_picture(material_of(comp, kSingle)) == gb::PictureKind::white);
  gb::MaterialOptions offered = kSingle;
  offered.compression_offered = true;
  offered.compressed_textures = 1;
  CHECK(first_picture(material_of(comp, offered)) == gb::PictureKind::lightmap);
  // Offered but not asked for: neither is taken, and the stage has no picture.
  offered.compressed_textures = 0;
  const gb::Material none = material_of(comp + "\n{\nmap $whiteimage\n}", offered);
  CHECK(none.scripted && !none.stages.empty() && !none.stages[0].active);
  // The animated forms by the same rules.
  const gb::Material anim =
      material_of("{\nanimmapcomp 5 a.tga b.tga\nanimmapnocomp 10 $whiteimage c.tga\n}", kMulti);
  CHECK(anim.scripted && !anim.stages.empty());
  if (!anim.stages.empty()) CHECK(anim.stages[0].layers[0].frames_per_second == 10.0f);
}

TEST(the_renderers_own_pictures) {
  CHECK(first_picture(material_of("{\nmap $dlight\n}", kSingle)) == gb::PictureKind::dynamic_light);
  CHECK(first_picture(material_of("{\nmap *white\n}", kMulti)) == gb::PictureKind::white);
}

TEST(fade_by_the_normal_fire_rise_coordinates_and_the_swap) {
  const gb::Material plain = material_of("{\nmap $whiteimage\nalphaGen normalzfade\n}", kSingle);
  CHECK(!plain.stages.empty());
  if (!plain.stages.empty()) {
    const gb::Stage& s = plain.stages[0];
    CHECK(s.alpha == gb::AlphaFrom::normal_z_fade);
    CHECK(s.fade_alpha == 1.0f && s.fade_low == -1.0f && s.fade_high == 1.0f);
  }
  const gb::Material given = material_of(
      "{\nmap $whiteimage\nalphaGen normalzfade 0.5 0 0.75\ntcGen firerisenv\ntcMod swap\n}",
      kMulti);
  CHECK(!given.stages.empty());
  if (!given.stages.empty()) {
    const gb::Stage& s = given.stages[0];
    CHECK(s.fade_alpha == 0.5f && s.fade_low == 0.0f && s.fade_high == 0.75f);
    CHECK(s.layers[0].coords == gb::CoordsFrom::fire_rise_environment);
    CHECK(s.layers[0].moves.size() == 1 && s.layers[0].moves[0].kind == gb::MoveKind::swap);
  }
  // The first rules know none of the three: noted and kept as they were.
  const gb::Material first =
      material_of("{\nmap $whiteimage\nalphaGen normalzfade\ntcMod swap\n}", {});
  CHECK(first.scripted && has_note(first, "unknown alphaGen") && has_note(first, "unknown tcMod"));
}

TEST(a_wave_of_negative_frequency_goes_the_way_fire_rises) {
  const auto wave = [](const std::string& text, const gb::MaterialOptions& o) {
    return material_of("deformVertexes " + text + "\n{\nmap a.tga\n}", o);
  };
  gb::Material m = wave("wave 45 sin 0 10 0 -.6", kSingle);
  CHECK(m.deforms.size() == 1 && m.deforms[0].along_rise == 1);
  CHECK(m.deforms[0].wave.frequency == 0.6f && m.deforms[0].wave.amplitude == 10);
  m = wave("wave 45 sin 0 10 0 -1001", kMulti);
  CHECK(m.deforms[0].along_rise == -1 && m.deforms[0].wave.frequency == 2);
  m = wave("wave 45 sin 0 10 0 .6", kSingle);
  CHECK(m.deforms[0].along_rise == 0 && m.deforms[0].wave.frequency == 0.6f);
  m = wave("wave 45 sin 0 10 0 -.6", rules(gb::MaterialRules::q3));  // there the wave runs backward
  CHECK(m.deforms[0].along_rise == 0 && m.deforms[0].wave.frequency == -0.6f);
}

TEST(a_game_hands_in_its_surface_words) {
  constexpr gb::SurfaceWord kOwn[] = {{"glass", 0x1, 0x2}, {"rubble", 0x4, 0}};
  gb::MaterialOptions own = kSingle;
  own.surface_words = kOwn;
  const gb::Material m = material_of(
      "surfaceparm glass\nsurfaceparm rubble\nsurfaceparm water\n{\nmap $whiteimage\n}", own);
  CHECK(m.surface_flags == 0x5 && m.contents == 0x2);  // `water` is not in the game's table
  const gb::Material q3 = material_of("surfaceparm water\n{\nmap $whiteimage\n}", kSingle);
  CHECK(q3.contents == 0x20 && !gb::q3_surface_words().empty());
}

TEST(the_text_form_shows_the_added_words) {
  const gb::Material m = material_of(
      "nofog\npicmip2\nfogvars ( 1 0 0 ) 2000\nsunshader s\n{\nmap $whiteimage\nfog on\n}",
      kSingle);
  const std::string text = gb::material_text(m);
  CHECK(text.find("flags2 no-fog picmip2 compress as-set") != std::string::npos);
  CHECK(text.find("map-fog 1 0 0; 2000 far") != std::string::npos);
  CHECK(text.find("sun-material s") != std::string::npos);
  CHECK(text.find("fog-on") != std::string::npos);
}

}  // namespace
