// THE EARTHLY PAINTED SKIES: weather and hours over a real land at war, as pictures of a mood. They
// have no land of their own: a map sets its own far hills before them.
//
// ge:summary The painted skies of a real land: two nights, winter's lid, summer, two dusks
// ge:keywords render sky painted-sky earthly wartime moonlit-cloud silver-night overcast summer-day
// ge:keywords burning-dusk last-light
// ge:skill render
// ge:test tests/render_sky_paint_test.cpp
#pragma once

#include "render/sky_paint.hpp"

namespace ge::render {

SkyPaint moonlit_cloud();
SkyPaint silver_night();
SkyPaint overcast();
SkyPaint summer_day();
SkyPaint burning_dusk();
SkyPaint last_light();

}  // namespace ge::render
