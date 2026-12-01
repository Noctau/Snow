#include "../src/window_tracking.hpp"
#include <cassert>
#include <iostream>
using namespace snow;
static void dragTracking() {
  WindowTracking tracking;
  World world(800, 600);
  Window window{4, {80, 120, 420, 210}};
  Point pointer{92, 130};
  auto frame = [&](double t, bool pressed) {
    if (!tracking.shouldSample(t, pressed, pointer))
      return false;
    if (world.layout({window}, 600))
      tracking.geometryChanged(t);
    return true;
  };

  assert(frame(1.0, false));
  world.surfaces.front().depth[3] = 8;
  assert(!frame(1.03, false));
  assert(frame(1.06, true)); // A press interrupts the pending idle scan.
  assert(tracking.frameRate(1.06, false) == 30);
  Settings settings;
  for (int i = 0; i < 12; ++i) {
    double now = 1.09 + i / 60.;
    window.frame.x += 8;
    window.frame.y += 2;
    pointer.x += 8;
    pointer.y += 2;
    assert(frame(now, true));
    assert(tracking.frameRate(now, true) == 60);
    assert(tracking.isDragFrame(now));
    world.step(1.f / 60, pointer, settings, false, tracking.isDragFrame(now));
    auto &shelf = world.surfaces.front();
    assert(shelf.frame.x == window.frame.x && shelf.frame.y == window.frame.y);
    assert(shelf.height(shelf.frame.x + 24) == 8);
  }
  assert(frame(1.28, false));
  assert(tracking.isDragFrame(1.28));
  world.step(1.f / 60, {pointer.x - 3, pointer.y}, settings, false,
             tracking.isDragFrame(1.28));
  assert(world.surfaces.front().depth[3] == 8);
  window.frame.x = 150; // The compositor snaps the window after release.
  assert(frame(1.30, false));
  assert(!tracking.isDragFrame(1.30));
  assert(world.surfaces.front().frame.x == 150);
  assert(!frame(1.51, false));
  assert(tracking.frameRate(1.51, true) == 15);
  tracking.invalidate();
  assert(frame(1.52, false));
  pointer.x += 10;
  assert(!frame(1.55, false)); // Ordinary cursor motion keeps the idle cadence.
  assert(!world.layout({window}, 600));
  window.frame.w += 40;
  assert(world.layout({window}, 600));
}

static void sweepSnowman() {
  World world(400, 300, 42);
  world.layout({{17, {60, 200, 290, 80}}}, 295);
  auto &ledge = world.surfaces.front();
  Settings settings;
  settings.autoPlow = false;
  world.balls.push_back({17, 140, 11, 3});
  const auto layers = world.balls.front().shape(ledge);
  const auto head = layers[2].center;
  auto step = [&](Point p, bool dragging = false) {
    world.step(1.f / 60, p, settings, false, dragging);
  };
  step({head.x + 50, head.y}); // First observation has no stroke history.
  assert(world.fragments.empty() && world.balls.front().stack == 3);
  step({head.x - 50, head.y});
  assert(world.balls.size() == 1 && world.balls.front().stack == 2 &&
         world.balls.front().decoratedBody);
  assert(!world.fragments.empty());
  float horizontal = 0;
  bool carrot = false, scarf = false;
  for (const auto &f : world.fragments) {
    horizontal += f.velocity.x;
    carrot |= f.kind == FragmentKind::Carrot;
    scarf |= f.kind == FragmentKind::Scarf;
  }
  assert(horizontal < 0 && carrot && scarf);
  const auto first = world.fragments.front();
  settings.paused = true;
  step({0, 0});
  settings.paused = false;
  assert(world.fragments.front().position.x == first.position.x &&
         world.fragments.front().life == first.life);
  const auto base = layers[0].center;
  step({base.x - 30, base.y});
  step({base.x + 35, base.y});
  assert(world.balls.empty());
  world.flakes.clear();
  for (int i = 0; i < 110; ++i)
    step({0, 0});
  assert(world.fragments.empty());
  assert(*std::max_element(ledge.depth.begin(), ledge.depth.end()) > 0);

  world.clear();
  world.balls.push_back({17, 140, 11, 3});
  settings.tool = 2;
  step({head.x - 40, head.y});
  step({head.x + 40, head.y});
  settings.tool = 1;
  step({head.x - 40, head.y});
  step({head.x + 40, head.y}, true);
  step({head.x - 40, head.y});
  step({-1, -1});
  step({head.x + 40, head.y});
  assert(world.fragments.empty() && world.balls.front().stack == 3);
  const auto middle = layers[1].center;
  world.interruptBrush();
  step({middle.x - 45, middle.y});
  step({middle.x + 45, middle.y});
  assert(world.balls.size() == 1 && world.balls.front().stack == 1);
  world.clear();
  assert(world.fragments.empty());

  // A single fast stroke may intersect many stacks on the same ledge.
  for (int i = 0; i < 48; ++i)
    world.balls.push_back({17, 20.f + 5 * i, 11, 3});
  step({65, base.y});
  step({340, base.y});
  assert(world.balls.empty() && !world.fragments.empty() &&
         world.fragments.size() <= 320);
}

int main() {
  dragTracking();
  sweepSnowman();
  World w(640, 400, 81);
  Window front{7, {100, 50, 100, 150}}, back{9, {40, 110, 440, 200}};
  w.layout({front, back}, 380);
  auto &shelf = w.surfaces[1];
  assert(shelf.id == 9 && shelf.visible.size() == 2);
  assert(shelf.exposed(45) && !shelf.exposed(150) && shelf.exposed(300));
  shelf.depth[4] = 8;
  back.frame.x += 15;
  back.frame.y += 10;
  w.layout({front, back}, 380);
  assert(w.surfaces[1].height(55 + 4 * 8) == 8);
  Settings s;
  s.tool = 0;
  s.autoPlow = false;
  for (int i = 0; i < 4500; ++i)
    w.step(1.f / 30, {-1, -1}, s);
  assert(w.flakes.size() <= 600);
  assert(*std::max_element(w.surfaces.back().depth.begin(),
                           w.surfaces.back().depth.end()) > 5);
  float run = w.time;
  s.paused = true;
  w.step(1, {12, 32}, s);
  assert(w.time == run);
  s.paused = false;
  s.tool = 2;
  auto &ground = w.surfaces.back();
  std::fill(ground.depth.begin(), ground.depth.end(), 12);
  w.step(.04f, {40, 375}, s);
  w.step(.04f, {60, 375}, s);
  assert(w.heldBall() >= 3);
  for (int i = 0; i < 15; ++i)
    w.step(.04f, {60, 375}, s);
  assert(!w.heldBall() && w.balls.size() == 1 && w.balls[0].shelf == 0);
  for (int i = 0; i < 2; ++i) {
    std::fill(ground.depth.begin(), ground.depth.end(), 12);
    w.step(.04f, {48, 374}, s);
    w.step(.04f, {60, 375}, s);
    for (int j = 0; j < 15; ++j)
      w.step(.04f, {60, 375}, s);
  }
  assert(w.balls.size() == 1 && w.balls[0].stack == 3);
  w.plow();
  assert(w.plowX >= -100);
  for (int i = 0; i < 300; ++i)
    w.step(.04f, {-1, -1}, s);
  assert(w.plowX < -100 && w.balls.empty());
  w.balls.push_back({9, 100, 8, 2});
  w.layout({}, 380);
  assert(w.balls.empty());
  w.snowman();
  assert(w.balls.back().stack == 3);
  w.clear();
  assert(w.balls.empty() && w.surfaces.back().height(40) == 0);
  w.layout({{8, {-300, 20, 800, 100}}, {3, {-2000, 110, 5, 80}}}, 380);
  assert(w.surfaces.size() == 2 && w.surfaces.front().visible[0].a == 0);
  for (int i = 0; i < 3; ++i) {
    assert(s.change(Weather + i));
    assert(s.checked(Weather + i));
  }
  assert(!s.change(999));
  std::cout
      << "Snow physics, geometry, controls and interaction checks passed\n";
}
