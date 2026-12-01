#pragma once
#include "../paint.hpp"
#import <Cocoa/Cocoa.h>
#import <ImageIO/ImageIO.h>
// Slice the sheet once. The subimages retain their provider for the lifetime
// of the renderer and can be drawn by every display without decoding again.
class WinterArt {
  std::array<CGImageRef, snow::illustrationCount> images{};

public:
  explicit WinterArt(NSURL *url) {
    if (!url)
      return;
    CGImageSourceRef source =
        CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
    if (!source)
      return;
    CGImageRef sheet = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
    CFRelease(source);
    if (!sheet)
      return;
    if (CGImageGetWidth(sheet) == snow::sheetWidth * snow::artScale &&
        CGImageGetHeight(sheet) == snow::sheetHeight * snow::artScale) {
      for (size_t i = 0; i < images.size(); ++i) {
        auto t = snow::tileAt(int(i));
        images[i] = CGImageCreateWithImageInRect(
            sheet, CGRectMake(t.x * snow::artScale, t.y * snow::artScale,
                              t.w * snow::artScale, t.h * snow::artScale));
      }
    }
    CGImageRelease(sheet);
  }
  WinterArt(const WinterArt &) = delete;
  ~WinterArt() {
    for (auto img : images)
      if (img)
        CGImageRelease(img);
  }
  CGImageRef get(int index) const { return images[index]; }
  static const WinterArt &bundled() {
    static const WinterArt art(
        [NSBundle.mainBundle URLForResource:@"winter" withExtension:@"png"]);
    return art;
  }
};
class QuartzPainter final : public snow::Painter {
  CGContextRef ctx;
  NSImage *image;
  NSImage *badgeImage;
  const WinterArt &art;
  static CGFloat r(snow::Ink c, int shift) {
    return ((c >> shift) & 255) / 255.;
  }
  void fill(snow::Ink c) {
    CGContextSetRGBFillColor(ctx, r(c, 24), r(c, 16), r(c, 8), r(c, 0));
  }

public:
  QuartzPainter(CGContextRef context, NSImage *picture = nil,
                NSImage *badge = nil,
                const WinterArt &artwork = WinterArt::bundled())
      : ctx(context), image(picture), badgeImage(badge), art(artwork) {}
  void oval(float x, float y, float w, float h, snow::Ink c) override {
    fill(c);
    CGContextFillEllipseInRect(ctx, CGRectMake(x, y, w, h));
  }
  void polygon(const snow::Point *points, size_t n, snow::Ink c) override {
    fill(c);
    CGContextBeginPath(ctx);
    CGContextMoveToPoint(ctx, points[0].x, points[0].y);
    for (size_t i = 1; i < n; ++i)
      CGContextAddLineToPoint(ctx, points[i].x, points[i].y);
    CGContextClosePath(ctx);
    CGContextFillPath(ctx);
  }
  void line(snow::Point a, snow::Point b, float width, snow::Ink c) override {
    CGContextSetRGBStrokeColor(ctx, r(c, 24), r(c, 16), r(c, 8), r(c, 0));
    CGContextSetLineWidth(ctx, width);
    CGContextBeginPath(ctx);
    CGContextMoveToPoint(ctx, a.x, a.y);
    CGContextAddLineToPoint(ctx, b.x, b.y);
    CGContextStrokePath(ctx);
  }
  void beginScenery(const std::vector<snow::Rect> &windows) override {
    CGContextSaveGState(ctx);
    for (auto r : windows) {
      CGRect box = CGContextGetClipBoundingBox(ctx);
      CGContextBeginPath(ctx);
      CGContextAddRect(ctx, box);
      CGContextAddRect(ctx, CGRectMake(r.x, r.y, r.w, r.h));
      CGContextEOClip(ctx);
    }
  }
  void endScenery() override { CGContextRestoreGState(ctx); }
  void illustration(snow::Illustration id, snow::Rect r, int pose,
                    bool mirror) override {
    auto img = art.get(snow::tileIndex(id, pose));
    if (!img)
      return;
    if (static_cast<int>(id) < 3) {
      // Adjacent strips share an exact device-pixel boundary at fractional
      // display scales; Quartz otherwise blends both edges with the wallpaper.
      auto left =
          CGContextConvertPointToDeviceSpace(ctx, CGPointMake(r.x, r.y));
      auto right =
          CGContextConvertPointToDeviceSpace(ctx, CGPointMake(r.x + r.w, r.y));
      left.x = std::round(left.x);
      right.x = std::round(right.x);
      r.x = CGContextConvertPointToUserSpace(ctx, left).x;
      r.w = CGContextConvertPointToUserSpace(ctx, right).x - r.x;
    }
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, mirror ? r.x + r.w : r.x, r.y + r.h);
    CGContextScaleCTM(ctx, mirror ? -1 : 1, -1);
    CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
    CGContextDrawImage(ctx, CGRectMake(0, 0, r.w, r.h), img);
    CGContextRestoreGState(ctx);
  }
  bool picture(snow::Rect r, bool badge) override {
    NSImage *selected = badge ? badgeImage : image;
    if (!selected || selected.size.width <= 0 || selected.size.height <= 0)
      return false;
    CGFloat scale =
        std::min(r.w / selected.size.width, r.h / selected.size.height);
    NSSize size =
        NSMakeSize(selected.size.width * scale, selected.size.height * scale);
    [selected drawInRect:NSMakeRect(r.x + (r.w - size.width) / 2,
                                    r.y + r.h - size.height, size.width,
                                    size.height)
                fromRect:NSZeroRect
               operation:NSCompositingOperationSourceOver
                fraction:1
          respectFlipped:YES
                   hints:nil];
    return true;
  }
};
