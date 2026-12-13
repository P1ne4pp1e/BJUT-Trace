#pragma once
#include "Commands.h"
#include <filesystem>

namespace trace {
struct PhotoPixels {
    int width = 0, height = 0;
    Bytes pixels; // 顺序为 B、G、R、A，适合 GDI+ 直接绘制
};
inline constexpr size_t maxImageBytes = 12 * 1024 * 1024;
Bytes loadImageFile(const std::filesystem::path& path);
PhotoPixels decodeImage(const Bytes& data, int maxSide);
Bytes normalizePhoto(const Bytes& original);
} // namespace trace
