// THE STREAM IN THE WINDOW: client/window/window_stream.hpp and client/window/stream_picture.hpp
// tied to the window's console, menu, frames and sound.
//
// - The picture is taken of the frame as shown, then the light is drawn over that frame, then it is
//   put up: what a viewer gets never has the light.
// - A frame made between two (vid_framegen) is shown with the light as well, and never streamed.
//
// ge:summary The window's side of a live stream: wired, followed, its frames and sound given
// ge:keywords stream live wire_stream stream_frame stream_take stream_present pull_streamed
// ge:keywords main-stages
// ge:skill replay shooter
#include <string>

#include "platform/window.hpp"
#include "shooters_edge/client/window/main_internal.hpp"

namespace shooters_edge::client::detail::main_window {

void wire_stream(MainEarly& early) {
  early.stream.add_settings(early.console);
  early.game_menu.stream_page().set_desk(early.stream.desk());
}

void stream_frame(MainRun& r) {
  for (const std::string& line : r.early.stream.frame(ge::platform::now_ns()))
    r.early.console.print(line);
}

void stream_take(ge::gpu::Device& device, MainEarly& early, MainLate& late) {
  late.stream_picture.take(device, early.stream, shown_target(late.frame_gen.get(), late.surface),
                           ge::platform::now_ns());
}

void stream_present(ge::gpu::Device& device, MainEarly& early, MainLate& late) {
  late.stream_picture.light(device, early.stream, late.surface.frame_target(),
                            ge::platform::now_ns());
  late.surface.present();
}

void pull_streamed(float* out, int frames, void* user) {
  const auto* sound = static_cast<const StreamedSound*>(user);
  sound->synth->render(out, frames);
  sound->stream->heard(out, frames, ge::platform::now_ns());
}

}  // namespace shooters_edge::client::detail::main_window
