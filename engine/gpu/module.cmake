# The native GPU device over Dawn (engine/gpu, GE_GPU, cmake/Dawn.cmake), with its shaders
# embedded (cmake/Wgsl.cmake). Optional, and nothing in the simulation depends on it. Not
# published yet (a consumer would need Dawn from the package too).
ge_module(ge_gpu)
if(GE_GPU)
  file(GLOB GE_GPU_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/*.cpp)
  add_library(ge_gpu STATIC ${GE_GPU_SOURCES})
  target_link_libraries(ge_gpu PUBLIC ge_core ge_shader dawn::webgpu_dawn)
  # The vendors' upscalers' registry (their code is ge_vendor_upscale's: cmake/VendorUpscalers.cmake).
  target_sources(ge_gpu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vendor_upscaler.cpp)
  ge_embed_wgsl(ge_gpu engine/gpu/test_scene.wgsl)
  # On a page every handle that goes is heard, so what it held is destroyed (engine/gpu/web_release.cpp).
  if(EMSCRIPTEN)
    target_link_options(ge_gpu INTERFACE -Wl,--wrap=emwgpuDelete)
  endif()
  # Dawn's platform headers (cmake/Dawn.cmake): the worker threads and the pipeline cache.
  if(GE_DAWN_PLATFORM_INCLUDE AND NOT EMSCRIPTEN)
    target_include_directories(ge_gpu SYSTEM PRIVATE ${GE_DAWN_PLATFORM_INCLUDE})
    target_compile_definitions(ge_gpu PRIVATE GE_DAWN_PLATFORM=1)
    # Dawn is built without RTTI, so its Platform has no type info for a subclass to name.
    if(NOT MSVC)
      set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/dawn_platform.cpp
                                  PROPERTIES COMPILE_OPTIONS -fno-rtti)
    endif()
  endif()
  # The native side path (engine/gpu/native, M105m): its Vulkan probe and device where the Vulkan headers are
  # found (the loader is opened at run time, so nothing is linked); without them it answers that
  # it was not built.
  target_sources(ge_gpu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vulkan_probe.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vulkan_side.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vulkan_side_mesh.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vulkan_side_compute.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vulkan_side_present.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/vulkan_side_upscale.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/metal_side.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/metal_side_fx.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/metal_side_rate.cpp
                              ${CMAKE_CURRENT_SOURCE_DIR}/engine/gpu/native/d3d12_side.cpp)
  # On Windows the side path is Direct3D 12 (the SDK's d3d12 and dxgi, in every Windows SDK).
  if(WIN32)
    target_compile_definitions(ge_gpu PRIVATE GE_GPU_NATIVE_D3D12=1)
    target_link_libraries(ge_gpu PRIVATE d3d12 dxgi)
  endif()
  # On Apple platforms the side path is Metal, through metal-cpp (cmake/MetalCpp.cmake).
  if(APPLE)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/MetalCpp.cmake)
    target_include_directories(ge_gpu SYSTEM PRIVATE ${GE_METAL_CPP_INCLUDE})
    target_compile_definitions(ge_gpu PRIVATE GE_GPU_NATIVE_METAL=1)
    target_link_libraries(ge_gpu PRIVATE "-framework Metal" "-framework Foundation"
                                         "-framework QuartzCore" "-framework IOSurface"
                                         "-framework CoreFoundation")
    # MetalFX (macOS 13, iOS 16) linked weakly: where it is missing its classes are nil and the
    # probe finds no scaler.
    target_link_libraries(ge_gpu PRIVATE "-weak_framework MetalFX")
    # The side path's hand-overs and commits are profile zones (framegen.* in a window's profile).
    target_link_libraries(ge_gpu PRIVATE ge_prof)
  endif()
  find_path(GE_VULKAN_INCLUDE vulkan/vulkan_core.h)
  if(GE_VULKAN_INCLUDE AND NOT EMSCRIPTEN AND NOT APPLE)
    target_include_directories(ge_gpu SYSTEM PRIVATE ${GE_VULKAN_INCLUDE})
    target_compile_definitions(ge_gpu PRIVATE GE_GPU_NATIVE_VULKAN=1)
    if(NOT WIN32)
      target_link_libraries(ge_gpu PRIVATE ${CMAKE_DL_LIBS})
    endif()
  endif()
endif()
