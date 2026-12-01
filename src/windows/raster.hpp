#pragma once
#include "../paint.hpp"

namespace snow {
// A top-down, premultiplied BGRA DIB, shared directly with the layered window.
class DibPainter : public Painter {
  static constexpr int tile = 32;
  uint32_t *pixels;
  int width, height, columns;
  float scale;
  std::vector<uint8_t> marked;
  std::vector<int> dirty;
  std::vector<Point> vertices;
  std::vector<float> crossings, coverage;
  const std::vector<Rect> *occluders = nullptr;

  struct CachedTile {
    int w = 0, h = 0;
    std::vector<uint32_t> pixels;
    std::vector<std::pair<int, int>> rowBounds;
  };
  std::array<CachedTile, illustrationCount> cachedTiles;
  using Interval = std::pair<int, int>;
  std::vector<Interval> hidden, visible;
  static int pixelEdge(float value) { return int(std::ceil(value - .5f)); }

  // Window coverage stays the same until the next horizontal window edge.
  int visibleSpans(int left, int right, int y, int bottom) {
    hidden.clear();
    visible.clear();
    int next = bottom;
    if (occluders) {
      for (auto r : *occluders) {
        int a = std::max(left, pixelEdge(r.x * scale));
        int b = std::min(right, pixelEdge((r.x + r.w) * scale));
        if (b <= a)
          continue;
        int top = pixelEdge(r.y * scale), end = pixelEdge((r.y + r.h) * scale);
        if (y < top)
          next = std::min(next, top);
        else if (y < end) {
          hidden.emplace_back(a, b);
          next = std::min(next, end);
        }
      }
    }
    std::sort(hidden.begin(), hidden.end());
    for (auto [a, b] : hidden) {
      if (left < a)
        visible.emplace_back(left, a);
      left = std::max(left, b);
    }
    if (left < right)
      visible.emplace_back(left, right);
    return next;
  }
  static uint32_t over(uint32_t src, uint32_t dst) {
    unsigned remainder = 255 - (src >> 24);
    if (!remainder)
      return src;
    auto channel = [&](int shift) {
      return ((src >> shift) & 255) +
             (((dst >> shift) & 255) * remainder + 127) / 255;
    };
    return channel(24) << 24 | channel(16) << 16 | channel(8) << 8 | channel(0);
  }
  void compositeTile(const CachedTile &tile, Rect r, bool mirror) {
    const int origin = pixelEdge(r.x * scale), top = pixelEdge(r.y * scale);
    int left = std::max(0, origin),
        right = std::min(width, pixelEdge((r.x + r.w) * scale));
    int first = std::max(0, top),
        bottom = std::min(height, pixelEdge((r.y + r.h) * scale));
    if (right <= left || bottom <= first)
      return;
    int next = first;
    for (int y = first; y < bottom; ++y) {
      if (y == next)
        next = visibleSpans(left, right, y, bottom);
      int sy = std::min(y - top, tile.h - 1);
      const auto &bounds = tile.rowBounds[sy];
      int begin = mirror ? tile.w - bounds.second : bounds.first;
      int end = mirror ? tile.w - bounds.first : bounds.second;
      // Rounded destination edges can include one extra pixel. Extend the
      // last texel to that edge so neighbouring strips meet at fractional DPI.
      if (end == tile.w)
        ++end;
      const uint32_t *row = tile.pixels.data() + size_t(sy) * tile.w;
      auto *dst = pixels + size_t(y) * width;
      for (auto [a, b] : visible) {
        a = std::max(a, origin + begin);
        b = std::min(b, origin + end);
        if (a >= b)
          continue;
        mark(a, y, b);
        for (int x = a; x < b; ++x) {
          int sx = std::min(x - origin, tile.w - 1);
          uint32_t src = row[mirror ? tile.w - 1 - sx : sx];
          if (src)
            dst[x] = over(src, dst[x]);
        }
      }
    }
  }
  static uint32_t mixPixel(uint32_t a, uint32_t b, float weight) {
    auto channel = [&](int shift) {
      float first = float((a >> shift) & 255);
      return uint32_t(first + (float((b >> shift) & 255) - first) * weight +
                      .5f);
    };
    return channel(24) << 24 | channel(16) << 16 | channel(8) << 8 | channel(0);
  }
  void mark(int left, int y, int right) {
    for (int i = y / tile * columns + left / tile,
             end = y / tile * columns + (right - 1) / tile;
         i <= end; ++i) {
      if (!marked[i]) {
        marked[i] = 1;
        dirty.push_back(i);
      }
    }
  }
  static uint32_t premultiply(Ink c) {
    unsigned a = c & 255;
    auto channel = [&](int shift) {
      return (((c >> shift) & 255) * a + 127) / 255;
    };
    return a << 24 | channel(24) << 16 | channel(16) << 8 | channel(8);
  }
  void blend(int x, int y, uint32_t src, float amount) {
    if (amount <= 0 || !src)
      return;
    if (occluders) {
      Point p{(x + .5f) / scale, (y + .5f) / scale};
      for (auto r : *occluders)
        if (r.contains(p))
          return;
    }
    unsigned weight = unsigned(std::min(1.f, amount) * 255 + .5f);
    unsigned remaining = 255 - ((src >> 24) * weight + 127) / 255;
    auto &dst = pixels[size_t(y) * width + x];
    auto channel = [&](int s) {
      return (((src >> s & 255) * weight + (dst >> s & 255) * remaining + 127) /
              255);
    };
    dst = channel(24) << 24 | channel(16) << 16 | channel(8) << 8 | channel(0);
  }

  void span(float a, float b, int left, int right) {
    for (int x = std::max(left, int(std::floor(a)));
         x < std::min(right, int(std::ceil(b))); ++x)
      coverage[x] += .25f * (std::min(b, x + 1.f) - std::max(a, float(x)));
  }

protected:
  // The sheet is immutable. Filter each pose once at the monitor's actual DPI.
  // Subsequent frames composite the cached premultiplied pixels at native size.
  void drawTile(int index, Rect r, const uint32_t *sheet, bool mirror) {
    int w = int(std::round(r.w * scale)), h = int(std::round(r.h * scale));
    if (w <= 0 || h <= 0)
      return;
    if (occluders)
      for (const Rect &window : *occluders)
        if (r.x >= window.x && r.y >= window.y &&
            r.x + r.w <= window.x + window.w &&
            r.y + r.h <= window.y + window.h)
          return;

    auto &tile = cachedTiles[index];
    if (tile.w != w || tile.h != h) {
      auto t = tileAt(index);
      int sw = t.w * artScale, sh = t.h * artScale,
          stride = sheetWidth * artScale;
      const uint32_t *src = sheet + t.y * artScale * stride + t.x * artScale;
      tile.pixels.resize(size_t(w) * h);
      tile.rowBounds.resize(h);
      for (int y = 0; y < h; ++y) {
        float sy = std::clamp((y + .5f) * sh / h - .5f, 0.f, float(sh - 1));
        int iy = int(sy);
        auto upper = src + iy * stride;
        auto lower = src + std::min(iy + 1, sh - 1) * stride;
        int first = w, last = 0;
        for (int x = 0; x < w; ++x) {
          float sx = std::clamp((x + .5f) * sw / w - .5f, 0.f, float(sw - 1));
          int ix = int(sx), next = std::min(ix + 1, sw - 1);
          auto top = mixPixel(upper[ix], upper[next], sx - ix);
          auto bottom = mixPixel(lower[ix], lower[next], sx - ix);
          auto color = mixPixel(top, bottom, sy - iy);
          tile.pixels[size_t(y) * w + x] = color;
          if (color) {
            first = std::min(first, x);
            last = x + 1;
          }
        }
        tile.rowBounds[y] = {first, last};
      }
      tile.w = w;
      tile.h = h;
    }
    compositeTile(tile, r, mirror);
  }
  // The source is premultiplied BGRA, with stride in bytes.
  void image(Rect r, const uint8_t *source, int w, int h, int stride) {
    float x0 = r.x * scale, y0 = r.y * scale;
    float dw = r.w * scale, dh = r.h * scale;
    int left = std::max(0, int(std::ceil(x0 - .5f)));
    int right = std::min(width, int(std::ceil(x0 + dw - .5f)));
    if (left >= right || dh <= 0)
      return;
    for (int y = std::max(0, int(std::ceil(y0 - .5f)));
         y < std::min(height, int(std::ceil(y0 + dh - .5f))); ++y) {
      mark(left, y, right);
      const auto *row = reinterpret_cast<const uint32_t *>(
          source + std::clamp(int((y + .5f - y0) * h / dh), 0, h - 1) * stride);
      for (int x = left; x < right; ++x)
        blend(x, y, row[std::clamp(int((x + .5f - x0) * w / dw), 0, w - 1)], 1);
    }
  }

public:
  DibPainter(uint32_t *bits, int w, int h, float dpiScale)
      : pixels(bits), width(w), height(h), columns((w + tile - 1) / tile),
        scale(dpiScale), marked(columns * ((h + tile - 1) / tile)),
        coverage(w) {
    std::fill_n(pixels, size_t(w) * h, 0u);
  }
  void clearFrame() {
    for (int i : dirty) {
      int x = i % columns * tile, y = i / columns * tile;
      int count = std::min(width - x, tile);
      for (int j = y; j < std::min(height, y + tile); ++j)
        std::fill_n(pixels + size_t(j) * width + x, count, 0u);
      marked[i] = 0;
    }
    dirty.clear();
  }
  void oval(float x, float y, float w, float h, Ink c) override {
    float rx = w * scale / 2, ry = h * scale / 2;
    if (rx <= 0 || ry <= 0)
      return;
    float cx = x * scale + rx, cy = y * scale + ry;
    int left = std::max(0, int(std::floor(cx - rx - .5f)));
    int right = std::min(width, int(std::ceil(cx + rx + .5f)));
    if (left >= right)
      return;
    uint32_t src = premultiply(c);
    // Integrate horizontal ellipse spans at four heights within each pixel.
    for (int py = std::max(0, int(std::floor(cy - ry)));
         py < std::min(height, int(std::ceil(cy + ry))); ++py) {
      mark(left, py, right);
      std::fill(coverage.begin() + left, coverage.begin() + right, 0.f);
      for (float sub : {.125f, .375f, .625f, .875f}) {
        float dy = (py + sub - cy) / ry;
        if (std::abs(dy) >= 1)
          continue;
        float dx = rx * std::sqrt(1 - dy * dy);
        span(cx - dx, cx + dx, left, right);
      }
      for (int px = left; px < right; ++px)
        blend(px, py, src, coverage[px]);
    }
  }
  void polygon(const Point *pts, size_t n, Ink c) override {
    if (n < 3)
      return;
    vertices.resize(n);
    float minX = float(width), maxX = 0, minY = float(height), maxY = 0;
    for (size_t i = 0; i < n; ++i) {
      auto &p = vertices[i];
      p = {pts[i].x * scale, pts[i].y * scale};
      minX = std::min(minX, p.x);
      maxX = std::max(maxX, p.x);
      minY = std::min(minY, p.y);
      maxY = std::max(maxY, p.y);
    }
    int left = std::max(0, int(std::floor(minX)));
    int right = std::min(width, int(std::ceil(maxX)));
    if (left >= right)
      return;
    uint32_t src = premultiply(c);
    for (int y = std::max(0, int(std::floor(minY)));
         y < std::min(height, int(std::ceil(maxY))); ++y) {
      std::fill(coverage.begin() + left, coverage.begin() + right, 0.f);
      for (float sub : {.125f, .375f, .625f, .875f}) {
        float scan = y + sub;
        crossings.clear();
        for (size_t i = 0, j = n - 1; i < n; j = i++) {
          auto a = vertices[j], b = vertices[i];
          if ((a.y > scan) != (b.y > scan))
            crossings.push_back(a.x + (scan - a.y) * (b.x - a.x) / (b.y - a.y));
        }
        std::sort(crossings.begin(), crossings.end());
        for (size_t i = 1; i < crossings.size(); i += 2)
          span(crossings[i - 1], crossings[i], left, right);
      }
      mark(left, y, right);
      for (int x = left; x < right; ++x)
        blend(x, y, src, coverage[x]);
    }
  }
  void line(Point a, Point b, float w, Ink c) override {
    float dx = b.x - a.x, dy = b.y - a.y;
    float len = std::hypot(dx, dy);
    if (!len)
      return;
    float nx = -.5f * w * dy / len, ny = .5f * w * dx / len;
    Point corners[] = {{a.x + nx, a.y + ny},
                       {b.x + nx, b.y + ny},
                       {b.x - nx, b.y - ny},
                       {a.x - nx, a.y - ny}};
    polygon(corners, 4, c);
  }
  void beginScenery(const std::vector<Rect> &windows) override {
    occluders = &windows;
  }
  void endScenery() override { occluders = nullptr; }
};
} // namespace snow
