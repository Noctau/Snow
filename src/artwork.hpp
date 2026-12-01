#pragma once
#include <array>
namespace snow {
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
constexpr int artScale = 2, sheetWidth = 720, sceneHeight = 174;
constexpr int crewWidth = 80, crewHeight = 58, crewPoses = 8, crewCount = 5;
constexpr int crewColumns = sheetWidth / crewWidth;
constexpr int sheetHeight =
    3 * sceneHeight +
    ((crewCount * crewPoses + crewColumns - 1) / crewColumns) * crewHeight;

// Boundaries fall in open snow, between the landmarks. Flexible sections can
// stretch or reflect into one another without scaling a house, tree or train.
struct Panorama {
  std::array<int, 6> cuts;
  std::array<float, 5> share;
  float lightX, lightY; // chimney outlet or lighthouse lantern, in sheet points
};
constexpr std::array<Panorama, 3> panoramas{
    {{{{0, 30, 188, 382, 696, 720}}, {{.19f, 0, .60f, 0, .21f}}, 517, 57},
     {{{0, 81, 289, 453, 640, 720}}, {{.22f, 0, .55f, 0, .23f}}, 183, 44},
     {{{0, 129, 151, 543, 554, 720}}, {{0, .67f, 0, .33f, 0}}, 458, 20}}};
constexpr int sections = 5, landscapeTiles = 3 * sections;
constexpr int illustrationCount = landscapeTiles + crewCount * crewPoses;
constexpr int tileIndex(Illustration id, int frame) {
  int i = static_cast<int>(id);
  if (i < 3)
    return i * sections + frame % sections;
  return landscapeTiles + (i - 3) * crewPoses + frame;
}
// The rail gap contains snow and tracks beneath the station lamp. Its halo
// belongs to the fixed station artwork, above the repeating terrain.
constexpr int terrainTop(int scene, int part) {
  return scene == 2 && part == 3 ? 136 : 0;
}
constexpr Tile tileAt(int index) {
  if (index < landscapeTiles) {
    int scene = index / sections, part = index % sections;
    const auto &cuts = panoramas[scene].cuts;
    int inset = terrainTop(scene, part);
    return {cuts[part], scene * sceneHeight + inset, cuts[part + 1] - cuts[part],
            sceneHeight - inset};
  }
  int crew = index - landscapeTiles;
  return {(crew % crewColumns) * crewWidth,
          3 * sceneHeight + (crew / crewColumns) * crewHeight, crewWidth,
          crewHeight};
}
} // namespace snow
