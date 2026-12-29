/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * window_mac: opens the plug-in's window in a window that is never shown, clicks and types in it with real events, resizes
 * it, and saves pictures. usage: window_mac <the plug-in's library> <folder for the pictures> */
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include "vst3_c_api.h"
static int checks, bad;
#define CHECK(ok, ...) do { checks++; if (!(ok)) { bad++; printf("FAILED  "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void turn(double s) { [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]]; }
static NSData *shot(NSView *v, NSString *path)
{
    NSBitmapImageRep *r = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:r];
    NSData *d = [r representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if (path) [d writeToFile:path atomically:YES];
    return d;
}
static void click(NSWindow *w, NSView *v, double x, double y)
{
    NSPoint p = [v convertPoint:NSMakePoint(x, y) toView:nil];
    for (int k = 0; k < 2; k++) {
        NSEvent *e = [NSEvent mouseEventWithType:k ? NSEventTypeLeftMouseUp : NSEventTypeLeftMouseDown location:p modifierFlags:0 timestamp:0 windowNumber:w.windowNumber
                                         context:nil eventNumber:0 clickCount:1 pressure:1];
        if (k) [v mouseUp:e]; else [v mouseDown:e];
        turn(0.08);
    }
}
static int up_seen;
@interface Parent : NSView
@end
@implementation Parent
- (void)keyDown:(NSEvent *)e { (void)e; up_seen++; }                /* what the DAW would get */
@end
static void key(NSWindow *w, NSView *v, NSString *c, unsigned short code, NSEventModifierFlags f)
{
    for (int k = 0; k < 2; k++) {
        NSEvent *e = [NSEvent keyEventWithType:k ? NSEventTypeKeyUp : NSEventTypeKeyDown location:NSZeroPoint modifierFlags:f timestamp:0 windowNumber:w.windowNumber context:nil
                                    characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:code];
        if (k) [v keyUp:e]; else [v keyDown:e];
        turn(0.08);
    }
}
int main(int c, char **a)
{
    @autoreleasepool {
        void *lib = c > 2 ? dlopen(a[1], RTLD_NOW) : 0;
        if (!lib) { printf("FAILED  %s\n", dlerror()); return 1; }
        NSString *out = [NSString stringWithUTF8String:a[2]];
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        const Steinberg_IPluginFactory3Vtbl **f = ((const Steinberg_IPluginFactory3Vtbl **(*)(void))dlsym(lib, "GetPluginFactory"))();
        struct Steinberg_PClassInfo ci;
        Steinberg_Vst_IEditController *e[2];
        struct Steinberg_IPlugView *pv[2];
        NSWindow *w[2];
        NSView *v[2];
        (*f)->getClassInfo((void *)f, 0, &ci);
        for (int i = 0; i < 2; i++) {                                 /* two tracks, two windows */
            struct Steinberg_ViewRect r;
            (*f)->createInstance((void *)f, ci.cid, Steinberg_Vst_IEditController_iid, (void **)&e[i]);
            e[i]->lpVtbl->initialize(e[i], 0);
            pv[i] = e[i]->lpVtbl->createView(e[i], "editor");
            CHECK(pv[i] != 0, "there is a window");
            pv[i]->lpVtbl->getSize(pv[i], &r);
            w[i] = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, r.right, r.bottom) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
            w[i].releasedWhenClosed = NO;
            w[i].contentView = [[[Parent alloc] initWithFrame:NSMakeRect(0, 0, r.right, r.bottom)] autorelease];
            CHECK(pv[i]->lpVtbl->attached(pv[i], w[i].contentView, "HIView") != 0, "it refuses a window it does not know");
            CHECK(pv[i]->lpVtbl->attached(pv[i], w[i].contentView, "NSView") == 0, "it opens in the DAW's window");
            v[i] = w[i].contentView.subviews.firstObject;
        }
        turn(0.4);
        NSData *p0 = shot(v[0], [out stringByAppendingPathComponent:@"vst3-1-open.png"]);
        CHECK([p0 isEqualToData:shot(v[1], nil)], "two new windows show the same");
        double tw = v[0].bounds.size.width / 9;
        click(w[0], v[0], tw * 4.5, 52);                              /* the tile of HARMONY */
        turn(0.2);
        NSData *p1 = shot(v[0], [out stringByAppendingPathComponent:@"vst3-2-harmony.png"]);
        CHECK(![p1 isEqualToData:p0], "a click on a tile opens its tab");
        CHECK([shot(v[1], nil) isEqualToData:p0], "and the other track's window stays where it is");
        key(w[0], v[0], @"w", 13, 0);                                 /* W = R1: the next tab */
        turn(0.2);
        NSData *p2 = shot(v[0], [out stringByAppendingPathComponent:@"vst3-3-melody.png"]);
        CHECK(![p2 isEqualToData:p1], "the keyboard works");
        up_seen = 0;
        key(w[0], v[0], @" ", 49, 0);
        key(w[0], v[0], @"z", 6, NSEventModifierFlagCommand);
        CHECK(up_seen == 2, "space and cmd-Z go to the DAW (%d)", up_seen);
        struct Steinberg_ViewRect r = {0, 0, 100, 100};
        pv[0]->lpVtbl->checkSizeConstraint(pv[0], &r);
        CHECK(r.right >= 400 && r.bottom >= 300, "it does not get too small");
        for (int i = 0; i < 12; i++) {
            r = (struct Steinberg_ViewRect){0, 0, 480 + i * 97, 400 + i * 41};
            pv[0]->lpVtbl->onSize(pv[0], &r);
            turn(0.03);
        }
        CHECK(v[0].bounds.size.width == r.right && v[0].bounds.size.height == r.bottom, "it follows the DAW's size");
        turn(0.2);
        shot(v[0], [out stringByAppendingPathComponent:@"vst3-4-wide.png"]);
        turn(2.2);                                                    /* messages fade */
        NSData *before = shot(v[0], nil);
        struct Steinberg_ViewRect big;
        for (int i = 0; i < 70; i++) {                                /* someone drags the corner, on every tab */
            big = (struct Steinberg_ViewRect){0, 0, 480 + i * 30, 400 + i * 24};
            for (int t = 0; t < 9; t++) {
                for (int k = 0; k < 2; k++) {
                    NSEvent *q = [NSEvent keyEventWithType:k ? NSEventTypeKeyUp : NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:w[0].windowNumber
                                                   context:nil characters:@"w" charactersIgnoringModifiers:@"w" isARepeat:NO keyCode:13];
                    if (k) [v[0] keyUp:q]; else [v[0] keyDown:q];
                }
                pv[0]->lpVtbl->onSize(pv[0], &big);                   /* draws at once */
            }
        }
        pv[0]->lpVtbl->onSize(pv[0], &r);
        turn(2.2);
        NSData *after = shot(v[0], [out stringByAppendingPathComponent:@"vst3-5-after-70-sizes.png"]);
        CHECK([after isEqualToData:before], "after 70 sizes on nine tabs every letter is still there");
        for (int n = 0; n < 5; n++) {                                 /* closed and opened again: it is where it was */
            CHECK(pv[1]->lpVtbl->removed(pv[1]) == 0 && w[1].contentView.subviews.count == 0, "it closes");
            pv[1]->lpVtbl->release(pv[1]);
            pv[1] = e[1]->lpVtbl->createView(e[1], "editor");
            pv[1]->lpVtbl->attached(pv[1], w[1].contentView, "NSView");
            turn(0.05);
        }
        v[1] = w[1].contentView.subviews.firstObject;
        turn(2.0);                                                    /* (the messages of the start are gone) */
        CHECK(shot(v[1], nil).length > 1000, "opened again it shows its page");
        for (int i = 0; i < 2; i++) {
            if (i) pv[i]->lpVtbl->removed(pv[i]);                     /* and once without, as a careless DAW would */
            pv[i]->lpVtbl->release(pv[i]);
            e[i]->lpVtbl->terminate(e[i]);
            e[i]->lpVtbl->release(e[i]);
        }
        turn(0.2);
        printf("the plug-in's window: %d checks, %d failed (scale %.0f)\n", checks, bad, w[0].backingScaleFactor);
    }
    return bad != 0;
}
