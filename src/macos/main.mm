#include "../menu.hpp"
#include "../window_tracking.hpp"
#include "Drawing.hpp"
#include "ImportPicture.hpp"
#import <Cocoa/Cocoa.h>
#import <ServiceManagement/ServiceManagement.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <memory>
#include <unistd.h>
using namespace snow;

static NSString *ns(const std::wstring &s) {
  return [[NSString alloc] initWithBytes:s.data()
                                  length:s.size() * sizeof(wchar_t)
                                encoding:NSUTF32LittleEndianStringEncoding];
}
static Settings loadSettings() {
  NSUserDefaults *d = NSUserDefaults.standardUserDefaults;
  Settings s;
  [d registerDefaults:@{
    @"weather" : @1,
    @"wind" : @1,
    @"tool" : @1,
    @"power" : @YES,
    @"fullscreen" : @YES,
    @"autoPlow" : @YES,
    @"paused" :
        @(NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion)
  }];
  auto number = [&](NSString *key, int hi) {
    return int(std::clamp<NSInteger>([d integerForKey:key], 0, hi));
  };
  s.weather = number(@"weather", 2);
  s.wind = number(@"wind", 2);
  s.tool = number(@"tool", 2);
  s.scene = number(@"scene", 3);
  s.vehicle = number(@"vehicle", 5);
  s.lights = [d boolForKey:@"lights"];
  s.power = [d boolForKey:@"power"];
  s.fullscreen = [d boolForKey:@"fullscreen"];
  s.autoPlow = [d boolForKey:@"autoPlow"];
  s.paused = [d boolForKey:@"paused"];
  return s;
}
static void saveSettings(const Settings &s) {
  NSUserDefaults *d = NSUserDefaults.standardUserDefaults;
  NSDictionary *values = @{
    @"weather" : @(s.weather),
    @"wind" : @(s.wind),
    @"tool" : @(s.tool),
    @"scene" : @(s.scene),
    @"vehicle" : @(s.vehicle),
    @"lights" : @(s.lights),
    @"power" : @(s.power),
    @"fullscreen" : @(s.fullscreen),
    @"autoPlow" : @(s.autoPlow),
    @"paused" : @(s.paused)
  };
  for (NSString *key in values)
    [d setObject:values[key] forKey:key];
}
static void message(NSString *title, NSString *body) {
  NSAlert *a = [NSAlert new];
  a.messageText = title;
  a.informativeText = body;
  [NSApp activateIgnoringOtherApps:YES];
  [a runModal];
}
static NSURL *agentURL() {
  return [[NSFileManager.defaultManager URLsForDirectory:NSLibraryDirectory
                                               inDomains:NSUserDomainMask]
              .firstObject
      URLByAppendingPathComponent:@"LaunchAgents/com.noctau.snow.plist"];
}
static bool loginEnabled() {
  if (@available(macOS 13, *))
    return SMAppService.mainAppService.status == SMAppServiceStatusEnabled ||
           SMAppService.mainAppService.status ==
               SMAppServiceStatusRequiresApproval;
  return [NSFileManager.defaultManager fileExistsAtPath:agentURL().path];
}
static void toggleLogin() {
  NSError *error = nil;
  if (@available(macOS 13, *)) {
    SMAppService *app = SMAppService.mainAppService;
    if (loginEnabled())
      [app unregisterAndReturnError:&error];
    else {
      [app registerAndReturnError:&error];
      if (app.status == SMAppServiceStatusRequiresApproval)
        [SMAppService openSystemSettingsLoginItems];
    }
  } else {
    if (loginEnabled())
      [NSFileManager.defaultManager removeItemAtURL:agentURL() error:&error];
    else {
      [NSFileManager.defaultManager
                 createDirectoryAtURL:agentURL().URLByDeletingLastPathComponent
          withIntermediateDirectories:YES
                           attributes:nil
                                error:&error];
      if (!error)
        [@{
          @"Label" : @"com.noctau.snow",
          @"ProgramArguments" : @[ NSBundle.mainBundle.executablePath ],
          @"RunAtLoad" : @YES
        } writeToURL:agentURL()
               error:&error];
    }
  }
  if (error)
    message(@"Не удалось изменить автозапуск", error.localizedDescription);
}
@interface SnowView : NSView {
@public
  std::unique_ptr<World> world;
}
@property NSImage *picture;
@property NSImage *badge;
@property Settings settings;
@property NSInteger renderedFrames;
@end
@implementation SnowView
- (BOOL)isFlipped {
  return YES;
}
- (BOOL)isOpaque {
  return NO;
}
- (void)drawRect:(NSRect)dirty {
  auto ctx = NSGraphicsContext.currentContext.CGContext;
  CGContextClearRect(ctx, dirty);
  QuartzPainter p(ctx, self.picture, self.badge);
  paint(p, *world, self.settings, FlakeLayer::Foreground);
  ++_renderedFrames;
}
@end

@interface SnowLayer : NSWindow
@property SnowView *snowView;
@property BOOL full;
@end
@implementation SnowLayer
- (BOOL)canBecomeKeyWindow {
  return NO;
}
- (BOOL)canBecomeMainWindow {
  return NO;
}
@end

@interface Controller : NSObject <NSApplicationDelegate, NSMenuDelegate> {
  Settings cfg;
  NSMutableArray<SnowLayer *> *layers;
  NSStatusItem *status;
  NSImage *custom;
  NSImage *badgeImage;
  bool importing;
  NSTimer *timer;
  double previous;
  WindowTracking tracking;
  bool sleeping, sessionInactive;
}
@property BOOL smoke;
@end
@implementation Controller
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app
                    hasVisibleWindows:(BOOL)visible {
  [status.button performClick:nil];
  return NO;
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
  cfg = loadSettings();
  NSString *path =
      [NSUserDefaults.standardUserDefaults stringForKey:@"picture"];
  if (path)
    custom = [[NSImage alloc] initWithContentsOfFile:path];
  NSString *badgePath =
      [NSUserDefaults.standardUserDefaults stringForKey:@"badge"];
  if (badgePath)
    badgeImage = [[NSImage alloc] initWithContentsOfFile:badgePath];
  if (self.smoke) {
    cfg.paused = false;
    cfg.fullscreen = false;
    cfg.scene = 1;
    for (int i = 0; i < illustrationCount; ++i)
      if (!WinterArt::bundled().get(i))
        exit(8);
    cfg.lights = true;
  }
  if (!custom && cfg.vehicle == 3)
    cfg.vehicle = 0;
  status = [NSStatusBar.systemStatusBar
      statusItemWithLength:NSSquareStatusItemLength];
  status.button.image = [NSImage imageWithSystemSymbolName:@"snowflake"
                                  accessibilityDescription:@"Snow"];
  status.button.toolTip = @"Snow — снег на рабочем столе";
  NSMenu *menu = [NSMenu new];
  menu.delegate = self;
  status.menu = menu;
  [self rebuild:nil];
  auto nc = NSNotificationCenter.defaultCenter;
  [nc addObserver:self
         selector:@selector(rebuild:)
             name:NSApplicationDidChangeScreenParametersNotification
           object:nil];
  auto wn = NSWorkspace.sharedWorkspace.notificationCenter;
  for (NSString *name in @[
         NSWorkspaceScreensDidSleepNotification,
         NSWorkspaceScreensDidWakeNotification,
         NSWorkspaceSessionDidResignActiveNotification,
         NSWorkspaceSessionDidBecomeActiveNotification,
         NSWorkspaceActiveSpaceDidChangeNotification
       ])
    [wn addObserver:self selector:@selector(workspace:) name:name object:nil];
  [self schedule];
  if (self.smoke)
    [NSTimer
        scheduledTimerWithTimeInterval:2.5
                               repeats:NO
                                 block:^(NSTimer *__unused t) {
                                   if (!self->layers.count)
                                     exit(3);
                                   for (SnowLayer *l in self->layers) {
                                     if (!l.visible || !l.ignoresMouseEvents ||
                                         l.canBecomeKeyWindow ||
                                         l.snowView.renderedFrames < 1 ||
                                         l.snowView->world->time <= 0)
                                       exit(4);
                                   }
                                   [self menuNeedsUpdate:self->status.menu];
                                   if (self->status.menu.numberOfItems < 10)
                                     exit(5);
                                   self->cfg.paused = true;
                                   [self schedule];
                                   for (SnowLayer *l in self->layers)
                                     if (l.visible)
                                       exit(6);
                                   if (self->timer)
                                     exit(7);
                                   NSLog(@"Snow smoke OK: %lu display(s)",
                                         (unsigned long)self->layers.count);
                                   [NSApp terminate:nil];
                                 }];
}
- (void)rebuild:(NSNotification *)note {
  for (SnowLayer *l in layers)
    [l orderOut:nil];
  layers = [NSMutableArray new];
  for (NSScreen *screen in NSScreen.screens) {
    NSRect f = screen.frame;
    SnowLayer *l =
        [[SnowLayer alloc] initWithContentRect:f
                                     styleMask:NSWindowStyleMaskBorderless
                                       backing:NSBackingStoreBuffered
                                         defer:NO];
    l.opaque = NO;
    l.backgroundColor = NSColor.clearColor;
    l.hasShadow = NO;
    l.ignoresMouseEvents = YES;
    l.level = NSFloatingWindowLevel;
    l.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
                           NSWindowCollectionBehaviorStationary |
                           NSWindowCollectionBehaviorIgnoresCycle |
                           NSWindowCollectionBehaviorFullScreenAuxiliary;
    l.animationBehavior = NSWindowAnimationBehaviorNone;
    l.releasedWhenClosed = NO;
    SnowView *view = [[SnowView alloc]
        initWithFrame:NSMakeRect(0, 0, f.size.width, f.size.height)];
    view->world =
        std::make_unique<World>(f.size.width, f.size.height, arc4random());
    view.settings = cfg;
    view.picture = custom;
    view.badge = badgeImage;
    l.contentView = view;
    l.snowView = view;
    [layers addObject:l];
  }
  tracking.invalidate();
  previous = 0;
}
- (void)workspace:(NSNotification *)n {
  if ([n.name isEqual:NSWorkspaceScreensDidSleepNotification])
    sleeping = true;
  if ([n.name isEqual:NSWorkspaceScreensDidWakeNotification])
    sleeping = false;
  if ([n.name isEqual:NSWorkspaceSessionDidResignActiveNotification])
    sessionInactive = true;
  if ([n.name isEqual:NSWorkspaceSessionDidBecomeActiveNotification])
    sessionInactive = false;
  tracking.invalidate();
  [self schedule];
}
- (void)setFrameRate:(int)rate {
  const double interval = 1. / rate;
  if (timer && std::abs(timer.timeInterval - interval) < .00001)
    return;
  [timer invalidate];
  timer = [NSTimer timerWithTimeInterval:interval
                                  target:self
                                selector:@selector(tick:)
                                userInfo:nil
                                 repeats:YES];
  timer.tolerance = rate == 60 ? 0 : .003;
  [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}
- (void)schedule {
  previous = 0;
  for (SnowLayer *l in layers)
    l.snowView->world->interruptBrush();
  tracking.invalidate();
  if (cfg.paused || sleeping || sessionInactive) {
    [timer invalidate];
    timer = nil;
    for (SnowLayer *l in layers)
      [l orderOut:nil];
    return;
  }
  bool eco = cfg.power && NSProcessInfo.processInfo.lowPowerModeEnabled;
  [self setFrameRate:tracking.frameRate(NSProcessInfo.processInfo.systemUptime,
                                        eco)];
}
- (BOOL)geometry {
  bool changed = false;
  NSArray *list = CFBridgingRelease(CGWindowListCopyWindowInfo(
      kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements,
      kCGNullWindowID));
  pid_t active =
      NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
  CGFloat origin = NSMaxY(NSScreen.screens.firstObject.frame);
  for (SnowLayer *l in layers) {
    auto &world = *l.snowView->world;
    NSRect f = l.frame;
    float top = origin - NSMaxY(f);
    std::vector<Window> windows;
    l.full = NO;
    for (NSDictionary *row in list) {
      pid_t pid = [row[(id)kCGWindowOwnerPID] intValue];
      if (pid == getpid() || [row[(id)kCGWindowAlpha] doubleValue] < .08)
        continue;
      int level = [row[(id)kCGWindowLayer] intValue];
      bool dock = [row[(id)kCGWindowOwnerName] isEqualToString:@"Dock"] &&
                  level == kCGDockWindowLevel;
      if (level != 0 && !dock)
        continue;
      CGRect b;
      if (!CGRectMakeWithDictionaryRepresentation(
              (__bridge CFDictionaryRef)row[(id)kCGWindowBounds], &b))
        continue;
      snow::Rect r{float(b.origin.x - NSMinX(f)), float(b.origin.y - top),
                   float(b.size.width), float(b.size.height)};
      if (r.w < 30 || r.h < 16 ||
          (dock && (r.w >= world.width - 2 && r.h >= world.height - 2)))
        continue;
      if (pid == active && level == 0 && r.x <= 1 && r.y <= 1 &&
          r.x + r.w >= world.width - 1 && r.y + r.h >= world.height - 1)
        l.full = YES;
      windows.push_back({[row[(id)kCGWindowNumber] unsignedIntValue], r});
    }
    if (world.layout(windows, world.height))
      changed = true;
  }
  return changed;
}
- (void)tick:(NSTimer *)t {
  double now = NSProcessInfo.processInfo.systemUptime;
  bool eco = cfg.power && NSProcessInfo.processInfo.lowPowerModeEnabled;
  NSPoint pos = NSEvent.mouseLocation;
  bool pressed = CGEventSourceButtonState(
      kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft);
  if (tracking.shouldSample(now, pressed, {float(pos.x), float(pos.y)}) &&
      [self geometry])
    tracking.geometryChanged(now);
  int rate = tracking.frameRate(now, eco);
  [self setFrameRate:rate];
  float dt = previous ? now - previous : 1. / rate;
  previous = now;
  for (SnowLayer *l in layers) {
    if (cfg.fullscreen && l.full) {
      l.snowView->world->interruptBrush();
      if (l.visible)
        [l orderOut:nil];
      continue;
    }
    if (!l.visible)
      [l orderFrontRegardless];
    NSRect f = l.frame;
    l.snowView->world->step(
        dt, {float(pos.x - NSMinX(f)), float(NSMaxY(f) - pos.y)}, cfg, eco,
        tracking.isDragFrame(now));
    l.snowView.settings = cfg;
    l.snowView.needsDisplay = YES;
    if (rate == 60)
      [l.snowView displayIfNeeded];
  }
}
- (void)populate:(NSMenu *)m items:(const std::vector<Item> &)items {
  for (auto &row : items) {
    if (row.text.empty()) {
      [m addItem:NSMenuItem.separatorItem];
      continue;
    }
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:ns(row.text)
                                                  action:@selector(action:)
                                           keyEquivalent:@""];
    if (row.items.empty()) {
      item.target = self;
      item.tag = row.id;
      item.state =
          (row.id == StartAtLogin ? loginEnabled() : cfg.checked(row.id))
              ? NSControlStateValueOn
              : NSControlStateValueOff;
    } else {
      NSMenu *child = [[NSMenu alloc] initWithTitle:item.title];
      [self populate:child items:row.items];
      item.submenu = child;
    }
    [m addItem:item];
  }
}
- (void)menuNeedsUpdate:(NSMenu *)m {
  [m removeAllItems];
  [self populate:m items:snow::menu(cfg, custom != nil, badgeImage != nil)];
}
- (void)action:(NSMenuItem *)item {
  int c = int(item.tag);
  if (c == Quit) {
    [NSApp terminate:nil];
    return;
  }
  if (c == Help) {
    message(@"Как пользоваться Snow", ns(guide));
    return;
  }
  if (c == StartAtLogin) {
    toggleLogin();
    return;
  }
  if (c == RemoveBadge) {
    badgeImage = nil;
    [NSUserDefaults.standardUserDefaults removeObjectForKey:@"badge"];
    for (SnowLayer *l in layers)
      l.snowView.badge = nil;
    return;
  }
  if (c == ChooseImage || c == ChooseBadge) {
    if (importing) {
      message(@"Обработка картинки",
              @"Дождитесь окончания обработки предыдущей картинки.");
      return;
    }
    NSOpenPanel *panel = NSOpenPanel.openPanel;
    panel.allowedContentTypes = @[ UTTypePNG, UTTypeJPEG ];
    [NSApp activateIgnoringOtherApps:YES];
    if ([panel runModal] != NSModalResponseOK)
      return;
    importing = true;
    NSURL *url = panel.URL;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
      NSImage *img = importPicture(
          url, c == ChooseImage ? @"picture" : @"badge", c == ChooseImage);
      dispatch_async(dispatch_get_main_queue(), ^{
        self->importing = false;
        if (!img) {
          message(@"Не удалось сохранить картинку",
                  @"Выберите PNG или JPEG и проверьте свободное место.");
          return;
        }
        if (c == ChooseImage) {
          self->custom = img;
          self->cfg.vehicle = 3;
        } else
          self->badgeImage = img;
        for (SnowLayer *l in self->layers) {
          l.snowView.picture = self->custom;
          l.snowView.badge = self->badgeImage;
          l.snowView->world->plow();
        }
        saveSettings(self->cfg);
      });
    });
    return;
  } else if (!cfg.change(c))
    for (SnowLayer *l in layers) {
      if (c == Clear)
        l.snowView->world->clear();
      if (c == PlowNow)
        l.snowView->world->plow();
      if (c == AddSnowman)
        l.snowView->world->snowman();
    }
  saveSettings(cfg);
  tracking.invalidate();
  [self schedule];
}
@end
int main(int argc, char **argv) {
  @autoreleasepool {
    NSApplication *app = NSApplication.sharedApplication;
    BOOL smoke = argc > 1 && strcmp(argv[1], "--smoke") == 0;
    NSString *bid = NSBundle.mainBundle.bundleIdentifier;
    if (!smoke && bid &&
        [NSRunningApplication runningApplicationsWithBundleIdentifier:bid]
                .count > 1)
      return 0;
    Controller *controller = [Controller new];
    controller.smoke = smoke;
    [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
    app.delegate = controller;
    [app run];
    (void)controller;
  }
  return 0;
}
