// The released packs and the parts of each game's data (known_packs.hpp).
//
// ge:summary The tables of released packs and needed maps, and a pack told by the maps it holds
// ge:keywords known-packs data-parts parts_of maps_of known_pack_of_size part_named sha256
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#include "shooters_edge/classic/content/known_packs.hpp"

#include <algorithm>

namespace ge::classic::content {

namespace {

constexpr KnownPack kKnownPacks[] = {
    {"q1", "id1", "pak0.pak", "the shareware, 1.06", 18689235,
     "35a9c55e5e5a284a159ad2a62e0e8def23d829561fe2f54eb402dbc0a9a946af"},
    {"q1", "id1", "pak1.pak", "the registered game", 34257856,
     "94e355836ec42bc464e4cbe794cfb7b5163c6efa1bcc575622bb36475bf1cf30"},
    {"q1", "hipnotic", "pak0.pak", "as released", 35527205,
     "62b83569ba975015535be73407796ce0829ebcfa75a68fb29c67514649dc655f"},
    {"q1", "rogue", "pak0.pak", "as released", 37875279,
     "c3c40408f953e2de99f241dd85bf7854b69f1ae264b4e55a5657ef2ab12201a7"},
    {"q2", "baseq2", "pak0.pak", "as released", 183997730,
     "1ce99eb11e7e251ccdf690858effba79836dbe5e32a4083ad00a13ecda491679"},
    {"q2", "baseq2", "pak0.pak", "the demo", 49951322,
     "cae257182f34d3913f3d663e1d7cf865d668feda6af393d4ecf3e9e408b48d09"},
    {"q2", "baseq2", "pak1.pak", "the 3.20 update", 12992754,
     "678210ecd1b27dde1c645660333a1a7b139d849425793859657f804d379b62ad"},
    {"q2", "baseq2", "pak2.pak", "the 3.20 update", 45055,
     "cb88d584ef939d08e24433a6cf86274737303fac2bbd94415927a75e6b269dd8"},
    {"q2", "xatrix", "pak0.pak", "as released", 93310499,
     "a0fb86664204a208cd812798b5152515e8fe07697aaba1e0b48f78e6ef387ef0"},
    {"q2", "rogue", "pak0.pak", "as released", 109117652,
     "9de07d2722c7667c681319163edfd8dcd58e0640f8a4aa0c5917a9b19d8be02e"},
    {"q3", "baseq3", "pak0.pk3", "as released", 479493658,
     "7ce8b3910620cd50a09e4f1100f426e8c6180f68895d589f80e6bd95af54bcae"},
    {"q3", "baseq3", "pak1.pk3", "an update", 374405,
     "d4ffd60b4b414c3419499e321b6f5c2e933cf082df85823ad2d6ae2f803e1682"},
    {"q3", "baseq3", "pak2.pk3", "an update", 7511182,
     "ccae938a2f13a03b24902d675181d516a431699701ed88023a307f34b5bcd58c"},
    {"q3", "baseq3", "pak3.pk3", "an update", 276305,
     "d03c0a0e06b99f9ecca2be7389f57faed406e85f7c09b9c56afdfa53ba25e312"},
    {"q3", "baseq3", "pak4.pk3", "an update", 9600350,
     "af5f6d5c82fe4440ae0bb660f0648d1fa1731a9e8305a9eb652aa243428697f1"},
    {"q3", "baseq3", "pak5.pk3", "an update", 191872,
     "69f87070ca7719e252a3ba97e6483f6663939c987ede550d1268d4d9a07b45bc"},
    {"q3", "baseq3", "pak6.pk3", "an update", 7346884,
     "bb4f0ae2bf603b050fb665436d3178ce7c1c20360e67bacf7c14d93daff38daf"},
    {"q3", "baseq3", "pak7.pk3", "the 1.32 update", 320873,
     "de6283ce23e3486a2622c5dbf73d3721a59f24debd380e90f43a97d952fea283"},
    {"q3", "baseq3", "pak8.pk3", "the 1.32 update", 454478,
     "812c9e97f231e89cefede3848c6110b7bd34245093af6f22c2cacde3e6b15663"},
    {"q3", "demoq3", "pak0.pk3", "the demo", 46853694,
     "e77abad2466f45a0a7ea018445528f9b95a0fe7789fa1abc1a7718bbf0754b08"},
    {"q3", "missionpack", "pak0.pk3", "as released", 351623691,
     "fdb5fe4f15f22bd270628d9b3153b733ca4548207722e768051c08c9dbff9135"},
    {"q3", "missionpack", "pak1.pk3", "an update", 383888,
     "9818e99ba58d91f231a650a3c42559d1c5661cb3c0dfd033ef4225ba8ecdfd60"},
    {"q3", "missionpack", "pak2.pk3", "an update", 376234,
     "6cc56de0bf7b58e30164ab487c51deb0fa7c62dbd7d0a5421a5d5aa58f31a3f4"},
    {"q3", "missionpack", "pak3.pk3", "an update", 384282,
     "77c0bcbb61be81a389d8959b76969a801a5e589d97ab8aeb2cb7ced54f187fc7"},
    {"rtcw", "main", "pak0.pk3", "as released", 315823656,
     "1dfcfc3187ba09fe32cd8a7921a09cd15dd789816186c89b11e5e0d954c55e6c"},
    {"rtcw", "main", "sp_pak1.pk3", "as released", 293887431,
     "66785d612f88a19c3bb5fd24f84d89b240375a28550a79039dfb6afae865ec9a"},
    {"rtcw", "main", "sp_pak2.pk3", "as released", 11026123,
     "eca64ea0fda6edd653865e2eb768f152d38abc8b89941aa954ed74fa36928796"},
    {"rtcw", "main", "sp_pak3.pk3", "an update", 152544,
     "936437413956f88b9e5d548ccab9b51b8c8b9754f8f8e13ee7b910813a24d0f9"},
    {"rtcw", "main", "sp_pak4.pk3", "an update", 15532040,
     "5532801005eaf2d74fe9098dc638abdb8284225c293cee3573ffa9b6c2edd8fc"},
    {"rtcw", "main", "mp_pak0.pk3", "as released", 63211149,
     "c0e090e7b4245313bea64b5fb20b24d69786e593716cfe6bf85ee9b4f3c794b3"},
    {"rtcw", "main", "mp_pak1.pk3", "as released", 4449596,
     "248ff7c6a4c12f3fc08e0bb73a0602ffdb2e31c4a4c50929d76fa5f814cbf974"},
    {"rtcw", "main", "mp_pak2.pk3", "as released", 1118,
     "0a9142be2539427189cc9b31d5af188298ce3e4c8f06d752e1809d22046b7b03"},
    {"rtcw", "main", "mp_pak5.pk3", "the 1.41 update", 167075,
     "8defe8227bd345c485bac98f8c1191c2360d0c784953e9c38a81d245eb1901b9"},
    {"rtcw", "main", "mp_bin.pk3", "the 1.41 update", 760207,
     "bb6ee2302de55cd35a3145b790e43958fa92a98d3494b9fa96b457d030b0c05d"},
    {"doom", "doom", "doom1.wad", "the shareware, 1.9", 4196020,
     "1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771"},
    {"doom", "doom", "doom.wad", "The Ultimate Doom, 1.9", 12408292,
     "6fdf361847b46228cfebd9f3af09cd844282ac75f3edbb61ca4cb27103ce2e7f"},
    {"doom", "doom", "doom2.wad", "Doom II, 1.9", 14604584,
     "10d67824b11025ddd9198e8cfc87ca335ee6e2d3e63af4180fa9b8a471893255"},
    {"doom", "doom", "freedoom1.wad", "Freedoom 0.13.0", 28795076,
     "7323bcc168c5a45ff10749b339960e98314740a734c30d4b9f3337001f9e703d"},
    {"doom", "doom", "freedoom2.wad", "Freedoom 0.13.0", 28787748,
     "a8772e088847032510d97ba2312406a6998f21cbab44d4ff10696faa9c0ecd4b"},
};

constexpr DataPart kDataParts[] = {
    {"q1", "id1", "pak0.pak", PartUse::need, "episode 1",
     "start e1m1 e1m2 e1m3 e1m4 e1m5 e1m6 e1m7 e1m8", "gfx.wad"},
    {"q1", "id1", "pak1.pak", PartUse::need, "episodes 2 to 4",
     "e2m1 e2m2 e2m3 e2m4 e2m5 e2m6 e2m7 e3m1 e3m2 e3m3 e3m4 e3m5 e3m6 e3m7 e4m1 "
     "e4m2 e4m3 e4m4 e4m5 e4m6 e4m7 e4m8 end dm1 dm2 dm3 dm4 dm5 dm6",
     "gfx/pop.lmp"},
    {"q1", "hipnotic", "pak0.pak", PartUse::need, "the mission pack",
     "start hip1m1 hip1m2 hip1m3 hip1m4 hip1m5 hip2m1 hip2m2 hip2m3 hip2m4 hip2m5 "
     "hip2m6 hip3m1 hip3m2 hip3m3 hip3m4 hipdm1 hipend",
     "progs.dat"},
    {"q1", "rogue", "pak0.pak", PartUse::need, "the mission pack",
     "start r1m1 r1m2 r1m3 r1m4 r1m5 r1m6 r1m7 r2m1 r2m2 r2m3 r2m4 r2m5 r2m6 r2m7 "
     "r2m8 ctf1",
     "progs.dat"},
    {"q2", "baseq2", "pak0.pak", PartUse::need, "the single player game",
     "base1 base2 base3 train bunk1 ware1 ware2 jail1 jail2 jail3 jail4 jail5 "
     "security mintro mine1 mine2 mine3 mine4 fact1 fact2 fact3 power1 power2 cool1 "
     "waste1 waste2 waste3 biggun hangar1 hangar2 lab command strike space city1 "
     "city2 city3 boss1 boss2",
     "pics/colormap.pcx"},
    {"q2", "baseq2", "pak0.pak", PartUse::demo, "the demo", "demo1 demo2 demo3", ""},
    {"q2", "baseq2", "pak1.pak", PartUse::update, "the deathmatch maps",
     "q2dm1 q2dm2 q2dm3 q2dm4 q2dm5 q2dm6 q2dm7 q2dm8", ""},
    {"q2", "xatrix", "pak0.pak", PartUse::need, "the mission pack",
     "badlands industry outbase refinery w_treat xcompnd1 xcompnd2 xdm1 xdm2 xdm3 "
     "xdm4 xdm5 xdm6 xdm7 xhangar1 xhangar2 xintell xmoon1 xmoon2 xreactor xsewer1 "
     "xsewer2 xship xswamp xware",
     ""},
    {"q2", "rogue", "pak0.pak", PartUse::need, "the mission pack",
     "rmine1 rmine2 rlava1 rlava2 rware1 rware2 rbase1 rbase2 rhangar1 rhangar2 "
     "rsewer1 rsewer2 rammo1 rammo2 rboss rdm1 rdm2 rdm3 rdm4 rdm5 rdm6 rdm7 rdm8 "
     "rdm9 rdm10 rdm11 rdm12 rdm13 rdm14 runit2 runit3 runit4",
     ""},
    {"q3", "baseq3", "pak0.pk3", PartUse::need, "the game",
     "q3dm0 q3dm1 q3dm2 q3dm3 q3dm4 q3dm5 q3dm6 q3dm7 q3dm8 q3dm9 q3dm10 q3dm11 "
     "q3dm12 q3dm13 q3dm14 q3dm15 q3dm16 q3dm17 q3dm18 q3dm19 q3tourney1 q3tourney2 "
     "q3tourney3 q3tourney4 q3tourney5 q3tourney6 q3ctf1 q3ctf2 q3ctf3 q3ctf4",
     ""},
    {"q3", "demoq3", "pak0.pk3", PartUse::demo, "the demo", "q3dm1 q3dm7 q3dm17 q3tourney2", ""},
    {"q3", "missionpack", "pak0.pk3", PartUse::need, "the mission pack",
     "mpteam1 mpteam2 mpteam3 mpteam4 mpteam5 mpteam6 mpteam7 mpteam8 mpterra1 "
     "mpterra2 mpterra3 mptourney1 mptourney2 mptourney3 mptourney4 mpq3ctf1 "
     "mpq3ctf2 mpq3ctf3 mpq3ctf4 mpq3tourney6",
     ""},
    {"rtcw", "main", "pak0.pk3", PartUse::need, "what both halves share",
     "escape1 escape2 tram village1 crypt1 crypt2 church boss1 forest rocket baseout "
     "assault sfm factory trainyard swf norway xlabs boss2 dam village2 chateau dark "
     "dig castle end",
     ""},
    {"rtcw", "main", "sp_pak1.pk3", PartUse::single, "the single player game", "", ""},
    {"rtcw", "main", "sp_pak2.pk3", PartUse::single, "the single player game", "", ""},
    {"rtcw", "main", "mp_pak0.pk3", PartUse::multiplayer, "the multiplayer game",
     "mp_assault mp_base mp_beach mp_castle mp_depot mp_destruction mp_sub "
     "mp_village",
     ""},
    {"rtcw", "main", "mp_pak1.pk3", PartUse::multiplayer, "the multiplayer game", "", ""},
    {"rtcw", "main", "mp_pak2.pk3", PartUse::multiplayer, "the multiplayer game", "", ""},
};

}  // namespace

std::span<const KnownPack> known_packs() { return kKnownPacks; }
std::span<const DataPart> data_parts() { return kDataParts; }

const KnownPack* known_pack_of_size(uint64_t size) {
  const auto* it = std::ranges::find(kKnownPacks, size, &KnownPack::size);
  return it == std::end(kKnownPacks) ? nullptr : it;
}

const DataPart* part_named(std::string_view game, std::string_view folder, std::string_view name) {
  const DataPart* demo = nullptr;
  for (const DataPart& p : kDataParts) {
    if (p.game != game || p.folder != folder || p.name != name) continue;
    if (p.use != PartUse::demo) return &p;
    demo = &p;
  }
  return demo;
}

std::vector<std::string_view> maps_of(const DataPart& part) {
  std::vector<std::string_view> out;
  for (std::string_view rest = part.maps; !rest.empty();) {
    const size_t sp = rest.find(' ');
    out.push_back(rest.substr(0, sp));
    rest = sp == std::string_view::npos ? std::string_view() : rest.substr(sp + 1);
  }
  return out;
}

std::vector<const DataPart*> parts_of(std::span<const std::string> files) {
  std::vector<std::string_view> maps;  // by name, without the folder and the ending
  for (const std::string& f : files) {
    const std::string_view v = f;
    if (v.starts_with("maps/") && v.ends_with(".bsp") && v.rfind('/') == 4)
      maps.push_back(v.substr(5, v.size() - 9));
  }
  std::ranges::sort(maps);
  std::vector<const DataPart*> out;
  for (const DataPart& p : kDataParts) {
    const std::vector<std::string_view> need = maps_of(p);
    if (need.empty()) continue;
    const auto held = std::ranges::count_if(
        need, [&](std::string_view m) { return std::ranges::binary_search(maps, m); });
    if (static_cast<double>(held) >= kPartShare * static_cast<double>(need.size()))
      out.push_back(&p);
  }
  // The demo's maps are the full game's too, and a repack of a whole game holds its add-ons' maps.
  const auto full = [&](const DataPart* p) {
    return std::ranges::any_of(out, [&](const DataPart* o) {
      const Profile* g = find_profile(o->game);
      return o != p && o->game == p->game && o->use == PartUse::need && g != nullptr &&
             o->folder == g->base_dir && o->folder != p->folder;
    });
  };
  const auto demo_of_full = [&](const DataPart* p) {
    return p->use == PartUse::demo && std::ranges::any_of(out, [&](const DataPart* o) {
             return o->game == p->game && o->use != PartUse::demo;
           });
  };
  std::vector<const DataPart*> kept;
  for (const DataPart* p : out)
    if (!demo_of_full(p) && !full(p)) kept.push_back(p);
  return kept;
}

}  // namespace ge::classic::content
