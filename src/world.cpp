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
                             return s.id == b.shelf && b.local.x < s.frame.w;
                           });
                     }),
      balls.end());
  settleBuildings(true);
  return true;
}
void World::clear() {
  for (auto &s : surfaces)
    std::fill(s.depth.begin(), s.depth.end(), 0);
  balls.clear();
  flying.clear();
  fragments.clear();
  interruptBrush();
  carried = 0;
  plowX = -1000;
  plowTimer = 0;
}
void World::plow() {
  if (plowX < -100)
    plowX = -50;
}
void World::scatter(const SnowLayerShape &layer, Point impulse, bool head) {
  // Coarse crust keeps the gesture's momentum; fine powder hangs in the air.
  constexpr size_t limit = 320;
  const int count = 10 + int(layer.radius * .7f);
  const size_t needed = count + (head ? 2 : 0);
  if (fragments.size() + needed > limit)
    fragments.erase(fragments.begin(),
                    fragments.begin() + (fragments.size() + needed - limit));
  for (int i = 0; i < count; ++i) {
    const bool crust = i % 3 == 0;
    float angle = random() * 6.283185f;
    float distance = std::sqrt(random()) * layer.radius * .85f;
    Point direction{std::cos(angle), std::sin(angle)};
    Point position{layer.center.x + direction.x * distance,
                   layer.center.y + direction.y * distance};
    float spread = 12 + random() * 44;
    float push = .3f + random() * .75f;
    Point velocity{impulse.x * push + direction.x * spread,
                   impulse.y * push + direction.y * spread - 34 -
                       random() * 38};
    float size =
        crust ? layer.radius * (.2f + random() * .18f) : .6f + random() * 1.15f;
    fragments.push_back({crust ? FragmentKind::Crust : FragmentKind::Powder,
                         position, velocity, size, angle, random() * 12 - 6,
                         crust ? 1.6f : .32f + random() * .32f});
  }
  if (head) {
    auto c = layer.center;
    fragments.push_back({FragmentKind::Carrot,
                         {c.x + 3, c.y + 1},
                         {impulse.x * .74f + 12, impulse.y * .4f - 66},
                         4,
                         0,
                         9,
                         1.35f});
    fragments.push_back({FragmentKind::Scarf,
                         {c.x, c.y + layer.radius * .7f},
                         {impulse.x * .52f - 8, impulse.y * .32f - 40},
                         layer.radius,
                         0,
                         -6,
                         1.05f});
  }
}

void World::sweepBalls(Point end, float dt) {
  Point delta{end.x - lastMouse.x, end.y - lastMouse.y};
  float length = std::hypot(delta.x, delta.y);
  float speed = std::clamp(length / dt * .20f, 20.f, 170.f);
  Point impulse{speed * delta.x / length, speed * delta.y / length};
  std::vector<bool> broken(balls.size());
  for (size_t i = 0; i < balls.size(); ++i) {
    const auto &b = balls[i];
    auto surface =
        std::find_if(surfaces.begin(), surfaces.end(), [&](const Surface &s) {
          return s.id == b.shelf && s.exposed(s.frame.x + b.local.x);
        });
    if (surface == surfaces.end())
      continue;
    auto center = b.center(*surface);
    Point offset{center.x - lastMouse.x, center.y - lastMouse.y};
    float t = std::clamp((offset.x * delta.x + offset.y * delta.y) /
                             (length * length),
                         0.f, 1.f);
    if (std::hypot(offset.x - t * delta.x, offset.y - t * delta.y) >
        b.radius + 2.5f)
      continue;
    broken[i] = true;
    if (b.figure >= 0)
      for (size_t j = 0; j < balls.size(); ++j)
        if (balls[j].figure == b.figure && balls[j].local.y < b.local.y)
          broken[j] = true;
  }
  bool changed = false;
  for (size_t i = balls.size(); i-- > 0;) {
    if (!broken[i])
      continue;
    const auto &b = balls[i];
    auto s = std::find_if(surfaces.begin(), surfaces.end(),
                          [&](const Surface &s) { return s.id == b.shelf; });
    scatter({b.center(*s), b.radius}, impulse, b.part == SnowmanPart::Head);
    balls.erase(balls.begin() + i);
    changed = true;
  }
  if (changed)
    settleBuildings(true);
}

void World::advanceFragments(float dt) {
  for (auto &f : fragments) {
    f.life -= dt;
    auto old = f.position;
    bool powder = f.kind == FragmentKind::Powder;
    float drag = powder ? 3.1f : .75f;
    f.velocity.x *= std::exp(-drag * dt);
    f.velocity.y += (powder ? 88.f : 295.f) * dt;
    f.position.x += f.velocity.x * dt;
    f.position.y += f.velocity.y * dt;
    f.angle += f.spin * dt;
    if (powder || f.velocity.y <= 0 || f.life <= 0)
      continue;
    Surface *hit = nullptr;
    float first = height + 1;
    for (auto &s : surfaces) {
      if (!s.exposed(f.position.x))
        continue;
      float top = s.frame.y - s.height(f.position.x);
      if (old.y + f.radius <= top + 1 && f.position.y + f.radius >= top &&
          top < first) {
        hit = &s;
        first = top;
      }
    }
    if (!hit)
      continue;
    if (f.kind == FragmentKind::Crust) {
      int index = indexAt(*hit, f.position.x);
      for (int j = std::max(0, index - 1);
           j <= std::min(int(hit->depth.size()) - 1, index + 1); ++j) {
        auto &depth = hit->depth[j];
        depth += std::clamp(
            (2 - std::abs(index - j)) * f.radius * .22f, 0.f,
            std::max(0.f, (hit->id == floorId ? 24.f : 15.f) - depth));
      }
      f.life = 0;
    } else {
      f.position.y = first - f.radius;
      if (f.bounced) {
        f.life = 0;
        continue;
      }
      f.bounced = true;
      f.velocity.y = -f.velocity.y * .28f;
      f.velocity.x *= .55f;
      f.spin *= .5f;
      f.life = std::min(f.life, .24f);
    }
  }
  fragments.erase(std::remove_if(fragments.begin(), fragments.end(),
                                 [](const Fragment &f) { return f.life <= 0; }),
                  fragments.end());
}

void World::brush(Point p, float dt, int tool) {
  float dx = p.x - lastMouse.x, dy = p.y - lastMouse.y;
  bool inside = p.x >= 0 && p.y >= 0 && p.x < width && p.y <= height;
  float travel = std::hypot(dx, dy);
  bool moved = inside && travel > .6f;
  // Arm only once the collected ball has left the snow. Rolling fast along a
  // ledge is still rolling; a subsequent flick launches from the last position.
  if (tool == 2 && carried >= 3 && throwArmed &&
      travel > std::max(8.f, 760.f * dt) &&
      balls.size() + flying.size() < ballLimit) {
    float scale = std::min(.72f / dt, 850.f / travel);
    flying.push_back({lastMouse, {dx * scale, dy * scale}, carried});
    carried = 0;
    stillTime = 0;
    throwArmed = pickupReady = false;
    lastMouse = p;
    brushStrokeStarted = false;
    return;
  }
  if (tool != 2 || !inside) {
    carried = 0;
    throwArmed = pickupReady = false;
  }
  if (moved && tool) {
    stillTime = 0;
    if (tool == 1 && brushStrokeStarted && !balls.empty())
      sweepBalls(p, dt);
    awaitingCarryMove = false;
    bool gathering = false;
    bool overBall = tool == 2 && !carried && ballAt(p) >= 0;
    for (auto &s : surfaces) {
      if (overBall || p.y < s.frame.y - 45 || p.y > s.frame.y + 12 ||
          !s.exposed(p.x))
        continue;
      if (tool == 2 &&
          (p.y < s.frame.y - s.height(p.x) - 4 || p.y > s.frame.y + 6))
        continue;
      int idx = indexAt(s, p.x);
      for (int j = std::max(0, idx - 3);
           j <= std::min(int(s.depth.size()) - 1, idx + 3); ++j) {
        float take = std::min(s.depth[j], (4 - std::abs(idx - j)) * 1.3f);
        s.depth[j] -= take;
        if (tool == 2 && take > 0 && balls.size() + flying.size() < ballLimit) {
          carried = std::min(17.f, std::max(3.f, carried) + take * .22f);
          gathering = true;
        }
      }
    }
    throwArmed = tool == 2 && carried >= 3 && !gathering;
    pickupReady = tool == 2 && !carried;
    if (tool == 1)
      for (auto &f : flakes)
        if (std::hypot(f.x - p.x, f.y - p.y) < 38)
          f.side = std::clamp(dx * 7 + (f.x < p.x ? -38 : 38), -200.f, 200.f);
  } else {
    stillTime += dt;
    if (tool == 2 && inside && stillTime > .32f && !awaitingCarryMove) {
      if (carried) {
        if (placeBall(p, carried)) {
          carried = 0;
          throwArmed = pickupReady = false;
        }
      } else if (pickupReady && pickUpBall(p)) {
        stillTime = 0;
        pickupReady = false;
        throwArmed = true;
        awaitingCarryMove = true;
      }
    }
  }
  lastMouse = p;
  brushStrokeStarted = tool == 1 && inside;
}
void World::step(float dt, Point cursor, const Settings &cfg, bool economical,
                 bool draggingWindow) {
  if (cfg.paused || !(dt > 0)) {
    interruptBrush();
    return;
  }
  dt = std::min(dt, .1f);
  time += dt;
  advanceFragments(dt);
  if (draggingWindow) {
    interruptBrush();
    // Grabbing a snowy title bar carries the snow along with the window.
    lastMouse = cursor;
    stillTime = 0;
  } else {
    brush(cursor, dt, cfg.tool);
  }
  if (!balls.empty() && time >= nextSettlement) {
    settleBuildings(false);
    nextSettlement = time + .15f;
  }
  advanceFlyingBalls(dt);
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
    size_t oldCount = balls.size();
    balls.erase(std::remove_if(balls.begin(), balls.end(),
                               [&](auto &b) {
                                 return b.shelf == floorId &&
                                        std::abs(b.local.x - plowX) < 24;
                               }),
                balls.end());
    if (oldCount != balls.size())
      settleBuildings(true);
    if (plowX > width + 65) {
      plowX = -1000;
      plowTimer = 0;
    }
  }
}
} // namespace snow
