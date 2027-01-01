# The platform layer (engine/platform, GE_PLATFORM, cmake/SDL.cmake): the window, input, the
# frame's clock and the audio device over SDL3. Optional, and nothing else depends on it: the
# simulation, the plugins and their tests build without it. Not published yet (a consumer would
# need SDL3 from the package too).
ge_module(ge_platform)
if(GE_PLATFORM)
  add_library(ge_platform STATIC engine/platform/window.cpp engine/platform/audio.cpp
    engine/platform/devices.cpp engine/platform/pacing.cpp engine/platform/window_cvars.cpp
    engine/platform/screen_settings.cpp engine/platform/microphone.cpp
    engine/platform/reveal.cpp engine/platform/folder_access.cpp engine/platform/raw_mouse.cpp
    engine/platform/x11_errors.cpp engine/platform/controls_deck.cpp
    engine/platform/controls_deck_watch.cpp)
  target_link_libraries(ge_platform PUBLIC ge_core ge_input ge_console ge_prof ge_ui ge_net PRIVATE ge_play SDL3::SDL3-static)
  if(APPLE)
    target_link_libraries(ge_platform PRIVATE "-framework CoreGraphics"  # the layer's HDR colour space
      "-framework CoreFoundation"  # folder_access.cpp's bookmarks
      "-framework GameController")  # raw_mouse.cpp's mice (raw counts)
  endif()
endif()
