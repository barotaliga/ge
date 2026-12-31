// A mod's own Quake III Arena menus hosted (q3_ui_host.hpp): its calls answered by subject, the
// client's record, its entry commands.
//
// ge:summary A mod's own Quake III Arena menus hosted: calls, the client record, keys handed in
// ge:keywords q3 ui ui-host system-call client-state key-binding menu-module
// ge:skill quakec shooter ui
// ge:test tests/shooters_edge_q3_ui_host_test.cpp
#include "shooters_edge/games/q3/client/q3_ui_host.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "console/cvar.hpp"
#include "gen3/keys.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "quakec/qvm.hpp"

namespace shooters_edge::client {

namespace gp = ge::quakec;
namespace vm3 = server::q3vm;

struct Q3UiVm : Q3ScreenModule {
  Q3UiHost lent;
  Q3Ui* ui = nullptr;
  int32_t real_ms = 0;
  std::array<bool, 256> down{};      // the keys held, as it was told
  std::vector<std::string> written;  // the settings it has set, each once, in order
};

namespace {

// The client's record: how far the connection is, (packets sent), the player's number, the
// server's name, (an update's text, a message).
struct ClientRecord {
  static constexpr int32_t kState = 0, kClient = 8, kServer = 12, kText = 1024,
                           kSize = 12 + 3 * kText;
};
constexpr int32_t kNotConnected = 1, kPlaying = 8;
// The versions it may answer: the game's own and the one before, which takes the same calls.
constexpr int32_t kApiVersion = 6, kOlderApiVersion = 4;

// The module's entry commands, in its own order.
enum Entry : uint8_t {
  kVersion,
  kStart,
  kStop,
  kKey,
  kMouse,
  kRefresh,
  kFullscreen,
  kOpen,
  kConsoleLine,
  kConnecting,
  kOwnKey
};

std::string text_of(Q3UiVm& m, const int32_t* a, int i) { return vm3::text_at(m.vm, a[i]); }

void note_written(Q3UiVm& m, const std::string& name) {
  for (const std::string& w : m.written)
    if (ge::gen3::same_text(w, name)) return;
  m.written.push_back(name);
}

// A setting as the menus read it. In a match the server's own come from what it tells its players
// (the map, the limits, its name), which the player's console may not hold: a match runs on a
// server of its own, even one this window hosts. One the menus have set is theirs again.
std::string value_of(Q3UiVm& m, const std::string& name) {
  const bool set = std::any_of(m.written.begin(), m.written.end(),
                               [&](const std::string& w) { return ge::gen3::same_text(w, name); });
  if (m.lent.told != nullptr && !set) {
    std::string value = ge::gen3::packet_info_value((*m.lent.told)[0], name);
    if (!value.empty()) return value;
  }
  return vm3::setting_value(m, name);
}

int32_t give_client(Q3UiVm& m, int32_t to) {
  uint8_t* p = gp::qvm_ptr(m.vm, to, ClientRecord::kSize, "the client's record");
  if (p == nullptr) return 0;
  std::memset(p, 0, ClientRecord::kSize);
  vm3::put<int32_t>(p + ClientRecord::kState, m.lent.told != nullptr ? kPlaying : kNotConnected);
  vm3::put<int32_t>(p + ClientRecord::kClient, m.lent.client);
  const std::string& name = m.lent.server;
  const size_t n = std::min<size_t>(name.size(), ClientRecord::kText - 1);
  std::copy_n(name.begin(), n, p + ClientRecord::kServer);
  p[ClientRecord::kServer + n] = 0;
  return 0;
}

// A text of the match being played: true when there is one.
int32_t give_text(Q3UiVm& m, const int32_t* a) {
  vm3::hand_text(m, a[2], a[3], "");
  if (m.lent.told == nullptr || a[1] < 0 || a[1] >= static_cast<int32_t>((*m.lent.told).size()))
    return 0;
  const std::string& text = (*m.lent.told)[static_cast<size_t>(a[1])];
  if (text.empty()) return 0;
  vm3::hand_text(m, a[2], a[3], text);
  return 1;
}

std::string number_text(float v) {
  char buf[48];
  if (static_cast<float>(static_cast<int32_t>(v)) == v)
    std::snprintf(buf, sizeof buf, "%d", static_cast<int32_t>(v));
  else
    std::snprintf(buf, sizeof buf, "%f", static_cast<double>(v));
  return buf;
}

// THE CALLS, by number: each answers one call from its arguments (`a[0]` its number).
using Answer = int32_t (*)(Q3UiVm& m, const int32_t* a);
template <int32_t (*F)(server::Q3ModuleCore&, const int32_t*)>
int32_t core_row(Q3UiVm& m, const int32_t* a) {
  return F(m, a);
}
int32_t nothing(Q3UiVm&, const int32_t*) { return 0; }
int32_t none_text_1(Q3UiVm& m, const int32_t* a) { return vm3::hand_text(m, a[1], a[2], ""); }

constexpr int32_t kOwnCount = 88, kSharedFirst = 100;
const std::array<Answer, 9> kShared = {
    &core_row<vm3::fill_bytes>,  &core_row<vm3::copy_bytes>, &core_row<vm3::copy_text>,
    &core_row<vm3::sine>,        &core_row<vm3::cosine>,     &core_row<vm3::arc_tangent2>,
    &core_row<vm3::square_root>, &core_row<vm3::round_down>, &core_row<vm3::round_up>,
};

std::array<Answer, kOwnCount> own_calls() {
  std::array<Answer, kOwnCount> t{};
  t.fill(&nothing);
  // The console and the settings.
  t[0] = [](Q3UiVm& m, const int32_t* a) {
    gp::qvm_raise(m.vm, "the mod's menus gave up: " + text_of(m, a, 1));
    return 0;
  };
  t[1] = [](Q3UiVm& m, const int32_t* a) {
    m.out->printed += text_of(m, a, 1);
    return 0;
  };
  t[2] = [](Q3UiVm& m, const int32_t*) { return m.real_ms; };
  t[3] = [](Q3UiVm& m, const int32_t* a) {
    const std::string name = text_of(m, a, 1);
    vm3::set_setting(m, name, text_of(m, a, 2));
    note_written(m, name);
    return 0;
  };
  t[4] = [](Q3UiVm& m, const int32_t* a) {
    const std::string v = value_of(m, text_of(m, a, 1));
    return std::bit_cast<int32_t>(static_cast<float>(std::atof(v.c_str())));
  };
  t[5] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[2], a[3], value_of(m, text_of(m, a, 1)));
  };
  t[6] = [](Q3UiVm& m, const int32_t* a) {
    const std::string name = text_of(m, a, 1);
    vm3::set_setting(m, name, number_text(vm3::as_float(a[2])));
    note_written(m, name);
    return 0;
  };
  t[7] = [](Q3UiVm& m, const int32_t* a) {
    const std::string name = text_of(m, a, 1);
    if (const ge::console::Cvar* c = m.host.cvars->find(name)) {
      const std::string back = c->fallback;
      vm3::set_setting(m, name, back);
    } else if (const ge::console::Synonym* s = m.host.cvars->synonym(name);
               s != nullptr && s->target != nullptr) {
      const std::string ours = s->target->name, back = s->target->fallback;
      vm3::set_setting(m, ours, back);
    }
    return 0;
  };
  t[8] = [](Q3UiVm& m, const int32_t* a) {
    const std::string name = text_of(m, a, 1);
    if (!vm3::has_setting(m, name)) vm3::set_setting(m, name, text_of(m, a, 2));
    return 0;
  };
  t[9] = [](Q3UiVm& m, const int32_t* a) { return vm3::hand_text(m, a[2], a[3], ""); };
  t[50] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::register_setting(m, a[1], text_of(m, a, 2), text_of(m, a, 3));
  };
  t[51] = [](Q3UiVm& m, const int32_t* a) { return vm3::refresh_setting(m, a[1]); };
  t[10] = [](Q3UiVm& m, const int32_t*) { return static_cast<int32_t>(m.words.size()); };
  t[11] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[2], a[3], vm3::word(m, a[1]));
  };
  t[12] = [](Q3UiVm& m, const int32_t* a) {
    m.out->console.push_back(text_of(m, a, 2));
    return 0;
  };
  // Files.
  t[13] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::open_file(m, text_of(m, a, 1), a[2], a[3]);
  };
  t[14] = [](Q3UiVm& m, const int32_t* a) { return vm3::read_file(m, a[1], a[2], a[3]); };
  t[15] = [](Q3UiVm& m, const int32_t* a) { return vm3::write_file(m, a[1], a[2], a[3]); };
  t[16] = [](Q3UiVm& m, const int32_t* a) {
    vm3::close_file(m, a[1]);
    return 0;
  };
  t[17] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::list_files(m, text_of(m, a, 1), text_of(m, a, 2), a[3], a[4]);
  };
  t[86] = [](Q3UiVm& m, const int32_t* a) { return vm3::seek_file(m, a[1], a[2], a[3]); };
  // Pictures, models and the scene.
  t[18] = [](Q3UiVm& m, const int32_t* a) {
    return q3screen::name_handle(m, Q3CgameName::model, text_of(m, a, 1));
  };
  t[19] = [](Q3UiVm& m, const int32_t* a) {
    return q3screen::name_handle(m, Q3CgameName::skin, text_of(m, a, 1));
  };
  t[20] = [](Q3UiVm& m, const int32_t* a) {
    return q3screen::name_handle(m, Q3CgameName::picture, text_of(m, a, 1));
  };
  t[21] = [](Q3UiVm& m, const int32_t*) {
    m.pending = Q3CgameScene{};
    return 0;
  };
  t[22] = [](Q3UiVm& m, const int32_t* a) { return q3screen::lay_thing(m, a[1]); };
  t[23] = [](Q3UiVm& m, const int32_t*) {
    ++m.pending.polys;
    return 0;
  };
  t[24] = [](Q3UiVm& m, const int32_t*) {
    ++m.pending.lights;
    return 0;
  };
  t[25] = [](Q3UiVm& m, const int32_t* a) { return q3screen::draw_view(m, a[1]); };
  t[26] = [](Q3UiVm& m, const int32_t* a) { return q3screen::set_colour(m, a[1]); };
  t[27] = [](Q3UiVm& m, const int32_t* a) { return q3screen::draw_picture(m, a); };
  t[29] = [](Q3UiVm& m, const int32_t* a) { return q3screen::place_tag(m, a[1]); };
  t[56] = [](Q3UiVm& m, const int32_t* a) { return q3screen::model_bounds(m, a); };
  t[55] = [](Q3UiVm& m, const int32_t* a) { return q3screen::register_font(m, a[2], a[3]); };
  // Script sources: the mod's menu files read through the game's preprocessor.
  t[57] = [](Q3UiVm& m, const int32_t* a) { return vm3::add_global_define(m, text_of(m, a, 1)); };
  t[58] = [](Q3UiVm& m, const int32_t* a) { return vm3::load_source(m, text_of(m, a, 1)); };
  t[59] = [](Q3UiVm& m, const int32_t* a) { return vm3::free_source(m, a[1]); };
  t[60] = [](Q3UiVm& m, const int32_t* a) { return vm3::read_source_token(m, a[1], a[2]); };
  t[61] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::source_file_and_line(m, a[1], a[2], a[3]);
  };
  // Sound.
  t[31] = [](Q3UiVm& m, const int32_t* a) {
    return q3screen::name_handle(m, Q3CgameName::sound, text_of(m, a, 1));
  };
  t[32] = [](Q3UiVm& m, const int32_t* a) {
    Q3CgameSound s;
    s.local = true;
    s.sound = a[1];
    s.channel = a[2];
    m.out->sounds.push_back(s);
    return 0;
  };
  t[62] = [](Q3UiVm& m, const int32_t*) {
    m.ui->music.clear();
    return 0;
  };
  t[63] = [](Q3UiVm& m, const int32_t* a) {
    m.ui->music = text_of(m, a, 1);
    return 0;
  };
  // Keys.
  t[33] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[2], a[3], ge::gen3::key_name(a[1]));
  };
  t[34] = [](Q3UiVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[2], a[3], m.lent.binding ? m.lent.binding(a[1]) : std::string());
  };
  t[35] = [](Q3UiVm& m, const int32_t* a) {
    if (m.lent.bind) m.lent.bind(a[1], text_of(m, a, 2));
    return 0;
  };
  t[36] = [](Q3UiVm& m, const int32_t* a) {
    return a[1] >= 0 && a[1] < 256 && m.down[static_cast<size_t>(a[1])] ? 1 : 0;
  };
  t[37] = [](Q3UiVm& m, const int32_t*) { return m.ui->overstrike ? 1 : 0; };
  t[38] = [](Q3UiVm& m, const int32_t* a) {
    m.ui->overstrike = a[1] != 0;
    return 0;
  };
  t[39] = [](Q3UiVm& m, const int32_t*) {
    m.down.fill(false);
    return 0;
  };
  t[40] = [](Q3UiVm& m, const int32_t*) { return m.ui->catcher; };
  t[41] = [](Q3UiVm& m, const int32_t* a) {
    m.ui->catcher = a[1];
    return 0;
  };
  t[42] = &none_text_1;  // the clipboard: empty
  // The client and the screen.
  t[43] = [](Q3UiVm& m, const int32_t* a) { return q3screen::give_screen(m, a[1]); };
  t[44] = [](Q3UiVm& m, const int32_t* a) { return give_client(m, a[1]); };
  t[45] = &give_text;
  t[52] = [](Q3UiVm&, const int32_t*) { return 0x1000000; };
  t[64] = [](Q3UiVm& m, const int32_t* a) { return vm3::tell_date(m, a[1]); };
  // No servers listed or pinged: every list is empty, every ping unanswered.
  t[48] = [](Q3UiVm& m, const int32_t* a) {
    vm3::hand_text(m, a[2], a[3], "");
    if (uint8_t* p = gp::qvm_ptr(m.vm, a[4], 4, "a ping's time")) vm3::put<int32_t>(p, 0);
    return 0;
  };
  t[49] = [](Q3UiVm& m, const int32_t* a) { return vm3::hand_text(m, a[2], a[3], ""); };
  t[66] = t[67] = [](Q3UiVm& m, const int32_t* a) { return vm3::hand_text(m, a[3], a[4], ""); };
  t[83] = [](Q3UiVm&, const int32_t*) { return -1; };
  // No CD key is asked for.
  t[53] = &none_text_1;
  t[81] = [](Q3UiVm&, const int32_t*) { return 1; };
  // Films: play, stop, run, draw, place.
  t[75] = [](Q3UiVm& m, const int32_t* a) { return q3screen::film_call(m, 0, a, m.real_ms); };
  t[76] = [](Q3UiVm& m, const int32_t* a) { return q3screen::film_call(m, 1, a, m.real_ms); };
  t[77] = [](Q3UiVm& m, const int32_t* a) { return q3screen::film_call(m, 2, a, m.real_ms); };
  t[78] = [](Q3UiVm& m, const int32_t* a) { return q3screen::film_call(m, 3, a, m.real_ms); };
  t[79] = [](Q3UiVm& m, const int32_t* a) { return q3screen::film_call(m, 4, a, m.real_ms); };
  return t;
}
const std::array<Answer, kOwnCount> kOwn = own_calls();

int32_t answer(void* user, gp::Qvm& vm, const int32_t* a) {
  Q3UiVm& m = *static_cast<Q3UiVm*>(user);
  const int32_t n = a[0];
  Answer row = nullptr;
  if (n >= 0 && n < kOwnCount) row = kOwn[static_cast<size_t>(n)];
  if (n >= kSharedFirst && n < kSharedFirst + static_cast<int32_t>(kShared.size()))
    row = kShared[static_cast<size_t>(n - kSharedFirst)];
  if (row != nullptr) return row(m, a);
  gp::qvm_raise(vm, "the mod's menus asked for something this client does not have (call " +
                        std::to_string(n) + ")");
  return 0;
}

bool enter(Q3Ui& ui, Q3CgameFrame* out, Entry entry, int32_t a0 = 0, int32_t a1 = 0,
           int32_t* result = nullptr) {
  if (!ui.vm || !ui.fault.empty()) return false;
  Q3UiVm& m = *ui.vm;
  m.ui = &ui;
  Q3CgameFrame scratch;
  m.out = out != nullptr ? out : &scratch;
  const int32_t r = gp::qvm_call(m.vm, entry, a0, a1);
  m.out = nullptr;
  if (!m.vm.fault.empty()) {
    ui.fault = m.vm.fault;
    return false;
  }
  if (result != nullptr) *result = r;
  return true;
}

}  // namespace

bool q3_ui_load(Q3Ui& ui, std::span<const uint8_t> file, Q3UiHost host, std::string& error) {
  if (host.core.cvars == nullptr) {
    error = "a mod's menus need the client's settings";
    return false;
  }
  auto m = std::make_shared<Q3UiVm>();
  if (!gp::load_qvm(file, m->vm, error)) return false;
  m->image.assign(file.begin(), file.end());
  m->host = host.core;
  m->width = host.width, m->height = host.height;
  m->has = host.has;
  m->bounds = host.bounds;
  m->lent = std::move(host);
  m->vm.syscall = &answer;
  m->vm.user = m.get();
  ui = Q3Ui{};
  ui.vm = std::move(m);
  int32_t version = 0;
  if (!enter(ui, nullptr, kVersion, 0, 0, &version)) {
    error = ui.fault;
    ui = Q3Ui{};
    return false;
  }
  if (version != kApiVersion && version != kOlderApiVersion) {
    error = "the menus answer version " + std::to_string(version) + ", not this game's " +
            std::to_string(kApiVersion) + " or " + std::to_string(kOlderApiVersion);
    ui = Q3Ui{};
    return false;
  }
  return true;
}

bool q3_ui_start(Q3Ui& ui, int32_t real_ms, Q3CgameFrame& out) {
  if (!ui.vm) return false;
  ui.vm->real_ms = real_ms;
  return enter(ui, &out, kStart);
}

bool q3_ui_open(Q3Ui& ui, Q3UiMenu menu, Q3CgameFrame& out) {
  return enter(ui, &out, kOpen, static_cast<int32_t>(menu));
}

void q3_ui_match(Q3Ui& ui, const std::vector<std::string>* told, int32_t client) {
  if (!ui.vm) return;
  ui.vm->lent.told = told;
  ui.vm->lent.client = client;
}

bool q3_ui_key(Q3Ui& ui, int32_t key, bool down, Q3CgameFrame& out) {
  if (!ui.vm) return false;
  if (key >= 0 && key < 256) ui.vm->down[static_cast<size_t>(key)] = down;
  return enter(ui, &out, kKey, key, down ? 1 : 0);
}

bool q3_ui_char(Q3Ui& ui, int32_t character, Q3CgameFrame& out) {
  return enter(ui, &out, kKey, character | ge::gen3::kCharFlag, 1);
}

bool q3_ui_mouse(Q3Ui& ui, int32_t dx, int32_t dy, Q3CgameFrame& out) {
  return enter(ui, &out, kMouse, dx, dy);
}

bool q3_ui_refresh(Q3Ui& ui, int32_t real_ms, Q3CgameFrame& out) {
  if (!ui.vm) return false;
  ui.vm->real_ms = real_ms;
  ui.vm->colour = ge::gen3::ScreenTint{};
  return enter(ui, &out, kRefresh, real_ms);
}

bool q3_ui_fullscreen(Q3Ui& ui) {
  int32_t full = 0;
  return enter(ui, nullptr, kFullscreen, 0, 0, &full) && full != 0;
}

bool q3_ui_console(Q3Ui& ui, std::span<const std::string_view> words, Q3CgameFrame& out) {
  if (!ui.vm) return false;
  ui.vm->words.assign(words.begin(), words.end());
  int32_t took = 0;
  return enter(ui, &out, kConsoleLine, ui.vm->real_ms, 0, &took) && took != 0;
}

const Q3ScreenModule* q3_ui_module(const Q3Ui& ui) { return ui.vm.get(); }
Q3ScreenModule* q3_ui_module(Q3Ui& ui) { return ui.vm.get(); }

std::span<const std::string> q3_ui_written(const Q3Ui& ui) {
  return ui.vm ? std::span<const std::string>(ui.vm->written) : std::span<const std::string>();
}

}  // namespace shooters_edge::client
