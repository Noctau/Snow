#pragma once
#include "artwork.hpp"
#include "world.hpp"
#include <initializer_list>
namespace snow {
using Ink = uint32_t; // RRGGBBAA
struct Painter {
  virtual ~Painter() = default;
  virtual void oval(float x, float y, float w, float h, Ink) = 0;
  virtual void polygon(const Point *, size_t, Ink) = 0;
  virtual void line(Point, Point, float, Ink) = 0;
  virtual void beginScenery(const std::vector<Rect> &) = 0;
  virtual void endScenery() = 0;
  virtual void illustration(Illustration, Rect, int frame = 0,
                            bool mirror = false) = 0;
  virtual bool picture(Rect, bool badge = false) = 0;
  void shape(std::initializer_list<Point> p, Ink c) {
    polygon(p.begin(), p.size(), c);
  }
};
enum class FlakeLayer { Foreground, BehindWindows };
void paint(Painter &, const World &, const Settings &, FlakeLayer);
} // namespace snow
