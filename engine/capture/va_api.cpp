// VA-API loaded at run time (va_api.hpp).
//
// ge:summary libva opened with dlopen, its functions found by name, the render nodes listed
// ge:keywords vaapi libva dlopen dlsym render-node dri
// ge:skill replay
// ge:test tests/capture_vaapi_test.cpp
#include "capture/va_api.hpp"

#if GE_VAAPI

#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>

#include <atomic>

namespace ge::capture {

namespace {

std::atomic<const VaTable*> g_used{nullptr};

using GetDisplayDrm = VADisplay (*)(int fd);
GetDisplayDrm g_get_display = nullptr;

std::vector<std::string> render_nodes() {
  std::vector<std::string> out;
  for (int n = 128; n < 144; n++) {
    std::string path = "/dev/dri/renderD" + std::to_string(n);
    if (::access(path.c_str(), R_OK | W_OK) == 0) out.push_back(std::move(path));
  }
  return out;
}

VADisplay open_render_node(const std::string& node, int& handle) {
  handle = ::open(node.c_str(), O_RDWR | O_CLOEXEC);
  if (handle < 0) return nullptr;
  VADisplay d = g_get_display(handle);
  if (!d) {
    ::close(handle);
    handle = -1;
  }
  return d;
}

void close_render_node(int handle) {
  if (handle >= 0) ::close(handle);
}

struct Loaded {
  VaTable table;
  std::string why;

  Loaded() {
    // Never closed: a driver it loads may leave threads and exit handlers behind.
    void* va = ::dlopen("libva.so.2", RTLD_NOW | RTLD_LOCAL);
    void* drm = ::dlopen("libva-drm.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!va || !drm) {
      why =
          "VA-API is not installed (libva.so.2 and libva-drm.so.2); install the graphics card's "
          "VA-API driver (Debian and Ubuntu: libva-drm2 and mesa-va-drivers or "
          "intel-media-va-driver)";
      return;
    }
    const auto find = [&](void* lib, const char* name, auto& f) {
      f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(::dlsym(lib, name));
      if (!f && why.empty()) why = std::string("the installed VA-API library has no ") + name;
    };
    find(drm, "vaGetDisplayDRM", g_get_display);
    find(va, "vaInitialize", table.Initialize);
    find(va, "vaTerminate", table.Terminate);
    find(va, "vaErrorStr", table.ErrorStr);
    find(va, "vaQueryVendorString", table.QueryVendorString);
    find(va, "vaSetErrorCallback", table.SetErrorCallback);
    find(va, "vaSetInfoCallback", table.SetInfoCallback);
    find(va, "vaMaxNumEntrypoints", table.MaxNumEntrypoints);
    find(va, "vaQueryConfigEntrypoints", table.QueryConfigEntrypoints);
    find(va, "vaGetConfigAttributes", table.GetConfigAttributes);
    find(va, "vaCreateConfig", table.CreateConfig);
    find(va, "vaDestroyConfig", table.DestroyConfig);
    find(va, "vaCreateSurfaces", table.CreateSurfaces);
    find(va, "vaDestroySurfaces", table.DestroySurfaces);
    find(va, "vaCreateContext", table.CreateContext);
    find(va, "vaDestroyContext", table.DestroyContext);
    find(va, "vaCreateBuffer", table.CreateBuffer);
    find(va, "vaDestroyBuffer", table.DestroyBuffer);
    find(va, "vaMapBuffer", table.MapBuffer);
    find(va, "vaUnmapBuffer", table.UnmapBuffer);
    find(va, "vaCreateImage", table.CreateImage);
    find(va, "vaDestroyImage", table.DestroyImage);
    find(va, "vaDeriveImage", table.DeriveImage);
    find(va, "vaPutImage", table.PutImage);
    find(va, "vaBeginPicture", table.BeginPicture);
    find(va, "vaRenderPicture", table.RenderPicture);
    find(va, "vaEndPicture", table.EndPicture);
    find(va, "vaSyncSurface", table.SyncSurface);
    table.nodes = render_nodes;
    table.open_node = open_render_node;
    table.close_node = close_render_node;
  }
};

}  // namespace

const VaTable* va_table(std::string& why) {
  if (const VaTable* used = g_used.load(std::memory_order_acquire)) return used;
  static const Loaded loaded;
  if (!loaded.why.empty()) {
    why = loaded.why;
    return nullptr;
  }
  return &loaded.table;
}

void va_use(const VaTable* table) { g_used.store(table, std::memory_order_release); }

}  // namespace ge::capture

#endif
