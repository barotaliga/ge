// The rolls of each material (coats.hpp).
//
// ge:summary The colour and bump ranges of each material kind the painter uses
// ge:keywords coat ranges hue chroma rust verdigris moss grain painter
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#include "blueprint/painter/coats.hpp"

#include <algorithm>
#include <cmath>

namespace ge::blueprint::painter {

Mood roll_mood(Dice& d) {
  Mood m;
  m.light = d.in(0.26f, 0.62f);
  m.hue = d.chance(0.65f) ? d.in(45, 100) : d.in(0, 360);
  m.worn = d.unit();
  m.busy = d.unit();
  m.tame = d.chance(0.6f) ? d.in(0.3f, 0.95f) : 0.0f;
  return m;
}

namespace {
void lay(Dice& d, Coat& c, const std::vector<Plane>& over) {
  c.first_at = dip(d, d.chance(0.7f) ? bank().cloud : over);
  c.second_at = dip(d, bank().cloud);
  c.tone_at = dip(d, over);
  c.fine_at = dip(d, bank().grit);
  c.soft = d.chance(0.5f) ? d.in(0.04f, 0.2f) : d.in(0.3f, 1.2f);
}
// Old palettes hold few hues: most pictures keep to one and its neighbours.
void tamed(Coat& c, const Mood& m) {
  const Lab lean = paint({1, 0.05f, m.hue});
  for (Lab* p : {&c.base, &c.second, &c.third}) {
    const float chroma = std::sqrt(p->a * p->a + p->b * p->b);
    p->a = mix(p->a, lean.a * p->l + 0.35f * chroma * lean.a / 0.05f, m.tame);
    p->b = mix(p->b, lean.b * p->l + 0.35f * chroma * lean.b / 0.05f, m.tame);
  }
}
}  // namespace

Coat coat_of(Dice& d, Kind kind, const Mood& m) {
  const Bank& b = bank();
  Coat c;
  c.kind = kind;
  const float light = std::clamp(m.light + d.in(-0.1f, 0.1f), 0.16f, 0.8f);
  const float busy = 0.35f + m.busy;
  switch (kind) {
    case Kind::metal: {
      lay(d, c, d.chance(0.25f) ? b.streak : b.cloud);
      c.tone_at.turned = d.chance(0.3f);
      const float hue = d.chance(0.6f) ? m.hue + d.in(-15, 15) : d.in(230, 290);
      c.base = paint({light, d.chance(0.5f) ? d.in(0.0f, 0.02f) : d.in(0.02f, 0.06f), hue});
      c.second = paint({light + d.in(-0.08f, 0.08f), d.in(0.0f, 0.05f), hue + d.in(-60, 60)});
      if (d.chance(0.6f * busy)) c.first_from = d.in(-0.8f, 1.2f);
      if (d.chance(0.25f + 0.6f * m.worn)) {  // rust, or verdigris on copper
        const bool green = d.chance(0.15f);
        if (green) c.base = paint({light * 0.9f, d.in(0.05f, 0.09f), d.in(35, 60)});
        c.third = green ? paint({light, d.in(0.03f, 0.07f), d.in(165, 200)})
                        : paint({light * d.in(0.75f, 1.1f), d.in(0.05f, 0.12f), d.in(35, 65)});
        c.second_from = d.in(-0.3f, 1.8f);
        c.second_bump = d.in(-0.1f, 0.12f);
      }
      c.tone = d.in(0.0f, 0.045f) * busy, c.fine = d.in(0.0f, 0.02f);
      c.bump = d.chance(0.3f) ? d.in(0.0f, 0.10f) : 0.0f;
      c.fine_bump = d.in(0.0f, 0.012f);
      c.rough = d.in(0.32f, 0.6f), c.metal = 1;
      break;
    }
    case Kind::stone:
    case Kind::unknown: {
      lay(d, c, d.chance(0.3f) ? b.ridge : b.cloud);
      const float hue = d.chance(0.75f) ? m.hue + d.in(-20, 20) : d.in(240, 290);
      const float chroma = d.in(0.0f, 0.05f);
      c.base = paint({light, chroma, hue});
      c.second =
          paint({light + d.in(-0.12f, 0.12f), chroma + d.in(0.0f, 0.04f), hue + d.in(-90, 90)});
      c.first_from = d.in(-0.6f, 1.6f);
      if (d.chance(0.25f)) {  // moss
        c.third = paint({light * d.in(0.7f, 1.1f), d.in(0.05f, 0.1f), d.in(105, 140)});
        c.second_from = d.in(0.0f, 1.8f);
        c.second_bump = d.in(0.0f, 0.2f);
      }
      c.tone = d.in(0.01f, 0.07f) * busy, c.fine = d.in(0.005f, 0.04f);
      c.bump = d.in(0.0f, 0.3f), c.fine_bump = d.in(0.01f, 0.07f);
      c.rough = d.in(0.75f, 0.95f);
      c.kind = Kind::stone;
      break;
    }
    case Kind::brick: {
      lay(d, c, b.cloud);
      c.base = paint({light, d.in(0.03f, 0.1f), d.in(28, 60)});
      c.second = paint({light * d.in(0.6f, 1.2f), d.in(0.02f, 0.08f), d.in(20, 80)});
      c.first_from = d.in(-0.2f, 1.6f);
      c.tone = d.in(0.01f, 0.05f) * busy, c.fine = d.in(0.005f, 0.035f);
      c.bump = d.in(0.0f, 0.16f), c.fine_bump = d.in(0.01f, 0.06f);
      c.rough = d.in(0.8f, 0.95f);
      break;
    }
    case Kind::wood: {
      lay(d, c, b.streak);
      c.first_at = dip(d, b.streak);
      c.fine_at = dip(d, b.streak);
      const float hue = d.in(40, 80), chroma = d.in(0.02f, 0.085f);
      c.base = paint({light, chroma, hue});
      c.second = paint({light * d.in(0.6f, 0.9f), chroma, hue + d.in(-15, 15)});
      c.first_from = d.in(-0.5f, 1.2f);
      c.tone = d.in(0.02f, 0.07f), c.fine = d.in(0.01f, 0.04f);
      c.bump = d.in(0.03f, 0.16f), c.fine_bump = d.in(0.01f, 0.05f);
      c.rough = d.in(0.6f, 0.85f);
      break;
    }
    case Kind::dirt: {
      lay(d, c, d.chance(0.4f) ? b.ridge : b.cloud);
      const float hue = d.in(50, 95);
      c.base = paint({light * 0.9f, d.in(0.01f, 0.06f), hue});
      c.second = paint({light * d.in(0.6f, 1.2f), d.in(0.01f, 0.06f), hue + d.in(-40, 60)});
      c.first_from = d.in(-0.6f, 1.2f);
      c.tone = d.in(0.02f, 0.08f), c.fine = d.in(0.02f, 0.05f);
      c.bump = d.in(0.05f, 0.5f), c.fine_bump = d.in(0.03f, 0.1f);
      c.rough = d.in(0.88f, 0.98f);
      break;
    }
    case Kind::grass: {
      lay(d, c, b.grit);
      c.first_at = dip(d, b.cloud);
      c.base = paint({light * 0.85f, d.in(0.04f, 0.11f), d.in(105, 140)});
      c.second = paint({light * d.in(0.5f, 1.1f), d.in(0.01f, 0.06f), d.in(50, 100)});
      c.first_from = d.in(-0.8f, 1.2f);
      c.tone = d.in(0.04f, 0.14f), c.fine = d.in(0.02f, 0.08f);
      c.bump = d.in(0.1f, 0.3f), c.fine_bump = d.in(0.05f, 0.12f);
      c.rough = d.in(0.85f, 0.97f);
      break;
    }
    case Kind::glass: {
      lay(d, c, b.cloud);
      c.base = paint({d.in(0.12f, 0.65f), d.in(0.0f, 0.18f), d.in(0, 360)});
      c.tone = d.in(0.0f, 0.03f);
      c.rough = d.in(0.08f, 0.2f);
      break;
    }
    case Kind::fluid: {  // a wet, soft thing: gore, slime, flesh
      lay(d, c, b.cloud);
      c.base = paint({light, d.in(0.08f, 0.2f), d.chance(0.7f) ? d.in(15, 35) : d.in(110, 145)});
      c.second = c.base * d.in(0.5f, 0.8f);
      c.first_from = d.in(-0.5f, 1.0f);
      c.tone = d.in(0.0f, 0.05f);
      c.bump = d.in(0.0f, 0.2f);
      c.rough = d.in(0.2f, 0.5f);
      break;
    }
    default: {  // plaster, cloth
      lay(d, c, b.cloud);
      c.base = paint({light * 1.1f, d.in(0.0f, 0.06f), kind == Kind::cloth ? d.in(0, 360) : m.hue});
      c.second = c.base * d.in(0.7f, 1.1f);
      c.first_from = d.in(-0.2f, 1.6f);
      c.tone = d.in(0.005f, 0.04f), c.fine = d.in(0.0f, 0.025f);
      c.bump = d.in(0.0f, 0.1f), c.fine_bump = d.in(0.0f, 0.03f);
      c.rough = d.in(0.82f, 0.95f);
      break;
    }
  }
  if (kind != Kind::glass && kind != Kind::fluid) tamed(c, m);
  return c;
}

Coat painted_metal(Dice& d, const Mood& m) {
  Coat c = coat_of(d, Kind::metal, m);
  const float light = std::clamp(m.light + d.in(-0.1f, 0.12f), 0.2f, 0.75f);
  // Chipped: the bare metal or its rust shows where the noise passes.
  c.third = d.chance(0.5f) ? c.base * d.in(0.6f, 1.0f)
                           : paint({light * 0.8f, d.in(0.04f, 0.1f), d.in(35, 65)});
  c.second_from = d.in(0.6f, 2.6f);
  c.second_bump = d.in(-0.06f, 0.0f);
  c.second_metal = d.in(0.2f, 1.0f), c.second_rough = d.in(0.45f, 0.9f);
  c.base = paint({light, d.in(0.0f, 0.14f), d.in(0, 360)});
  c.second = c.base * d.in(0.8f, 1.1f);
  c.rough = d.in(0.45f, 0.75f), c.metal = 0;
  if (d.chance(0.6f)) tamed(c, m);
  return c;
}

Kind any_hard_kind(Dice& d) {
  const float u = d.unit();
  return u < 0.45f   ? Kind::metal
         : u < 0.75f ? Kind::stone
         : u < 0.85f ? Kind::brick
         : u < 0.93f ? Kind::plaster
                     : Kind::wood;
}

}  // namespace ge::blueprint::painter
