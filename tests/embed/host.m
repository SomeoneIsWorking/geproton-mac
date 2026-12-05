// Copied from the macos session's stand-in host (2026-11-20); prints its window number too.
// A stand-in for Painted Wall: shows another process's CAContext in its own window through a
// CALayerHost (no copy, no Screen Recording permission). Prints its own CPU once a second.
//   host <contextId> [seconds]   (HOST_FIT=WxH scales a WxH window to fit, letterboxed)
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <sys/resource.h>

@interface CALayerHost : CALayer
@property uint32_t contextId;
@end

static double cpu_s(void) {
    struct rusage u; getrusage(RUSAGE_SELF, &u);
    return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        setvbuf(stdout, NULL, _IOLBF, 0);
        if (argc < 2) { fprintf(stderr, "usage: host <contextId> [seconds]\n"); return 2; }
        uint32_t contextId = (uint32_t)strtoul(argv[1], NULL, 10);
        double seconds = argc > 2 ? atof(argv[2]) : 30;
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(300, 300, 640, 360)
                                                       styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        window.title = @"layer host";
        NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 640, 360)];
        view.wantsLayer = YES;
        CALayerHost *host = [CALayerHost layer];
        host.contextId = contextId;
        host.frame = view.bounds;
        const char *fit = getenv("HOST_FIT");  /* WxH of the hosted window: scale it to fit, letterboxed */
        int fw, fh;
        if (fit && sscanf(fit, "%dx%d", &fw, &fh) == 2 && fw > 0 && fh > 0)
        {
            CGFloat k = MIN(view.bounds.size.width / fw, view.bounds.size.height / fh);
            host.anchorPoint = CGPointZero;
            host.bounds = CGRectMake(0, 0, fw, fh);
            host.position = CGPointMake((view.bounds.size.width - fw * k) / 2, (view.bounds.size.height - fh * k) / 2);
            host.transform = CATransform3DMakeScale(k, k, 1);
            host.masksToBounds = YES;
        }
        [view.layer addSublayer:host];
        window.contentView = view;
        [window makeKeyAndOrderFront:nil];
        [app activateIgnoringOtherApps:YES];
        printf("hosting context %u window %ld\n", contextId, (long)window.windowNumber);
        BOOL cover = argc > 3 && strcmp(argv[3], "--cover") == 0;
        __block NSWindow *coverWindow = nil;
        __block double last = cpu_s();
        __block int ticks = 0;
        [NSTimer scheduledTimerWithTimeInterval:1 repeats:YES block:^(NSTimer *t) {
            double cpu = cpu_s();
            printf("host cpu %4.1f%% occluded %d\n", (cpu - last) * 100,
                   !(window.occlusionState & NSWindowOcclusionStateVisible));
            last = cpu;
            if (cover && ticks == 3) {
                coverWindow = [[NSWindow alloc] initWithContentRect:NSInsetRect(window.frame, -40, -40)
                                                          styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
                coverWindow.backgroundColor = NSColor.blackColor;
                coverWindow.opaque = YES;
                coverWindow.level = NSFloatingWindowLevel;
                [coverWindow orderFrontRegardless];
                printf("covered\n");
            }
            if (++ticks >= seconds) exit(0);
        }];
        [app run];
    }
}
