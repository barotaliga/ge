// tests/brush_material_test.cpp: a 46-family game's materials read from scripts: how a script's
// text is cleaned and cut into words, which of several definitions a name finds, each general
// and stage word with its good and bad values, what refuses a material and what is only noted,
// the finish (sort, fog fade, texture coordinates, the first two stages joined into two layers),
// the plain materials of a picture with no script, the default material, and the text form.
//
// ge:summary Tests for the material reader: script text, the winning definition, words, the finish
// ge:keywords test brush material shader script read_materials stage layer blend sort tcmod
// ge:keywords deform sky fog plain_material default_material material_text
// ge:skill brush testing
#include <string>
#include <vector>

#include "brush/material.hpp"
#include "check.hpp"

namespace {

namespace gb = ge::brush;

gb::MaterialBook book_of(std::vector<gb::ScriptFile> scripts, const gb::MaterialFiles& files = {},
                         const gb::MaterialOptions& options = {}) {
  return gb::read_materials(scripts, files, options);
}

// The one material `words` define under the name "m", inside `m { ... }`.
gb::Material material_of(const std::string& words, const gb::MaterialFiles& files = {},
                         const gb::MaterialOptions& options = {}) {
  const gb::MaterialBook book =
      book_of({{"scripts/t.shader", "m\n{\n" + words + "\n}\n"}}, files, options);
  const gb::Material* m = book.find("m");
  CHECK(m != nullptr);
  return m != nullptr ? *m : gb::Material{};
}

bool has_note(const gb::Material& m, const std::string& part) {
  for (const std::string& note : m.notes)
    if (note.find(part) != std::string::npos) return true;
  return false;
}

TEST(comments_go_wherever_they_stand_and_quotes_keep_theirs) {
  // A block comment joins the words round it; a line comment ends the line; a quoted name keeps
  // its slashes and spaces.
  const gb::MaterialBook book =
      book_of({{"scripts/a.shader",
                "tex/**/tures/one // a wall\n"
                "{\n\t{\n\t\tmap \"pics/a // b.tga\" /* the\n picture */\n\t}\n}\n"
                "\"textures/two words\"\r\n{ { map $whiteimage } }\n"}});
  CHECK(book.definitions == 2 && book.files == 1);
  const gb::Material* one = book.find("textures/one");
  CHECK(one != nullptr && one->scripted && one->stages.size() == 1);
  if (one != nullptr && one->stages.size() == 1)
    CHECK(one->stages[0].layers[0].frames[0].name == "pics/a // b.tga");
  const gb::Material* two = book.find("textures/two words");
  CHECK(two != nullptr && two->scripted && two->line == 8 && two->file == "scripts/a.shader");
}

TEST(a_value_missing_at_a_lines_end_spends_the_line_end) {
  // `sort` reads nothing on its own line and is noted; the next word is read as a word of the
  // definition, so `nearest` here is an unknown word and refuses the material.
  const gb::Material lost = material_of("sort\nnearest\n{ map $whiteimage }");
  CHECK(lost.refused() && lost.fault.find("'nearest'") != std::string::npos);
  CHECK(lost.fault.find("scripts/t.shader:4") != std::string::npos);
  // A word reading several values takes the later ones from the next line: the first read for
  // the missing fourth spends the line end, the reads after it go on.
  const gb::Material sun = material_of("q3map_sun 1 2 3\n100 45\n{ map $whiteimage }");
  CHECK(!sun.refused() && sun.sun.set && sun.sun.colour[2] == 3);
  CHECK(sun.sun.intensity == 0 && sun.sun.degrees == 100 && sun.sun.elevation == 45);
  // One value more on that second line is then a word of its own, which nothing knows.
  CHECK(material_of("q3map_sun 1 2 3\n100 45 60\n{ map $whiteimage }").refused());
}

TEST(the_first_definition_of_a_file_is_found_before_any_other) {
  // Listed first is searched first. The text is joined last file first, so of two later
  // definitions the LAST file's wins; but each file's first definition is tried before those.
  const std::string white = " { { map $whiteimage } }\n";
  const std::string light = " { { map $lightmap } }\n";
  const gb::MaterialBook book = book_of({
      {"scripts/a.shader", "first" + white + "later" + white + "both_first" + white},
      {"scripts/b.shader", "other" + white + "later" + light + "first" + light},
      {"scripts/c.shader", "both_first" + light + "last_only" + white},
  });
  CHECK(book.files == 3 && book.definitions == 8 && book.shadowed == 3 && book.unreachable == 0);
  const auto kind_of = [&](const char* name) {
    const gb::Material* m = book.find(name);
    return m != nullptr && !m->stages.empty() ? m->stages[0].layers[0].frames[0].kind
                                              : gb::PictureKind::stand_in;
  };
  CHECK(kind_of("first") == gb::PictureKind::white);          // a's first, before b's later one
  CHECK(kind_of("later") == gb::PictureKind::lightmap);       // neither is a first: c, b, a order
  CHECK(kind_of("both_first") == gb::PictureKind::lightmap);  // c is the last file: scanned first
  CHECK(kind_of("last_only") == gb::PictureKind::white);
  const gb::Material* later = book.find("LATER.tga");  // case set aside, cut at the first dot
  CHECK(later != nullptr && later->file == "scripts/b.shader");
  CHECK(book.find("nothing") == nullptr);
}

TEST(a_definition_named_with_a_dot_is_never_found) {
  const gb::MaterialBook book = book_of(
      {{"scripts/a.shader", "textures/a.tga { { map $whiteimage } }\nb { { map $whiteimage } }"}});
  CHECK(book.definitions == 2 && book.unreachable == 1 && book.materials().size() == 1);
  CHECK(book.find("textures/a.tga") == nullptr && book.find("textures/a") == nullptr);
  CHECK(book.find("b") != nullptr);
}

TEST(a_lightmapped_wall_is_one_stage_of_two_layers) {
  const std::string wall =
      "{\nmap $lightmap\nrgbGen identity\n}\n"
      "{\nmap textures/wall.tga\nblendFunc GL_DST_COLOR GL_ZERO\nrgbGen identity\n}";
  const gb::Material m = material_of(wall);
  CHECK(m.scripted && m.stages.size() == 1 && m.passes == 1 && m.drawn() == 1);
  CHECK(m.combine == gb::Combine::modulate && m.sort == gb::sort_class::kOpaque);
  CHECK(m.fog_pass == gb::FogPass::equal && m.cull == gb::Cull::front);
  if (m.stages.size() != 1) return;
  const gb::Stage& s = m.stages[0];
  CHECK(!s.blended() && s.depth_write && s.colour == gb::ColourFrom::identity);
  CHECK(s.layers[0].frames[0].name == "textures/wall.tga");
  CHECK(s.layers[0].coords == gb::CoordsFrom::texture && !s.layers[0].lightmap);
  CHECK(s.layers[1].frames[0].kind == gb::PictureKind::lightmap && s.layers[1].lightmap);
  CHECK(s.layers[1].coords == gb::CoordsFrom::lightmap);

  // Told not to join, the two stay two stages, in the order written.
  gb::MaterialOptions apart;
  apart.merge_layers = false;
  const gb::Material two = material_of(wall, {}, apart);
  CHECK(two.stages.size() == 2 && two.passes == 2 && two.combine == gb::Combine::none);
  if (two.stages.size() == 2) {
    CHECK(two.stages[0].layers[0].lightmap && two.stages[1].src == gb::Factor::dst_colour);
    CHECK(!two.stages[1].depth_write && two.stages[1].fog_fade == gb::FogFade::none);
  }
}

TEST(what_keeps_two_stages_apart) {
  const std::string base = "{\nmap $lightmap\nrgbGen identity\n}\n";
  // Another colour source.
  CHECK(material_of(base + "{\nmap a.tga\nblendFunc filter\n}").stages.size() == 1);
  CHECK(material_of(base + "{\nmap a.tga\nblendFunc filter\nrgbGen vertex\n}").stages.size() == 2);
  // Another alpha test or depth test.
  CHECK(material_of(base + "{\nmap a.tga\nblendFunc filter\nalphaFunc GE128\n}").stages.size() ==
        2);
  CHECK(material_of(base + "{\nmap a.tga\nblendFunc filter\ndepthFunc equal\n}").stages.size() ==
        2);
  // A blend that is neither a multiply nor an add.
  CHECK(material_of(base + "{\nmap a.tga\nblendFunc blend\nrgbGen identity\n}").stages.size() == 2);
  // An add joins only identity colours, and only when adds may join.
  const std::string glow =
      "{\nmap a.tga\nrgbGen identity\n}\n{\nmap b.tga\nblendFunc add\nrgbGen identity\n}";
  const gb::Material added = material_of(glow);
  CHECK(added.stages.size() == 1 && added.combine == gb::Combine::add);
  gb::MaterialOptions no_add;
  no_add.merge_add = false;
  CHECK(material_of(glow, {}, no_add).stages.size() == 2);
  CHECK(material_of("{\nmap a.tga\n}\n{\nmap b.tga\nblendFunc add\n}").stages.size() == 2);
  // Two filters over each other join as a filter; the first layer stays first.
  const gb::Material filters = material_of(
      "{\nmap a.tga\nblendFunc filter\n}\n{\nmap b.tga\nblendFunc GL_ZERO GL_SRC_COLOR\n}");
  CHECK(filters.stages.size() == 1 && filters.combine == gb::Combine::modulate);
  if (filters.stages.size() == 1) {
    CHECK(filters.stages[0].src == gb::Factor::dst_colour &&
          filters.stages[0].dst == gb::Factor::zero);
    CHECK(filters.stages[0].layers[0].frames[0].name == "a.tga");
    CHECK(filters.stages[0].layers[1].frames[0].name == "b.tga");
  }
  // A stage with no picture is not joined, and ends the stages drawn.
  const gb::Material hole =
      material_of("{\nrgbGen identity\n}\n{\nmap b.tga\nblendFunc filter\nrgbGen identity\n}");
  CHECK(hole.stages.size() == 2 && hole.passes == 2 && hole.drawn() == 0);
  CHECK(has_note(hole, "no picture"));
}

TEST(blends_set_depth_writing_the_sort_and_the_fog_fade) {
  gb::Material m = material_of("{\nmap a.tga\nblendFunc add\n}");
  CHECK(m.stages[0].src == gb::Factor::one && m.stages[0].dst == gb::Factor::one);
  CHECK(!m.stages[0].depth_write && m.sort == gb::sort_class::kBlend);
  CHECK(m.stages[0].fog_fade == gb::FogFade::colour && m.fog_pass == gb::FogPass::none);
  CHECK(m.stages[0].colour == gb::ColourFrom::identity_lighting);

  m = material_of("{\nmap a.tga\nblendFunc blend\ndepthWrite\n}");
  CHECK(m.stages[0].depth_write && m.sort == gb::sort_class::kSeeThrough);
  CHECK(m.stages[0].fog_fade == gb::FogFade::alpha);

  m = material_of("{\nmap a.tga\ndepthWrite\nblendFunc GL_ONE GL_ONE_MINUS_SRC_ALPHA\n}");
  CHECK(m.stages[0].depth_write && m.stages[0].fog_fade == gb::FogFade::colour_and_alpha);

  // A filter's colour defaults to plain white, not the light scale.
  m = material_of("{\nmap a.tga\nblendFunc filter\n}");
  CHECK(m.stages[0].colour == gb::ColourFrom::identity &&
        m.stages[0].fog_fade == gb::FogFade::none);

  // A blend that replaces is no blend: depth is written again.
  m = material_of("{\nmap a.tga\nblendFunc GL_ONE GL_ZERO\n}");
  CHECK(!m.stages[0].blended() && m.stages[0].depth_write && m.sort == gb::sort_class::kOpaque);

  // A blended stage over an opaque first stage changes neither sort nor fade.
  m = material_of("{\nmap a.tga\n}\n{\nmap b.tga\nblendFunc blend\n}");
  CHECK(m.sort == gb::sort_class::kOpaque && m.stages[1].fog_fade == gb::FogFade::none);

  // A source with no destination: the source is set, depth is still written.
  m = material_of("{\nmap a.tga\nblendFunc GL_SRC_ALPHA\n}");
  CHECK(m.stages[0].src == gb::Factor::src_alpha && m.stages[0].dst == gb::Factor::unset);
  CHECK(m.stages[0].depth_write && has_note(m, "no destination"));
  // An unknown factor reads as one.
  m = material_of("{\nmap a.tga\nblendFunc GL_WHAT GL_ONE\n}");
  CHECK(m.stages[0].src == gb::Factor::one && has_note(m, "GL_WHAT"));
}

TEST(colour_and_alpha_sources) {
  gb::Material m =
      material_of("{\nmap a.tga\nrgbGen wave sin 0.5 0.25 0 2\nalphaGen wave square 1 2 3 4\n}");
  CHECK(m.stages[0].colour == gb::ColourFrom::wave &&
        m.stages[0].colour_wave.cycle == gb::Cycle::sine);
  CHECK(m.stages[0].colour_wave.base == 0.5f && m.stages[0].colour_wave.frequency == 2);
  CHECK(m.stages[0].alpha == gb::AlphaFrom::wave &&
        m.stages[0].alpha_wave.cycle == gb::Cycle::square);
  CHECK(m.stages[0].alpha_wave.phase == 3);

  m = material_of("{\nmap a.tga\nrgbGen const ( 1 0.5 0.1 )\nalphaGen const 0.5\n}");
  CHECK(m.stages[0].colour == gb::ColourFrom::constant && m.stages[0].constant[0] == 255);
  CHECK(m.stages[0].constant[1] == 127 && m.stages[0].constant[2] == 25);
  CHECK(m.stages[0].alpha == gb::AlphaFrom::constant && m.stages[0].constant[3] == 127);

  // A vertex colour brings the vertex alpha while the alpha is still identity.
  m = material_of("{\nmap a.tga\nrgbGen vertex\n}");
  CHECK(m.stages[0].colour == gb::ColourFrom::vertex && m.stages[0].alpha == gb::AlphaFrom::vertex);
  m = material_of("{\nmap a.tga\nalphaGen lightingSpecular\nrgbGen vertex\n}");
  CHECK(m.stages[0].alpha == gb::AlphaFrom::specular_light);
  m = material_of("{\nmap a.tga\nrgbGen exactVertex\n}");
  CHECK(m.stages[0].alpha == gb::AlphaFrom::identity);

  // An entity alpha under a plain colour is left as the colour wrote it.
  m = material_of("{\nmap a.tga\nrgbGen lightingDiffuse\nalphaGen entity\n}");
  CHECK(m.stages[0].colour == gb::ColourFrom::diffuse_light &&
        m.stages[0].alpha == gb::AlphaFrom::as_colour);
  m = material_of("{\nmap a.tga\nrgbGen entity\nalphaGen entity\n}");
  CHECK(m.stages[0].alpha == gb::AlphaFrom::entity);

  m = material_of("{\nmap a.tga\nalphaGen portal 128\n}");
  CHECK(m.stages[0].alpha == gb::AlphaFrom::portal && m.portal_range == 128);
  m = material_of("{\nmap a.tga\nalphaGen portal\n}");
  CHECK(m.portal_range == 256 && has_note(m, "no range"));

  m = material_of("{\nmap a.tga\nrgbGen sparkle\nalphaGen shimmer\nrgbGen wave bumpy 1\n}");
  CHECK(!m.refused() && has_note(m, "'sparkle'") && has_note(m, "'shimmer'") &&
        has_note(m, "'bumpy'"));
  CHECK(m.stages[0].colour == gb::ColourFrom::wave &&
        m.stages[0].colour_wave.cycle == gb::Cycle::sine);
  CHECK(m.stages[0].colour_wave.base == 1 && m.stages[0].colour_wave.amplitude == 0);
}

TEST(pictures_animations_and_tests) {
  gb::Material m =
      material_of("nomipmaps\n{\nclampmap gfx/a.tga\nalphaFunc GE128\ndepthFunc equal\ndetail\n}");
  const gb::Picture& a = m.stages[0].layers[0].frames[0];
  CHECK(a.kind == gb::PictureKind::file && a.clamp && !a.mipmaps && !a.picmip);
  CHECK(m.stages[0].alpha_test == gb::AlphaTest::from_128 &&
        m.stages[0].depth == gb::DepthTest::equal);
  CHECK(m.stages[0].detail && m.no_mipmaps && m.no_picmip);

  // The flags a picture carries are the material's as they stood when its word was read.
  m = material_of("{\nmap a.tga\n}\nnopicmip\n{\nmap b.tga\n}");
  CHECK(m.stages[0].layers[0].frames[0].picmip && !m.stages[1].layers[0].frames[0].picmip);

  m = material_of("{\nanimMap 10 a.tga b.tga c.tga d.tga e.tga f.tga g.tga h.tga i.tga j.tga\n}");
  CHECK(m.stages[0].layers[0].animated == 8 && m.stages[0].layers[0].frames.size() == 8);
  CHECK(m.stages[0].layers[0].frames_per_second == 10 &&
        m.stages[0].layers[0].frames[7].name == "h.tga");

  // An unknown alpha test turns the test off; an unknown depth test keeps the one set.
  m = material_of(
      "{\nmap a.tga\nalphaFunc GT0\nalphaFunc GT9\ndepthFunc equal\ndepthFunc deeper\n}");
  CHECK(m.stages[0].alpha_test == gb::AlphaTest::none && m.stages[0].depth == gb::DepthTest::equal);

  // A video plays only where the files say it does; one that does not leaves no picture.
  gb::MaterialFiles files;
  files.has_video = [](std::string_view name) { return name == "video/on.roq"; };
  m = material_of("{\nvideoMap video/on.roq\n}", files);
  CHECK(m.drawn() == 1 && m.stages[0].layers[0].frames[0].kind == gb::PictureKind::video);
  m = material_of("{\nvideoMap video/off.roq\n}", files);
  CHECK(m.drawn() == 0 && m.passes == 1 && has_note(m, "does not play"));
}

TEST(texture_coordinates_and_their_moves) {
  gb::Material m = material_of(
      "{\nmap a.tga\ntcGen environment\ntcMod scroll 0.5 -1\ntcMod scale 2 3\n"
      "tcMod rotate 30\ntcMod turb 0 0.25 0.5 1\n}");
  const gb::Layer& l = m.stages[0].layers[0];
  CHECK(l.coords == gb::CoordsFrom::environment && l.moves.size() == 4);
  if (l.moves.size() == 4) {
    CHECK(l.moves[0].kind == gb::MoveKind::scroll && l.moves[0].scroll[0] == 0.5f &&
          l.moves[0].scroll[1] == -1);
    CHECK(l.moves[1].kind == gb::MoveKind::scale && l.moves[1].scale[1] == 3);
    CHECK(l.moves[2].kind == gb::MoveKind::rotate && l.moves[2].rotate_speed == 30);
    CHECK(l.moves[3].kind == gb::MoveKind::turbulence && l.moves[3].wave.amplitude == 0.25f);
  }
  m = material_of(
      "{\nmap a.tga\ntcMod stretch triangle 1 0.1 0 2\ntcMod transform 1 2 3 4 5 6\n"
      "tcMod entityTranslate\ntcGen vector ( 1 0 0 ) ( 0 0.5 0 )\n}");
  const gb::Layer& v = m.stages[0].layers[0];
  CHECK(v.coords == gb::CoordsFrom::vector && v.vectors[0][0] == 1 && v.vectors[1][1] == 0.5f);
  CHECK(v.moves.size() == 3 && v.moves[0].kind == gb::MoveKind::stretch);
  CHECK(v.moves[0].wave.cycle == gb::Cycle::triangle && v.moves[1].matrix[1][0] == 3);
  CHECK(v.moves[1].translate[1] == 6 && v.moves[2].kind == gb::MoveKind::entity_translate);

  // A move short of a value, or of an unknown kind, is kept as a step that does nothing.
  m = material_of("{\nmap a.tga\ntcMod scale 2\ntcMod wobble 1 2\ntcMod scroll 1 1\n}");
  const gb::Layer& bad = m.stages[0].layers[0];
  CHECK(!m.refused() && bad.moves.size() == 3 && bad.moves[0].kind == gb::MoveKind::none);
  CHECK(bad.moves[1].kind == gb::MoveKind::none && bad.moves[2].kind == gb::MoveKind::scroll);
  CHECK(has_note(m, "short of a value") && has_note(m, "'wobble'"));

  // A fifth move refuses the material.
  m = material_of(
      "{\nmap a.tga\ntcMod rotate 1\ntcMod rotate 2\ntcMod rotate 3\ntcMod rotate 4\ntcMod rotate "
      "5\n}");
  CHECK(m.refused() && m.fault.find("fifth tcMod") != std::string::npos && m.stages.empty());

  // Unset coordinates follow the layer: the lightmap's for the lightmap, the texture's otherwise.
  m = material_of("{\nmap $lightmap\n}\n{\nmap a.tga\nblendFunc add\ntcGen lightmap\n}");
  CHECK(m.stages[0].layers[0].coords == gb::CoordsFrom::lightmap);
  CHECK(m.stages[1].layers[0].coords == gb::CoordsFrom::lightmap &&
        !m.stages[1].layers[0].lightmap);
}

TEST(deforms) {
  // Three are kept. A fourth is noted and its kind read, nothing more: one with no value goes
  // unnoticed, one with values leaves them standing as words nothing knows.
  gb::Material m = material_of(
      "deformVertexes wave 100 sin 0 2 0 0.5\ndeformVertexes autoSprite2\n"
      "deformVertexes text3\ndeformVertexes autoSprite\n{\nmap a.tga\n}");
  CHECK(!m.refused() && m.deforms.size() == 3 && has_note(m, "fourth"));
  CHECK(material_of("deformVertexes autoSprite\ndeformVertexes autoSprite\ndeformVertexes "
                    "autoSprite\ndeformVertexes bulge 1 2 3\n{\nmap a.tga\n}")
            .refused());
  if (m.deforms.size() == 3) {
    CHECK(m.deforms[0].kind == gb::DeformKind::wave && m.deforms[0].spread == 0.01f);
    CHECK(m.deforms[0].wave.cycle == gb::Cycle::sine && m.deforms[0].wave.amplitude == 2);
    CHECK(m.deforms[1].kind == gb::DeformKind::autosprite2);
    CHECK(m.deforms[2].kind == gb::DeformKind::text && m.deforms[2].text_slot == 3);
  }
  m = material_of(
      "deformVertexes move 0 0 8 sawtooth 0 1 0 0.2\ndeformVertexes normal 0.5 4\n"
      "deformVertexes bulge 3 2\n{\nmap a.tga\n}");
  CHECK(m.deforms.size() == 3);
  if (m.deforms.size() == 3) {
    CHECK(m.deforms[0].kind == gb::DeformKind::move && m.deforms[0].move[2] == 8);
    CHECK(m.deforms[0].wave.cycle == gb::Cycle::saw && m.deforms[0].wave.frequency == 0.2f);
    CHECK(m.deforms[1].kind == gb::DeformKind::normals && m.deforms[1].wave.amplitude == 0.5f);
    CHECK(m.deforms[1].wave.frequency == 4 && m.deforms[2].kind == gb::DeformKind::none);
  }
  m = material_of(
      "deformVertexes wave 0 sin 0 1 0 1\ndeformVertexes text\ndeformVertexes twist\n{\nmap "
      "a.tga\n}");
  CHECK(m.deforms.size() == 3 && m.deforms[0].spread == 100 && m.deforms[1].text_slot == 0);
  CHECK(m.deforms[2].kind == gb::DeformKind::none && has_note(m, "'twist'"));
}

TEST(general_words) {
  gb::Material m = material_of(
      "surfaceparm nonsolid\nsurfaceParm water\nsurfaceparm trans\nsurfaceparm mapmakers_own\n"
      "cull disable\nsort additive\npolygonOffset\nentityMergable\nclampTime 2.5\n"
      "qer_editorimage textures/x.tga\nq3map_surfacelight 100\ntessSize 64\nlight 1\n"
      "{\nmap a.tga\n}");
  CHECK(!m.refused() && m.surface_flags == 0x4000 && m.contents == (0x20u | 0x20000000u));
  CHECK(m.cull == gb::Cull::none && m.sort == gb::sort_class::kAdditive && m.polygon_offset);
  CHECK(m.entity_mergable && m.clamp_time == 2.5f && m.fog_pass == gb::FogPass::none);

  m = material_of("cull back\nsort 6.5\n{\nmap a.tga\n}");
  CHECK(m.cull == gb::Cull::back && m.sort == 6.5f);
  m = material_of("cull sideways\nportal\n{\nmap a.tga\n}");
  CHECK(m.cull == gb::Cull::front && has_note(m, "'sideways'") &&
        m.sort == gb::sort_class::kPortal);
  // A polygon-offset material with no sort of its own is a decal.
  m = material_of("polygonOffset\n{\nmap a.tga\n}");
  CHECK(m.sort == gb::sort_class::kDecal);

  m = material_of("skyParms env/space 1024 -\n{\nmap a.tga\n}");
  CHECK(m.sky && m.sky_outer == "env/space" && m.sky_inner.empty() && m.cloud_height == 1024);
  CHECK(m.sort == gb::sort_class::kSky && gb::sky_side(m.sky_outer, 4) == "env/space_up.tga");
  // A sky needs no stage; its cloud height of 0 is 512; short of a value it is no sky.
  m = material_of("skyParms - 0 -\nsort nearest");
  CHECK(!m.refused() && m.sky && m.cloud_height == 512 && m.passes == 0);
  CHECK(m.sort == gb::sort_class::kFog);  // no stage: sorted with what only fog draws
  m = material_of("skyParms env/space 1024\n{\nmap a.tga\n}");
  CHECK(!m.sky && has_note(m, "not a sky"));

  // Fog needs no stage either: a material only fog draws.
  m = material_of("surfaceparm fog\nfogParms ( 0.5 0.25 0 ) 300 and more\n");
  CHECK(!m.refused() && m.fog_colour[0] == 0.5f && m.fog_colour[1] == 0.25f && m.fog_depth == 300);
  CHECK(m.passes == 0 && m.sort == gb::sort_class::kFog && m.fog_pass == gb::FogPass::not_behind);
  m = material_of("surfaceparm fog\nfogParms 0.5 0.25 0 300\n");
  CHECK(m.refused() && m.fault.find("fogParms") != std::string::npos);
}

TEST(what_refuses_a_material) {
  const auto refused_for = [](const std::string& words, const std::string& part,
                              const gb::MaterialFiles& files = {}) {
    const gb::Material m = material_of(words, files);
    return m.refused() && !m.scripted && m.stages.empty() &&
           m.fault.find(part) != std::string::npos && m.fault.find("next:") != std::string::npos;
  };
  CHECK(refused_for("cloudparms 512\n{\nmap a.tga\n}", "unknown word 'cloudparms'"));
  CHECK(refused_for("{\nmap a.tga\nalphaMap b.tga\n}", "unknown stage word 'alphaMap'"));
  CHECK(refused_for("surfaceparm nodraw", "no stage"));
  CHECK(refused_for("{\nmap\n}", "map names no picture"));
  CHECK(refused_for("{\nmap a.tga\nalphaFunc\n}", "alphaFunc names no test"));
  CHECK(refused_for("{\nmap a.tga\ndepthFunc\n}", "depthfunc names no test"));
  CHECK(refused_for("{\nanimMap\n}", "animMap gives no rate"));
  gb::MaterialFiles files;
  files.has_picture = [](std::string_view name) { return name == "here.tga"; };
  CHECK(refused_for("{\nmap gone.tga\n}", "'gone.tga' is not in the files", files));
  CHECK(refused_for("{\nanimMap 2 here.tga gone.tga\n}", "'gone.tga'", files));
  CHECK(!material_of("{\nmap here.tga\n}\n{\nmap $lightmap\n}", files).refused());

  std::string nine;
  for (int i = 0; i < 9; ++i) nine += "{\nmap $whiteimage\nblendFunc blend\n}\n";
  CHECK(refused_for(nine, "ninth stage"));

  // No opening brace, and a definition or a stage the text ends inside.
  gb::MaterialBook book = book_of({{"scripts/a.shader", "a b { }"}});
  CHECK(book.find("a") != nullptr && book.find("a")->refused());
  book = book_of({{"scripts/a.shader", "a { { map $whiteimage }"}});
  CHECK(book.find("a") != nullptr &&
        book.find("a")->fault.find("no closing '}'") != std::string::npos);
  book = book_of({{"scripts/a.shader", "a { { map $whiteimage"}});
  CHECK(book.find("a") != nullptr &&
        book.find("a")->fault.find("stage has no closing") != std::string::npos);
}

TEST(a_refused_material_keeps_what_it_read_for_who_asks) {
  // The general words and the whole stages before the fault, finished as a material of their
  // own; the name still finds the refused one, and one that read no stage keeps nothing.
  gb::MaterialFiles files;
  files.has_picture = [](std::string_view name) { return name != "pics/glow.tga"; };
  const gb::MaterialBook book = book_of({{"scripts/a.shader",
                                          "hat\n{\n cull none\n { map pics/hat.tga }\n"
                                          " { map pics/glow.tga\n blendFunc add }\n"
                                          " sort nearest\n}\n"
                                          "bare { glimmer }\n"
                                          "whole { { map pics/hat.tga } }\n"}},
                                        files);
  const gb::Material* hat = book.find("hat");
  CHECK(hat != nullptr && hat->refused() && hat->stages.empty());
  const gb::Material* part = book.find_part_read("Hat.tga");
  CHECK(part != nullptr && part != hat);
  if (part != nullptr) {
    CHECK(!part->refused() && part->scripted && part->name == "hat");
    CHECK(part->stages.size() == 1 && part->cull == gb::Cull::none);
    CHECK(part->stages[0].layers[0].frames[0].name == "pics/hat.tga");
    CHECK(part->sort == gb::sort_class::kOpaque);  // the `sort` after the fault was never read
  }
  CHECK(book.find("bare") != nullptr && book.find("bare")->refused());
  CHECK(book.find_part_read("bare") == nullptr);
  CHECK(book.find("whole") != nullptr && book.find_part_read("whole") == nullptr);
  CHECK(book.find_part_read("nothing") == nullptr);
}

TEST(a_picture_with_no_script_is_drawn_a_plain_way) {
  gb::MaterialFiles files;
  files.has_picture = [](std::string_view name) {
    return name == "textures/wall.tga" || name == "gfx/2d/icon.jpg";
  };

  const auto wall = gb::plain_material("textures/wall", gb::Lit::by_lightmap, true, files);
  CHECK(wall.has_value());
  if (wall) {
    const gb::Material& m = *wall;
    CHECK(!m.scripted && m.name == "textures/wall" && m.stages.size() == 1);
    CHECK(m.combine == gb::Combine::modulate && m.sort == gb::sort_class::kOpaque && m.passes == 1);
    CHECK(m.stages[0].layers[0].frames[0].name == "textures/wall.tga");
    CHECK(m.stages[0].layers[1].frames[0].kind == gb::PictureKind::lightmap);
    CHECK(m.stages[0].layers[1].coords == gb::CoordsFrom::lightmap);
  }
  // Full light: white, then the picture multiplied in; their colours differ, so two stages.
  const auto white = gb::plain_material("textures/wall", gb::Lit::white, true, files);
  CHECK(white && white->stages.size() == 2);
  if (white && white->stages.size() == 2) {
    CHECK(white->stages[0].layers[0].frames[0].kind == gb::PictureKind::white);
    CHECK(white->stages[0].colour == gb::ColourFrom::identity_lighting);
    CHECK(white->stages[1].src == gb::Factor::dst_colour && !white->stages[1].depth_write);
  }
  const auto model = gb::plain_material("textures/wall.tga", gb::Lit::by_light_grid, true, files);
  CHECK(model && model->stages[0].colour == gb::ColourFrom::diffuse_light &&
        model->name == "textures/wall");
  const auto vertex = gb::plain_material("textures/wall", gb::Lit::by_vertex, true, files);
  CHECK(vertex && vertex->stages[0].colour == gb::ColourFrom::exact_vertex);
  CHECK(vertex && vertex->stages[0].alpha == gb::AlphaFrom::as_colour);

  const auto icon = gb::plain_material("gfx/2d/icon.jpg", gb::Lit::flat_2d, false, files);
  CHECK(icon.has_value());
  if (icon) {
    const gb::Stage& s = icon->stages[0];
    CHECK(s.colour == gb::ColourFrom::vertex && s.alpha == gb::AlphaFrom::vertex && !s.depth_test);
    CHECK(s.src == gb::Factor::src_alpha && s.dst == gb::Factor::one_minus_src_alpha &&
          !s.depth_write);
    CHECK(s.layers[0].frames[0].clamp && !s.layers[0].frames[0].mipmaps);
    CHECK(icon->sort == gb::sort_class::kBlend && s.fog_fade == gb::FogFade::alpha);
  }
  CHECK(!gb::plain_material("textures/gone", gb::Lit::by_lightmap, true, files).has_value());

  const gb::Material fallback = gb::default_material();
  CHECK(fallback.name == "<default>" && fallback.stages.size() == 1 && fallback.passes == 1);
  CHECK(fallback.stages[0].layers[0].frames[0].kind == gb::PictureKind::stand_in);
  CHECK(fallback.stages[0].colour == gb::ColourFrom::unset &&
        fallback.sort == gb::sort_class::kOpaque);
}

TEST(a_material_as_text) {
  const gb::Material m = material_of(
      "surfaceparm trans\ncull none\ndeformVertexes wave 64 sin 0 3 0 0.5\n"
      "{\nmap textures/liquids/pool.tga\nblendFunc GL_DST_COLOR GL_ONE\nrgbGen identity\n"
      "tcMod scale 0.5 0.5\ntcMod scroll 0.025 0.01\n}\n"
      "{\nmap $lightmap\nblendFunc filter\n}");
  const std::string want =
      "material m [scripts/t.shader:1]\n"
      "  sort 9; cull none; passes 2; combine none; fog-pass none\n"
      "  surface 0x0; contents 0x20000000\n"
      "  deform wave spread 0.015625 sin 0 3 0 0.5\n"
      "  stage 0: blend dst_colour one; no-depth-write; colour identity; alpha identity\n"
      "    layer 0: file textures/liquids/pool.tga repeat; coords texture; scale 0.5 0.5; "
      "scroll 0.0250000004 0.00999999978\n"
      "  stage 1: blend dst_colour zero; no-depth-write; colour identity; alpha identity\n"
      "    layer 0: lightmap; coords lightmap; the lightmap layer\n";
  CHECK_MSG(gb::material_text(m) == want, "the text is:\n" + gb::material_text(m));
  const gb::Material refused = material_of("glimmer");
  CHECK(gb::material_text(refused).find("material m [scripts/t.shader:1]\n  refused: "
                                        "scripts/t.shader:3: m: unknown word 'glimmer'") == 0);
}

}  // namespace

TEST(the_compiles_light_words) {
  const gb::Material m = material_of(
      "q3map_surfacelight 2500\nq3map_lightsubdivide 64\nq3map_lightimage textures/Sfx/Glow.tga\n"
      "qer_editorimage textures/Sfx/Ed.tga\n{ map $whiteimage }");
  CHECK(!m.refused() && m.surface_light == 2500 && m.light_subdivide == 64);
  CHECK(m.light_image == "textures/sfx/glow.tga" && m.editor_image == "textures/sfx/ed.tga");
  // Not given: its faces light nothing, whole, in the material's own colour.
  const gb::Material plain = material_of("{ map $whiteimage }");
  CHECK(plain.surface_light == 0 && plain.light_subdivide == 0 && plain.light_image.empty() &&
        plain.editor_image.empty());
}

TEST(lit_by_its_vertices_a_material_is_drawn_as_its_best_picture_alone) {
  gb::MaterialOptions corners;
  corners.vertex_light = true;
  // An opaque wall: the lightmap and the moving glow lose to the plain picture, which is kept,
  // unblended, written over what is there, coloured by its vertices as stored.
  const gb::Material wall = material_of(
      "{\nmap $lightmap\nrgbGen identity\n}\n"
      "{\nmap textures/wall.tga\nblendFunc GL_DST_COLOR GL_ZERO\nrgbGen identity\n}\n"
      "{\nmap textures/glow.tga\nblendFunc GL_ONE GL_ONE\ntcMod scroll 1 0\n}",
      {}, corners);
  CHECK(wall.vertex_lit && wall.stages.size() == 1 && wall.passes == 1);
  if (wall.stages.size() == 1) {
    const gb::Stage& s = wall.stages[0];
    CHECK(s.layers[0].frames[0].name == "textures/wall.tga" && !s.layers[0].lightmap);
    CHECK(!s.blended() && s.depth_write && s.colour == gb::ColourFrom::exact_vertex);
    CHECK(s.alpha == gb::AlphaFrom::as_colour);
  }
  // A see-through one keeps its first picture past the lightmap, its fade's colour plain light.
  const gb::Material glass = material_of(
      "{\nmap $lightmap\nblendFunc GL_ONE GL_ONE\n}\n"
      "{\nmap textures/glass.tga\nblendFunc GL_ONE GL_ONE\nrgbGen oneMinusEntity\n}",
      {}, corners);
  CHECK(glass.vertex_lit && glass.stages.size() == 1);
  if (glass.stages.size() == 1) {
    CHECK(glass.stages[0].layers[0].frames[0].name == "textures/glass.tga");
    CHECK(glass.stages[0].colour == gb::ColourFrom::identity_lighting);
  }
  // One stage is left as it is.
  const gb::Material one = material_of("{\nmap textures/a.tga\nrgbGen vertex\n}", {}, corners);
  CHECK(!one.vertex_lit && one.stages.size() == 1 &&
        one.stages[0].colour == gb::ColourFrom::vertex);
}

TEST(detail_stages_are_dropped_as_read_when_turned_off) {
  const std::string words =
      "{\nmap textures/wall.tga\n}\n"
      "{\nmap textures/grain.tga\nblendFunc GL_DST_COLOR GL_SRC_COLOR\ndetail\n}";
  gb::MaterialOptions apart;
  apart.merge_layers = false;
  CHECK(material_of(words, {}, apart).stages.size() == 2);
  apart.detail_stages = false;
  const gb::Material plain = material_of(words, {}, apart);
  CHECK(plain.stages.size() == 1 && plain.passes == 1);
  if (!plain.stages.empty()) CHECK(plain.stages[0].layers[0].frames[0].name == "textures/wall.tga");
}
