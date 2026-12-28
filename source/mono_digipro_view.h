/* DigiPRO Manager. A child of the scaled editor, in its own coordinate
 * system, so no clicks or drags can reach a control underneath.
 * SPDX-License-Identifier: GPL-3.0-only */

enum {
   WV_PLAY = MT_WAVE_SLOTS, WV_AUTO, WV_C2, WV_C3, WV_C4, WV_C5,
   WV_LOAD, WV_EXPORT, WV_RENAME, WV_MOVE, WV_ERASE, WV_CLOSE, WV_COUNT
};
static const NSRect wavePanel = {{84, 24}, {1200, 504}};
static const NSRect waveScope = {{906, 140}, {356, 158}};
static const NSRect waveTitle = {{953, 88}, {134, 36}};
static const NSRect waveFooter = {{106, 490}, {1156, 28}};
static NSRect waveBox(int i) {
   if (i < MT_WAVE_SLOTS) return NSMakeRect(106 + 98 * (i % 8), 88 + 48 * (i / 8), 94, 44);
   if (i >= WV_C2 && i <= WV_C5) return NSMakeRect(1094 + (i - WV_C2) * 43, 312, 39, 34);
   switch (i) {
   case WV_PLAY:   return NSMakeRect(906, 312, 100, 34);
   case WV_AUTO:   return NSMakeRect(1014, 312, 66, 34);
   case WV_LOAD:   return NSMakeRect(906, 380, 174, 38);
   case WV_EXPORT: return NSMakeRect(1088, 380, 174, 38);
   case WV_RENAME: return NSMakeRect(906, 428, 113, 40);
   case WV_MOVE:   return NSMakeRect(1027, 428, 114, 40);
   case WV_ERASE:  return NSMakeRect(1149, 428, 113, 40);
   default:        return NSMakeRect(1232, 33, 30, 30);
   }
}
static int waveHit(NSPoint point) {
   for (int i = 0; i < WV_COUNT; ++i) if (NSPointInRect(point, waveBox(i))) return i;
   return -1;
}
static void waveLine(CGFloat x, CGFloat y, CGFloat w, CGFloat h, NSColor *color) {
   [color setFill];
   NSRectFill(NSMakeRect(x, y, w, h));
}
/* The display uses the first 1024 words of the actual slot. Normalize
 * the height for inspection only. The monitor retains the original level. */
static NSBezierPath *waveTrace(const float cycle[MT_WAVE_CYCLE], NSRect r, int points) {
   double peak = 0.001;
   for (int i = 0; i < MT_WAVE_CYCLE; ++i) peak = fmax(peak, fabs(cycle[i]));
   NSBezierPath *p = [NSBezierPath bezierPath];
   p.lineJoinStyle = NSLineJoinStyleRound;
   p.lineCapStyle = NSLineCapStyleRound;
   for (int i = 0; i <= points; ++i) {
      const int j = i * MT_WAVE_CYCLE / points;
      const NSPoint pt = NSMakePoint(NSMinX(r) + i * r.size.width / points,
                                    NSMidY(r) - cycle[j % MT_WAVE_CYCLE] * (r.size.height / 2) / peak);
      if (i) [p lineToPoint:pt]; else [p moveToPoint:pt];
   }
   return p;
}

@interface MTWaveView : NSView <NSTextFieldDelegate>
- (instancetype)initWithPlugin:(const clap_plugin_t *)plugin;
- (void)remember;
- (void)takeKeys;
- (void)refresh;
- (void)resign;
- (BOOL)handleKey:(NSEvent *)e;
@property (readonly) int slot;
@end

@implementation MTWaveView {
   const clap_plugin_t *_p;
   char _name[MT_WAVE_SLOTS][5];
   BOOL _user[MT_WAVE_SLOTS];
   NSBezierPath *_thumb[MT_WAVE_SLOTS], *_trace;
   int _count, _octave, _hover, _pressed, _source, _drop;
   BOOL _automatic, _playing, _dragging, _badName, _fileDrag;
   NSPoint _down;
   NSTextField *_field;
   NSString *_notice;
}
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (instancetype)initWithPlugin:(const clap_plugin_t *)plugin {
   if (!(self = [super initWithFrame:NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H)])) return nil;
   _p = plugin;
   MtWaveBrowser *b = mt_ui_wave_browser(_p);
   _octave = b->octave;
   _slot = b->slot;
   _automatic = b->automatic;
   b->open = true;
   _hover = _pressed = _source = _drop = -1;
   [self reloadBank];
   [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
      options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
      owner:self userInfo:nil]];
   [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
   return self;
}
- (void)remember {
   *mt_ui_wave_browser(_p) = (MtWaveBrowser){.slot = _slot, .octave = _octave, .automatic = _automatic};
}
- (void)takeKeys { if (!_field) [self.window makeFirstResponder:self]; }
- (void)reloadScope {
   float cycle[MT_WAVE_CYCLE];
   mt_ui_wave_info(_p, _slot, _name[_slot], cycle);
   _trace = waveTrace(cycle, NSInsetRect(waveScope, 12, 16), MT_WAVE_CYCLE);
   self.needsDisplay = YES;
}
- (void)reloadBank {
   float cycle[MT_WAVE_CYCLE];
   _count = 0;
   for (int i = 0; i < MT_WAVE_SLOTS; ++i) {
      _user[i] = mt_ui_wave_info(_p, i, _name[i], cycle);
      if (_user[i]) { ++_count; if (_slot < 0) _slot = i; }
      NSRect box = waveBox(i);
      _thumb[i] = waveTrace(cycle, NSMakeRect(box.origin.x + 8, box.origin.y + 22, box.size.width - 16, 15), 96);
   }
   if (_slot < 0) _slot = 0;
   [self reloadScope];
}
- (void)refresh {
   const BOOL playing = mt_ui_wave_playing(_p);
   if (_playing != playing) {
      _playing = playing;
      [self setNeedsDisplayInRect:waveBox(WV_PLAY)];
      [self setNeedsDisplayInRect:waveScope];
   }
}
- (BOOL)enabled:(int)i {
   if (_source >= 0) return i < MT_WAVE_SLOTS || i == WV_MOVE || i == WV_CLOSE;
   return i < WV_EXPORT || i == WV_CLOSE || _user[_slot];
}
- (void)drawCell:(int)i {
   const NSRect r = waveBox(i);
   const BOOL selected = i == _slot, source = _source == i;
   const BOOL target = _drop == i || ((_dragging || _source >= 0) && _hover == i);
   const unsigned ink = target || source ? LOCK : NOTE;
   const BOOL focus = selected || source || target;
   fillRound(r, 5, C(DARK, 1));
   if (focus || _hover == i) fillRound(r, 5, C(focus ? ink : TEXT, focus ? .12 : .08));
   strokeRound(r, 5, focus ? 1.6 : 1, C(focus ? ink : _hover == i ? MUTED : LINE, 1));
   char number[4];
   snprintf(number, sizeof number, "%02d", i + 1);
   drawText(number, NSMakeRect(r.origin.x + 7, r.origin.y + 4, 20, 15), 11, NSFontWeightMedium,
            C(focus ? ink : MUTED, 1), NSTextAlignmentLeft);
   drawText(_name[i], NSMakeRect(r.origin.x + 26, r.origin.y + 3, 42, 17), 13, NSFontWeightSemibold,
            C(_user[i] ? LOCK : focus ? VALUE : TEXT, 1), NSTextAlignmentCenter);
   if (_user[i]) fillRound(NSMakeRect(NSMaxX(r) - 13, r.origin.y + 9, 6, 6), 3, C(LOCK, 1));
   [C(focus ? ink : _user[i] ? LOCK : PLUME, focus || _user[i] ? .95 : .60) setStroke];
   _thumb[i].lineWidth = focus ? 1.5 : 1;
   [_thumb[i] stroke];
}
- (void)drawScope {
   char number[8];
   snprintf(number, sizeof number, "%02d", _slot + 1);
   drawText(number, NSMakeRect(906, 91, 46, 32), 24, NSFontWeightMedium, C(NOTE, 1), NSTextAlignmentLeft);
   if (!_field) drawText(_name[_slot], NSOffsetRect(waveTitle, 3, 3), 24, NSFontWeightBold, C(VALUE, 1), NSTextAlignmentLeft);
   const BOOL user = _user[_slot];
   const unsigned ink = user ? LOCK : MUTED;
   NSRect tag = NSMakeRect(1180, 94, 82, 24);
   fillRound(tag, 4, C(ink, .12));
   drawText(user ? "USER" : "FACTORY", NSOffsetRect(tag, 0, 5), 11, NSFontWeightSemibold, C(ink, 1), NSTextAlignmentCenter);
   fillRound(waveScope, 6, C(DARK, 1));
   NSRect grid = NSInsetRect(waveScope, 12, 12);
   for (int i = 0; i <= 8; ++i)
      waveLine(grid.origin.x + grid.size.width * i / 8, grid.origin.y, 1, grid.size.height, C(LINE, .65));
   for (int i = 0; i <= 4; ++i)
      waveLine(grid.origin.x, grid.origin.y + grid.size.height * i / 4, grid.size.width, 1, C(i == 2 ? MUTED : LINE, .55));
   strokeRound(waveScope, 6, 1, C(_playing ? NOTE : LINE, _playing ? .75 : 1));
   [C(NOTE, .10) setStroke]; _trace.lineWidth = 6; [_trace stroke];
   [C(NOTE, 1) setStroke]; _trace.lineWidth = 1.8; [_trace stroke];
}
- (void)drawButton:(int)i {
   const NSRect r = waveBox(i);
   const BOOL enabled = [self enabled:i], hot = enabled && _hover == i;
   const BOOL on = i == WV_PLAY || (i == WV_AUTO && _automatic) || i == WV_C2 + _octave - 2 || (i == WV_MOVE && _source >= 0);
   const CGFloat alpha = enabled ? 1 : .35;
   const unsigned ink = i == WV_MOVE ? LOCK : i == WV_ERASE ? TRIG : NOTE;
   const BOOL press = hot && _pressed == i;
   if (on) fillRound(r, 5, C(ink, alpha * (press ? .65 : hot ? .86 : 1)));
   else {
      fillRound(r, 5, C(hot ? ink : BG, hot ? (press ? .28 : .13) : .8));
      strokeRound(r, 5, 1, C(hot ? ink : LINE, alpha));
   }
   const char *titles[] = {_playing ? "STOP" : "PLAY", "AUTO", "C2", "C3", "C4", "C5",
      _user[_slot] ? "REPLACE..." : "LOAD...", "EXPORT...", "RENAME", _source >= 0 ? "CANCEL" : "MOVE", "ERASE...", "×"};
   NSRect text = NSMakeRect(r.origin.x, NSMidY(r) - 8, r.size.width, 16);
   if (i == WV_PLAY) {
      text = NSOffsetRect(text, 9, 0);
      NSRect glyph = NSMakeRect(r.origin.x + 21, NSMidY(r) - 5, 9, 10);
      [C(DARK, alpha) setFill];
      if (_playing) NSRectFill(glyph);
      else {
         NSBezierPath *p = [NSBezierPath bezierPath];
         [p moveToPoint:glyph.origin];
         [p lineToPoint:NSMakePoint(NSMaxX(glyph), NSMidY(glyph))];
         [p lineToPoint:NSMakePoint(NSMinX(glyph), NSMaxY(glyph))];
         [p closePath]; [p fill];
      }
   }
   if (i == WV_CLOSE) text = NSMakeRect(r.origin.x, NSMidY(r) - 13, r.size.width, 26);
   drawText(titles[i - WV_PLAY], text, i == WV_CLOSE ? 20 : 12, NSFontWeightSemibold,
            C(on ? DARK : hot ? ink : VALUE, alpha), NSTextAlignmentCenter);
}
- (void)drawFooter {
   NSString *hint = @"Double-click or press Return to play. Drag a user wave to move or swap.";
   if (_notice) hint = _notice;
   else if (_field) hint = @"Use 1–4 printable ASCII characters. Return saves the name. Esc cancels.";
   else if (_drop >= 0) hint = [NSString stringWithFormat:@"Load a waveform from SysEx into slot %02d.", _drop + 1];
   else if (_source >= 0 || _dragging) {
      const int src = _source >= 0 ? _source : _slot;
      const int to = _hover >= 0 && _hover < MT_WAVE_SLOTS ? _hover : _slot;
      if (to == src) hint = [NSString stringWithFormat:@"Choose a destination for %02d  %s. Kits keep their slot numbers.", src + 1, _name[src]];
      else hint = [NSString stringWithFormat:@"%s %02d  %s %s %02d  %s. Kits keep their slot numbers.",
                   _user[to] ? "Swap" : "Move", src + 1, _name[src], _user[to] ? "with" : "to", to + 1, _name[to]];
   } else if (_hover == WV_AUTO) hint = @"Automatically play a wave when you select its slot.";
   else if (_hover == WV_LOAD) hint = @"Choose one waveform from a SysEx file, or drop the file on a slot.";
   else if (_hover == WV_EXPORT && _user[_slot]) hint = @"Save this user waveform as a single SysEx dump.";
   else if (_hover == WV_MOVE && _user[_slot]) hint = @"Choose a destination. Occupied slots swap. Kits keep their slot numbers.";
   else if (_hover == WV_ERASE && _user[_slot]) hint = @"Restore the factory wave in this slot.";
   else if (_hover >= WV_EXPORT && _hover <= WV_ERASE && !_user[_slot]) hint = @"Factory waves stay in place. Load a user wave to edit this slot.";
   drawText(hint.UTF8String, NSMakeRect(106, 494, 836, 18), 12, NSFontWeightMedium,
            C(_badName ? TRIG : _notice || _source >= 0 || _dragging ? LOCK : TEXT, 1), NSTextAlignmentLeft);
   const char *keys = _field ? "" : _dragging ? "Esc cancels" : _source >= 0 ? "Return confirms   ·   Esc cancels" : "Arrows select   ·   Esc closes";
   drawText(keys, NSMakeRect(960, 494, 302, 18), 12, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentRight);
}
- (void)drawRect:(NSRect)dirty {
   (void)dirty;
   [C(DARK, .76) setFill]; NSRectFillUsingOperation(self.bounds, NSCompositingOperationSourceOver);
   fillRound(wavePanel, 10, C(PANEL, 1));
   strokeRound(wavePanel, 10, 1, C(MUTED, .8));
   waveLine(85, 71, 1198, 1, C(LINE, 1));
   waveLine(85, 484, 1198, 1, C(LINE, 1));
   waveLine(906, 362, 356, 1, C(LINE, 1));
   for (int i = 0; i < 7; ++i) {
      const int h = (int[]){6, 13, 21, 12, 7, 17, 9}[i];
      fillRound(NSMakeRect(107 + 4 * i, 48 - h * .5, 2.5, h), 1.25, C(NOTE, 1));
   }
   drawText("DIGIPRO MANAGER", NSMakeRect(147, 38, 210, 24), 16, NSFontWeightBold, C(VALUE, 1), NSTextAlignmentLeft);
   char counter[48];
   snprintf(counter, sizeof counter, "%d USER", _count);
   drawText(counter, NSMakeRect(665, 41, 106, 18), 12, NSFontWeightSemibold, C(LOCK, 1), NSTextAlignmentRight);
   snprintf(counter, sizeof counter, "%d FACTORY", MT_WAVE_SLOTS - _count);
   drawText(counter, NSMakeRect(777, 41, 109, 18), 12, NSFontWeightSemibold, C(MUTED, 1), NSTextAlignmentRight);
   drawText("PREVIEW  /  A+B", NSMakeRect(906, 41, 228, 18), 12, NSFontWeightSemibold, C(MUTED, 1), NSTextAlignmentLeft);
   for (int i = 0; i < MT_WAVE_SLOTS; ++i) if ([self needsToDrawRect:waveBox(i)]) [self drawCell:i];
   if ([self needsToDrawRect:NSMakeRect(905, 88, 358, 211)]) [self drawScope];
   for (int i = WV_PLAY; i < WV_COUNT; ++i) if ([self needsToDrawRect:waveBox(i)]) [self drawButton:i];
   if ([self needsToDrawRect:waveFooter]) [self drawFooter];
}

- (void)play {
   _notice = mt_ui_wave_play(_p, _slot, _octave) ? nil : @"Preview is off during offline rendering.";
   [self refresh];
   self.needsDisplay = YES;
}
- (void)stop {
   if (_p) mt_ui_wave_play(_p, -1, 0);
   _playing = NO;
   self.needsDisplay = YES;
}
- (void)selectSlot:(int)i {
   if (_slot == i) return;
   _slot = i;
   _notice = nil;
   [self reloadScope];
   if (_automatic && _source < 0) [self play]; else [self stop];
}
- (void)movedFrom:(int)from to:(int)to {
   _source = -1;
   if (to == from) { self.needsDisplay = YES; return; }
   [self stop];
   if (!mt_ui_wave_move(_p, from, to)) { _notice = @"Could not move this wave."; return; }
   _slot = to;
   [self reloadBank];
}
- (void)endName {
   NSTextField *f = _field;
   _field = nil;
   f.delegate = nil;
   [f removeFromSuperview];
   _badName = NO;
   self.needsDisplay = YES;
}
- (BOOL)saveName {
   if (!_field) return YES;
   NSString *text = _field.stringValue;
   const char *name = text.UTF8String;
   if (!name || text.length > 4 || text.length != strlen(name) || !mt_ui_wave_rename(_p, _slot, name)) {
      _badName = YES;
      [_field.currentEditor selectAll:nil];
      self.needsDisplay = YES;
      return NO;
   }
   [self endName];
   [self reloadBank];
   [self.window makeFirstResponder:self];
   return YES;
}
- (void)rename {
   if (!_user[_slot] || _field) return;
   _field = [NSTextField textFieldWithString:@(_name[_slot])];
   _field.frame = waveTitle;
   _field.font = mono(23, NSFontWeightBold);
   _field.bezeled = _field.bordered = NO;
   _field.drawsBackground = YES;
   _field.textColor = C(VALUE, 1);
   _field.backgroundColor = C(DARK, 1);
   _field.focusRingType = NSFocusRingTypeNone;
   _field.cell.usesSingleLineMode = YES;
   _field.cell.scrollable = YES;
   _field.wantsLayer = YES;
   _field.layer.cornerRadius = 4;
   _field.layer.borderWidth = 1;
   _field.layer.borderColor = C(NOTE, 1).CGColor;
   _field.delegate = self;
   _field.accessibilityLabel = @"Wave name, up to four characters";
   [self addSubview:_field];
   [self.window makeKeyWindow];
   [self.window makeFirstResponder:_field];
   if ([_field.currentEditor isKindOfClass:NSTextView.class]) ((NSTextView *)_field.currentEditor).insertionPointColor = C(VALUE, 1);
   self.needsDisplay = YES;
}
- (BOOL)control:(NSControl *)control textView:(NSTextView *)tv doCommandBySelector:(SEL)sel {
   (void)control; (void)tv;
   if (sel == @selector(cancelOperation:)) {
      [self endName];
      [self.window makeFirstResponder:self];
      return YES;
   }
   if (sel == @selector(insertNewline:) || sel == @selector(insertTab:)) { [self saveName]; return YES; }
   return NO;
}
- (void)controlTextDidChange:(NSNotification *)n {
   (void)n;
   _badName = NO;
   self.needsDisplay = YES;
}
- (void)controlTextDidEndEditing:(NSNotification *)n {
   if (n.object == _field) [self endName];
}

/* File operations target one slot. A mixed file never imports a pattern
 * or kit here. Keep the chosen data alive until any nested modal loop ends. */
- (BOOL)loadURL:(NSURL *)url slot:(int)slot {
   NSData *data = [NSData dataWithContentsOfURL:url];
   const uint8_t *bytes = data.bytes;
   NSPopUpButton *source = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 256, 26) pullsDown:NO];
   source.accessibilityLabel = @"Source waveform";
   char label[5];
   for (NSUInteger i = 0; i + MT_WAVE_DUMP <= data.length; ++i) {
      if (bytes[i] != 0xf0) continue;
      const int k = mt_ui_wave_source(bytes + i, MT_WAVE_DUMP, label);
      if (k < 0) continue;
      NSString *title = [NSString stringWithFormat:@"%ld.   Slot %02d   %s", (long)source.numberOfItems + 1, k + 1, label];
      NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:title action:nil keyEquivalent:@""];
      item.tag = (NSInteger)i;
      [source.menu addItem:item];   /* a bank may contain a slot more than once */
      i += MT_WAVE_DUMP - 1;
   }
   if (!source.numberOfItems) {
      _notice = @"No valid DigiPRO waveform found. Choose a waveform SysEx file.";
      self.needsDisplay = YES;
      return NO;
   }
   [source selectItemAtIndex:0];
   if (_user[slot] || source.numberOfItems > 1) {
      NSAlert *a = [NSAlert new];
      a.messageText = [NSString stringWithFormat:@"%@ slot %02d  %s?", _user[slot] ? @"Replace" : @"Load into", slot + 1, _name[slot]];
      if (source.numberOfItems > 1) {
         a.informativeText = @"Choose one waveform in file order. Only the selected destination slot will change.";
         a.accessoryView = source;
      } else a.informativeText = [NSString stringWithFormat:@"The user waveform in this slot will be replaced by %s.", label];
      [a addButtonWithTitle:_user[slot] ? @"Replace" : @"Load"];
      [a addButtonWithTitle:@"Cancel"];
      if ([a runModal] != NSAlertFirstButtonReturn || !self.superview) return NO;
   }
   const NSUInteger offset = (NSUInteger)source.selectedItem.tag;
   if (!mt_ui_wave_replace(_p, slot, (const uint8_t *)data.bytes + offset, MT_WAVE_DUMP)) {
      _notice = @"Could not load this waveform.";
      self.needsDisplay = YES;
      return NO;
   }
   _slot = slot;
   [self reloadBank];
   if (_automatic) [self play];
   return YES;
}
- (void)loadWave {
   [self stop];
   NSOpenPanel *panel = [NSOpenPanel openPanel];
   panel.message = [NSString stringWithFormat:@"Choose a DigiPRO SysEx file for slot %02d.", _slot + 1];
   if ([panel runModal] == NSModalResponseOK && self.superview) [self loadURL:panel.URL slot:_slot];
}
- (void)exportWave {
   uint8_t dump[MT_WAVE_DUMP];
   if (!mt_ui_wave_dump(_p, _slot, dump)) return;
   NSSavePanel *panel = [NSSavePanel savePanel];
   panel.nameFieldStringValue = [NSString stringWithFormat:@"DigiPRO-%02d.syx", _slot + 1];
   if ([panel runModal] != NSModalResponseOK || !self.superview) return;
   if (![[NSData dataWithBytes:dump length:sizeof dump] writeToURL:panel.URL atomically:YES]) {
      _notice = @"Could not save this waveform.";
      self.needsDisplay = YES;
   }
}
- (void)erase {
   [self stop];
   NSAlert *a = [NSAlert new];
   a.messageText = [NSString stringWithFormat:@"Erase %s from slot %02d?", _name[_slot], _slot + 1];
   a.informativeText = @"This slot will play its factory waveform again. All other slots will stay as they are.";
   [a addButtonWithTitle:@"Erase"];
   [a addButtonWithTitle:@"Cancel"];
   if ([a runModal] == NSAlertFirstButtonReturn && self.superview && mt_ui_wave_erase(_p, _slot)) [self reloadBank];
}
- (void)action:(int)i {
   _notice = nil;
   self.needsDisplay = YES;
   switch (i) {
   case WV_PLAY: if (mt_ui_wave_playing(_p)) [self stop]; else [self play]; break;
   case WV_AUTO: _automatic = !_automatic; if (_automatic) [self play]; else [self stop]; break;
   case WV_C2: case WV_C3: case WV_C4: case WV_C5: _octave = 2 + i - WV_C2; [self play]; break;
   case WV_LOAD: [self loadWave]; break;
   case WV_EXPORT: [self exportWave]; break;
   case WV_RENAME: [self rename]; break;
   case WV_MOVE:
      [self stop];
      if (_source >= 0) { _slot = _source; _source = -1; [self reloadScope]; }
      else _source = _slot;
      break;
   case WV_ERASE: [self erase]; break;
   case WV_CLOSE: [(MTEditorView *)self.superview closeWaves]; break;
   }
}

- (void)resign {
   [self endName];
   [self stop];
   _dragging = _fileDrag = NO;
   _pressed = _hover = _drop = -1;
   if (_source >= 0) { _slot = _source; _source = -1; [self reloadScope]; }
}
- (BOOL)handleKey:(NSEvent *)e {
   if (_field || (e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption))) return NO;
   const int key = e.keyCode;
   if (key == 53) {
      if (!e.isARepeat) {
         if (_dragging) { _dragging = NO; _pressed = _hover = -1; self.needsDisplay = YES; }
         else [self action:_source >= 0 ? WV_MOVE : WV_CLOSE];
      }
      return YES;
   }
   if (_pressed >= 0) return NO;
   _hover = -1;
   const int dx = key == 123 ? -1 : key == 124 ? 1 : 0;
   const int dy = key == 126 ? -1 : key == 125 ? 1 : 0;
   if (dx || dy) {
      const int x = _slot % 8 + dx, y = _slot / 8 + dy;
      if (x >= 0 && x < 8 && y >= 0 && y < 8) [self selectSlot:8 * y + x];
      return YES;
   }
   if (key == 36 || key == 76) {
      if (!e.isARepeat) {
         if (_source >= 0) [self movedFrom:_source to:_slot]; else [self play];
      }
      return YES;
   }
   if ((key == 51 || key == 117) && [self enabled:WV_ERASE]) {
      if (!e.isARepeat) [self action:WV_ERASE];
      return YES;
   }
   return NO;
}
- (void)keyDown:(NSEvent *)e { if (![self handleKey:e]) [super keyDown:e]; }
- (void)scrollWheel:(NSEvent *)e { (void)e; }
- (void)rightMouseDown:(NSEvent *)e { (void)e; }
- (void)rightMouseDragged:(NSEvent *)e { (void)e; }
- (void)rightMouseUp:(NSEvent *)e { (void)e; }
- (void)hover:(int)i {
   if (_hover == i) return;
   if (_hover >= 0) [self setNeedsDisplayInRect:NSInsetRect(waveBox(_hover), -1, -1)];
   _hover = i;
   if (_hover >= 0) [self setNeedsDisplayInRect:NSInsetRect(waveBox(_hover), -1, -1)];
   [self setNeedsDisplayInRect:waveFooter];
}
- (void)mouseMoved:(NSEvent *)e { [self hover:waveHit([self convertPoint:e.locationInWindow fromView:nil])]; }
- (void)mouseExited:(NSEvent *)e { (void)e; [self hover:-1]; }
- (void)mouseDown:(NSEvent *)e {
   _down = [self convertPoint:e.locationInWindow fromView:nil];
   const int i = waveHit(_down);
   _pressed = -1;
   _dragging = NO;
   if (!NSPointInRect(_down, wavePanel) || i == WV_CLOSE) { [self action:WV_CLOSE]; return; }
   if (_field && ![self saveName]) return;
   [self.window makeFirstResponder:self];
   _notice = nil;
   self.needsDisplay = YES;
   if (i < 0) {
      if (e.clickCount == 2 && _source < 0 && NSPointInRect(_down, waveTitle)) [self rename];
      return;
   }
   if (![self enabled:i]) return;
   _hover = _pressed = i;
   if (i < MT_WAVE_SLOTS && _source < 0) {
      [self selectSlot:i];
      if (e.clickCount == 2 && (!_automatic || !mt_ui_wave_playing(_p))) [self play];
   }
}
- (void)mouseDragged:(NSEvent *)e {
   if (_pressed < 0) return;
   const NSPoint pt = [self convertPoint:e.locationInWindow fromView:nil];
   if (!_dragging && _source < 0 && _pressed < MT_WAVE_SLOTS && _user[_pressed]
       && hypot(pt.x - _down.x, pt.y - _down.y) > 4) {
      _dragging = YES;
      [self stop];
   }
   [self mouseMoved:e];
}
- (void)mouseUp:(NSEvent *)e {
   const int from = _pressed, i = waveHit([self convertPoint:e.locationInWindow fromView:nil]);
   const BOOL dragged = _dragging;
   _pressed = -1;
   _dragging = NO;
   self.needsDisplay = YES;
   if (from < 0 || !self.superview) return;
   if (dragged) {
      if (i >= 0 && i < MT_WAVE_SLOTS) [self movedFrom:from to:i];
   } else if (from == i) {
      if (i >= MT_WAVE_SLOTS) [self action:i];
      else if (_source >= 0) [self movedFrom:_source to:i];
   }
}
- (NSURL *)droppedURL:(id<NSDraggingInfo>)sender {
   NSArray *files = [sender.draggingPasteboard readObjectsForClasses:@[NSURL.class]
      options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
   return files.count == 1 ? files.firstObject : nil;
}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
   const int k = waveHit([self convertPoint:sender.draggingLocation fromView:nil]);
   const int target = _fileDrag && k >= 0 && k < MT_WAVE_SLOTS && _source < 0 && !_field ? k : -1;
   if (_drop != target) { _drop = target; _notice = nil; self.needsDisplay = YES; }
   return _drop >= 0 ? NSDragOperationCopy : NSDragOperationNone;
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
   _fileDrag = [self droppedURL:sender] != nil;
   return [self draggingUpdated:sender];
}
- (void)draggingExited:(id<NSDraggingInfo>)sender { (void)sender; _fileDrag = NO; _drop = -1; self.needsDisplay = YES; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
   NSURL *url = [self droppedURL:sender];
   const int k = [self draggingUpdated:sender] ? _drop : -1;
   [self draggingExited:sender];
   if (!url || k < 0 || !self.superview) return NO;
   [self stop];
   return [self loadURL:url slot:k];
}
@end
