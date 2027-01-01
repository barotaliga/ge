// The screen before a broadcast's first picture (tv_waiting_screen.hpp).
//
// ge:summary The game's console background and the waiting line, drawn with a 2D pass of its own
// ge:keywords tv live starts-in countdown waiting canvas conback
// ge:skill net ui replay
// ge:test tests/shooters_edge_tv_live_test.cpp
#include "shooters_edge/client/tv/tv_waiting_screen.hpp"

#include <utility>

#include "console/console.hpp"
#include "console/view.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/ui_pass.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/menu/classic_console.hpp"

namespace shooters_edge::client {

namespace gg = ge::gpu;
namespace gr = ge::render;

struct TvWaitingScreen::Drawn {
  ge::console::Console console;
  ge::console::ConsoleView view{console};
  // The look and the pictures it is a view into, whole anew for another game.
  struct Look {
    ClassicPictures pictures;
    ge::classic::ClassicConsole console;
  };
  std::unique_ptr<Look> look = std::make_unique<Look>();  // off: the engine's own letters
  const GameAdapter* game = nullptr;                      // whose look it is
  bool header_read = false;
  gg::PipelineSet pipelines;
  gr::UiPass ui;
  gr::FrameRecorder rec;
  ge::ui::DrawList list;
  bool built = false, tried = false, tried_packs = false;

  bool read(const SearchPath& files, const GameAdapter& of) {
    if (game == &of) return true;
    auto l = std::make_unique<Look>();
    l->pictures = load_classic_pictures(files, false, {}, &of);
    menu::classic_console(l->pictures.menu, l->console);
    if (!l->console.on()) return false;
    look = std::move(l);
    game = &of;
    ui = {};  // its pictures are named by where they lie: none of the last look's may stay
    tried = false;
    return true;
  }
  void pick(const SearchPath& files, const ge::tv::Watch& watch) {
    if (!std::exchange(tried_packs, true))
      for (const ClientModule* m : client_modules())
        if (m->adapter != nullptr && read(files, m->adapter())) break;
    if (header_read || !watch.have_header) return;
    header_read = true;
    ge::replay::StreamReader reader;
    std::string error;
    if (!ge::replay::read_stream_header(watch.stream, reader, error)) return;
    if (const ClientModule* m = module_of_recordings(reader.header.game);
        m != nullptr && m->adapter != nullptr)
      read(files, m->adapter());
  }
};

TvWaitingScreen::TvWaitingScreen() : drawn_(std::make_unique<Drawn>()) {}
TvWaitingScreen::~TvWaitingScreen() = default;

void TvWaitingScreen::draw(gg::Device& device, const SearchPath& files, const ge::tv::Watch& watch,
                           std::string_view line, const wgpu::TextureView& target,
                           wgpu::TextureFormat format, uint32_t w, uint32_t h) {
  Drawn& d = *drawn_;
  d.pick(files, watch);
  if (!d.tried) {
    d.tried = true;
    d.pipelines = {};
    gr::create_ui_pass(device, d.pipelines, d.ui, format);
    d.built = d.pipelines.finish(device);
    d.rec.init(device, "tv.waiting", 1);
  }
  if (!d.built) return;
  const ge::classic::ClassicConsole& look = d.look->console;
  d.list.begin(static_cast<int>(w), static_cast<int>(h));
  draw_title_backdrop(d.list, look, static_cast<int>(w), static_cast<int>(h), true);
  ge::classic::draw_game_centre(d.list, d.view, look, line);
  gr::prepare_ui(device, d.ui, d.list, w, h);
  d.rec.begin_frame(device);
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  gr::encode_ui(d.ui, d.pipelines, d.rec, e, target);  // the backdrop covers it whole
  d.rec.end_frame(e);
  const wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
  d.rec.after_submit(device);
}

}  // namespace shooters_edge::client
