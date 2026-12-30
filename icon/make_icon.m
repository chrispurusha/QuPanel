// Draws the application's icon, AppIcon-1024.png: three faders, their caps at different heights, and a meter.
//
//   clang -fobjc-arc icon/make_icon.m -framework Cocoa -o <somewhere>/make_icon && <somewhere>/make_icon icon/AppIcon-1024.png [side]

#import <Cocoa/Cocoa.h>

static NSColor * grey(double v) {
    return [NSColor colorWithSRGBRed:v green:v blue:(v * 1.05) alpha:1.0];
}

static void shaded(NSRect r, double radius, NSColor * top, NSColor * bottom) {
    [[[NSGradient alloc] initWithStartingColor:bottom endingColor:top]
     drawInBezierPath:[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] angle:90.0];
}

int main(int argc, char ** argv) {
    @autoreleasepool {
        static const double kCaps[] = {560.0, 320.0, 450.0};
        int                 side    = (argc > 2) ? atoi(argv[2]) : 1024;
        NSBitmapImageRep *  rep     = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:side pixelsHigh:side bitsPerSample:8
                                                                    samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                                     colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        NSColor *           blue    = [NSColor colorWithSRGBRed:0.30 green:0.55 blue:0.95 alpha:1.0];
        NSAffineTransform * smaller = [NSAffineTransform transform];

        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
        [smaller scaleBy:side / 1024.0];
        [smaller concat];
        shaded(NSMakeRect(72, 72, 880, 880), 196, grey(0.34), grey(0.12));

        for (int i = 0; i < 3; i++) {
            double x = 250.0 + (i * 190.0);

            shaded(NSMakeRect(x - 16, 200, 32, 624), 16, grey(0.03), grey(0.08));
            shaded(NSMakeRect(x - 68, kCaps[i], 136, 150), 26, grey(0.86), grey(0.55));
            [(i == 1) ? blue : grey(0.15) setFill];
            NSRectFill(NSMakeRect(x - 68, kCaps[i] + 66, 136, 18));
        }

        for (int i = 0; i < 9; i++) {
            [[NSColor colorWithSRGBRed:(i > 6) ? 0.95 : 0.35 green:(i > 7) ? 0.30 : 0.85 blue:(i > 6) ? 0.25 : 0.45 alpha:1.0] setFill];
            [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(780, 200 + (i * 70), 76, 52) xRadius:10 yRadius:10] fill];
        }

        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@((argc > 1) ? argv[1] : "AppIcon-1024.png") atomically:YES];
    }
    return 0;
}
