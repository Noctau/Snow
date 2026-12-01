#pragma once
#include "world.hpp"

namespace snow {
// Times are monotonic seconds. Query the compositor again briefly after the
// pointer stops: some window managers apply the final move or snap later.
class WindowTracking {
  Point previousCursor{};
  bool wasPressed = false;
  bool releasedDrag = false;
  double nextIdleScan = 0;
  double sampleUntil = 0;
  double fastUntil = 0;

public:
  bool shouldSample(double now, bool pressed, Point cursor) {
    const bool changedButton = pressed != wasPressed;
    const bool moved =
        cursor.x != previousCursor.x || cursor.y != previousCursor.y;
    if (changedButton || (pressed && moved))
      sampleUntil = now + .12;
    releasedDrag = wasPressed && !pressed && now < fastUntil;
    if (releasedDrag)
      fastUntil = sampleUntil;
    wasPressed = pressed;
    previousCursor = cursor;
    if (now >= sampleUntil && now >= fastUntil && now < nextIdleScan)
      return false;
    nextIdleScan = now + .45;
    return true;
  }

  void geometryChanged(double now) {
    if (now < sampleUntil || now < fastUntil)
      fastUntil = now + .12;
  }

  bool isDragFrame(double now) const {
    return releasedDrag || (wasPressed && now < fastUntil);
  }

  int frameRate(double now, bool economical) const {
    return now < fastUntil ? 60 : (economical ? 15 : 30);
  }
  void invalidate() { nextIdleScan = 0; }
};
} // namespace snow
