// Regenerate the icon master and the README illustration with the application's
// renderer.
#import "../src/macos/Drawing.hpp"
#include <functional>
using snow::Ink;
void image(NSString *path, int w, int h,
           const std::function<void(CGContextRef)> &draw) {
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef ctx = CGBitmapContextCreate(nullptr, w, h, 8, w * 4, space,
                                           kCGImageAlphaPremultipliedLast);
  CGColorSpaceRelease(space);
  CGContextTranslateCTM(ctx, 0, h);
  CGContextScaleCTM(ctx, 1, -1);
  draw(ctx);
  CGImageRef img = CGBitmapContextCreateImage(ctx);
  NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:img];
  [[rep representationUsingType:NSBitmapImageFileTypePNG
                     properties:@{}] writeToFile:path atomically:YES];
  CGImageRelease(img);
  CGContextRelease(ctx);
}
void gradient(CGContextRef ctx, float height, const CGFloat *colors) {
  auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  auto g = CGGradientCreateWithColorComponents(space, colors, nullptr, 2);
  CGContextDrawLinearGradient(ctx, g, CGPointZero, CGPointMake(0, height), 0);
  CGGradientRelease(g);
  CGColorSpaceRelease(space);
}
void plate(CGContextRef ctx, CGRect bounds, float radius, Ink c) {
  CGPathRef path = CGPathCreateWithRoundedRect(bounds, radius, radius, nullptr);
  CGContextSetRGBFillColor(ctx, (c >> 24) / 255., ((c >> 16) & 255) / 255.,
                           ((c >> 8) & 255) / 255., (c & 255) / 255.);
  CGContextAddPath(ctx, path);
  CGContextFillPath(ctx);
  CGPathRelease(path);
}
int main() {
  @autoreleasepool {
    image(@"assets/icon.png", 1024, 1024, [](auto ctx) {
      auto path = CGPathCreateWithRoundedRect(CGRectMake(56, 56, 912, 912), 207,
                                              207, nullptr);
      CGContextAddPath(ctx, path);
      CGContextClip(ctx);
      CGPathRelease(path);
      CGFloat colors[] = {.09, .20, .27, 1, .12, .43, .48, 1};
      gradient(ctx, 1024, colors);
      QuartzPainter p(ctx);
      CGContextSetLineCap(ctx, kCGLineCapRound);
      p.shape({{0, 800},
               {250, 722},
               {485, 766},
               {715, 645},
               {1024, 704},
               {1024, 1024},
               {0, 1024}},
              0x285b67ff);
      p.shape({{0, 865},
               {260, 821},
               {460, 850},
               {741, 756},
               {1024, 828},
               {1024, 1024},
               {0, 1024}},
              0x38727bff);
      for (int i = 0; i < 6; ++i) {
        float a = (i * .333333f - .5f) * 3.141593f, dx = std::cos(a),
              dy = std::sin(a);
        auto pt = [&](float d, float side = 0.f) {
          return snow::Point{512 + dx * d - dy * side,
                             466 + dy * d + dx * side};
        };
        p.line(pt(0), pt(254), 32, 0xf1fafaff);
        for (float q : {132.f, 202.f}) {
          p.line(pt(q - 48), pt(q, 54), 24, 0xf1fafaff);
          p.line(pt(q - 48), pt(q, -54), 24, 0xf1fafaff);
        }
      }
      p.oval(493, 447, 38, 38, 0xffc97dff);
    });
    image(@"docs/preview.png", 1280, 640, [](auto ctx) {
      CGContextScaleCTM(ctx, 1.6, 1.6);
      WinterArt art([NSURL fileURLWithPath:@"assets/winter.png"]);
      QuartzPainter p(ctx, nil, nil, art);
      CGFloat colors[] = {.055, .12, .18, 1, .19, .32, .38, 1};
      gradient(ctx, 400, colors);
      p.shape({{0, 250},
               {140, 225},
               {221, 241},
               {311, 185},
               {483, 243},
               {595, 216},
               {800, 251},
               {800, 400},
               {0, 400}},
              0x2d4d5eff);
      p.shape({{0, 298},
               {180, 272},
               {355, 298},
               {570, 242},
               {800, 277},
               {800, 400},
               {0, 400}},
              0x355868ff);
      // Synthetic desktop windows keep private desktop contents out of the
      // documentation.
      plate(ctx, CGRectMake(48, 76, 290, 208), 8, 0x213341ff);
      plate(ctx, CGRectMake(48, 76, 290, 30), 7, 0x314858ff);
      for (int i = 0; i < 3; ++i)
        p.oval(62 + 12 * i, 88, 6, 6,
               i == 0   ? 0xc47767ff
               : i == 1 ? 0xd4b478ff
                        : 0x74a695ff);
      for (int i = 0; i < 5; ++i)
        plate(ctx, CGRectMake(68, 131 + i * 21, 165 - (i * 33) % 90, 4), 2,
              0x59707aff);
      plate(ctx, CGRectMake(249, 175, 218, 122), 7, 0x385263ff);
      plate(ctx, CGRectMake(263, 191, 55, 5), 2, 0xb6cbccff);
      for (int i = 0; i < 13; ++i) {
        float h = 6 + 26 * (.5 + .5 * std::sin(i * .79));
        plate(ctx, CGRectMake(265 + i * 14, 245 - h * .5, 5, h), 2.5,
              0x84b9b6ff);
      }
      snow::Settings s;
      s.scene = 1;
      s.lights = true;
      s.autoPlow = false;
      s.tool = 0;
      s.weather = 2;
      snow::World w(800, 400, 21);
      w.layout({{2, {249, 175, 218, 122}}, {1, {48, 76, 290, 208}}}, 398);
      for (int i = 0; i < 1750; ++i)
        w.step(1.f / 30, {-1, -1}, s);
      for (float r : {10.f, 7.9f, 6.3f})
        w.placeBall({398, 170}, r);
      w.plowX = 124;
      paint(p, w, s);
    });
  }
}
