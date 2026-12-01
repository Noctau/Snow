#include "paint.hpp"
namespace snow {
namespace {
constexpr Ink snowcap = 0xf1f8ffff, ice = 0xb9d8e9ef, ink = 0x203c50ff,
              amber = 0xffbd63ff;
void disc(Painter &p, float x, float y, float r, Ink c) {
  p.oval(x - r, y - r, 2 * r, 2 * r, c);
}
void pine(Painter &p, float x, float y, float h, bool near) {
  Ink shade = near ? 0x204b53ff : 0x50767ef2;
  p.line({x, y - h * .6f}, {x, y}, h * .055f, shade);
  for (int i = 0; i < 3; ++i) {
    float tip = y - h + i * h * .19f, w = h * (.14f + i * .042f);
    p.shape({{x, tip},
             {x + w, tip + h * .43f},
             {x + w * .15f, tip + h * .38f},
             {x - w, tip + h * .44f}},
            shade);
    p.shape({{x, tip},
             {x + w * .54f, tip + h * .24f},
             {x + w * .04f, tip + h * .19f},
             {x - w * .54f, tip + h * .27f}},
            ice);
  }
}
void scene(Painter &p, const World &w, int mode) {
  // A small illustrated landscape on the exposed desktop, behind normal
  // windows.
  p.beginScenery(w.occluders);
  float x = std::max(0.f, w.width - 272), y = w.floorY;
  p.oval(x + 3, y - 13, 268, 22, 0xc0dfebed);
  pine(p, x + 36, y - 4, 49, false);
  pine(p, x + 60, y - 8, 72, false);
  pine(p, x + 222, y - 5, 83, false);
  pine(p, x + 245, y - 3, 57, true);
  if (mode == 1) {
    p.shape({{x + 94, y - 49},
             {x + 144, y - 72},
             {x + 184, y - 46},
             {x + 184, y - 6},
             {x + 94, y - 6}},
            0x79594aff);
    p.shape({{x + 145, y - 71},
             {x + 181, y - 48},
             {x + 181, y - 6},
             {x + 145, y - 6}},
            0x91694fff);
    p.shape({{x + 109, y - 71},
             {x + 120, y - 74},
             {x + 120, y - 52},
             {x + 109, y - 52}},
            0x65514aff);
    p.shape({{x + 80, y - 42},
             {x + 103, y - 72},
             {x + 150, y - 79},
             {x + 192, y - 47},
             {x + 182, y - 44},
             {x + 147, y - 68},
             {x + 136, y - 48}},
            ink);
    p.shape({{x + 79, y - 46},
             {x + 102, y - 76},
             {x + 150, y - 83},
             {x + 192, y - 50},
             {x + 182, y - 49},
             {x + 149, y - 73},
             {x + 135, y - 52}},
            snowcap);
    for (int i = 0; i < 5; ++i) {
      float sy = y - 10 - 6 * i;
      p.line({x + 96, sy}, {x + 142, sy - 2}, .75f, 0x523e36aa);
      p.line({x + 146, sy - 2}, {x + 182, sy}, .75f, 0x634737aa);
    }
    for (float dx : {106.f, 126.f, 159.f}) {
      p.oval(x + dx - 4, y - 40, 18, 23, 0xffc97e1a);
      p.line({x + dx - 2, y - 20}, {x + dx + 12, y - 20}, 2.4f, ice);
      p.shape({{x + dx, y - 36},
               {x + dx + 10, y - 36},
               {x + dx + 10, y - 21},
               {x + dx, y - 21}},
              amber);
      p.line({x + dx + 5, y - 36}, {x + dx + 5, y - 21}, 1.6f, ink);
      p.line({x + dx, y - 29}, {x + dx + 10, y - 29}, 1.6f, ink);
    }
    for (int i = 0; i < 5; ++i) {
      float t = std::fmod(w.time * .22f + i * .2f, 1.f);
      disc(p, x + 115 + std::sin(t * 5) * 5 + t * 15, y - 77 - t * 31,
           2 + t * 5, 0xe3edf000u + uint32_t(78 * (1 - t)));
    }
  } else {
    // A timber lookout with a slowly rotating lantern.
    p.shape({{x + 118, y - 8},
             {x + 134, y - 89},
             {x + 151, y - 89},
             {x + 167, y - 8}},
            0xdbe7e9ff);
    p.shape({{x + 126, y - 46},
             {x + 160, y - 37},
             {x + 156, y - 56},
             {x + 130, y - 64}},
            0xb75543ff);
    p.shape({{x + 131, y - 88},
             {x + 155, y - 88},
             {x + 155, y - 103},
             {x + 131, y - 103}},
            amber);
    for (float dx : {131.f, 143.f, 155.f})
      p.line({x + dx, y - 88}, {x + dx, y - 103}, 2, ink);
    p.shape({{x + 126, y - 103}, {x + 143, y - 117}, {x + 161, y - 103}}, ink);
    p.line({x + 126, y - 87}, {x + 161, y - 87}, 4, ink);
    float beam = std::cos(w.time * .66f);
    p.shape({{x + 143, y - 97},
             {x + 143 + beam * 105, y - 109},
             {x + 143 + beam * 105, y - 83}},
            0xffe6a826);
  }
  pine(p, x + 75, y - 3, 43, true);
  pine(p, x + 199, y - 2, 58, true);
  p.endScenery();
}
void ball(Painter &p, Point center, float r,
          SnowmanPart part = SnowmanPart::None) {
  auto [x, y] = center;
  disc(p, x, y, r, ice);
  disc(p, x - r * .07f, y - r * .12f, r * .88f, snowcap);
  if (part == SnowmanPart::Body) {
    disc(p, x, y - 2, 1.3f, ink);
    disc(p, x, y + 3, 1.3f, ink);
    p.line({x - r * .79f, y}, {x - r - 6, y - 5}, 1.7f, 0x735447ff);
    p.line({x + r * .79f, y}, {x + r + 6, y - 5}, 1.7f, 0x735447ff);
  }
  if (part == SnowmanPart::Head) {
    disc(p, x - .29f * r, y - .14f * r, .15f * r, ink);
    disc(p, x + .29f * r, y - .14f * r, .15f * r, ink);
    p.shape({{x + .14f * r, y},
             {x + r, y + .14f * r},
             {x + .14f * r, y + .29f * r}},
            0xe67f36ff);
    p.line({x - r, y + r * .7f}, {x + r, y + r * .7f}, .35f * r, 0xc45444ff);
  }
}
void fragment(Painter &p, const Fragment &f) {
  float r = f.radius;
  auto tint = [&](Ink c) {
    return (c & 0xffffff00) |
           uint32_t(255 * std::clamp(f.life / .22f, 0.f, 1.f));
  };
  if (f.kind == FragmentKind::Powder) {
    disc(p, f.position.x, f.position.y, r, tint(0xe4f3ffff));
    return;
  }
  float c = std::cos(f.angle), s = std::sin(f.angle);
  auto point = [&](float x, float y) {
    return Point{f.position.x + r * (x * c - y * s),
                 f.position.y + r * (x * s + y * c)};
  };
  switch (f.kind) {
  case FragmentKind::Crust:
    p.shape({point(-.9f, -.5f), point(-.1f, -1), point(.9f, -.4f),
             point(.7f, .7f), point(-.45f, .85f)},
            tint(ice));
    p.shape({point(-.9f, -.5f), point(-.1f, -1), point(.9f, -.4f),
             point(.05f, .12f)},
            tint(snowcap));
    break;
  case FragmentKind::Carrot:
    p.shape({point(-.65f, -.45f), point(1.3f, 0), point(-.65f, .4f)},
            tint(0xe67f36ff));
    break;
  case FragmentKind::Scarf:
    p.shape({point(-.9f, -.15f), point(.05f, -.25f), point(.92f, .1f),
             point(.74f, .43f), point(0, .06f), point(-.88f, .18f)},
            tint(0xc45444ff));
    break;
  case FragmentKind::Powder:
    break;
  }
}
void vehicle(Painter &p, const World &w, int mode) {
  float x = w.plowX, y = w.floorY;
  if (mode == 3 && p.picture({x - 20, y - 34, 40, 34})) {
  } else if (mode == 2) {
    p.oval(x - 12, y - 32, 21, 30, ink);
    disc(p, x + 1, y - 29, 9, ink);
    p.oval(x - 6, y - 24, 13, 20, snowcap);
    disc(p, x + 4, y - 31, 1.4f, snowcap);
    p.shape({{x + 8, y - 30}, {x + 16, y - 27}, {x + 8, y - 25}}, amber);
    p.line({x - 9, y - 2}, {x - 2, y - 2}, 3, amber);
    p.line({x + 3, y - 2}, {x + 10, y - 2}, 3, amber);
    p.line({x + 4, y - 15}, {x + 19, y - 22}, 3, ink);
  } else {
    Ink body = mode == 1 ? 0x64afaaff : mode == 4 ? 0xb15c4aff : 0xe8934bff;
    p.shape({{x - 19, y - 21},
             {x - 13, y - 21},
             {x - 12, y - 32},
             {x + 2, y - 32},
             {x + 6, y - 21},
             {x + 16, y - 20},
             {x + 18, y - 8},
             {x - 19, y - 8}},
            body);
    p.shape({{x - 10, y - 29}, {x, y - 29}, {x + 3, y - 21}, {x - 10, y - 21}},
            ink);
    p.line({x - 14, y - 33}, {x + 3, y - 33}, 3, snowcap);
    disc(p, x - 10, y - 8, 8, ink);
    disc(p, x + 11, y - 6, 6, ink);
    disc(p, x - 10, y - 8, 3, ice);
    disc(p, x + 11, y - 6, 2, ice);
    for (float wx : {x - 10, x + 11}) {
      float a = w.time * 6;
      p.line({wx - std::cos(a) * 3, y - 7 - std::sin(a) * 3},
             {wx + std::cos(a) * 3, y - 7 + std::sin(a) * 3}, 1, ink);
    }
    if (mode == 4) {
      p.line({x + 9, y - 20}, {x + 9, y - 32}, 2.5f, ink);
      p.line({x + 11, y - 20}, {x + 17, y - 20}, 2, amber);
    }
    if (mode == 1)
      p.line({x - 13, y - 4}, {x + 12, y - 4}, 5, ink);
  }
  for (int i = 0; i < 5; ++i) {
    float t = std::fmod(w.time * 1.7f + i * .2f, 1.f);
    disc(p, x + 29 + t * 13, y - 4 - std::sin(t * 3.14f) * 9, 1.8f - t,
         0xeaf6ffd8);
  }
  p.line({x + 13, y - 11}, {x + 27, y - 4}, 2, ink);
  p.shape(
      {{x + 22, y - 14}, {x + 26, y - 15}, {x + 30, y - 2}, {x + 20, y - 2}},
      ice);
  p.picture({x + 16, y - 21, 17, 17}, true);
}
} // namespace
void paint(Painter &p, const World &w, const Settings &settings) {
  if (settings.scene)
    scene(p, w, settings.scene);
  for (auto &s : w.surfaces)
    for (auto range : s.visible) {
      if (range.b - range.a < 1)
        continue;
      std::vector<Point> edge{{range.a, s.frame.y}};
      bool any = false;
      for (float x = range.a; x < range.b; x += 6) {
        float d = s.height(x);
        any = any || d > .15f;
        edge.push_back({x, s.frame.y - d});
      }
      if (any) {
        edge.push_back({range.b, s.frame.y - s.height(range.b - .01f)});
        edge.push_back({range.b, s.frame.y});
        p.polygon(edge.data(), edge.size(), 0xdfedf6f5);
      }
      if (settings.lights && s.id != 0) {
        float anchor = s.frame.x + 8;
        int first = std::max(0, int(std::ceil((range.a - anchor) / 18.f)));
        for (int i = first; anchor + i * 18 + 3 < range.b; ++i) {
          float x = anchor + i * 18, y = s.frame.y + 3 + (i % 2) * 2;
          if (x + 18 < range.b) {
            p.line({x, y - 2}, {x + 9, s.frame.y + 5}, .9f, 0x44615de0);
            p.line({x + 9, s.frame.y + 5},
                   {x + 18, s.frame.y + 1 + ((i + 1) % 2) * 2}, .9f,
                   0x44615de0);
          }
          Ink hues[] = {0xffbf60ff, 0xd66f5fff, 0x63bdabff, 0xf5df9cff};
          Ink c = hues[i % 4];
          float glow = 1 + .8f * std::sin(w.time * 1.6f - i * .7f);
          disc(p, x, y + 1, 3.8f + glow, (c & 0xffffff00) | 45);
          p.oval(x - 1.6f, y - 1, 3.2f, 4.6f, c);
          disc(p, x - .25f, y + .3f, .6f, snowcap);
        }
      }
    }
  for (auto &b : w.balls)
    for (auto &s : w.surfaces)
      if (s.id == b.shelf && s.exposed(s.frame.x + b.local.x))
        ball(p, b.center(s), b.radius, b.part);
  for (const auto &b : w.flying) {
    float speed = std::hypot(b.velocity.x, b.velocity.y);
    if (speed > 120) {
      float trail = std::min(.035f, 3 * b.radius / speed);
      for (float k : {.6f, 1.f})
        disc(p, b.center.x - b.velocity.x * trail * k,
             b.center.y - b.velocity.y * trail * k,
             b.radius * (.32f - .16f * k), 0xe2f3ff78);
    }
    ball(p, b.center, b.radius);
  }
  for (const auto &f : w.fragments)
    fragment(p, f);
  if (w.plowX >= -100)
    vehicle(p, w, settings.vehicle);
  for (auto f : w.flakes) {
    float r = .58f + f.depth * 1.66f;
    Ink c = 0xeaf6ff00u + uint32_t(85 + 160 * f.depth);
    if (f.depth > .92f) {
      float a = f.phase + w.time * .22f;
      for (int i = 0; i < 3; ++i) {
        float dx = std::cos(a + i * 1.0472f) * r * 1.55f,
              dy = std::sin(a + i * 1.0472f) * r * 1.55f;
        p.line({f.x - dx, f.y - dy}, {f.x + dx, f.y + dy}, .9f, c);
      }
    } else
      disc(p, f.x, f.y, r, c);
  }
  if (w.heldBall()) {
    if (auto target = w.placement(w.pointer(), w.heldBall())) {
      for (const auto &surface : w.surfaces)
        if (surface.id == target->shelf) {
          auto center = target->center(surface);
          if (std::hypot(w.pointer().x - center.x, w.pointer().y - center.y) <
              w.heldBall() * 1.5f)
            break;
          for (int i = 0; i < 12; ++i) {
            float a = i * .523599f, b = a + .31f;
            p.line({center.x + target->radius * std::cos(a),
                    center.y + target->radius * std::sin(a)},
                   {center.x + target->radius * std::cos(b),
                    center.y + target->radius * std::sin(b)},
                   1.f, 0xd3edffa8);
          }
          break;
        }
    }
    ball(p, w.pointer(), w.heldBall());
  }
}
} // namespace snow
