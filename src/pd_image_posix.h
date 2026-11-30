// Pictures on Linux (pd_image_posix.cpp): what Windows does with its WIC codecs.
#pragma once

#if !defined(_WIN32)

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace pd::image {

// A PNG or JPEG as RGBA8 (false if damaged, or a side over max_side).
bool DecodeRgba(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& rgba, uint32_t& w, uint32_t& h,
                uint32_t max_side = 4096);

// Rows of R G B A (opaque: R G B X) bytes, `stride` apart, as a PNG.
bool WritePng(const std::filesystem::path& path, const uint8_t* pixels, uint32_t w, uint32_t h, size_t stride,
              bool opaque);

}  // namespace pd::image

#endif  // !_WIN32
