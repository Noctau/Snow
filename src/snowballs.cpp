#include "world.hpp"
#include <limits>

namespace snow {
namespace {
bool touches(const Ball &a, const Ball &b) {
  const float dx = a.local.x - b.local.x, dy = a.local.y - b.local.y;
  // A small seam between hand-placed neighbours still belongs to the wall.
  const float reach = a.radius + b.radius + 1.5f;
  return a.shelf == b.shelf && dx * dx + dy * dy <= reach * reach;
}
} // namespace

void World::recognizeSnowmen() {
  std::vector<bool> visited(balls.size());
  for (auto &b : balls) {
    b.part = SnowmanPart::None;
    b.figure = -1;
  }
  std::vector<size_t> component;
  for (size_t start = 0; start < balls.size(); ++start) {
    if (visited[start])
      continue;
    component.assign(1, start);
    visited[start] = true;
    for (size_t n = 0; n < component.size(); ++n) {
      for (size_t j = 0; j < balls.size(); ++j) {
        if (!visited[j] && touches(balls[component[n]], balls[j])) {
          visited[j] = true;
          component.push_back(j);
        }
      }
    }
    if (component.size() != 3)
      continue;
    std::sort(component.begin(), component.end(), [&](size_t a, size_t b) {
      return balls[a].local.y > balls[b].local.y;
    });
    auto &base = balls[component[0]], &body = balls[component[1]],
         &head = balls[component[2]];
    float span = std::max({base.local.x, body.local.x, head.local.x}) -
                 std::min({base.local.x, body.local.x, head.local.x});
    if (span > std::max(1.f, .32f * std::min({base.radius, body.radius,
                                              head.radius})) ||
        !touches(base, body) || !touches(body, head))
      continue;
    base.part = SnowmanPart::Base;
    body.part = SnowmanPart::Body;
    head.part = SnowmanPart::Head;
    base.figure = body.figure = head.figure = int(start);
  }
}

// A resting snowball sticks where it is put. At its chosen X the first tangent
// below it determines the Y; no grid and no limit on the height of a pile.
float World::restingY(const Surface &s, float x, float r, size_t before) const {
  float y = -s.height(s.frame.x + x) - r;
  for (size_t i = 0; i < before; ++i) {
    auto &b = balls[i];
    if (b.shelf != s.id)
      continue;
    float dx = x - b.local.x, reach = r + b.radius;
    if (std::abs(dx) < reach)
      y = std::min(y, b.local.y -
                          std::sqrt(std::max(0.f, reach * reach - dx * dx)));
  }
  return y;
}

void World::settleBuildings(bool changed) {
  for (size_t i = 0; i < balls.size(); ++i) {
    Ball &b = balls[i];
    auto s = std::find_if(surfaces.begin(), surfaces.end(),
                          [&](const Surface &s) { return s.id == b.shelf; });
    if (s == surfaces.end())
      continue;
    float y = restingY(*s, b.local.x, b.radius, i);
    if (y != b.local.y) {
      b.local.y = y;
      changed = true;
    }
  }
  if (changed)
    recognizeSnowmen();
}

void World::restBall(const Surface &s, float x, float r) {
  float localX = x - s.frame.x;
  balls.push_back({s.id, {localX, restingY(s, localX, r, balls.size())}, r});
  recognizeSnowmen();
}

std::optional<Ball> World::placement(Point p, float r) const {
  if (r < 3 || r > 17 || balls.size() >= ballLimit)
    return std::nullopt;
  const Surface *best = nullptr;
  for (auto &s : surfaces)
    if (s.exposed(p.x) && s.frame.y >= p.y - 18 &&
        (!best || s.frame.y < best->frame.y))
      best = &s;
  if (!best)
    return std::nullopt;
  float x = p.x, closest = std::numeric_limits<float>::max();
  for (auto &b : balls) {
    float bx = b.local.x + best->frame.x;
    float dx = std::abs(p.x - bx);
    if (b.shelf == best->id && dx <= std::min(r, b.radius) * .3f &&
        dx < closest && best->exposed(bx)) {
      x = bx;
      closest = dx;
    }
  }
  float localX = x - best->frame.x;
  return Ball{best->id, {localX, restingY(*best, localX, r, balls.size())}, r};
}

bool World::placeBall(Point p, float r) {
  auto ball = placement(p, r);
  if (!ball)
    return false;
  balls.push_back(*ball);
  recognizeSnowmen();
  return true;
}

void World::snowman() {
  if (balls.size() + 3 + (carried > 0 ? 1 : 0) > ballLimit)
    return;
  auto &ground = surfaces.back();
  for (int attempt = 0; attempt < 24; ++attempt) {
    float x = width * (.12f + .76f * random());
    bool clear = std::none_of(balls.begin(), balls.end(), [&](const Ball &b) {
      return b.shelf == ground.id && std::abs(x - b.local.x) < b.radius + 14;
    });
    if (!clear)
      continue;
    for (float r : {11.f, 8.7f, 6.9f})
      restBall(ground, x, r);
    return;
  }
}

int World::ballAt(Point p) const {
  for (size_t i = balls.size(); i-- > 0;) {
    auto &b = balls[i];
    auto s =
        std::find_if(surfaces.begin(), surfaces.end(), [&](const Surface &s) {
          return s.id == b.shelf && s.exposed(s.frame.x + b.local.x);
        });
    if (s == surfaces.end())
      continue;
    auto c = b.center(*s);
    if (std::hypot(c.x - p.x, c.y - p.y) > b.radius)
      continue;
    return int(i);
  }
  return -1;
}

bool World::pickUpBall(Point p) {
  int index = ballAt(p);
  if (index < 0)
    return false;
  carried = balls[index].radius;
  balls.erase(balls.begin() + index);
  settleBuildings(true);
  return true;
}
} // namespace snow
