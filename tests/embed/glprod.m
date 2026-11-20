// GL producer drawn the way winemac.drv draws: an NSOpenGLContext attached to a view (setView +
// flushBuffer), core 4.1 profile, 60 fps. Modes:
//   window : plain window (baseline)
//   A      : window ordered in but transparent and at the back; its layer tree's context id is printed
//   B      : content view's layer moved into a new CAContext; window ordered out
// Every second: frames flushed, and how many times the IOSurface behind the view's layers changed
// (what a CALayerHost composites).
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <OpenGL/gl3.h>
#import <IOSurface/IOSurface.h>
#include <objc/runtime.h>

@interface CAContext : NSObject
+ (instancetype)remoteContextWithOptions:(NSDictionary *)options;
+ (NSArray *)allContexts;
@property(readonly) uint32_t contextId;
@property(retain) CALayer *layer;
@end
@interface CALayer (Private)
- (CAContext *)context;
@end

static void dump(CALayer *l, int depth, NSMutableArray *surfaces) {
    id c = l.contents;
    printf("%*s%s %.0fx%.0f contents %s\n", depth * 2, "", class_getName([l class]), l.bounds.size.width, l.bounds.size.height,
           c ? class_getName([c class]) : "-");
    if (c && CFGetTypeID((__bridge CFTypeRef)c) == IOSurfaceGetTypeID()) [surfaces addObject:c];
    for (CALayer *s in l.sublayers) dump(s, depth + 1, surfaces);
}
static void collect(CALayer *l, NSMutableArray *out) {
    id c = l.contents;
    if (c && CFGetTypeID((__bridge CFTypeRef)c) == IOSurfaceGetTypeID()) [out addObject:c];
    else if (c && [c respondsToSelector:@selector(surfaceID)]) {
        IOSurfaceRef s = IOSurfaceLookup((IOSurfaceID)(uintptr_t)[c performSelector:@selector(surfaceID)]);
        if (s) { [out addObject:(__bridge_transfer id)s]; }
    }
    for (CALayer *s in l.sublayers) collect(s, out);
}

int main(int argc, char **argv) {
    @autoreleasepool {
        setvbuf(stdout, NULL, _IOLBF, 0);
        const char *mode = argc > 1 ? argv[1] : "window";
        double seconds = argc > 2 ? atof(argv[2]) : 20;
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(argc > 4 ? 300 : 200, argc > 4 ? 300 : 200, 640, 360)
                                                  styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        NSView *v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 640, 360)];
        v.wantsLayer = YES;
        w.contentView = v;
        NSOpenGLPixelFormatAttribute attrs[] = { NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion4_1Core,
            NSOpenGLPFADoubleBuffer, NSOpenGLPFAAccelerated, NSOpenGLPFAColorSize, 24, 0 };
        NSOpenGLContext *ctx = [[NSOpenGLContext alloc] initWithFormat:[[NSOpenGLPixelFormat alloc] initWithAttributes:attrs] shareContext:nil];
        [w makeKeyAndOrderFront:nil];
        [ctx setView:v];
        CAContext *cactx = nil;
        if (!strcmp(mode, "A")) {
            w.alphaValue = 0;
            [w orderBack:nil];
            CALayer *root = v.layer; while (root.superlayer) root = root.superlayer;
            int want = argc > 3 ? atoi(argv[3]) : 0, idx = 0;
            for (CAContext *c in [CAContext allContexts]) {
                if (c.layer && idx++ == want) cactx = c;
                printf("ctx %u layer %s%s\n", c.contextId, c.layer ? class_getName([c.layer class]) : "-", c.layer == root ? " (window root)" : "");
                for (CALayer *l = v.layer; l; l = l.superlayer) if (l == c.layer) { cactx = c; printf("  ancestor of the view\n"); }
            }
        } else if (!strcmp(mode, "B")) {
            CALayer *layer = v.layer;
            [layer removeFromSuperlayer];
            cactx = [CAContext remoteContextWithOptions:@{}];
            cactx.layer = layer;
            [w orderOut:nil];
        } else if (!strcmp(mode, "B2")) {
            CALayer *layer = v.layer;
            [layer removeFromSuperlayer];
            cactx = [CAContext remoteContextWithOptions:@{}];
            cactx.layer = layer;
            w.alphaValue = 0;
            [w orderBack:nil];
        }
        if (!strcmp(mode, "A") && argc > 3 && !strcmp(argv[3], "wlc")) { cactx = [w performSelector:@selector(_windowLayerContext)]; printf("_windowLayerContext class %s\n", class_getName([cactx class])); }
        if (cactx) printf("context %u\n", cactx.contextId);
        __block int flushed = 0, changes = 0;
        __block uint32_t lastSeed = 0; __block IOSurfaceRef lastSurf = NULL;
        __block double last = CACurrentMediaTime(), start = last;
        __block uint64_t frame = 0;
        [NSTimer scheduledTimerWithTimeInterval:1.0 / 60 repeats:YES block:^(NSTimer *t) {
            [ctx makeCurrentContext];
            double hue = fmod(++frame / 120.0, 1.0);
            glClearColor(hue, 1 - hue, 0.5, 1); glClear(GL_COLOR_BUFFER_BIT);
            [ctx flushBuffer]; flushed++;
            NSMutableArray *s = [NSMutableArray array]; collect(v.layer, s);
            IOSurfaceRef surf = s.count ? (__bridge IOSurfaceRef)s.lastObject : NULL;
            uint32_t seed = surf ? IOSurfaceGetSeed(surf) : 0;
            if (surf && (surf != lastSurf || seed != lastSeed)) changes++;
            lastSurf = surf; lastSeed = seed;
            double now = CACurrentMediaTime();
            if (frame == 30) { NSMutableArray *x = [NSMutableArray array]; dump(v.layer, 0, x); }
            if (now - last >= 1) {
                printf("%4.1fs flushed %d surface changes %d visible %d\n", now - start, flushed, changes,
                       !!(w.occlusionState & NSWindowOcclusionStateVisible));
                flushed = changes = 0; last = now;
                if (now - start >= seconds) exit(0);
            }
        }];
        [app run];
    }
}
