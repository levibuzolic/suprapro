#pragma once
#include <cstdint>

struct snapshot;
namespace preview {
constexpr int Width=1280, Height=480, Pages=5;
enum Layout { Native, Centered, Stock, Sport };
enum Scene { Drive, Hot, Stale, Missing };
constexpr int SportPages=3;
void sportFrame(uint32_t *pixels,int page,Scene scene,const snapshot &s,double t);
int sportTab(int x,int y);
int render(uint32_t *pixels, int page, Layout layout, Scene scene, uint64_t ms);
int footerTab(Layout layout, int x, int y);
}
