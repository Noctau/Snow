#include "paint.hpp"
namespace snow {
namespace {
constexpr Ink snowcap = 0xf1f8ffff, ice = 0xb9d8e9ef, ink = 0x203c50ff;
void disc(Painter &p, float x, float y, float r, Ink c) {
  p.oval(x - r, y - r, 2 * r, 2 * r, c);
}
void garland(Painter &p, const Surface &s, Range range, float time) {
  // Anchor the cable to the window so its pattern follows it through occlusion.
  constexpr float spacing = 21.f;
  const float anchor = s.frame.x + spacing * .5f;
  constexpr float drops[] = {1.6f, 4.f, 4.8f, 3.8f};
  constexpr Ink glass[] = {0xffb52bff, 0xff465aff, 0x00d7a4ff, 0xff9750ff,
                           0x449effff};
  constexpr Ink rim[] = {0xb96517ff, 0xae3041ff, 0x187965ff, 0xb8552aff,
                         0x365eb7ff};
  int first = std::max(0, int(std::ceil((range.a - anchor) / spacing)));
  for (int i = first;; ++i) {
    float x = anchor + spacing * i;
    if (x + 3 > range.b)
      break;
    float socket = s.frame.y + drops[i % 4];
    if (x + spacing <= range.b) {
      float next = s.frame.y + drops[(i + 1) % 4];
      p.line({x, socket}, {x + spacing, next}, 1.15f, 0x38564deb);
    }
    float room = std::min(x - range.a, range.b - x);
    if (room < 3)
      continue;
    int hue = i % 5;
    float wave = .5f + .5f * std::sin(time * 1.9f - i * .55f);
    float y = socket + 4.6f;
    // The soft outer light can touch the snow above the cable. Keep the
    // saturated glass edge and hot filament readable even over white windows.
    float halo = std::min(room, 8.f + 2.2f * wave);
    Ink tint = glass[hue] & 0xffffff00u;
    disc(p, x, y, halo, tint | uint32_t(19 + 10 * wave));
    disc(p, x, y, .76f * halo, tint | uint32_t(30 + 22 * wave));
    disc(p, x, y, .53f * halo, tint | uint32_t(51 + 33 * wave));
    p.oval(x - 3.f, y - 3.8f, 6.f, 7.6f, rim[hue]);
    p.oval(x - 2.6f, y - 3.3f, 5.2f, 6.6f, glass[hue]);
    p.oval(x - 1.15f, y - 2.f, 2.3f, 3.8f, 0xfffae6e8u + uint32_t(20 * wave));
    p.line({x - 1.55f, socket + .55f}, {x + 1.55f, socket + .55f}, 1.7f,
           0x354c49ff);
  }
}
void chimneySmoke(Painter &p, Point chimney, float time, float scale) {
  for (int i = 0; i < 6; ++i) {
    float t = std::fmod(time * .21f + i / 6.f, 1.f);
    float drift = t * (10 + 3 * std::sin(time * .7f + t * 4));
    float size = (1.7f + 5.2f * t) * scale;
    p.oval(chimney.x + drift * scale - size, chimney.y - 24 * t * scale - size,
           size * 2.4f, size * 1.65f,
           0xe7dcd200u | uint32_t(82 * (1 - t) * (1 - t)));
  }
}

void scene(Painter &p, const World &w, int mode) {
  const auto id = Illustration(mode - 1);
  const Panorama &art = panoramas[mode - 1];
  const float k =
      std::min({1.f, w.width / sheetWidth, w.floorY * .25f / sceneHeight});
  const float h = sceneHeight * k, top = w.floorY - h;
  const float extra = w.width - sheetWidth * k;
  std::array<Rect, sections> bands{};
  float left = 0;
  Point light{};
  for (int i = 0; i < sections; ++i) {
    float native = art.cuts[i + 1] - art.cuts[i];
    float right = (i == sections - 1)
                      ? w.width
                      : left + native * k + extra * art.share[i];
    bands[i] = {left, top, right - left, h};
    if (art.lightX >= art.cuts[i] && art.lightX < art.cuts[i + 1])
      light = {left + (art.lightX - art.cuts[i]) * (right - left) / native,
               top + art.lightY * k};
    left = right;
  }
  p.beginScenery(w.occluders);
  if (mode == 2) {
    float sweep = std::sin(w.time * .49f);
    Point lamp = light;
    for (int i = 0; i < 12; ++i) {
      float from = i / 12.f, to = (i + 1) / 12.f;
      auto edge = [&](float t, float side) {
        return Point{lamp.x + 133 * k * sweep * t,
                     lamp.y + (side * 8 - 3) * k * t};
      };
      p.shape({edge(from, -1), edge(to, -1), edge(to, 1), edge(from, 1)},
              0xffe6af00u | uint32_t(43 * (1 - from) * std::abs(sweep)));
    }
  } else {
    chimneySmoke(p, light, w.time, k);
  }
  for (int i = 0; i < sections; ++i) {
    Rect band = bands[i];
    float sky = terrainTop(mode - 1, i) * k;
    band.y += sky;
    band.h -= sky;
    float naturalWidth = (art.cuts[i + 1] - art.cuts[i]) * k;
    // An odd number of alternating passes joins both neighbouring sections
    // at their original edge pixels, including on ultrawide desktops.
    int repeats = 1 + 2 * int(band.w / (3.f * naturalWidth));
    if (art.cuts[i + 1] - art.cuts[i] < 48)
      repeats = std::min(repeats, 3);
    for (int part = 0; part < repeats; ++part) {
      float x0 = band.x + band.w * part / repeats;
      float x1 = band.x + band.w * (part + 1) / repeats;
      p.illustration(id, {x0, band.y, x1 - x0, band.h}, i, part % 2 != 0);
    }
  }
  if (mode == 2)
    disc(p, light.x, light.y, 1.5f * k, 0xffdfa88c);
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
  const float x = w.plowX, y = w.floorY;
  const bool custom = mode == 3 && p.picture({x - 20, y - 34, 40, 34});
  if (custom) {
    p.line({x + 12, y - 11}, {x + 26, y - 5}, 2, ink);
    p.shape(
        {{x + 22, y - 14}, {x + 27, y - 15}, {x + 30, y - 2}, {x + 20, y - 2}},
        ice);
  } else {
    Illustration id = Illustration::Tractor;
    float posesPerSecond = 13;
    switch (mode) {
    case 1:
      id = Illustration::Snowmobile;
      posesPerSecond = 19;
      break;
    case 2:
      id = Illustration::Penguin;
      posesPerSecond = 11;
      break;
    case 4:
      id = Illustration::Vintage;
      posesPerSecond = 14;
      break;
    case 5:
      id = Illustration::Fox;
      posesPerSecond = 12;
      break;
    }
    const float phase = std::fmod(w.time * posesPerSecond, float(crewPoses));
    const bool walking = mode == 2 || mode == 5;
    float bounce = walking ? .9f * std::abs(std::sin(phase * .7854f)) : 0;
    // The leading edge of each blade lines up with the simulation's clearing
    // front.
    p.illustration(id,
                   {x + 26 - crewWidth, y - crewHeight - bounce + 1, crewWidth,
                    crewHeight},
                   int(phase));
    if (walking) {
      for (int i = 0; i < 4; ++i) {
        float age = std::fmod(w.time * 2.6f + .25f * i, 1.f);
        p.oval(x - 19 - age * 33, y - 1.6f + (i % 2) * .7f, 3.2f, 1.3f,
               0xb6cfdf00u | uint32_t(78 * (1 - age)));
      }
    }
  }
  for (int i = 0; i < 7; ++i) {
    float t = std::fmod(w.time * 1.9f + i / 7.f, 1.f);
    float lift = mode == 2 || mode == 5 ? 7.f : 13.f;
    disc(p, x + 24 + t * 15, y - 2 - std::sin(t * 3.14159f) * lift,
         1.9f - 1.3f * t, 0xeaf6ff00u | uint32_t(195 * (1 - t)));
  }
  p.picture({x + 14, y - 19, 15, 15}, true);
}
} // namespace
void paint(Painter &p, const World &w, const Settings &settings,
           FlakeLayer flakeLayer) {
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
      if (settings.lights && s.id != 0)
        garland(p, s, range, w.time);
    }
  for (auto &b : w.balls)
    for (auto &s : w.surfaces)
      if (s.id == b.shelf && s.exposed(s.frame.x + b.local.x))
        ball(p, b.center(s), b.radius, b.part);
  for (const auto &f : w.fragments)
    fragment(p, f);
  if (w.plowX >= -100)
    vehicle(p, w, settings.vehicle);
  if (flakeLayer == FlakeLayer::BehindWindows)
    p.beginScenery(w.occluders);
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
  if (flakeLayer == FlakeLayer::BehindWindows)
    p.endScenery();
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
