#pragma once
#include <cstdint>

namespace preview {
constexpr int Width=1280, Height=480, Pages=5;
enum Layout { Native, Centered, Stock };
enum Scene { Drive, Hot, Stale, Missing };
int render(uint32_t *pixels, int page, Layout layout, Scene scene, uint64_t ms);
int footerTab(Layout layout, int x, int y);
}
