#include "../src/world.hpp"
#include <cassert>
#include <iostream>
using namespace snow;
int main() {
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
