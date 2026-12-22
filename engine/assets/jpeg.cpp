// stb_image compiled here alone, with every format but JPEG and its file reading left out.
//
// ge:summary The JPEG reader over stb_image, the one file that compiles it
// ge:keywords jpeg decode stb_image stbi memory opaque
// ge:skill assets
// ge:test tests/assets_texture_test.cpp
#include "assets/jpeg.hpp"

#include <climits>
#include <memory>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_FAILURE_STRINGS
#define STBI_MAX_DIMENSIONS 16384
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4505)
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include <stb_image.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif

namespace ge::assets {

std::optional<Image> decode_jpeg(std::span<const uint8_t> bytes) {
  if (bytes.size() < 4 || bytes.size() > INT_MAX) return {};
  Image out;
  int channels = 0;
  const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> texels(
      stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &out.width, &out.height,
                            &channels, 4),
      &stbi_image_free);
  if (!texels) return {};
  out.rgba.assign(texels.get(), texels.get() + size_t{4} * out.width * out.height);
  return out;
}

}  // namespace ge::assets
