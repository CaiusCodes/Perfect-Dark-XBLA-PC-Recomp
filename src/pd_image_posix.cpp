// Pictures on Linux, where Windows uses its own WIC codecs: JPEG (and PNG) decoding for texture
// packs through stb_image, compiled privately here (STB_IMAGE_STATIC: the SDK has its own,
// PNG-only copy), and PNG writing (screenshots, texture dumps) through SDL3's SDL_SavePNG.
#if !defined(_WIN32)

#include "pd_image_posix.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_surface.h>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#include "thirdparty/stb_image.h"

#include <system_error>

namespace pd::image {

bool DecodeRgba(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& rgba, uint32_t& w, uint32_t& h,
                uint32_t max_side) {
  int iw = 0, ih = 0, channels = 0;
  stbi_uc* pixels = stbi_load_from_memory(bytes.data(), int(bytes.size()), &iw, &ih, &channels, 4);
  if (!pixels) return false;
  const bool ok = iw > 0 && ih > 0 && uint32_t(iw) <= max_side && uint32_t(ih) <= max_side;
  if (ok) {
    rgba.assign(pixels, pixels + size_t(iw) * size_t(ih) * 4);
    w = uint32_t(iw);
    h = uint32_t(ih);
  }
  stbi_image_free(pixels);
  return ok;
}

bool WritePng(const std::filesystem::path& path, const uint8_t* pixels, uint32_t w, uint32_t h, size_t stride,
              bool opaque) {
  SDL_Surface* surface = SDL_CreateSurfaceFrom(int(w), int(h), opaque ? SDL_PIXELFORMAT_RGBX32 : SDL_PIXELFORMAT_RGBA32,
                                               const_cast<uint8_t*>(pixels), int(stride));
  if (!surface) return false;
  // Written beside it first, then renamed: a dump or a screenshot is never left half written.
  std::filesystem::path tmp = path;
  tmp += ".tmp";
  bool ok = SDL_SavePNG(surface, tmp.c_str());
  SDL_DestroySurface(surface);
  std::error_code ec;
  if (ok) {
    std::filesystem::rename(tmp, path, ec);
    ok = !ec;
  }
  if (!ok) std::filesystem::remove(tmp, ec);
  return ok;
}

}  // namespace pd::image

#endif  // !_WIN32
