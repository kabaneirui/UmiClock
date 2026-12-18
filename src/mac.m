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

enum { CITY=20, REFRESH, OFF, EFFECTS, THEMES=30, PREVIEWS=40 };
static int get_json(const char *host,const char *path,char *body) {
    NSString *url=[NSString stringWithFormat:@"https://%s%s",host,path];
    NSMutableURLRequest *request=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:url]
        cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:12];
    [request setValue:@"UmiClock/1.1" forHTTPHeaderField:@"User-Agent"];
    dispatch_semaphore_t done=dispatch_semaphore_create(0);
    __block NSData *result=nil;
    NSURLSessionDataTask *task=[NSURLSession.sharedSession dataTaskWithRequest:request
        completionHandler:^(NSData *data,NSURLResponse *response,NSError *error) {
            if(!error && [(NSHTTPURLResponse *)response statusCode]==200) result=data;
            dispatch_semaphore_signal(done);
        }];
    [task resume];
    if(dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,15*NSEC_PER_SEC))) {
        [task cancel]; return 0;
    }
    if(!result.length || result.length>=RESPONSE_SIZE) return 0;
    memcpy(body,result.bytes,result.length);
    body[result.length]=0;
    return 1;
}
static void poll_weather(void) {
    Forecast job;
    if(!weather_start(&scene.weather,now(),&job)) return;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
        Forecast result=job;
        weather_fetch(&result,get_json);
        dispatch_async(dispatch_get_main_queue(),^{
            weather_accept(&scene.weather,now(),&result);
        });
    });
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
- (void)editCity {
    NSAlert *alert=[NSAlert new];
    alert.messageText=@"当地天气";
    alert.informativeText=@"输入城市名或纬度,经度。将向 Open-Meteo 查询该地点的天气，每 15 分钟更新。";
    NSTextField *input=[[NSTextField alloc] initWithFrame:NSMakeRect(0,0,280,26)];
    input.placeholderString=@"杭州 或 30.29,120.16";
    input.stringValue=@(scene.weather.location.place);
    alert.accessoryView=input;
    [alert addButtonWithTitle:@"确定"];
    [alert addButtonWithTitle:@"取消"];
    alert.window.initialFirstResponder=input;
    alert.window.level=self.window.level+1;
    if([alert runModal]==NSAlertFirstButtonReturn) {
        if([input.stringValue lengthOfBytesUsingEncoding:NSUTF8StringEncoding]>=PLACE_SIZE) {
            NSBeep(); return;
        }
        weather_set(&scene.weather,input.stringValue.UTF8String);
        scene.previewUntil=0;
    }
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
        case 8: [self place:item.representedObject full:YES]; break;
        case CITY: [self editCity]; break;
        case REFRESH: scene.weather.next=0; scene.previewUntil=0; break;
        case OFF: weather_set(&scene.weather,""); scene.previewUntil=0; break;
        case EFFECTS: scene.effectsOff^=1; scene.previewUntil=0; break;
        default:
            if(item.tag>=PREVIEWS) {
                scene.preview=(enum SkyKind)(item.tag-PREVIEWS);
                scene.previewUntil=scene.preview?now()+30:0;
            } else scene.theme=(enum Theme)(item.tag-THEMES);
    }
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    [prefs setInteger:scene.theme forKey:@"Theme"];
    [prefs setBool:scene.effectsOff forKey:@"EffectsOff"];
    [prefs setObject:@(scene.weather.location.place) forKey:@"WeatherCity"];
    poll_weather();
    [self setNeedsDisplay:YES];
}
- (void)sceneMenus:(NSMenu *)menu {
    NSMenu *themes=[NSMenu new],*weather=[NSMenu new],*demo=[NSMenu new];
    NSMenuItem *(^add)(NSMenu *,NSString *,NSInteger)=^NSMenuItem *(NSMenu *parent,NSString *title,NSInteger tag) {
        NSMenuItem *item=[parent addItemWithTitle:title action:tag?@selector(choose:):NULL keyEquivalent:@""];
        item.target=self; item.tag=tag;
        return item;
    };
    add(menu,@"画面主题",0).submenu=themes;
    for(int i=0;i<THEME_COUNT;i++)
        add(themes,@(theme_names[i]),THEMES+i).state=scene.theme==(enum Theme)i;
    add(menu,@"当地天气",0).submenu=weather;
    char status[STATUS_SIZE];
    weather_status(&scene.weather,status);
    add(weather,@(status),0);
    add(weather,@"设置城市…",CITY);
    if(scene.weather.location.place[0]) {
        add(weather,@"立即刷新",scene.weather.busy?0:REFRESH);
        add(weather,@"关闭天气并清除城市",OFF);
    }
    [weather addItem:NSMenuItem.separatorItem];
    add(weather,@"天气联动画面",EFFECTS).state=!scene.effectsOff;
    add(weather,@"天气预览（30 秒）",0).submenu=demo;
    add(demo,@"结束预览",PREVIEWS);
    for(int i=CLEAR;i<SKY_COUNT;i++) add(demo,@(sky_names[i]),PREVIEWS+i);
    add(weather,@"天气数据：Open-Meteo",0);
}
- (NSMenu *)menuForEvent:(NSEvent *)event {
    return [self stationMenu];
}
- (NSMenu *)stationMenu {
    NSMenu *menu=[NSMenu new];
    NSArray *labels=@[self.full?@"返回小窗（双击）":@"铺满当前屏幕（双击）",
        scene.finish>now()?@"取消专注":@"专注 25 分钟（空格）",
        @"显示秒数",@"场景动画",@"明亮",@"柔和",@"夜灯",@"退出星海小站"];
    for(int i=0;i<8;i++) {
        if(i==1 || i==4 || i==7) [menu addItem:NSMenuItem.separatorItem];
        if(i==1) [self sceneMenus:menu];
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
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    scene.theme=(unsigned)[prefs integerForKey:@"Theme"]%THEME_COUNT;
    scene.effectsOff=[prefs boolForKey:@"EffectsOff"];
    weather_set(&scene.weather,[prefs stringForKey:@"WeatherCity"].UTF8String?:"");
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
        NSString *city=[prefs stringForKey:@"TestCity"];
        if(city) {
            weather_set(&scene.weather,city.UTF8String);
            Forecast job;
            if(!weather_start(&scene.weather,now(),&job)) exit(2);
            weather_fetch(&job,get_json);
            weather_accept(&scene.weather,now(),&job);
            char status[STATUS_SIZE];
            weather_status(&scene.weather,status);
            puts(status);
            if(!scene.weather.current.sky) exit(3);
        }
        if(![view stationMenu].numberOfItems) exit(4);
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
        poll_weather();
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
