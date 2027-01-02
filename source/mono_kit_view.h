/* AppKit bridge for the shared, non-modal kit chooser.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "mono_kit_grid.h"

static NSRect kitRect(KitRect r) { return NSMakeRect(r.x,r.y,r.w,r.h); }
static void kitFill(void *g, KitRect r, unsigned color, double alpha, int radius) {
   (void)g;
   fillRound(kitRect(r),radius,C(color,alpha));
}
static void kitOutline(void *g, KitRect r) {
   (void)g;
   strokeRound(kitRect(r),10,1,C(MUTED,.65));
}
static void kitText(void *g, KitRect r, const char *s, int size, unsigned color, bool center) {
   (void)g;
   NSRect box = kitRect(r);
   box.origin.y = NSMidY(box) - (size+3)*.5;
   drawText(s,box,size,center || size >= 13 ? NSFontWeightSemibold : NSFontWeightMedium,
            C(color,1),center ? NSTextAlignmentCenter : NSTextAlignmentLeft);
}

@interface MTKitView : NSView
- (instancetype)initWithPlugin:(const clap_plugin_t *)p op:(int)op pattern:(int)pattern;
- (BOOL)handleKey:(NSEvent *)event;
@end
@implementation MTKitView {
   const clap_plugin_t *_p;
   KitGrid _grid;
}
- (instancetype)initWithPlugin:(const clap_plugin_t *)p op:(int)op pattern:(int)pattern {
   if ((self = [super initWithFrame:NSMakeRect(0,0,MT_GUI_W,MT_GUI_H)])) {
      _p = p;
      _grid = kitGrid(p,op,pattern);
      [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
               options:NSTrackingMouseMoved|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
               owner:self userInfo:nil]];
   }
   return self;
}
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (int)slot { return _grid.slot; }
- (int)pattern { return _grid.pattern; }
- (BOOL)confirm { return _grid.confirm; }
- (int)linked { return self.superview && _grid.pattern >= 0 ? mt_ui_pattern_kit(_p,_grid.pattern) : -1; }
- (BOOL)available { return self.superview && mt_ui_kit_info(_p,_grid.slot,NULL); }
- (void)drawRect:(NSRect)dirty {
   (void)dirty;
   if (self.superview) kitDraw(NULL,&_grid,_p);
}
- (void)act:(int)action {
   if (!self.superview || action < 0) return;
   if (kitAction(&_grid,_p,action,NSProcessInfo.processInfo.systemUptime))
      [(MTEditorView *)self.superview closeKits];
   else self.needsDisplay = YES;
}
- (int)target:(NSEvent *)e {
   NSPoint point = [self convertPoint:e.locationInWindow fromView:nil];
   return kitHit(&_grid,point.x,point.y);
}
- (void)mouseMoved:(NSEvent *)e {
   int target = [self target:e];
   if (target != _grid.hover) { _grid.hover = target; self.needsDisplay = YES; }
}
- (void)mouseDown:(NSEvent *)e {
   if (e.clickCount == 1) [self act:[self target:e]];
}
- (void)rightMouseDown:(NSEvent *)e { (void)e; [self act:KG_CANCEL]; }
- (void)scrollWheel:(NSEvent *)e { (void)e; }
- (BOOL)handleKey:(NSEvent *)e {
   if (e.modifierFlags & (NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagOption)) return NO;
   int action;
   switch (e.keyCode) {
      case 53: action = KG_CANCEL; break;
      case 36: case 76: action = KG_APPLY; break;
      case 123: action = KG_LEFT; break;
      case 124: action = KG_RIGHT; break;
      case 125: action = KG_DOWN; break;
      case 126: action = KG_UP; break;
      case 51: action = KG_BACK; break;
      default: {
         NSString *s = e.charactersIgnoringModifiers;
         if (s.length != 1) return NO;
         unichar c = [s characterAtIndex:0];
         if (c < '0' || c > '9') return NO;
         action = KG_DIGIT + c - '0';
      }
   }
   if (!e.isARepeat || (action >= KG_LEFT && action <= KG_BACK)) [self act:action];
   return YES;
}
- (void)keyDown:(NSEvent *)e { if (![self handleKey:e]) [super keyDown:e]; }
- (void)keyUp:(NSEvent *)e { (void)e; }
@end
