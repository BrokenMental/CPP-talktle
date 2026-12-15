#import <AppKit/AppKit.h>
#include "timer.hpp"
#include <chrono>

using namespace talktle;
static Ms nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

@interface Pet : NSView <NSApplicationDelegate> {
    Settings cfg;
    talktle::Timer cycle;
    int visible;
    NSPoint press, origin;
    BOOL dragged;
}
@property(strong) NSPanel *panel;
@property(strong) NSImage *atlas;
@property(strong) NSStatusItem *status;
@property(strong) NSTimer *wake;
@property(copy) NSString *prefs;
@end

@implementation Pet
- (NSRect)source:(int)i {
    return NSMakeRect((i % columns) * width, (columns - 1 - i / columns) * height, width, height);
}
- (void)drawRect:(NSRect)dirty {
    [self.atlas drawInRect:self.bounds
                  fromRect:[self source:visible]
                 operation:NSCompositingOperationCopy
                  fraction:1];
}
- (void)refresh {
    [self.wake invalidate];
    auto frame = cycle.next(nowMs(), cfg);
    visible = frame.index;
    self.needsDisplay = YES;
    if (frame.delay) {
        self.wake = [NSTimer scheduledTimerWithTimeInterval:frame.delay / 1000.0
                                                     target:self
                                                   selector:@selector(tick:)
                                                   userInfo:nil
                                                    repeats:NO];
    }
}
- (void)tick:(NSTimer *)timer {
    [self refresh];
}
- (void)selectOption:(NSMenuItem *)item {
    NSInteger tag = item.tag;
    if (tag == 5) {
        [NSApp terminate:nil];
        return;
    }
    if (tag == 4) {
        [self.panel center];
        return;
    }
    if (tag == 1)
        cycle.reset(nowMs(), visible);
    if (tag == 2)
        cfg.top = !cfg.top;
    if (tag == 3)
        cfg.pass = !cfg.pass;
    if (tag >= 10 && tag < 17) {
        cfg.seconds = periods[tag - 10];
        cycle.reset(nowMs(), visible);
    }
    if (tag >= 20 && tag < 24)
        cfg.alpha = opacity[tag - 20];
    if (tag != 1 && !cfg.save(fopen(self.prefs.fileSystemRepresentation, "wb")))
        NSLog(@"Talktle settings save failed");
    [self applyOptions];
}
- (void)add:(NSString *)title to:(NSMenu *)menu tag:(int)tag checked:(BOOL)checked {
    NSMenuItem *item = [menu addItemWithTitle:title
                                       action:@selector(selectOption:)
                                keyEquivalent:@""];
    item.target = self;
    item.tag = tag;
    item.state = checked ? NSControlStateValueOn : NSControlStateValueOff;
}
- (void)applyOptions {
    self.panel.level = cfg.top ? NSFloatingWindowLevel : NSNormalWindowLevel;
    self.panel.alphaValue = cfg.alpha / 100.0;
    self.panel.ignoresMouseEvents = cfg.pass;
    NSMenu *menu = [NSMenu new];
    [self add:@"자세 확인 · 다시 시작" to:menu tag:1 checked:NO];
    NSMenu *times = [NSMenu new], *levels = [NSMenu new];
    int tag = 10;
    for (int s : periods) {
        NSString *title = s == 20 ? @"20초 체험" : [NSString stringWithFormat:@"%d분", s / 60];
        [self add:title to:times tag:tag++ checked:s == cfg.seconds];
    }
    [menu addItemWithTitle:@"알림 주기" action:NULL keyEquivalent:@""].submenu = times;
    [self add:@"항상 위에 표시" to:menu tag:2 checked:cfg.top];
    [self add:@"클릭 통과 · 7초 뒤 자동 초기화" to:menu tag:3 checked:cfg.pass];
    tag = 20;
    for (int a : opacity)
        [self add:[NSString stringWithFormat:@"%d%%", a]
                 to:levels
                tag:tag++
            checked:a == cfg.alpha];
    [menu addItemWithTitle:@"불투명도" action:NULL keyEquivalent:@""].submenu = levels;
    [self add:@"화면 가운데로" to:menu tag:4 checked:NO];
    [menu addItem:[NSMenuItem separatorItem]];
    [self add:@"Talktle 종료" to:menu tag:5 checked:NO];
    self.status.menu = menu;
    [self refresh];
}
- (BOOL)acceptsFirstMouse:(NSEvent *)event {
    return YES;
}
- (void)rightMouseUp:(NSEvent *)event {
    [NSMenu popUpContextMenu:self.status.menu withEvent:event forView:self];
}
- (void)mouseDown:(NSEvent *)event {
    press = NSEvent.mouseLocation;
    origin = self.panel.frame.origin;
    dragged = NO;
}
- (void)mouseDragged:(NSEvent *)event {
    NSPoint p = NSEvent.mouseLocation;
    CGFloat dx = p.x - press.x, dy = p.y - press.y;
    if (!dragged && dx * dx + dy * dy <= 16)
        return;
    dragged = YES;
    for (NSScreen *screen in NSScreen.screens) {
        if (!NSPointInRect(p, screen.frame))
            continue;
        NSRect a = screen.visibleFrame;
        [self.panel
            setFrameOrigin:NSMakePoint(std::clamp(origin.x + dx, NSMinX(a), NSMaxX(a) - width),
                                       std::clamp(origin.y + dy, NSMinY(a), NSMaxY(a) - height))];
        break;
    }
}
- (void)mouseUp:(NSEvent *)event {
    if (!dragged) {
        cycle.reset(nowMs(), visible);
        [self refresh];
    }
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    NSString *path = [NSBundle.mainBundle pathForResource:@"talktle" ofType:@"png"];
    self.atlas = [[NSImage alloc] initWithContentsOfFile:path];
    if (!self.atlas) {
        [NSApp terminate:nil];
        return;
    }
    self.atlas.size = NSMakeSize(columns * width, columns * height);
    NSFileManager *files = NSFileManager.defaultManager;
    NSURL *support = [files URLsForDirectory:NSApplicationSupportDirectory
                                   inDomains:NSUserDomainMask]
                         .firstObject;
    NSURL *folder = [support URLByAppendingPathComponent:@"talktle"];
    [files createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nil];
    self.prefs = [folder URLByAppendingPathComponent:@"talktle.json"].path;
    cfg.load(fopen(self.prefs.fileSystemRepresentation, "rb"));
    NSRect area = NSScreen.mainScreen.visibleFrame;
    NSRect rect = NSMakeRect(NSMaxX(area) - width - 25, NSMinY(area) + 20, width, height);
    self.panel = [[NSPanel alloc]
        initWithContentRect:rect
                  styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                    backing:NSBackingStoreBuffered
                      defer:NO];
    self.panel.opaque = NO;
    self.panel.backgroundColor = NSColor.clearColor;
    self.panel.hasShadow = NO;
    self.panel.hidesOnDeactivate = NO;
    self.panel.contentView = self;
    self.status = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    NSImage *atlas = self.atlas;
    NSRect crop = [self source:0];
    crop.size = NSMakeSize(72, 72);
    self.status.button.image = [NSImage imageWithSize:NSMakeSize(18, 18)
                                              flipped:NO
                                       drawingHandler:^BOOL(NSRect dest) {
                                         [atlas drawInRect:dest
                                                  fromRect:crop
                                                 operation:NSCompositingOperationSourceOver
                                                  fraction:1];
                                         return YES;
                                       }];
    cycle.reset(nowMs(), 0);
    [self applyOptions];
    [self.panel orderFrontRegardless];
}
@end

int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        Pet *pet = [[Pet alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
        app.delegate = pet;
        [app run];
        (void)pet;
    }
    return 0;
}
