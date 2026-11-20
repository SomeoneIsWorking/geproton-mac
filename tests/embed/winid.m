// winid <pid>: print the on-screen windows of one process (id, bounds, layer, name), for capturing
// only a test's own window with screencapture -l.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: winid <pid>\n"); return 2; }
    int pid = atoi(argv[1]);
    NSArray *list = CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID));
    for (NSDictionary *w in list)
    {
        if ([w[(id)kCGWindowOwnerPID] intValue] != pid) continue;
        NSDictionary *b = w[(id)kCGWindowBounds];
        printf("%u %d,%d %dx%d layer %d alpha %.2f %s\n", [w[(id)kCGWindowNumber] unsignedIntValue],
               [b[@"X"] intValue], [b[@"Y"] intValue], [b[@"Width"] intValue], [b[@"Height"] intValue],
               [w[(id)kCGWindowLayer] intValue], [w[(id)kCGWindowAlpha] doubleValue],
               [w[(id)kCGWindowName] UTF8String] ?: "");
    }
    return 0;
}
