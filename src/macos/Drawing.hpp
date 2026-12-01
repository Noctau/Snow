#pragma once
#include "../paint.hpp"
#import <Cocoa/Cocoa.h>
class QuartzPainter final : public snow::Painter {
  CGContextRef ctx;
  NSImage *image;
  NSImage *badgeImage;
  static CGFloat r(snow::Ink c, int shift) {
    return ((c >> shift) & 255) / 255.;
  }
  void fill(snow::Ink c) {
    CGContextSetRGBFillColor(ctx, r(c, 24), r(c, 16), r(c, 8), r(c, 0));
  }

public:
  QuartzPainter(CGContextRef context, NSImage *picture = nil,
                NSImage *badge = nil)
      : ctx(context), image(picture), badgeImage(badge) {}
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
