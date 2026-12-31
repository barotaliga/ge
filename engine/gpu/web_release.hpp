// A page's textures and buffers destroyed when the last handle goes (web_release.cpp says why).
// `create_device` turns it on before anything is made; the web build alone has it.
//
// ge:summary Turns on the web build's count of who holds each texture and buffer
// ge:keywords web gpu-memory release destroy texture buffer refcount web_release_install
// ge:skill gpu
// ge:test tests/gpu_release_test.cpp
#pragma once

namespace ge::gpu {

void web_release_install();

}  // namespace ge::gpu
