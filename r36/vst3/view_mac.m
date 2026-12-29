/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * view_mac: the plug-in's window on a Mac, a view inside the DAW's. The class carries the version in its name, because a
 * Mac process knows a class name only once, and two versions of a plug-in may be open. */
#import <Cocoa/Cocoa.h>
#include "plugin.h"
#define PASTE_(a, b) a##b
#define PASTE(a, b) PASTE_(a, b)
#define S4AView PASTE(S4AView_, S4A_PLUGIN_ID)

const char *const WIN_TYPE = "NSView";

@interface S4AView : NSView {
@public
    Plug *plug;
    NSTimer *timer;
    CGImageRef image;
    NSTrackingArea *area;
    double wheel;
}
@end
static void image_free(void *info, const void *data, size_t n) { (void)info; (void)n; free((void *)data); }

@implementation S4AView
- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (void)picture:(int)force
{
    NSSize s = [self convertSizeToBacking:self.bounds.size];
    int w = (int)s.width, h = (int)s.height;
    const uint32_t *px = plug_frame(plug, w, h, force || !image);
    if (!px) return;
    size_t n = (size_t)w * (size_t)h * 4;
    void *copy = malloc(n);                             /* the Mac may read it later than the next picture is drawn */
    if (!copy) return;
    memcpy(copy, px, n);
    CGDataProviderRef d = CGDataProviderCreateWithData(0, copy, n, image_free);
    CGColorSpaceRef c = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (image) CGImageRelease(image);
    image = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4, c, kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little, d, 0, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(c);
    CGDataProviderRelease(d);
    [self setNeedsDisplay:YES];
}
- (void)tick:(NSTimer *)t { (void)t; if (self.window) [self picture:0]; }
- (void)drawRect:(NSRect)r
{
    (void)r;
    if (!image) [self picture:1];
    if (!image) return;
    CGContextRef c = [[NSGraphicsContext currentContext] CGContext];
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, 0, self.bounds.size.height);
    CGContextScaleCTM(c, 1, -1);
    CGContextSetInterpolationQuality(c, kCGInterpolationNone);
    CGContextDrawImage(c, NSRectToCGRect(self.bounds), image);
    CGContextRestoreGState(c);
}
- (void)viewDidChangeBackingProperties { [super viewDidChangeBackingProperties]; [self picture:1]; }
- (void)setFrameSize:(NSSize)s { [super setFrameSize:s]; if (plug && self.window) [self picture:1]; }
- (void)at:(NSEvent *)e x:(int *)x y:(int *)y
{
    NSPoint p = [self convertPointToBacking:[self convertPoint:e.locationInWindow fromView:nil]];
    *x = (int)p.x;
    *y = (int)fabs(p.y);                                /* the backing store of a flipped view counts down from 0 */
}
- (void)mouseDown:(NSEvent *)e { int x, y; [self.window makeFirstResponder:self]; [self at:e x:&x y:&y]; plug_mouse(plug, SM_DOWN, x, y, 0); [self picture:0]; }
- (void)mouseDragged:(NSEvent *)e { int x, y; [self at:e x:&x y:&y]; plug_mouse(plug, SM_MOVE, x, y, 0); }
- (void)mouseUp:(NSEvent *)e { int x, y; [self at:e x:&x y:&y]; plug_mouse(plug, SM_UP, x, y, 0); }
- (void)scrollWheel:(NSEvent *)e
{
    int x, y, d;
    [self at:e x:&x y:&y];
    wheel += e.hasPreciseScrollingDeltas ? e.scrollingDeltaY / 12.0 : e.scrollingDeltaY;
    d = (int)wheel;
    wheel -= d;
    if (d) plug_mouse(plug, SM_WHEEL, x, y, d);
}
static int key_of(NSEvent *e)
{
    switch (e.keyCode) {
    case 126: return SK_UP;
    case 125: return SK_DOWN;
    case 123: return SK_LEFT;
    case 124: return SK_RIGHT;
    case 36: case 76: return SK_ENTER;
    default: break;
    }
    NSString *s = e.charactersIgnoringModifiers.lowercaseString;
    return s.length ? [s characterAtIndex:0] : 0;
}
/* with cmd, ctrl or alt it is the DAW's shortcut; space and every key the app has no use for go to the DAW too */
- (void)keyDown:(NSEvent *)e
{
    if ((e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption)) || (!e.isARepeat && !plug_key(plug, key_of(e), 1))) [super keyDown:e];
}
- (void)keyUp:(NSEvent *)e { if (!plug_key(plug, key_of(e), 0)) [super keyUp:e]; }
- (void)flagsChanged:(NSEvent *)e { if (e.keyCode == 56 || e.keyCode == 60) plug_key(plug, SK_SHIFT, (e.modifierFlags & NSEventModifierFlagShift) != 0); [super flagsChanged:e]; }
- (BOOL)resignFirstResponder { if (plug) plug_blur(plug); return [super resignFirstResponder]; }
@end

void *win_open(Plug *p, void *parent, int w, int h, void *frame)
{
    S4AView *v = [[S4AView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
    (void)frame;
    v->plug = p;
    [(NSView *)parent addSubview:v];
    v->timer = [NSTimer timerWithTimeInterval:WIN_MS / 1000.0 target:v selector:@selector(tick:) userInfo:nil repeats:YES];
    [[NSRunLoop mainRunLoop] addTimer:v->timer forMode:NSRunLoopCommonModes];
    [v picture:1];
    return v;
}
void win_size(void *win, int w, int h) { [(S4AView *)win setFrameSize:NSMakeSize(w, h)]; }
void win_close(void *win)
{
    S4AView *v = win;
    [v->timer invalidate];
    plug_blur(v->plug);
    v->plug = 0;
    [v removeFromSuperview];
    if (v->image) CGImageRelease(v->image);
    v->image = 0;
    [v release];
}
