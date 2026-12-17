#import <Cocoa/Cocoa.h>
#include "umi.h"
#include <mach/mach_time.h>

static Scene scene;
static double now(void) {
    static uint64_t epoch;
    static mach_timebase_info_data_t units;
    if (!epoch) { epoch=mach_continuous_time(); mach_timebase_info(&units); }
    return (mach_continuous_time()-epoch)*(1e-9*units.numer/units.denom);
}

@interface Station : NSWindow
@end
@implementation Station
- (BOOL)canBecomeKeyWindow { return YES; }
- (BOOL)canBecomeMainWindow { return YES; }
@end

@interface Sky : NSView
@property BOOL full;
@property NSPoint initial;
@property NSPoint start;
@property BOOL dragged;
@end

@implementation Sky
- (BOOL)isOpaque { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)drawRect:(NSRect)dirty {
    NSRect frame=self.bounds;
    viewport(&scene,frame.size.width,frame.size.height);
    time_t t=time(NULL);
    struct tm date;
    localtime_r(&t,&date);
    render(&scene,&date,now());
    CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGDataProviderRef src=CGDataProviderCreateWithData(NULL,scene.pixels,scene.w*scene.h*4,NULL);
    CGImageRef image=CGImageCreate(scene.w,scene.h,8,32,scene.w*4,space,
        kCGImageAlphaNoneSkipFirst|kCGBitmapByteOrder32Little,src,NULL,false,kCGRenderingIntentDefault);
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSetInterpolationQuality(ctx,kCGInterpolationNone);
    CGContextDrawImage(ctx,frame,image);
    CGImageRelease(image); CGDataProviderRelease(src); CGColorSpaceRelease(space);
}
- (void)place:(NSScreen *)screen full:(BOOL)full {
    self.full=full;
    if (!screen) screen=NSScreen.mainScreen;
    NSRect area=full?screen.frame:screen.visibleFrame;
    if (!full) {
        BOOL tall=area.size.height>area.size.width;
        CGFloat len=MIN(960,MIN(NSWidth(area)*(tall?3.2:.8),NSHeight(area)*(tall?.8:3.2)));
        CGFloat w=tall?len/4:len,h=tall?len:len/4;
        area=NSIntegralRect(NSMakeRect(NSMidX(area)-w/2,NSMidY(area)-h/2,w,h));
    }
    self.window.level=full ? NSMainMenuWindowLevel+1 : NSNormalWindowLevel;
    self.window.hasShadow=!full;
    [self.window setFrame:area display:YES];
}
- (void)keyDown:(NSEvent *)event {
    switch(event.keyCode) {
        case 53: if(!self.full) { [NSApp terminate:nil]; break; }
        case 103: case 36: [self place:self.window.screen full:!self.full]; break;
        case 49: if(!event.isARepeat) focus(&scene,now()); break;
        case 12: if(event.modifierFlags&NSEventModifierFlagCommand) [NSApp terminate:nil]; break;
        default: [super keyDown:event];
    }
}
- (void)mouseDown:(NSEvent *)event {
    self.initial=NSEvent.mouseLocation; self.start=self.window.frame.origin;
    self.dragged=event.clickCount==2;
    if(self.dragged) [self place:self.window.screen full:!self.full];
}
- (void)mouseDragged:(NSEvent *)event {
    if(self.full) return;
    NSPoint p=NSEvent.mouseLocation;
    self.dragged=YES;
    [self.window setFrameOrigin:NSMakePoint(self.start.x+p.x-self.initial.x,
                                             self.start.y+p.y-self.initial.y)];
}
- (void)mouseUp:(NSEvent *)event {
    if(self.dragged) return;
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    interact(&scene,now(),p.x*scene.w/NSWidth(self.bounds),
             scene.h-p.y*scene.h/NSHeight(self.bounds));
}
- (void)choose:(NSMenuItem *)item {
    switch (item.tag) {
        case 0: [self place:self.window.screen full:!self.full]; break;
        case 1: focus(&scene,now()); break;
        case 2: scene.seconds^=1; break;
        case 3: scene.still^=1; break;
        case 4: scene.dim=0; break;
        case 5: scene.dim=76; break;
        case 6: scene.dim=155; break;
        case 7: [NSApp terminate:nil]; break;
        default: [self place:item.representedObject full:YES];
    }
}
- (NSMenu *)menuForEvent:(NSEvent *)event {
    NSMenu *menu=[NSMenu new];
    NSArray *labels=@[self.full?@"返回小窗（双击）":@"铺满当前屏幕（双击）",
        scene.finish>now()?@"取消专注":@"专注 25 分钟（空格）",
        @"显示秒数",@"场景动画",@"明亮",@"柔和",@"夜灯",@"退出星海小站"];
    for(int i=0;i<8;i++) {
        if(i==1 || i==4 || i==7) [menu addItem:NSMenuItem.separatorItem];
        NSMenuItem *item=[menu addItemWithTitle:labels[i] action:@selector(choose:) keyEquivalent:@""];
        item.target=self; item.tag=i;
        item.state=(i==2&&scene.seconds)||(i==3&&!scene.still)||(i==4&&!scene.dim)||
                   (i==5&&scene.dim==76)||(i==6&&scene.dim==155);
        if(i==0) for(NSScreen *screen in NSScreen.screens) {
            NSMenuItem *dest=[menu addItemWithTitle:[@"全屏显示到  " stringByAppendingString:screen.localizedName]
                                            action:@selector(choose:) keyEquivalent:@""];
            dest.target=self; dest.tag=8; dest.representedObject=screen;
        }
    }
    return menu;
}
@end

@interface App : NSObject <NSApplicationDelegate>
@property(nonatomic,strong) Station *window;
@end
@implementation App
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    scene.seconds=1;
    Station *w=[[Station alloc] initWithContentRect:NSMakeRect(0,0,960,240)
        styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    self.window=w;
    w.title=@"星海小站";
    Sky *view=[[Sky alloc] initWithFrame:NSMakeRect(0,0,960,240)];
    w.contentView=view;
    NSScreen *target=nil;
    for(NSScreen *screen in NSScreen.screens) {
        NSSize sz=screen.frame.size;
        if(screen!=NSScreen.screens.firstObject && MAX(sz.width,sz.height)>=2.25*MIN(sz.width,sz.height)
            && MIN(sz.width,sz.height)<=800) { target=screen; break; }
    }
    [view place:target full:target!=nil];
    [w makeFirstResponder:view];
    if([NSProcessInfo.processInfo.arguments containsObject:@"--test"]) {
        [view display];
        NSBitmapImageRep *bmp=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
        [view cacheDisplayInRect:view.bounds toBitmapImageRep:bmp];
        NSData *png=[bmp representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        BOOL ok=[png writeToFile:@"build/mac-test.png" atomically:YES];
        exit(ok?0:1);
    }
    [w makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [NSTimer scheduledTimerWithTimeInterval:.066 repeats:YES block:^(NSTimer *timer) {
        (void)timer;
        static double last=-1;
        double t=now();
        if((w.occlusionState&NSWindowOcclusionStateVisible) && t-last>=cadence(&scene,t)*.0009) {
            [view setNeedsDisplay:YES]; last=t;
        }
    }];
}
@end

int main(void) {
    @autoreleasepool {
        NSApplication *app=NSApplication.sharedApplication;
        App *delegate=[App new];
        app.delegate=delegate;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        [app run];
        (void)delegate;
    }
    return 0;
}
