/* File and pattern controls through the shipping editor. Included by gui_test.m.
 * SPDX-License-Identifier: GPL-3.0-only */
static void sxRefresh(void) {
   flush();
   P->on_main_thread(P);
   V = W.contentView.subviews.firstObject;
   pump();
}
static BOOL sxKit(NSString *selector, int number) {
   return ((BOOL (*)(id,SEL,int))objc_msgSend)(V, NSSelectorFromString(selector), number);
}
static void sxReceive(NSData *file) {
   CHECK(((BOOL (*)(id,SEL,id))objc_msgSend)(V, @selector(importSysexData:), file), "receive SysEx");
   sxRefresh();
}
static void sxAppend(NSMutableData *file, int kind, int slot, const uint8_t *image) {
   uint8_t msg[MX_MESSAGE(MX_PATTERN_SIZE)], runs[2 * MX_PATTERN_SIZE];
   const BOOL kit = kind == MX_KIT;
   const int n = mx_dump(kind, kit ? MX_KIT_VERSION : MX_PATTERN_VERSION, slot, image, kit ? MX_KIT_SIZE : MX_PATTERN_SIZE, msg, runs);
   [file appendBytes:msg length:(NSUInteger)n];
}
static NSData *sxPattern(int slot, int kit, int pitch) {
   NSMutableData *file = [NSMutableData data];
   uint8_t b[MX_PATTERN_SIZE];
   mx_pattern_clear(b);
   b[XP_KIT] = (uint8_t)kit;
   b[XP_PITCH] = (uint8_t)pitch;
   mx_put_mask(b + XP_AMP, 1);
   b[XP_MIDI_ARP + 30] = (uint8_t)slot;
   sxAppend(file, MX_PATTERN, slot, b);
   return file;
}
static void sxClickItem(NSMenu *menu, NSString *title) {
   const NSInteger index = [menu indexOfItemWithTitle:title];
   NSMenuItem *item = index >= 0 ? [menu itemAtIndex:index] : nil;
   CHECK(item && item.enabled && item.action, "missing or disabled %s", title.UTF8String);
   [menu performActionForItemAtIndex:index];
}
static NSView *sxCell(NSTableView *table, int row, int column) {
   [table layoutSubtreeIfNeeded];
   NSView *cell = [table viewAtColumn:column row:row makeIfNecessary:YES];
   CHECK(cell, "missing cell %d, %d", row, column);
   return cell;
}
static NSString *sxText(NSTableView *table, int row, int column) {
   return [(NSTableCellView *)sxCell(table,row,column) textField].stringValue;
}
static void sxTab(NSSegmentedControl *tabs, int g) {
   CHECK([tabs isEnabledForSegment:g], "tab %d disabled", g);
   tabs.selectedSegment = g;
   CHECK([tabs sendAction:tabs.action to:tabs.target], "tab %d", g);
}
static void sxPlay(int k);
static void testLibrary(const clap_plugin_factory_t *f, const char *home) {
   const clap_plugin_gui_t *g = openSuper(f);
   uint8_t kit[MX_KIT_SIZE];
   NSUInteger at = 0;
   bulkRead([V valueForKey:@"kitSysex"], &at, MX_KIT, 0, kit);
   NSMutableData *file = [NSMutableData data];
   kit[XK_LEVEL] = 92;
   memcpy(kit + XK_NAME, "FIRST", 6);
   sxAppend(file, MX_KIT, 1, kit);
   for (int k = 0; k < 10; ++k)
      [file appendData:sxPattern(k, k == 9 ? 4 : 1 + k%2, k+60)];
   kit[XK_LEVEL] = 54;
   memcpy(kit + XK_NAME, "BELLS", 6);
   sxAppend(file, MX_KIT, 1, kit);
   kit[XK_LEVEL] = 77;
   memcpy(kit + XK_NAME, "DRUMS", 6);
   sxAppend(file, MX_KIT, 2, kit);
   [file appendData:waveFile()];
   /* A truncated message, a failed checksum and a non-dump. */
   const uint8_t broken[] = {0xf0, 0x7d, 0, 0xf0, 0x7d, 0xf7};
   [file appendBytes:broken length:sizeof broken];
   NSMutableData *bad = [sxPattern(127, 0, 85) mutableCopy];
   ((uint8_t *)bad.mutableBytes)[bad.length-4] ^= 1;
   [file appendData:bad];
   sxReceive(sxPattern(80, 0, 49));
   setp(P_LEVEL, 106);
   NSData *before = saveSuper();
   FilePanel *open = [FilePanel new];
   open.URL = [NSURL fileURLWithPath:[@(home) stringByAppendingPathComponent:@"Session.syx"]];
   CHECK([file writeToURL:open.URL atomically:YES], "save mixed bank");
   Method op = class_getClassMethod(NSOpenPanel.class, @selector(openPanel));
   IMP wasOpen = method_setImplementation(op, imp_implementationWithBlock(^id(id cls){ (void)cls; return open; }));
   Method ask = class_getInstanceMethod(NSAlert.class, @selector(runModal));
   __block int pass = 0, reviews = 0;
   IMP wasAsk = method_setImplementation(ask, imp_implementationWithBlock(^NSModalResponse(NSAlert *alert) {
      ++reviews;
      if (pass == 4) {
         CHECK([alert.messageText isEqual:@"No items to import"], "undecodable file accepted");
         return NSAlertFirstButtonReturn;
      }
      CHECK([alert.messageText isEqual:@"Import SysEx"] && alert.buttons.firstObject.enabled, "no import review");
      [alert layout];
      NSView *a = alert.accessoryView;
      NSSegmentedControl *tabs = [a valueForKey:@"tabs"];
      NSTableView *table = [a valueForKey:@"table"];
      NSPopUpButton *place = [a valueForKey:@"place"];
      NSButton *accept = alert.buttons.firstObject, *linked = [a valueForKey:@"linked"], *play = [a valueForKey:@"play"];
      NSTextField *summary = [a valueForKey:@"summary"], *notice = [a valueForKey:@"notice"];
      NSButton *clear = nil;
      for (NSView *child in a.subviews) if ([child isKindOfClass:NSButton.class] && [[(NSButton *)child title] isEqual:@"Deselect all"]) clear = (NSButton *)child;
      CHECK(clear, "file selection controls");
      CHECK([notice.stringValue containsString:@"Ignored 1"] && [notice.stringValue containsString:@"Skipped 3"], "damaged file summary %s", notice.stringValue.UTF8String);
      CHECK(tabs.selectedSegment == MT_IN_PATTERN && table.numberOfRows == 10 && [summary.stringValue containsString:@"13 selected"], "wrong initial selection");
      if (pass == 3) {
         restoreSuper(before);
         return NSAlertFirstButtonReturn;   /* the stale review must stay dismissed */
      }
      if (pass == 2) {
         /* A single kit, with a choice to leave live edits alone. */
         sxTab(tabs, MT_IN_KIT);
         [clear performClick:nil];
         CHECK(!accept.enabled, "clear all");
         [(NSButton *)sxCell(table,0,0) performClick:nil];
         CHECK(accept.enabled && play.enabled && play.state && [play.title containsString:@"02"], "single incoming kit");
         [play performClick:nil];
         return NSAlertFirstButtonReturn;
      }
      CHECK([sxText(table,0,1) isEqual:@"A01"] && [sxText(table,0,2) containsString:@"Kit 02"], "source details");
      sxTab(tabs, MT_IN_KIT);
      CHECK(table.numberOfRows == 2 && [sxText(table,0,2) isEqual:@"BELLS"] && ![(NSButton *)sxCell(table,0,0) isEnabled], "last valid kit or linked selection");
      selectSlot((NSPopUpButton *)sxCell(table,0,3), 4);
      CHECK(!accept.enabled && [summary.stringValue containsString:@"needs kit 05"], "unrelated replacement");
      sxClickItem(place.menu, @"First available slots");
      CHECK(accept.enabled && [(NSPopUpButton *)sxCell(table,0,3) indexOfSelectedItem] == 1, "skip working kit");
      sxTab(tabs, MT_IN_PATTERN);
      [clear performClick:nil];
      CHECK(!accept.enabled && !place.enabled, "empty selection");
      [table selectRowIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0,8)] byExtendingSelection:NO];
      NSButton *use = [a valueForKey:@"all"];
      CHECK([use.title isEqual:@"Use highlighted"], "highlighted source range");
      [use performClick:nil];
      CHECK([summary.stringValue containsString:@"10 selected"] && ![place itemWithTitle:@"Start at H10"], "range or wraparound");
      [linked performClick:nil];
      CHECK([summary.stringValue containsString:@"8 selected"] && [sxText(table,1,4) containsString:@"Kit missing"], "skip linked kits");
      [linked performClick:nil];
      sxClickItem(place.menu, @"Start at F01");
      CHECK([sxText(table,0,4) containsString:@"Replace"] && [sxText(table,1,4) containsString:@"Free"], "overwrite preview");
      selectSlot((NSPopUpButton *)sxCell(table,1,3), 80);
      CHECK(!accept.enabled && [sxText(table,0,4) containsString:@"conflict"] && [sxText(table,1,4) containsString:@"conflict"], "duplicate destination");
      selectSlot((NSPopUpButton *)sxCell(table,1,3), 81);
      sxTab(tabs, MT_IN_KIT);
      sxClickItem(place.menu, @"Start at 127");
      sxTab(tabs, MT_IN_WAVE);
      CHECK(place.hidden && [sxText(table,0,2) isEqual:@"MINE"] && [sxText(table,0,3) isEqual:@"06"], "wave tab");
      [(NSButton *)sxCell(table,0,0) performClick:nil];
      sxTab(tabs, MT_IN_PATTERN);
      CHECK(accept.enabled && [sxText(table,0,2) containsString:@"→ 127"] && [sxText(table,1,2) containsString:@"→ 128"] &&
            [summary.stringValue containsString:@"11 selected"] && [summary.stringValue containsString:@"1 replacing"], "planned import %s", summary.stringValue.UTF8String);
      return pass ? NSAlertFirstButtonReturn : NSAlertSecondButtonReturn;
   }));
   void (^readFile)(void) = ^{
      [V performSelector:@selector(importSysex:) withObject:nil];
      sxRefresh();
   };
   undoSteps = 0;
   readFile();
   CHECK(!undoSteps && [before isEqual:saveSuper()], "Cancel changed the project");
   ++pass;
   readFile();
   CHECK(undoSteps == 1 && !strcmp(undoName, "Import SysEx") && [superMade isEqual:saveSuper()] && val(P_LEVEL) == 106, "import undo or working kit");
   CHECK([[V valueForKey:@"wavesSysex"] isEqual:waveFile()], "wave contents");
   NSData *after = saveSuper();
   restoreSuper(before);
   CHECK(![V valueForKey:@"wavesSysex"] && !sxKit(@"loadKitNumber:",128), "undo left imported slots");
   restoreSuper(after);
   for (int i = 0; i < 10; ++i) {
      CHECK(atomic_load(&ui_of()->pat[80+i].pitch[0]) == (i < 8 ? i+60 : UI_NO_PITCH), "relocated pitch %d", i);
      CHECK(atomic_load(&ui_of()->pat[i].pitch[0]) == UI_NO_PITCH, "original %d was overwritten", i);
   }
   for (int i = 0; i < 2; ++i) {
      CHECK(sxKit(@"loadKitNumber:",127+i) && val(P_LEVEL) == (i ? 77 : 54), "relocated sound %d", i);
      sxRefresh();
   }
   CHECK(P->activate(P,44100,1,256) && P->start_processing(P), "play relocated bank");
   click(1288,PATTERN_Y);
   for (int i = 0; i < 8; ++i) {
      if (i == 3) { P->reset(P); click(1188,245); }  /* NOW and F04 before the first block */
      sxPlay(80+i);
      CHECK(val(6*256+SU_PAT_BANK) == 5 && val(6*256+SU_PAT_NUMBER) == i && val(6*256+SU_PAT_NOW) == (i>=3),
            "linked selection lost at activation/reset");
      for (int t = 0; t < 6; ++t)
         CHECK(val(256*t+P_BANK) == 5 && val(256*t+P_NUMBER) == i && val(256*t+P_PAT_NOW) == (i>=3),
               "track %d did not follow F%02d", t+1, i+1);
      uint8_t b[MX_PATTERN_SIZE];
      NSUInteger start = 0;
      bulkRead([V valueForKey:@"patternSysex"], &start, MX_PATTERN, 80+i, b);
      CHECK(val(P_LEVEL) == (i%2 ? 77 : 54) && b[XP_KIT] == 126+i%2 &&
            b[XP_PITCH] == 60+i && b[XP_MIDI_ARP+30] == i, "sound, link or MIDI data of F%02d", i+1);
   }
   click(1288,PATTERN_Y);
   P->stop_processing(P);
   P->deactivate(P);
   restoreSuper(before);
   ++pass;
   readFile();
   CHECK(val(P_LEVEL) == 106 && sxKit(@"loadKitNumber:",2) && val(P_LEVEL) == 54, "unchecked load after import");
   sxRefresh();
   ++pass;
   int steps = undoSteps;
   readFile();
   CHECK(undoSteps == steps && [before isEqual:saveSuper()], "recall during review");
   ++pass;
   CHECK([bad writeToURL:open.URL atomically:YES], "damaged input");
   readFile();
   CHECK(undoSteps == steps && [before isEqual:saveSuper()] && reviews == 5, "invalid file changed memory");
   method_setImplementation(ask, wasAsk);
   method_setImplementation(op, wasOpen);
   closeSuper(g);
}

static NSMenuItem *sxChoice(NSMenu *menu, int kit) {
   for (NSMenuItem *item in menu.itemArray)
      if (item.action && item.tag == kit) return item;
   return nil;
}
static void sxFrame(int k) { right(774 + 28*(k%16), 61 + 22*(k/16)); }
static void sxPlay(int k) {
   click(774 + 28*(k%16), 61 + 22*(k/16));
   flush();
   process(NULL, 0, false);
   sxRefresh();
}
static void testLinks(const clap_plugin_factory_t *f) {
   const clap_plugin_gui_t *g = openSuper(f);
   enum { OWN = 6*256 };
   setp(P_LEVEL, 22);
   CHECK(sxKit(@"saveKitNumber:",1), "save first");
   setp(P_LEVEL, 79);
   CHECK(sxKit(@"saveKitNumber:",128), "save last");
   setp(P_LEVEL, 112);
   sxReceive(sxPattern(16, 5, 58));    /* B01 has an unresolved link */
   NSData *before = saveSuper();
   __block NSMenu *shown = nil;
   Method menu = class_getInstanceMethod(NSMenu.class, @selector(popUpMenuPositioningItem:atLocation:inView:));
   IMP wasMenu = method_setImplementation(menu, imp_implementationWithBlock(^BOOL(NSMenu *m, NSMenuItem *item, NSPoint o, NSView *v) {
      (void)item; (void)o; (void)v;
      shown = m;
      return YES;
   }));
   __block int answer = 0;
   __block NSData *recalled = nil;
   Method ask = class_getInstanceMethod(NSAlert.class, @selector(runModal));
   IMP wasAsk = method_setImplementation(ask, imp_implementationWithBlock(^NSModalResponse(NSAlert *alert) {
      CHECK([alert.messageText containsString:@"H16"] && [alert.buttons[0].title isEqual:@"Save and Link"], "wrong target");
      NSTextField *field = (NSTextField *)alert.accessoryView;
      if (answer < 0) { restoreSuper(recalled); return NSAlertFirstButtonReturn; }
      field.integerValue = answer;
      return answer == 0 ? NSAlertSecondButtonReturn : NSAlertFirstButtonReturn;
   }));
   NSMenu *(^choices)(int) = ^NSMenu *(int pattern) {
      shown = nil;
      click(950,245);
      CHECK(shown && sxChoice(shown,-1) && [sxChoice(shown,-1).representedObject intValue] == pattern,
            "wrong frame %d or missing link menu", pattern);
      return shown;
   };
   void (^choose)(int,int) = ^(int pattern,int kit) {
      NSMenu *m = choices(pattern);
      NSMenuItem *item = sxChoice(m,kit);
      CHECK(item && item.enabled && item.target == V, "kit choice %d", kit);
      [m performActionForItemAtIndex:[m indexOfItem:item]];
      sxRefresh();
   };
   click(1288,PATTERN_Y);
   const uint64_t oldHeader = rectHash(NSMakeRect(922,16,254,21));
   [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(774,83) modifierFlags:0
                       timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
   CHECK([[V valueForKey:@"gridHover"] intValue] == 16 && [[V valueForKey:@"cursor"] intValue] == 0 &&
         rectHash(NSMakeRect(922,16,254,21)) != oldHeader && [before isEqual:saveSuper()], "hover changed selection or failed to preview");
   [V mouseExited:[NSEvent enterExitEventWithType:NSEventTypeMouseExited location:at(1350,20) modifierFlags:0
                        timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 trackingNumber:1 userData:NULL]];
   pump();
   CHECK(rectHash(NSMakeRect(922,16,254,21)) == oldHeader, "hover preview stayed after exit");
   sxFrame(16);
   NSMenuItem *missing = sxChoice(choices(16),5);
   CHECK(missing && !missing.enabled && missing.state && [missing.title containsString:@"missing"], "missing kit not marked");
   sxFrame(0);
   CHECK(sxChoice(choices(0),-1).state && !sxChoice(shown,5) && [sxChoice(shown,127).title containsString:@"playing"], "stored kit list");
   undoSteps = 0;
   choose(0,0);
   choose(0,0);
   CHECK(undoSteps == 1 && !strcmp(undoName,"Link Pattern Kit") && val(P_LEVEL) == 112 && [superMade isEqual:saveSuper()], "link-only change");
   NSData *linked = saveSuper();
   CHECK(P->activate(P,44100,1,256) && P->start_processing(P), "playback");
   process(NULL, 0, false);
   CHECK(val(P_LEVEL) == 112, "assigning the playing pattern before processing dropped edits");
   restoreSuper(before);
   CHECK(sxChoice(choices(0),-1).state && val(P_LEVEL) == 112, "link undo");
   restoreSuper(linked);
   CHECK(sxChoice(choices(0),0).state && val(P_LEVEL) == 112, "link redo");
   /* Copy A01 with only a link. The hardware file of B01 should name
    * its new kit. The previous missing link must be gone. */
   click(777,245);
   sxFrame(16);
   click(811,245);
   CHECK(sxChoice(choices(16),0).state && !sxChoice(shown,5), "paste did not carry link");
   sxPlay(16);
   CHECK(val(P_LEVEL) == 22 && sxChoice(choices(16),0).state, "linked playback");
   uint8_t b[MX_PATTERN_SIZE];
   NSUInteger at = 0;
   bulkRead([V valueForKey:@"patternSysex"], &at, MX_PATTERN, 16, b);
   CHECK(b[XP_KIT] == 0, "kit absent from pattern export");
   choose(16,127);
   click(845,245);
   CHECK(sxChoice(choices(16),127).state && val(P_LEVEL) == 22, "clear discarded the link or changed the sound");
   sxPlay(0);
   sxPlay(16);
   CHECK(val(P_LEVEL) == 79, "next selection at kit 128");
   choose(16,-1);
   CHECK(!strcmp(undoName,"Unlink Pattern Kit") && sxChoice(choices(16),-1).state, "unlink");
   sxPlay(0);
   sxPlay(16);
   CHECK(val(P_LEVEL) == 22, "unlinked pattern changed the kit");
   /* A copy of one track must not replace the other pattern's link. */
   sxReceive(sxPattern(2, 127, 43));
   setp(OWN+SU_PAT_LINK,0);
   sxFrame(2);
   click(777,245);
   sxFrame(16);
   click(811,245);
   CHECK(sxChoice(choices(16),-1).state && atomic_load(&ui_of()->pat[16].pitch[0]) == 43, "per-track paste");
   setp(OWN+SU_PAT_LINK,1);
   sxFrame(17);
   click(811,245);
   CHECK(sxChoice(choices(17),-1).state && atomic_load(&ui_of()->pat[17].pitch[0]) == 43, "stale whole-pattern paste");
   setp(OWN+SU_PAT_LINK,0);
   setp(OWN+SU_EDIT,1);
   sxRefresh();
   sxPlay(2);
   CHECK(val(P_LEVEL) == 22, "track 2 took the kit");
   setp(OWN+SU_EDIT,0);
   sxRefresh();
   sxPlay(2);
   CHECK(val(P_LEVEL) == 79, "track 1 did not recall kit 128");
   sxFrame(127);
   setp(P_LEVEL, 95);
   NSData *working = saveSuper();
   recalled = working;    /* both editor widths are now known and retained on undo */
   undoSteps = 0;
   choose(127,-2);
   answer = 129;
   choose(127,-2);
   CHECK(!undoSteps && [working isEqual:saveSuper()], "cancel or invalid save mutated memory");
   answer = 64;
   choose(127,-2);
   CHECK(undoSteps == 1 && !strcmp(undoName,"Save Kit and Link Pattern") && sxChoice(choices(127),63).state, "save and link");
   NSData *saved = saveSuper();
   restoreSuper(working);
   CHECK(!sxChoice(choices(127),63), "save and link undo");
   restoreSuper(saved);
   CHECK(sxChoice(choices(127),63).state && sxKit(@"loadKitNumber:",64) && val(P_LEVEL) == 95, "save and link redo");
   sxRefresh();
   answer = -1;
   choose(127,-2);
   CHECK([working isEqual:saveSuper()], "stale save dialog replaced recalled state");
   P->stop_processing(P);
   P->deactivate(P);
   method_setImplementation(ask, wasAsk);
   method_setImplementation(menu, wasMenu);
   closeSuper(g);
}

static void testCompatibility(const clap_plugin_factory_t *f, const char *home) {
   const clap_plugin_gui_t *g = openSuper(f);
   enum { OWN = 6*256 };
   FilePanel *save = [FilePanel new];
   NSURL *url = [NSURL fileURLWithPath:[@(home) stringByAppendingPathComponent:@"review.syx"]];
   save.URL = url;
   Method sp = class_getClassMethod(NSSavePanel.class, @selector(savePanel));
   IMP wasSave = method_setImplementation(sp, imp_implementationWithBlock(^id(id cls){ (void)cls; return save; }));
   __block NSMenu *shown = nil;
   Method menu = class_getInstanceMethod(NSMenu.class, @selector(popUpMenuPositioningItem:atLocation:inView:));
   IMP wasMenu = method_setImplementation(menu, imp_implementationWithBlock(^BOOL(NSMenu *m, NSMenuItem *it, NSPoint o, NSView *v) {
      (void)it; (void)o; (void)v;
      shown = m;
      return YES;
   }));
   void (^send)(NSString *) = ^(NSString *title) {
      shown = nil;
      click(1288, 12 + 53*5 + 29);
      sxClickItem(shown, title);
      sxRefresh();
   };
   __block NSString *report = nil;
   __block BOOL confirm = NO, change = NO;
   __block NSData *recall = nil;
   __block int reviews = 0, failed = 0, changed = 0;
   Method ask = class_getInstanceMethod(NSAlert.class, @selector(runModal));
   IMP wasAsk = method_setImplementation(ask, imp_implementationWithBlock(^NSModalResponse(NSAlert *alert) {
      if ([alert.messageText isEqual:@"Could not save the SysEx file"]) { ++failed; return NSAlertFirstButtonReturn; }
      if ([alert.messageText isEqual:@"SysEx file saved"]) { ++changed; return NSAlertFirstButtonReturn; }
      ++reviews;
      CHECK([alert.messageText isEqual:@"Review SysEx compatibility"] && [alert.buttons.firstObject.title isEqual:@"Cancel"] &&
            [alert.buttons.lastObject.title isEqual:@"Export Anyway"], "unexpected confirmation");
      NSTextView *view = [(NSScrollView *)alert.accessoryView documentView];
      CHECK(!view.editable && view.selectable && view.string.length, "compatibility details");
      report = [view.string copy];
      if ([report containsString:@"Swing changes"]) {
         [alert layout];
         [view.layoutManager ensureLayoutForTextContainer:view.textContainer];
         CHECK(NSMinY(view.visibleRect) < 1 && NSHeight(view.bounds) > NSHeight(view.visibleRect), "long warning does not start at the top");
         [view scrollRangeToVisible:NSMakeRange(report.length-1,1)];
         CHECK(NSMinY(view.visibleRect) > 0, "last export warning is unreachable");
      }
      if (change) setp(P_LEVEL, 49);
      if (recall) restoreSuper(recall);
      return confirm ? NSAlertSecondButtonReturn : NSAlertFirstButtonReturn;
   }));
   NSString *pattern = @"Export Pattern as SysEx…", *kit = @"Export Kit as SysEx…";
   /* Both limits exactly. Include a reserved LFO row and a MIDI row from
    * a dump, after the 60 written audio parameters. */
   CHECK(sxKit(@"saveKitNumber:",1), "save kit 1");
   uint8_t b[MX_PATTERN_SIZE];
   mx_pattern_clear(b);
   b[XP_KIT] = 0;
   b[XP_SLOTS+5*8+6] = 128;
   b[XP_SLOTS+5*8+7] = 128;
   memset(b + XP_LOCKS, 0xff, 128);
   b[XP_LOCKS + 64] = 87;
   b[XP_LOCKS - 1] = 2;
   NSMutableData *source = [NSMutableData data];
   sxAppend(source,MX_PATTERN,0,b);
   sxReceive(source);
   MtPattern *one = &ui_of()->pat[0];
   for (int id = 0; id < 56; ++id) atomic_store(&one->lock[0][id], 1);
   for (int n = 0; n < 192; ++n) atomic_store(&one->chord[n/5][n%5], (uint8_t)(60+n%5));
   setp(OWN+SU_EDIT,1);
   sxRefresh();
   MtPattern *two = &ui_of()->pat[0];
   CHECK(one != two, "second track");
   for (int id = 0; id < 4; ++id) atomic_store(&two->lock[1][id], 2);
   setp(OWN+SU_EDIT,0);
   sxRefresh();
   undoSteps = 0;
   send(pattern);
   NSData *limit = [NSData dataWithContentsOfURL:url];
   NSUInteger at = 0;
   bulkRead(limit, &at, MX_PATTERN, 0, b);
   CHECK(!reviews && !undoSteps && b[XP_LOCKS-1] == 62 && b[XP_LOCKS+61*64] == 87 && b[XP_CHORDS] == 192, "warned at the limit");
   setp(OWN+SU_PAT_LINK,0);   /* lengths and speeds can now differ */
   /* The 63rd row is a real audio parameter. The two imported rows
    * move to positions 64 and 65. The 193rd note is D4. */
   atomic_store(&two->lock[12][4], 13);
   atomic_store(&two->lock[12][5], 14);
   atomic_store(&two->lock[12][P_FILT], 17);
   atomic_store(&one->chord[38][2], 62);
   atomic_store(&two->length, 13);
   atomic_store(&two->speed, 1);
   setp(P_LEVEL, 114);
   NSData *overflow = saveSuper();
   send(pattern);
   CHECK(reviews == 1 && [report containsString:@"65 lock rows"] && [report containsString:@"FILT 1"] &&
      [report containsString:@"LFO3 8"] && [report containsString:@"(reserved)"] && [report containsString:@"MIDI 8"] &&
      [report containsString:@"193 extra chord notes"] && [report containsString:@"Track 1, step 39"] && [report containsString:@"D4"] &&
      [report containsString:@"T2 13 steps at 2X"] && [report containsString:@"unsaved edits"], "omissions: %s", report.UTF8String);
   CHECK(!undoSteps && [limit isEqual:[NSData dataWithContentsOfURL:url]] && [overflow isEqual:saveSuper()], "Cancel changed file or project");
   confirm = YES;
   send(pattern);
   NSData *trimmed = [NSData dataWithContentsOfURL:url];
   at = 0;
   bulkRead(trimmed,&at,MX_PATTERN,0,b);
   CHECK(reviews == 2 && !undoSteps && [trimmed isEqual:[V valueForKey:@"patternSysex"]] && [overflow isEqual:saveSuper()] &&
         b[XP_SLOTS+8] == 63 && !b[XP_SLOTS+10] && !b[XP_SLOTS+46] && !b[XP_SLOTS+47] &&
         b[XP_CHORDS] == 192 && b[XP_LENGTH] == 16 && !b[XP_SPEED], "review vs file");
   /* Wave data and Super-only settings. Force a write failure as well as a
    * parameter change during the compatibility review. */
   setp(OWN+SU_MACHINE,19);    /* DDRW */
   sxRefresh();
   setp(0,10);
   sxReceive(waveFile());
   NSData *wave = saveSuper();
   undoSteps = 0;
   confirm = NO;
   send(kit);
   CHECK(reviews == 3 && [report containsString:@"user slot 06"] && [report containsString:@"Export User Waveforms"] &&
         ![report containsString:@"lock rows"] && !undoSteps && [wave isEqual:saveSuper()] && [trimmed isEqual:[NSData dataWithContentsOfURL:url]], "kit cancel");
   confirm = YES;
   save.URL = [url URLByAppendingPathComponent:@"missing.syx"];    /* url is an existing regular file */
   send(kit);
   CHECK(failed == 1 && !undoSteps && [wave isEqual:saveSuper()], "failed save stored a kit");
   save.URL = url;
   change = YES;
   send(kit);
   at = 0;
   bulkRead([NSData dataWithContentsOfURL:url],&at,MX_KIT,0,b);
   CHECK(changed == 1 && !undoSteps && val(P_LEVEL) == 49 && b[XK_LEVEL] == 114, "changed playing kit replaced the reviewed file");
   change = NO;
   send(kit);
   CHECK(undoSteps == 1 && !strcmp(undoName,"Save Kit"), "successful kit save");
   click(200,7);
   sxClickItem(shown, @"Extended Ranges (experimental)");
   sxRefresh();
   setp(2048 + OWN + SU_SWING, 0);   /* 20% in Extended, 50% in Normal */
   atomic_store(&ui_of()->pat[0].speed, 5);
   confirm = NO;
   send(pattern);
   CHECK([report containsString:@"Extended Ranges"] && [report containsString:@"1/4X"] && [report containsString:@"Swing changes from 20% to 50%"], "extended: %s", report.UTF8String);
   confirm = YES;
   NSData *oldFile = [NSData dataWithContentsOfURL:url];
   recall = wave;
   send(pattern);
   CHECK([wave isEqual:saveSuper()] && [oldFile isEqual:[NSData dataWithContentsOfURL:url]], "stale review wrote a file");
   confirm = NO;
   recall = nil;
   sxReceive(waveAt(63,"LAST",1));
   setp(P_SYN,0);
   setp(P_SYN+2,0);
   atomic_store(&ui_of()->pat[0].lock[0][0], 127);
   CHECK(sxKit(@"saveKitNumber:",1), "save DDRW kit");
   send(pattern);
   CHECK([report containsString:@"user slot 64"], "DDRW lock missing from user wave list");
   setp(OWN+SU_MACHINE,20);    /* DENS */
   sxRefresh();
   setp(P_SYN+3,10);
   send(kit);
   CHECK([report containsString:@"user slot 06"], "DENS missing from user wave list");
   const int previous = reviews;
   setp(OWN+SU_MACHINE,0);
   sxRefresh();
   send(kit);
   CHECK(reviews == previous, "unrelated user waves in a sine kit warning");
   method_setImplementation(ask, wasAsk);
   method_setImplementation(menu, wasMenu);
   method_setImplementation(sp, wasSave);
   closeSuper(g);
}
