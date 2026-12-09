// THE TEAM'S WORDS: every kind written and read back the same; the messages people type read as
// what they mean (colour codes and braces, other spellings, the old "enemy at mega" form, a timer
// with "delayed"); a server's team line split into its speaker and text.
//
// ge:summary Tests: team messages written and read back, players' spellings, team lines split
// ge:keywords test talk team-message parse_say say_text split_team_line timer status
// ge:skill shooter testing
#include "check.hpp"
#include "shooters_edge/bots/talk.hpp"

namespace bt = shooters_edge::bots;

TEST(every_kind_reads_back_as_written) {
  bt::SayStatus st;
  st.armor_kind = "ra";
  st.armor = 150;
  st.health = 100;
  st.weapon = "rl";
  st.ammo = 25;
  const bt::SayKind kinds[] = {bt::SayKind::report, bt::SayKind::took,        bt::SayKind::safe,
                               bt::SayKind::lost,   bt::SayKind::help,        bt::SayKind::coming,
                               bt::SayKind::point,  bt::SayKind::enemy,       bt::SayKind::have,
                               bt::SayKind::get,    bt::SayKind::enemy_power, bt::SayKind::over,
                               bt::SayKind::timer,  bt::SayKind::attack};
  for (bt::SayKind k : kinds) {
    bt::Said s;
    s.kind = k;
    s.loc = "quad-low";
    s.item = k == bt::SayKind::enemy ? "" : "quad";
    if (k == bt::SayKind::took || k == bt::SayKind::point || k == bt::SayKind::coming ||
        k == bt::SayKind::attack)
      s.item = "ra";
    s.secs = k == bt::SayKind::timer ? 15 : -1;
    if (k == bt::SayKind::report || k == bt::SayKind::safe || k == bt::SayKind::help) s.status = st;
    const std::string text = bt::say_text(s);
    const bt::Said r = bt::parse_say(text);
    CHECK_MSG(r.kind == k, std::string(bt::say_kind_name(k)) + ": \"" + text + "\" read as " +
                               bt::say_kind_name(r.kind));
    if (k != bt::SayKind::get && k != bt::SayKind::over && k != bt::SayKind::timer)
      CHECK_MSG(r.loc == "quad-low", text);
    if (k == bt::SayKind::timer) CHECK(r.item == "quad" && r.secs == 15);
    if (k == bt::SayKind::point || k == bt::SayKind::took || k == bt::SayKind::attack)
      CHECK_MSG(r.item == "ra", text);
    if (k == bt::SayKind::safe || k == bt::SayKind::report)
      CHECK_MSG(r.status.armor == 150 && r.status.health == 100 && r.status.weapon == "rl" &&
                    r.status.ammo == 25 && r.status.armor_kind == "ra",
                text);
  }
}

TEST(what_people_type_reads_as_meant) {
  CHECK(bt::parse_say("{&c0b0safe&cfff} $[{ra}$] ra:200 h:100 rl").kind == bt::SayKind::safe);
  CHECK(bt::parse_say("GOT RA").kind == bt::SayKind::took);
  CHECK(bt::parse_say("going quad").kind == bt::SayKind::coming);
  CHECK(bt::parse_say("going quad").item == "quad");
  const bt::Said e = bt::parse_say("enemy at mega");
  CHECK(e.kind == bt::SayKind::enemy && e.loc == "mh");
  CHECK(bt::parse_say("enemy quad [rl]").kind == bt::SayKind::enemy_power);
  const bt::Said d = bt::parse_say("quad delayed 12 secs");
  CHECK(d.kind == bt::SayKind::timer && d.secs == 12 && d.item == "quad");
  CHECK(bt::parse_say("ra in 10").item == "ra");
  CHECK(bt::parse_say("quad over").kind == bt::SayKind::over);
  CHECK(bt::parse_say("get pent!").kind == bt::SayKind::get);
  CHECK(bt::parse_say("150/100 rl").kind == bt::SayKind::report);
  CHECK(bt::parse_say("gg").kind == bt::SayKind::none);
  const bt::Said a = bt::parse_say("push ya [gl]");
  CHECK(a.kind == bt::SayKind::attack && a.item == "ya" && a.loc == "gl");
}

// The status binds of recorded matches: armor, its kind, health, the weapon and its ammunition,
// each read whichever way the bind glues them ("rl:91" is a launcher's 91 rockets, not armor).
TEST(a_status_bind_gives_armor_health_weapon_and_ammo) {
  const auto read = [](const char* text) { return bt::parse_say(text).status; };
  bt::SayStatus s = read("0/36/rl:91  RA");
  CHECK(s.armor == 0 && s.health == 36 && s.weapon == "rl" && s.ammo == 91);
  s = read("200r/142/rl:15  [top]");
  CHECK(s.armor == 200 && s.armor_kind == "ra" && s.health == 142 && s.ammo == 15);
  s = read("r111/78rl:0 window QUAD");
  CHECK(s.armor == 111 && s.armor_kind == "ra" && s.health == 78 && s.weapon == "rl" &&
        s.ammo == 0);
  s = read("x dare: y150/100 ssg:89  at rl");
  CHECK(s.armor == 150 && s.armor_kind == "ya" && s.health == 100 && s.weapon == "ssg" &&
        s.ammo == 89);
  s = read("safe RA rl:10");
  CHECK(s.armor == -1 && s.health == -1 && s.weapon == "rl" && s.ammo == 10);
  s = read("ra:150 h:100");
  CHECK(s.armor == 150 && s.armor_kind == "ra" && s.health == 100 && s.ammo == -1);
  CHECK(bt::parse_say("x dare: y150/100 rl:10  at quad").loc == "quad");
}

// The long tail of recorded matches' lines, each read as what it most often means.
TEST(the_long_tail_reads_as_meant) {
  bt::Said d = bt::parse_say(" drz: died at window high - 2");
  CHECK(d.kind == bt::SayKind::lost && d.loc == "window high" && d.enemies == 2);
  CHECK(bt::parse_say("x peki: status?").kind == bt::SayKind::ask);
  const bt::Said c = bt::parse_say(" Check Pent/Eyes ");
  CHECK(c.kind == bt::SayKind::ask && c.item == "pent");
  const bt::Said u = bt::parse_say("RL up!");
  CHECK(u.kind == bt::SayKind::up && u.item == "rl");
  CHECK(bt::parse_say(">HURT BAD<").kind == bt::SayKind::help);
  const bt::Said e = bt::parse_say("tc  dm4 ya  e:2");
  CHECK(e.kind == bt::SayKind::enemy && e.enemies == 2);
  const bt::Said t = bt::parse_say("golo:     PENTA <-10sec");
  CHECK(t.kind == bt::SayKind::timer && t.item == "pent" && t.secs == 10);
  CHECK(bt::parse_say("kan:  PENTA IN 1MIN").secs == 60);
  const bt::Said r = bt::parse_say(" drz: 0/100/sg:24  rl");
  CHECK(r.kind == bt::SayKind::report && r.loc == "rl" && r.status.ammo == 24);
  CHECK(bt::parse_say(" geno ya secured").kind == bt::SayKind::safe);
  CHECK(bt::parse_say("Quad #1 picked up.q").kind == bt::SayKind::took);
}

TEST(a_team_line_splits_into_speaker_and_text) {
  std::string name, text;
  CHECK(bt::split_team_line("(red2): safe [ra] ra:200 h:100 rl\n", name, text));
  CHECK(name == "red2" && text == "safe [ra] ra:200 h:100 rl");
  CHECK(!bt::split_team_line("red2: gg\n", name, text));
}

TEST(a_plan_line_reads_as_the_plan_its_words_mean) {
  const auto plan = [](const char* text) { return bt::parse_say(text); };
  for (const char* t : {"lets take quad", "all quad", "rush quad together", "Lets TAKE quad!"}) {
    const bt::Said s = plan(t);
    CHECK(s.kind == bt::SayKind::plan && s.plan == bt::Plan::take && s.item == "quad");
  }
  for (const char* t : {"camp ra and rl", "lets hold ra rl", "control ra + rl"}) {
    const bt::Said s = plan(t);
    CHECK(s.kind == bt::SayKind::plan && s.plan == bt::Plan::camp);
    CHECK(s.item == "ra" && s.item2 == "rl");
  }
  CHECK(plan("camp ra").plan == bt::Plan::camp && plan("camp ra").item2.empty());
  for (const char* t : {"free play", "go free", "play free now"})
    CHECK(plan(t).kind == bt::SayKind::plan && plan(t).plan == bt::Plan::free);
  for (const char* t : {"ok", "k", "np", "ok!"}) CHECK(plan(t).kind == bt::SayKind::ack);
  // Not plans: the old kinds keep their words.
  CHECK(plan("took quad").kind == bt::SayKind::took);
  CHECK(plan("enemy quad [ra]").kind == bt::SayKind::enemy_power);
  // Every wording a bot says reads back as its plan.
  for (int v = 0; v < 3; v++) {
    bt::Said s;
    s.kind = bt::SayKind::plan;
    s.plan = bt::Plan::camp;
    s.item = "ya";
    s.item2 = "gl";
    s.variant = v;
    const bt::Said r = bt::parse_say(bt::say_text(s));
    CHECK(r.plan == bt::Plan::camp && r.item == "ya" && r.item2 == "gl");
    s.plan = bt::Plan::take;
    CHECK(bt::parse_say(bt::say_text(s)).plan == bt::Plan::take);
    s.plan = bt::Plan::free;
    CHECK(bt::parse_say(bt::say_text(s)).plan == bt::Plan::free);
  }
}

TEST(a_pack_call_reads_as_a_pack_and_its_launcher) {
  const bt::Said s = bt::parse_say("rl pack [mh]");
  CHECK(s.kind == bt::SayKind::pack && s.item == "rl" && s.loc == "mh");
  CHECK(bt::parse_say("pack here [ra]").kind == bt::SayKind::pack);
  CHECK(bt::parse_say("took rl pack").kind == bt::SayKind::took);  // taken, not called
  bt::Said w;
  w.kind = bt::SayKind::pack;
  w.item = "rl";
  w.loc = "ya";
  const bt::Said r = bt::parse_say(bt::say_text(w));
  CHECK(r.kind == bt::SayKind::pack && r.item == "rl" && r.loc == "ya");
}

TEST(a_floor_traps_call_reads_back_as_a_trap) {
  // `floortrap`: the presser's call, as written and as a person types it.
  bt::Said s;
  s.kind = bt::SayKind::trap;
  s.loc = "big";
  const std::string text = bt::say_text(s);
  CHECK(text == "trap [big]");
  CHECK(bt::parse_say(text).kind == bt::SayKind::trap);
  CHECK(bt::parse_say("TRAP!").kind == bt::SayKind::trap ||
        bt::parse_say("trap").kind == bt::SayKind::trap);
}

// The wordings of recorded matches' team lines (the most common ones the reader once missed).
TEST(recorded_matches_wordings_read_as_meant) {
  const auto kind = [](const char* t) { return bt::parse_say(t).kind; };
  CHECK(kind("affirmative") == bt::SayKind::ack);
  CHECK(kind("roger that") == bt::SayKind::ack);
  CHECK(kind("ON MY WAY!") == bt::SayKind::coming);
  const bt::Said at = bt::parse_say("at RED ARMOR");
  CHECK(at.kind == bt::SayKind::report && at.loc == "ra");
  const bt::Said im = bt::parse_say("I'm @YA");
  CHECK(im.kind == bt::SayKind::report && im.loc == "ya");
  const bt::Said nmy = bt::parse_say("kan:  NMY quad ");
  CHECK(nmy.kind == bt::SayKind::enemy_power && nmy.item == "quad");
  CHECK(bt::parse_say(" QUAD nmy").kind == bt::SayKind::enemy_power);
  const bt::Said fr = bt::parse_say("friendly QUAD!");
  CHECK(fr.kind == bt::SayKind::have && fr.item == "quad");
  CHECK(kind("spc  Quad Now!") == bt::SayKind::have);
  const bt::Said need = bt::parse_say("I NEED A RL, SAVE PACKS!");
  CHECK(need.kind == bt::SayKind::help && need.item == "rl");
  const bt::Said to = bt::parse_say("QUAD-->RED ARMOR");
  CHECK(to.kind == bt::SayKind::coming && to.item == "quad");
  const bt::Said pent = bt::parse_say("PENT-->1 min");
  CHECK(pent.kind == bt::SayKind::timer && pent.item == "pent" && pent.secs == 60);
  CHECK(kind("x peki: get quad") == bt::SayKind::get);
  CHECK(kind(" QUAD killed") == bt::SayKind::over);
  CHECK(kind("in WATER") == bt::SayKind::report);
  CHECK(kind("RL") == bt::SayKind::have);
}

TEST(a_lines_place_is_only_a_place) {
  // A score in brackets is no place: the item named is ("quad lost [0-1]").
  CHECK(bt::parse_say("quad lost [0-1]").loc == "quad");
  CHECK(bt::parse_say(" lost [0-2]").loc.empty());
  // The line's chatter is not where anything is.
  CHECK(bt::parse_say("ENEMY AT/HAS:").loc.empty());
  CHECK(bt::parse_say("you take!").loc.empty());
  CHECK(bt::parse_say("Position Secured!").loc.empty());
  CHECK(bt::parse_say("discharge threat").loc.empty());
  CHECK(bt::parse_say(" ARMOR AT ra-up").loc == "ra-up");
  // A short tag before a status is the speaker's, not his place.
  CHECK(bt::parse_say("spc  147/100/sg:25  Pent").loc == "pent");
  CHECK(bt::parse_say("camping ya rl:80").loc == "ya");
  // Real places stay as they were.
  CHECK(bt::parse_say("enemy at mega").loc == "mh");
  CHECK(bt::parse_say("nev: 0/100/sg:24 rl[low]").loc == "rl low");
}
