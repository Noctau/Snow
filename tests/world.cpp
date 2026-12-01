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

static void buildFigure(World &w, Point p) {
  for (float r : {11.f, 8.7f, 6.9f})
    assert(w.placeBall(p, r));
}

static void sweepSnowman() {
  World world(400, 300, 42);
  world.layout({{17, {60, 200, 290, 80}}}, 295);
  auto &ledge = world.surfaces.front();
  Settings settings;
  settings.autoPlow = false;
  buildFigure(world, {200, 165});
  const auto head = world.balls[2].center(ledge);
  const auto base = world.balls[0].center(ledge);
  const auto middle = world.balls[1].center(ledge);
  auto step = [&](Point p, bool dragging = false) {
    world.step(1.f / 60, p, settings, false, dragging);
  };
  step({head.x + 50, head.y}); // First observation has no stroke history.
  assert(world.fragments.empty() && world.balls.size() == 3 &&
         world.balls.back().part == SnowmanPart::Head);
  step({head.x - 50, head.y});
  assert(world.balls.size() == 2 &&
         world.balls.back().part == SnowmanPart::None);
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

  step({base.x - 30, base.y});
  step({base.x + 35, base.y});
  // After taking off the head, the two remaining balls are ordinary building
  // blocks.
  assert(world.balls.size() == 1);
  auto leftover = world.balls[0].center(ledge);
  step({leftover.x - 35, leftover.y});
  assert(world.balls.empty());
  world.flakes.clear();
  for (int i = 0; i < 110; ++i)
    step({0, 0});
  assert(world.fragments.empty());
  assert(*std::max_element(ledge.depth.begin(), ledge.depth.end()) > 0);

  world.clear();
  buildFigure(world, {200, 165});
  settings.tool = 2;
  step({head.x - 40, head.y});
  step({head.x + 40, head.y});
  settings.tool = 1;
  step({head.x - 40, head.y});
  step({head.x + 40, head.y}, true);
  step({head.x - 40, head.y});
  step({-1, -1});
  step({head.x + 40, head.y});
  assert(world.fragments.empty() && world.balls.size() == 3 &&
         world.balls.back().part == SnowmanPart::Head);

  world.interruptBrush();
  step({middle.x - 45, middle.y});
  step({middle.x + 45, middle.y});
  assert(world.balls.size() == 1 &&
         world.balls.front().part == SnowmanPart::None);
  world.clear();
  assert(world.fragments.empty());

  World row(1400, 300, 42);
  for (int i = 0; i < 32; ++i)
    buildFigure(row, {30.f + 42 * i, 270});
  row.step(.02f, {2, 289}, settings);
  row.step(.02f, {1390, 289}, settings);
  assert(row.balls.empty() && !row.fragments.empty() &&
         row.fragments.size() <= 320);
}

static int heads(const World &w) {
  return int(std::count_if(w.balls.begin(), w.balls.end(), [](const Ball &b) {
    return b.part == SnowmanPart::Head;
  }));
}

static void checkPacking(const World &w) {
  for (size_t i = 0; i < w.balls.size(); ++i)
    for (size_t j = 0; j < i; ++j) {
      auto &a = w.balls[i], &b = w.balls[j];
      if (a.shelf == b.shelf)
        assert(std::hypot(a.local.x - b.local.x, a.local.y - b.local.y) +
                   .001f >=
               a.radius + b.radius);
    }
}

static void buildWithSnowballs() {
  World w(640, 360);
  auto put = [&](float x, float r = 10) {
    assert(w.placeBall({x, 180}, r));
    checkPacking(w);
  };
  put(100, 14);
  put(100.5f, 11);
  put(100, 8);
  assert(heads(w) == 1);
  assert(w.balls[0].part == SnowmanPart::Base &&
         w.balls[1].part == SnowmanPart::Body);
  assert(std::abs(w.balls[2].radius - 8) < .001f);
  put(100, 8);
  assert(heads(w) == 0);
  put(260);
  put(260);
  put(260);
  assert(heads(w) == 1);
  put(280);
  assert(heads(w) == 0); // Neighbour touches the base of a complete trio.
  Settings roll;
  roll.tool = 2;
  roll.autoPlow = false;
  for (int i = 0; i < 28; ++i)
    w.step(1.f / 60, {280, 350}, roll);
  assert(w.heldBall() == 10 &&
         heads(w) == 1); // Removing the branch restores the isolated trio.
  for (int y = 345; y >= 300; y -= 5)
    w.step(1.f / 60, {280, float(y)}, roll);
  for (int i = 0; i < 24; ++i)
    w.step(1.f / 60, {280, 300}, roll);
  assert(!w.heldBall() && heads(w) == 0);
  put(280);
  put(280);
  assert(heads(w) == 0);
  put(450);
  put(470);
  put(490);
  assert(heads(w) == 0);
  w.clear();
  put(240);
  put(260);
  put(250);
  assert(heads(w) == 0); // Bridged pyramid.
  assert(w.balls.back().local.y < w.balls.front().local.y);
  w.clear();
  put(100);
  put(105);
  put(110);
  assert(heads(w) == 0); // Slanted column.
  w.clear();
  w.layout({{88, {80, 200, 220, 90}}}, 358);
  for (int n = 0; n < 3; ++n)
    put(130);
  auto old = w.balls.back().center(w.surfaces.front());
  w.layout({{88, {106, 215, 220, 90}}}, 358);
  auto now = w.balls.back().center(w.surfaces.front());
  assert(heads(w) == 1 && now.x == old.x + 26 && now.y == old.y + 15);
  w.layout({}, 358);
  assert(w.balls.empty());
}

static void throwSnowballs() {
  World w(640, 360);
  Settings s;
  s.autoPlow = false;
  s.tool = 2;
  auto frame = [&](Point p) { w.step(1.f / 60, p, s); };
  auto hover = [&](Point p) {
    for (int i = 0; i < 24; ++i)
      frame(p);
  };
  // Roll a ball, lift it, carry slowly, then flick hard to the right.
  std::fill(w.surfaces.back().depth.begin(), w.surfaces.back().depth.end(), 12);
  frame({55, 353});
  frame({65, 350});
  float r = w.heldBall();
  assert(r >= 3);
  frame({65, 270});
  frame({70, 264});
  assert(w.heldBall() == r);
  frame({103, 249});
  assert(w.heldBall() == 0 && w.flying.size() == 1 &&
         w.flying[0].velocity.x > 0 && w.flying[0].velocity.y < 0);
  auto launch = w.flying.front().center;
  s.paused = true;
  frame({0, 0});
  s.paused = false;
  assert(w.flying.front().center.x == launch.x);
  s.tool = 0;
  for (int i = 0; i < 360 && !w.flying.empty(); ++i)
    frame({0, 0});
  assert(w.flying.empty() && w.balls.size() == 1 && w.balls[0].radius == r);
  // Pick up an existing ball on a snowy ledge; it stays held until the cursor
  // moves.
  auto c = w.balls.front().center(w.surfaces.back());
  s.tool = 2;
  hover(c);
  assert(w.balls.empty() && w.heldBall() == r);
  hover(c);
  assert(w.heldBall() == r);
  frame({c.x - 38, c.y - 18});
  assert(w.flying.size() == 1 && w.flying.front().velocity.x < 0);
  w.clear();
  assert(w.flying.empty());
  w.layout({{12, {150, 175, 300, 90}}}, 360);
  assert(w.placeBall({220, 100}, 12));
  w.flying.push_back({{220, 30}, {0, 600}, 9});
  for (int i = 0; i < 120 && !w.flying.empty(); ++i)
    frame({0, 0});
  assert(w.balls.size() == 2 && w.balls[1].shelf == 12);
  assert(std::abs(w.balls[0].local.y - w.balls[1].local.y - 21) < .01f);
  checkPacking(w);
  // A fast side impact hits a settled ball even at the lowest frame rate.
  w.flying.push_back({{155, 161}, {740, 0}, 5});
  for (int i = 0; i < 2; ++i)
    w.step(.06f, {0, 0}, s);
  assert(w.flying.size() == 1 && w.flying[0].velocity.x < 0);
  w.clear();
  w.flying = {{{250, 65}, {400, 0}, 7}, {{288, 65}, {-400, 0}, 7}};
  w.step(.05f, {0, 0}, s);
  assert(w.flying.size() == 2 && w.flying[0].velocity.x < 0 &&
         w.flying[1].velocity.x > 0);
}

int main() {
  dragTracking();
  sweepSnowman();
  buildWithSnowballs();
  throwSnowballs();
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
  for (int i = 0; i < 2; ++i)
    assert(w.placeBall({60, 350}, 9));
  assert(w.balls.size() == 3 && w.balls.back().part == SnowmanPart::Head);
  w.plow();
  assert(w.plowX >= -100);
  for (int i = 0; i < 300; ++i)
    w.step(.04f, {-1, -1}, s);
  assert(w.plowX < -100 && w.balls.empty());
  assert(w.placeBall({280, 119}, 8));
  assert(w.balls.back().shelf == 9);
  w.layout({}, 380);
  assert(w.balls.empty());
  w.snowman();
  assert(w.balls.size() == 3 && w.balls.back().part == SnowmanPart::Head);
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
