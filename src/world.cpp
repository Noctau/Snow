#include "world.hpp"
#include <utility>
namespace snow {
namespace {
constexpr float bin = 8;
constexpr uint64_t floorId = 0;
int indexAt(const Surface &s, float x) {
  return std::clamp(int((x - s.frame.x) / bin), 0, int(s.depth.size()) - 1);
}
} // namespace
bool Surface::exposed(float x) const {
  for (auto r : visible)
    if (x >= r.a && x < r.b)
      return true;
  return false;
}
float Surface::height(float x) const {
  float u = std::max(0.f, (x - frame.x) / bin);
  int left = indexAt(*this, x);
  float t = std::clamp(u - left, 0.f, 1.f);
  t = t * t * (3 - 2 * t);
  float d =
      depth[left] +
      (depth[std::min(left + 1, int(depth.size()) - 1)] - depth[left]) * t;
  float end = std::min(x - frame.x, frame.x + frame.w - x);
  return id == floorId ? d : d * std::clamp(end / 9.f, 0.f, 1.f);
}
bool Settings::change(int c) {
  if (c >= Weather && c <= Weather + 2)
    weather = c - Weather;
  else if (c >= Wind && c <= Wind + 2)
    wind = c - Wind;
  else if (c >= Tool && c <= Tool + 2)
    tool = c - Tool;
  else if (c >= Scene && c <= Scene + 2)
    scene = c - Scene;
  else if (c >= Vehicle && c <= Vehicle + 4)
    vehicle = c - Vehicle;
  else
    switch (c) {
    case Pause:
      paused = !paused;
      break;
    case Power:
      power = !power;
      break;
    case Fullscreen:
      fullscreen = !fullscreen;
      break;
    case Lights:
      lights = !lights;
      break;
    case AutoPlow:
      autoPlow = !autoPlow;
      break;
    default:
      return false;
    }
  return true;
}
bool Settings::checked(int c) const {
  switch (c) {
  case Power:
    return power;
  case Fullscreen:
    return fullscreen;
  case Lights:
    return lights;
  case AutoPlow:
    return autoPlow;
  default:
    return c == Weather + weather || c == Wind + wind || c == Tool + tool ||
           c == Scene + scene || c == Vehicle + vehicle;
  }
}
float World::random() { return std::generate_canonical<float, 24>(rng); }
World::World(float w, float h, uint32_t seed)
    : rng(seed), width(w), height(h), floorY(h) {
  layout({}, h);
  for (int i = 0; i < std::clamp(int(w * h / 13500), 12, 140); ++i)
    spawn(true);
}
void World::spawn(bool fill) {
  flakes.push_back({random() * (width + 80) - 40, fill ? random() * height : -5,
                    .15f + .85f * random(), 6.28f * random()});
}
bool World::layout(const std::vector<Window> &windows, float ground) {
  ground = std::clamp(ground, 1.f, height);
  if (!surfaces.empty() && floorY == ground && previousWindows == windows)
    return false;
  previousWindows = windows;
  floorY = ground;
  std::vector<Surface> next;
  occluders.clear();
  auto add = [&](uint64_t id, Rect f, bool floor) {
    if (f.w < 1 || f.w > 65536 || f.y < 0 || f.y > height + 1)
      return;
    Surface s{id, f, {}, {}};
    float a = std::max(0.f, f.x), b = std::min(width, f.x + f.w);
    if (b <= a)
      return;
    s.visible.push_back({a, b});
    if (!floor)
      for (auto r : occluders) {
        if (r.y > f.y || r.y + r.h <= f.y)
          continue;
        std::vector<Range> parts;
        for (auto seg : s.visible) {
          if (seg.a < r.x)
            parts.push_back({seg.a, std::min(seg.b, r.x)});
          if (seg.b > r.x + r.w)
            parts.push_back({std::max(seg.a, r.x + r.w), seg.b});
        }
        s.visible = std::move(parts);
      }
    auto old = std::find_if(surfaces.begin(), surfaces.end(),
                            [&](const auto &v) { return v.id == id; });
    if (old != surfaces.end())
      s.depth = std::move(old->depth);
    s.depth.resize(size_t(std::ceil(f.w / bin)) + 1, 0);
    next.push_back(std::move(s));
  };
  for (auto &w : windows) {
    if (w.frame.x >= width || w.frame.x + w.frame.w <= 0 ||
        w.frame.y >= height || w.frame.y + w.frame.h <= 0)
      continue;
    if (w.shelf)
      add(w.id, w.frame, false);
    occluders.push_back(w.frame);
  }
  add(floorId, {0, floorY, width, 0}, true);
  surfaces = std::move(next);
  balls.erase(
      std::remove_if(balls.begin(), balls.end(),
                     [&](auto &b) {
                       return std::none_of(
                           surfaces.begin(), surfaces.end(), [&](auto &s) {
                             return s.id == b.shelf && b.localX < s.frame.w;
                           });
                     }),
      balls.end());
  return true;
}
void World::clear() {
  for (auto &s : surfaces)
    std::fill(s.depth.begin(), s.depth.end(), 0);
  balls.clear();
  carried = 0;
  plowX = -1000;
  plowTimer = 0;
}
void World::plow() {
  if (plowX < -100)
    plowX = -50;
}
void World::snowman() {
  if (balls.size() >= 48)
    balls.erase(balls.begin());
  balls.push_back(
      {floorId, std::clamp(width * (.2f + .6f * random()), 0.f, width), 11, 3});
}
void World::depositBall(Point p) {
  if (carried < 3) {
    carried = 0;
    return;
  }
  Surface *best = nullptr;
  for (auto &s : surfaces)
    if (s.exposed(p.x) && s.frame.y >= p.y - 18 &&
        (!best || s.frame.y < best->frame.y))
      best = &s;
  if (best) {
    for (auto &b : balls)
      if (b.shelf == best->id && b.stack < 3 &&
          std::abs(best->frame.x + b.localX - p.x) < b.radius + 9) {
        ++b.stack;
        carried = 0;
        return;
      }
    if (balls.size() >= 48)
      balls.erase(balls.begin());
    balls.push_back({best->id, p.x - best->frame.x, carried, 1});
  }
  carried = 0;
}
void World::brush(Point p, float dt, int tool) {
  float dx = p.x - lastMouse.x, dy = p.y - lastMouse.y;
  bool inside = p.x >= 0 && p.y >= 0 && p.x < width && p.y <= height;
  bool moved = inside && std::hypot(dx, dy) > .6f;
  if (tool != 2 || !inside)
    carried = 0;
  if (moved && tool) {
    stillTime = 0;
    for (auto &s : surfaces) {
      if (p.y < s.frame.y - 45 || p.y > s.frame.y + 12 || !s.exposed(p.x))
        continue;
      int idx = indexAt(s, p.x);
      for (int j = std::max(0, idx - 3);
           j <= std::min(int(s.depth.size()) - 1, idx + 3); ++j) {
        float take = std::min(s.depth[j], (4 - std::abs(idx - j)) * 1.3f);
        s.depth[j] -= take;
        if (tool == 2 && take > 0)
          carried = std::min(17.f, std::max(3.f, carried) + take * .22f);
      }
    }
    if (tool == 1)
      for (auto &f : flakes)
        if (std::hypot(f.x - p.x, f.y - p.y) < 38)
          f.side = std::clamp(dx * 7 + (f.x < p.x ? -38 : 38), -200.f, 200.f);
  } else {
    stillTime += dt;
    if (tool == 2 && carried && (stillTime > .32f || !inside))
      depositBall(lastMouse);
  }
  lastMouse = p;
}
void World::step(float dt, Point cursor, const Settings &cfg, bool economical,
                 bool draggingWindow) {
  if (cfg.paused || !(dt > 0))
    return;
  dt = std::min(dt, .1f);
  time += dt;
  if (draggingWindow) {
    // Grabbing a snowy title bar carries the snow along with the window.
    lastMouse = cursor;
    stillTime = 0;
  } else {
    brush(cursor, dt, cfg.tool);
  }
  const float rate[] = {8, 22, 57};
  emission += dt * rate[cfg.weather] * std::clamp(width / 1200.f, .45f, 2.4f) *
              (economical ? .52f : 1.f);
  while (emission >= 1) {
    if (flakes.size() < 600)
      spawn();
    --emission;
  }
  float wind = (cfg.wind - 1) * (cfg.weather == 2 ? 140.f : 67.f);
  for (auto &f : flakes) {
    float old = f.y;
    f.y += dt * (23 + 50 * f.depth) * (cfg.weather == 2 ? 1.48f : 1.f);
    f.x += dt * (std::sin(time * .8f + f.phase) * 12 + wind * (.4f + f.depth) +
                 f.side);
    f.side *= std::max(0.f, 1 - 3 * dt);
    if (f.x < -5)
      f.x = width + 2;
    if (f.x > width + 5)
      f.x = -2;
    Surface *hit = nullptr;
    float first = height + 10;
    for (auto &s : surfaces) {
      if (s.frame.y < old - 2 || s.frame.y > f.y + 26 || !s.exposed(f.x))
        continue;
      float top = s.frame.y - s.height(f.x);
      if (old <= top + 2 && f.y >= top && top < first) {
        first = top;
        hit = &s;
      }
    }
    if (hit) {
      int idx = indexAt(*hit, f.x);
      for (int j = std::max(0, idx - 2);
           j <= std::min(int(hit->depth.size()) - 1, idx + 2); ++j) {
        float ripple = .5f + .27f * std::sin(j * .32f + float(hit->id % 17)) +
                       .23f * std::sin(j * .13f);
        float limit = hit->id == floorId ? 15.f + 9 * ripple : 7.f + 8 * ripple;
        hit->depth[j] =
            std::min(limit, hit->depth[j] + (3 - std::abs(j - idx)) * .31f);
      }
      f.y = height + 20;
    }
  }
  flakes.erase(std::remove_if(flakes.begin(), flakes.end(),
                              [&](auto &f) { return f.y > height + 6; }),
               flakes.end());
  plowTimer += dt;
  auto &ground = surfaces.back();
  if (cfg.autoPlow && plowTimer > 10 &&
      *std::max_element(ground.depth.begin(), ground.depth.end()) > 12)
    plow();
  if (plowX >= -100) {
    plowX += dt * 95;
    for (size_t i = 0; i < ground.depth.size(); ++i)
      if (i * bin < plowX + 25 && i * bin > plowX - 25)
        ground.depth[i] = 0;
    balls.erase(std::remove_if(balls.begin(), balls.end(),
                               [&](auto &b) {
                                 return b.shelf == floorId &&
                                        std::abs(b.localX - plowX) < 24;
                               }),
                balls.end());
    if (plowX > width + 65) {
      plowX = -1000;
      plowTimer = 0;
    }
  }
}
} // namespace snow
