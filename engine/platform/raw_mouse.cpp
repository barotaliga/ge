// The raw mouse feed's OS half: on Apple, the GameController framework's mice through the
// Objective-C runtime (so the file stays C++; Apple's clang compiles blocks in C++), each mouse's
// moved handler on one private serial queue adding to the feed. Elsewhere a stub.
//
// ge:summary The raw mouse feed's OS half: GCMouse moved handlers on Apple, a stub elsewhere
// ge:keywords raw-mouse gcmouse gamecontroller objc-runtime blocks dispatch-queue autorelease-pool
// ge:skill input platform
// ge:test tests/platform_raw_mouse_test.cpp
#include "platform/raw_mouse.hpp"

#if defined(__APPLE__)
#include <dispatch/dispatch.h>
#include <objc/message.h>
#include <objc/runtime.h>

// The runtime's autorelease pool, exported by libobjc (what `@autoreleasepool` compiles to).
extern "C" void* objc_autoreleasePoolPush(void);
extern "C" void objc_autoreleasePoolPop(void* pool);
#endif

namespace ge::platform {

RawMouseFeed& raw_mouse_feed() {
  static RawMouseFeed feed;
  return feed;
}

#if defined(__APPLE__)

namespace {

using Id = void*;
using MovedHandler = void (^)(Id mouse_input, float delta_x, float delta_y);

template <typename R, typename... A>
R send(Id target, const char* selector, A... args) {
  using Fn = R (*)(Id, SEL, A...);
  return reinterpret_cast<Fn>(objc_msgSend)(target, sel_registerName(selector), args...);
}

bool responds(Id target, const char* selector) {
  return target != nullptr && class_respondsToSelector(object_getClass(static_cast<id>(target)),
                                                       sel_registerName(selector));
}

dispatch_queue_t handler_queue() {
  static dispatch_queue_t queue = dispatch_queue_create("ge.platform.raw-mouse", nullptr);
  return queue;
}

}  // namespace

void raw_mouse_attach() {
  // GCMouse is macOS 11+; nil on an older system, and then the window's motion stays.
  Class gc_mouse = objc_getClass("GCMouse");
  if (gc_mouse == nullptr) return;
  void* pool = objc_autoreleasePoolPush();
  Id mice = send<Id>(reinterpret_cast<Id>(gc_mouse), "mice");
  const unsigned long count = mice ? send<unsigned long>(mice, "count") : 0;
  for (unsigned long i = 0; i < count; i++) {
    Id mouse = send<Id>(mice, "objectAtIndex:", i);
    Id input = responds(mouse, "mouseInput") ? send<Id>(mouse, "mouseInput") : nullptr;
    if (input == nullptr || !responds(input, "setMouseMovedHandler:")) continue;
    if (send<Id>(input, "mouseMovedHandler") != nullptr) continue;  // already fed
    if (responds(mouse, "setHandlerQueue:")) {
      send<void>(mouse, "setHandlerQueue:", static_cast<Id>(handler_queue()));
    }
    // y is up in the framework's deltas; the feed's is the screen's, down.
    MovedHandler moved = ^(Id, float delta_x, float delta_y) {
      raw_mouse_feed().add(delta_x, -delta_y);
    };
    send<void>(input, "setMouseMovedHandler:", (Id)moved);  // a block is an object pointer
  }
  objc_autoreleasePoolPop(pool);
}

#else

void raw_mouse_attach() {}

#endif

}  // namespace ge::platform
