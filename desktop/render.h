#pragma once
#include <cstdint>
#include "settings.h"
namespace sport { struct Trail; struct BoostHistory; }

struct snapshot;
namespace preview {
constexpr int Width=1280, Height=480, Pages=5;
enum Layout { Native, Centered, Stock, Sport };
enum Scene { Drive, Hot, Stale, Missing };
constexpr int SportPages=3;
extern sport::Settings settings;
void sportFrame(uint32_t *pixels,int page,Scene scene,const snapshot &s,const sport::Trail &trail,const sport::BoostHistory &peak);
void checkAtlasDigits();
void checkSportDigits();
int sportTab(int x,int y);
int render(uint32_t *pixels, int page, Layout layout, Scene scene, uint64_t ms);
int footerTab(Layout layout, int x, int y);
}
