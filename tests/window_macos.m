/* SPDX-License-Identifier: GPL-3.0-only */
#import <Cocoa/Cocoa.h>
#include "window.h"
static NSWindow *window;
int editor_test(int argc, char **argv);
int main(int argc, char **argv) {
   @autoreleasepool {
      [NSApplication sharedApplication];
      return editor_test(argc,argv);
   }
}
void *parent_open(void) {
   window = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000,-6000,1368,552)
      styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
   window.releasedWhenClosed = NO;
   return (__bridge void *)window.contentView;
}
int child_count(void) { return (int)window.contentView.subviews.count; }
void parent_idle(void) {
   @autoreleasepool {
      [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.035]];
      [window.contentView displayIfNeeded];
   }
}
void parent_close(void) { [window close]; window = nil; }
void parent_input(int type, int x, int y) {
   NSView *v = window.contentView.subviews.firstObject;
   if (!v) abort();
   if (type == KEY_DOWN || type == KEY_UP) {
      NSString *s = [NSString stringWithFormat:@"%c",x];
      NSEvent *e = [NSEvent keyEventWithType:type == KEY_DOWN ? NSEventTypeKeyDown : NSEventTypeKeyUp
             location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:window.windowNumber context:nil
             characters:s charactersIgnoringModifiers:s isARepeat:NO keyCode:18];
      if (type == KEY_DOWN) [v keyDown:e]; else [v keyUp:e];
      return;
   }
   const NSEventType kinds[] = {NSEventTypeLeftMouseDown,NSEventTypeLeftMouseDragged,NSEventTypeLeftMouseUp,
                                NSEventTypeRightMouseDown,NSEventTypeRightMouseUp};
   NSPoint pos = [v convertPoint:NSMakePoint(x,y) toView:nil];
   NSEvent *e = [NSEvent mouseEventWithType:kinds[type] location:pos modifierFlags:0 timestamp:0
               windowNumber:window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
   switch (type) {
   case DOWN: [v mouseDown:e]; break;
   case DRAG: [v mouseDragged:e]; break;
   case UP: [v mouseUp:e]; break;
   case RIGHT_DOWN: [v rightMouseDown:e]; break;
   case RIGHT_UP: [v rightMouseUp:e]; break;
   }
}
void parent_capture(const char *file) {
   NSView *v = window.contentView.subviews.firstObject;
   NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
   [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
   if (!rep || rep.pixelsWide < 684 || rep.pixelsHigh < 276) abort();
   if (file && ![[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
                  writeToFile:[NSString stringWithFormat:@"%s.png",file] atomically:YES]) abort();
}
