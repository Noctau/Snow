#include "../src/windows/raster.hpp"
#include <cassert>

using namespace snow;
namespace {
class TestPainter final : public DibPainter {
public:
  using DibPainter::DibPainter;
  void illustration(Illustration id, Rect r, int pose,
                    bool mirror = false) override {
    static const auto sheet = [] {
      constexpr int stride = sheetWidth * artScale;
      std::vector<uint32_t> data(stride * sheetHeight * artScale);
      for (int i = 0; i < illustrationCount; ++i) {
        auto tile = tileAt(i);
        for (int y = tile.y * artScale; y < (tile.y + tile.h) * artScale; ++y)
          std::fill_n(data.data() + y * stride + tile.x * artScale,
                      tile.w * artScale, 0xff000001u + i);
      }
      return data;
    }();
    drawTile(tileIndex(id, pose), r, sheet.data(), mirror);
  }
  bool picture(Rect r, bool) override {
    const uint32_t pixels[] = {0xffff0000, 0x80008000, 0xff0000ff, 0};
    image(r, reinterpret_cast<const uint8_t *>(pixels), 2, 2, 8);
    return true;
  }
};

void primitives() {
  constexpr int w = 67, h = 45;
  std::vector<uint32_t> bits(w * h, ~0u);
  TestPainter p(bits.data(), w, h, 1);
  auto at = [&](int x, int y) { return bits[y * w + x]; };
  p.oval(-10, -10, 25, 25, 0xff000080);
  assert(at(0, 0) == 0x80800000);
  p.oval(-10, -10, 25, 25, 0x0000ff80);
  assert(at(0, 0) == 0xc0400080);
  std::vector<Rect> windows{{14, 14, 4, 4}};
  p.beginScenery(windows);
  p.shape({{10, 10}, {21, 10}, {21, 21}, {10, 21}}, 0xffffffff);
  p.endScenery();
  assert(at(15, 15) == 0 && at(13, 15) == ~0u);
  p.line({14, 15.5f}, {18, 15.5f}, 1, 0x00ff00ff);
  assert(at(15, 15) == 0xff00ff00);
  p.picture({65, 43, 2, 2}, false);
  assert(at(65, 43) == 0xffff0000 && at(66, 43) == 0x80008000);
  assert(at(65, 44) == 0xff0000ff && at(66, 44) == 0);
  p.illustration(Illustration::Fox, {64, 42, 8, 8}, 7);
  assert(at(66, 44) == 0xff000001u + illustrationCount - 1);
  p.clearFrame();
  assert(std::all_of(bits.begin(), bits.end(), [](auto v) { return !v; }));
}

void panoramicGround(int width, int height, float scale) {
  World world(width / scale, height / scale, 9);
  float floor = world.height - 14;
  Rect window{world.width * .3f, floor - 47, world.width * .32f, 60};
  world.layout({{1, window}}, floor);
  world.flakes.clear();
  Settings cfg;
  cfg.lights = false;
  std::vector<uint32_t> pixels(size_t(width) * height);
  TestPainter painter(pixels.data(), width, height, scale);
  int y = int(floor * scale) - 2;
  for (int mode = 1; mode <= 3; ++mode) {
    painter.clearFrame();
    cfg.scene = mode;
    paint(painter, world, cfg, FlakeLayer::BehindWindows);
    for (int x = 0; x < width; ++x) {
      bool covered = window.contains({(x + .5f) / scale, (y + .5f) / scale});
      assert(bool(pixels[y * width + x]) == !covered);
      assert(pixels[(height - 1) * width + x] == 0);
    }
  }
}

void flakesAtWindowEdges(float scale) {
  constexpr int width = 134, height = 100;
  World world(width / scale, height / scale);
  Settings cfg;
  // Both flake shapes straddle a frame, and one flake starts inside a window.
  world.flakes = {{30, 19.5f, 1, .2f}, {19.5f, 29, .8f, 0},
                  {37, 28, .9f, 0}, {8, 8, .8f, 0}};
  std::vector<uint32_t> open(width * height), actual(width * height);
  TestPainter desktop(open.data(), width, height, scale);
  paint(desktop, world, cfg, FlakeLayer::BehindWindows);
  TestPainter painter(actual.data(), width, height, scale);
  for (float left : {20.f, 24.f, 65.f}) {
    world.layout({{1, {left, 20, 30, 22}}, {2, {left + 10, 26, 22, 18}}},
                 world.height);
    painter.clearFrame();
    paint(painter, world, cfg, FlakeLayer::BehindWindows);
    for (int y = 0; y < height; ++y)
      for (int x = 0; x < width; ++x) {
        Point center{(x + .5f) / scale, (y + .5f) / scale};
        bool covered = std::any_of(world.occluders.begin(), world.occluders.end(),
                                   [&](Rect r) { return r.contains(center); });
        auto i = y * width + x;
        assert(actual[i] == (covered ? 0u : open[i]));
      }
  }
}

void movingScene(float scale) {
  constexpr int w = 483, h = 291;
  World world(w / scale, h / scale, 758);
  Settings cfg;
  cfg.scene = 1;
  cfg.lights = true;
  world.layout({{1, {12, 115, 123, 80}}, {2, {150, 100, 140, 80}}},
               h / scale - 7);
  world.snowman();
  world.plow();
  std::vector<uint32_t> frames(w * h), reference(w * h);
  TestPainter persistent(frames.data(), w, h, scale);
  for (int i = 0; i < 16; ++i) {
    world.step(1.f / 30, {float(i * 5), 27}, cfg, false);
    persistent.clearFrame();
    paint(persistent, world, cfg, FlakeLayer::BehindWindows);
    TestPainter fresh(reference.data(), w, h, scale);
    paint(fresh, world, cfg, FlakeLayer::BehindWindows);
    assert(frames == reference);
    assert(std::any_of(frames.begin(), frames.end(),
                       [](auto v) { return v >> 24; }));
  }
}
} // namespace
int main() {
  primitives();
  for (float scale : {1.f, 1.25f, 1.5f, 2.f})
    flakesAtWindowEdges(scale);
  panoramicGround(394, 844, 1);
  panoramicGround(1365, 800, 1.25f);
  panoramicGround(3440, 1440, 1.5f);
  movingScene(1);
  movingScene(1.5f);
  movingScene(2);
}
