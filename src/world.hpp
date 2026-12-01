#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

namespace snow {
struct Point {
  float x, y;
};
struct Rect {
  float x, y, w, h;
  bool contains(Point p) const {
    return x <= p.x && p.x < x + w && y <= p.y && p.y < y + h;
  }
};
struct Window {
  uint64_t id;
  Rect frame;
  bool shelf = true;
  bool operator==(const Window &other) const {
    return id == other.id && shelf == other.shelf && frame.x == other.frame.x &&
           frame.y == other.frame.y && frame.w == other.frame.w &&
           frame.h == other.frame.h;
  }
};
struct Range {
  float a, b;
};
struct Surface {
  uint64_t id;
  Rect frame;
  std::vector<Range> visible;
  std::vector<float> depth;
  bool exposed(float x) const;
  float height(float x) const;
};
enum Command {
  Pause = 1,
  Clear,
  StartAtLogin,
  Power,
  Fullscreen,
  Lights,
  AutoPlow,
  Help,
  Quit,
  PlowNow,
  AddSnowman,
  Weather = 20,
  Wind = 30,
  Tool = 40,
  Scene = 50,
  Vehicle = 60,
  ChooseImage = 70,
  ChooseBadge,
  RemoveBadge
};
struct Settings {
  int weather = 1, wind = 1, tool = 1, scene = 0, vehicle = 0;
  bool paused = false, power = true, fullscreen = true, lights = false,
       autoPlow = true;
  bool change(int command);
  bool checked(int command) const;
};
struct Flake {
  float x, y, depth, phase, side = 0;
};
struct SnowLayerShape {
  Point center;
  float radius;
};
enum class SnowmanPart { None, Base, Body, Head };
struct Ball {
  uint64_t shelf;
  Point local;
  float radius;
  SnowmanPart part = SnowmanPart::None;
  int figure = -1;
  Point center(const Surface &s) const {
    return {s.frame.x + local.x, s.frame.y + local.y};
  }
};
struct FlyingBall {
  Point center, velocity;
  float radius;
};
enum class FragmentKind { Powder, Crust, Carrot, Scarf };
struct Fragment {
  FragmentKind kind;
  Point position, velocity;
  float radius, angle, spin, life;
  bool bounced = false;
};
class World {
  std::vector<Window> previousWindows;
  std::mt19937 rng;
  float emission = 0, stillTime = 0, carried = 0, plowTimer = 0;
  Point lastMouse{-10000, -10000};
  bool brushStrokeStarted = false;
  float random();
  void sweepBalls(Point destination, float dt);
  void scatter(const SnowLayerShape &layer, Point impulse, bool head);
  void advanceFragments(float dt);
  void spawn(bool fill = false);
  bool throwArmed = false, pickupReady = false, awaitingCarryMove = false;
  float nextSettlement = 0;
  static constexpr size_t ballLimit = 144;
  void recognizeSnowmen();
  void settleBuildings(bool changed);
  float restingY(const Surface &s, float localX, float radius,
                 size_t before) const;
  void restBall(const Surface &s, float x, float radius);
  int ballAt(Point p) const;
  bool pickUpBall(Point p);
  void advanceFlyingBalls(float dt);
  void brush(Point p, float dt, int tool);

public:
  float width, height, time = 0, plowX = -1000, floorY;
  std::vector<Flake> flakes;
  std::vector<Surface> surfaces;
  std::vector<Rect> occluders;
  std::vector<Ball> balls;
  std::vector<FlyingBall> flying;
  std::vector<Fragment> fragments;
  World(float w, float h, uint32_t seed = 1);
  bool layout(const std::vector<Window> &frontToBack, float ground);
  void step(float dt, Point cursor, const Settings &settings,
            bool economical = false, bool draggingWindow = false);
  void interruptBrush() {
    brushStrokeStarted = false;
    throwArmed = false;
    pickupReady = false;
    stillTime = 0;
  }
  std::optional<Ball> placement(Point p, float radius) const;
  bool placeBall(Point p, float radius);
  void clear();
  void plow();
  void snowman();
  float heldBall() const { return carried; }
  Point pointer() const { return lastMouse; }
};
} // namespace snow
