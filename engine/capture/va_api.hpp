// VA-API, LOADED WHEN IT IS THERE (docs/replays.md § The platform's encoders): the Linux interface
// to a graphics card's video encoder. The program links nothing of it: the two libraries
// (libva.so.2, libva-drm.so.2) are the player's own, opened the first time an encoder is asked for
// and found missing without harm, so one binary runs with and without them. Its headers (MIT) are
// downloaded at configure time (cmake/Vaapi.cmake) for the types and the structures alone.
//
// Every call goes through a TABLE of the library's functions, and the table can be swapped
// (`va_use`): the simulated driver (va_sim.hpp) is another table, so the encoder's own code runs
// whole on a machine with no graphics card.
//
// Included by the VA-API files alone (vaapi.cpp, va_sim.cpp), with GE_VAAPI on.
//
// ge:summary VA-API's functions as a table loaded at run time, and the graphics cards' nodes
// ge:keywords vaapi libva va-api dlopen render-node dri linux graphics-card function-table
// ge:skill replay
// ge:test tests/capture_vaapi_test.cpp
#pragma once

#if GE_VAAPI

#include <va/va.h>

#include <string>
#include <vector>

namespace ge::capture {

struct VaTable {
  // The graphics cards to try, in order ("/dev/dri/renderD128"), and one opened as a display
  // (null when it cannot be) and let go again.
  std::vector<std::string> (*nodes)() = nullptr;
  VADisplay (*open_node)(const std::string& node, int& handle) = nullptr;
  void (*close_node)(int handle) = nullptr;

  decltype(&::vaInitialize) Initialize = nullptr;
  decltype(&::vaTerminate) Terminate = nullptr;
  decltype(&::vaErrorStr) ErrorStr = nullptr;
  decltype(&::vaQueryVendorString) QueryVendorString = nullptr;
  decltype(&::vaSetErrorCallback) SetErrorCallback = nullptr;
  decltype(&::vaSetInfoCallback) SetInfoCallback = nullptr;
  decltype(&::vaMaxNumEntrypoints) MaxNumEntrypoints = nullptr;
  decltype(&::vaQueryConfigEntrypoints) QueryConfigEntrypoints = nullptr;
  decltype(&::vaGetConfigAttributes) GetConfigAttributes = nullptr;
  decltype(&::vaCreateConfig) CreateConfig = nullptr;
  decltype(&::vaDestroyConfig) DestroyConfig = nullptr;
  decltype(&::vaCreateSurfaces) CreateSurfaces = nullptr;
  decltype(&::vaDestroySurfaces) DestroySurfaces = nullptr;
  decltype(&::vaCreateContext) CreateContext = nullptr;
  decltype(&::vaDestroyContext) DestroyContext = nullptr;
  decltype(&::vaCreateBuffer) CreateBuffer = nullptr;
  decltype(&::vaDestroyBuffer) DestroyBuffer = nullptr;
  decltype(&::vaMapBuffer) MapBuffer = nullptr;
  decltype(&::vaUnmapBuffer) UnmapBuffer = nullptr;
  decltype(&::vaCreateImage) CreateImage = nullptr;
  decltype(&::vaDestroyImage) DestroyImage = nullptr;
  decltype(&::vaDeriveImage) DeriveImage = nullptr;
  decltype(&::vaPutImage) PutImage = nullptr;
  decltype(&::vaBeginPicture) BeginPicture = nullptr;
  decltype(&::vaRenderPicture) RenderPicture = nullptr;
  decltype(&::vaEndPicture) EndPicture = nullptr;
  decltype(&::vaSyncSurface) SyncSurface = nullptr;
};

// The table in use: the one given to `va_use`, else the machine's own library; null, with `why`,
// when the library is not installed.
const VaTable* va_table(std::string& why);
// Another table in its place (a simulated driver); null: the machine's own again.
void va_use(const VaTable* table);

}  // namespace ge::capture

#endif
