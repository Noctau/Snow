#pragma once
#include <array>
namespace snow {
// Logical coordinates in winter.png. The sheet has two source pixels per point.
enum class Illustration {
  Cabin,
  Lighthouse,
  Station,
  Tractor,
  Snowmobile,
  Penguin,
  Vintage,
  Fox
};
struct Tile {
  int x, y, w, h;
};
constexpr int artScale = 2, sheetWidth = 320, sceneHeight = 150, crewWidth = 80,
              crewHeight = 58, crewPoses = 8,
              sheetHeight = 3 * sceneHeight + (crewPoses + 2) * crewHeight;
constexpr int illustrationCount = 3 + 5 * crewPoses;
constexpr int tileIndex(Illustration id, int pose) {
  int index = static_cast<int>(id);
  if (id == Illustration::Fox)
    return 3 + 4 * crewPoses + pose % crewPoses;
  return index < 3 ? index : index + 4 * (pose % crewPoses);
}
constexpr Tile tileAt(int index) {
  if (index < 3)
    return {0, index * sceneHeight, sheetWidth, sceneHeight};
  return {((index - 3) % 4) * crewWidth,
          3 * sceneHeight + ((index - 3) / 4) * crewHeight, crewWidth,
          crewHeight};
}
} // namespace snow
