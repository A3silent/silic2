#pragma once

#include "hud/bitmap_font_renderer.h"
#include <algorithm>

namespace silic2::ascension_hud {

// The same scale maps logical input into the layout and the batch back out.
inline float layoutScale(int width,int height) {
    return std::min({1.f,width/640.f,height/480.f});
}

void logo(HudBatch& b,float x,float y,float pixel,float ruleY,float seconds);
void bindings(HudBatch& b,const HudViewModel& m,float x,float y,float w,float h);
void pausedHealth(HudBatch& b,const HudViewModel& m,float x,float y);
void menu(HudBatch& b,const HudViewModel& m,float width,float height);
bool riftWarning(HudBatch& b,const HudViewModel& m,float cx);
void combat(HudBatch& b,const HudViewModel& m,float width,float height,float margin);
} // namespace silic2::ascension_hud
