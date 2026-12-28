/* SysEx file review for Mono Super. Included by mono_track_gui.m.
 * SPDX-License-Identifier: GPL-3.0-only */

static NSString *sxSlot(int kind, int k) {
   return kind == MT_IN_PATTERN ? patternTitle(k) : [NSString stringWithFormat:@"%02d", k+1];
}

static NSTextField *sxLabel(NSRect frame, BOOL strong) {
   NSTextField *v = [NSTextField labelWithString:@""];
   v.frame = frame;
   v.lineBreakMode = NSLineBreakByTruncatingTail;
   v.font = [NSFont systemFontOfSize:12 weight:strong ? NSFontWeightSemibold : NSFontWeightRegular];
   return v;
}

/* Source and destination numbers belong to different banks. Always keep
 * selections on the source, including while the other tabs are visible. */
@interface MTImportView : NSView <NSTableViewDataSource, NSTableViewDelegate>
- (instancetype)initWithFile:(MtImport *)file action:(NSButton *)action;
- (int)apply:(const clap_plugin_t *)plugin;
@end

@implementation MTImportView {
   MtImport *_file;
   MtImportMap _map;
   int _group, _rows[UI_PATTERNS];
   NSSegmentedControl *_tabs;
   NSButton *_linked, *_play, *_all, *_none;
   __weak NSButton *_action;
   NSPopUpButton *_place;
   NSTableView *_table;
   NSTextField *_summary, *_notice;
   BOOL _valid;
}
- (void)dealloc { free(_file); }

- (NSButton *)button:(NSString *)title x:(CGFloat)x y:(CGFloat)y width:(CGFloat)w tag:(int)tag {
   NSButton *btn = [NSButton buttonWithTitle:title target:self action:@selector(selectGroup:)];
   btn.frame = NSMakeRect(x,y,w,26);
   btn.tag = tag;
   btn.controlSize = NSControlSizeSmall;
   [self addSubview:btn];
   return btn;
}
- (instancetype)initWithFile:(MtImport *)file action:(NSButton *)action {
   if (!(self = [super initWithFrame:NSMakeRect(0,0,622,392)])) { free(file); return nil; }
   _file = file;
   _action = action;
   _tabs = [NSSegmentedControl segmentedControlWithLabels:@[@"Kits", @"Patterns", @"Waves"]
                               trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeGroup:)];
   _tabs.frame = NSMakeRect(0,362,406,26);
   _tabs.font = [NSFont systemFontOfSize:12];
   for (int g = 0; g < MT_IN_KINDS; ++g) {
      [_tabs setWidth:g == MT_IN_PATTERN ? 146 : 122 forSegment:g];
      [_tabs setEnabled:file->count[g] > 0 forSegment:g];
   }
   [self addSubview:_tabs];
   [self button:@"Select all" x:418 y:361 width:94 tag:1].toolTip = @"Select all items in the file";
   [self button:@"Deselect all" x:518 y:361 width:104 tag:0].toolTip = @"Clear the selection in all three tabs";
   NSScrollView *scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0,129,622,222)];
   scroll.hasVerticalScroller = YES;
   scroll.borderType = NSBezelBorder;
   _table = [[NSTableView alloc] initWithFrame:scroll.contentView.bounds];
   _table.usesAlternatingRowBackgroundColors = YES;
   _table.allowsColumnReordering = NO;
   _table.allowsColumnResizing = NO;
   _table.allowsMultipleSelection = YES;
   _table.rowHeight = 23;
   _table.intercellSpacing = NSMakeSize(4,1);
   _table.columnAutoresizingStyle = NSTableViewLastColumnOnlyAutoresizingStyle;
   if (@available(macOS 11.0, *)) _table.style = NSTableViewStylePlain;
   const CGFloat widths[] = {39, 68, 184, 114, 180};
   int j = 0;
   for (NSString *title in @[@"Use", @"Source", @"Contents", @"Destination", @"Result"]) {
      NSTableColumn *col = [[NSTableColumn alloc] initWithIdentifier:title];
      col.title = title;
      col.width = widths[j++];
      [_table addTableColumn:col];
   }
   _table.dataSource = self;
   _table.delegate = self;
   scroll.documentView = _table;
   [self addSubview:scroll];
   _all = [self button:@"All" x:0 y:95 width:112 tag:3];
   _none = [self button:@"None" x:118 y:95 width:112 tag:2];
   _place = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(410,96,212,25) pullsDown:YES];
   _place.accessibilityLabel = @"Place selected items";
   [self addSubview:_place];
   _linked = [NSButton checkboxWithTitle:@"Include linked kits" target:self action:@selector(toggleLinks:)];
   _linked.state = NSControlStateValueOn;
   _linked.frame = NSMakeRect(1,70,200,21);
   _linked.toolTip = @"Include each selected pattern’s kit once. Moving a selected kit also updates its imported links.";
   _linked.enabled = file->count[MT_IN_KIT] && file->count[MT_IN_PATTERN];
   [self addSubview:_linked];
   _play = [NSButton checkboxWithTitle:@"" target:self action:@selector(toggleLoad:)];
   _play.state = NSControlStateValueOn;
   _play.frame = NSMakeRect(205,70,415,21);
   [self addSubview:_play];
   _summary = sxLabel(NSMakeRect(2,42,618,20), YES);
   _notice = [NSTextField wrappingLabelWithString:@""];
   _notice.font = [NSFont systemFontOfSize:11.5];
   _notice.textColor = NSColor.secondaryLabelColor;
   _notice.frame = NSMakeRect(2,0,618,40);
   [self addSubview:_summary];
   [self addSubview:_notice];
   _tabs.selectedSegment = file->count[MT_IN_PATTERN] ? MT_IN_PATTERN : file->count[MT_IN_KIT] ? MT_IN_KIT : MT_IN_WAVE;
   [self changeGroup:_tabs];
   return self;
}
- (BOOL)included:(int)k {
   return _file->item[_group][k].selected || (_group == MT_IN_KIT && _map.needed[k]);
}
- (void)changeGroup:(NSSegmentedControl *)sender {
   _group = (int)sender.selectedSegment;
   int n = 0;
   for (int k = 0; k < UI_PATTERNS; ++k)
      if (_file->item[_group][k].version) _rows[n++] = k;
   [_table deselectAll:nil];
   [self refreshPlan];
   if (n) [_table scrollRowToVisible:0];
}
- (void)selectGroup:(NSButton *)button {
   const BOOL select = button.tag & 1;
   if (button.tag < 2) {
      for (int g = 0; g < MT_IN_KINDS; ++g)
         for (int k = 0; k < UI_PATTERNS; ++k) if (_file->item[g][k].version) _file->item[g][k].selected = select;
   } else {
      const BOOL range = _table.numberOfSelectedRows > 1;
      for (int i = 0; i < _file->count[_group]; ++i)
         if (!range || [_table isRowSelected:i]) _file->item[_group][_rows[i]].selected = select;
   }
   [self refreshPlan];
}
- (void)toggleLinks:(NSButton *)button {
   _file->include_kits = button.state == NSControlStateValueOn;
   [self refreshPlan];
}
- (void)toggleLoad:(NSButton *)button { (void)button; [self refreshPlan]; }
- (void)toggleItem:(NSButton *)button {
   _file->item[_group][button.tag].selected = button.state == NSControlStateValueOn;
   [self refreshPlan];
}
- (void)destination:(NSPopUpButton *)sender {
   _file->item[_group][sender.tag].dest = (int)sender.indexOfSelectedItem;
   [self refreshPlan];
}
- (BOOL)available:(int)k {
   return !_file->occupied[_group][k] && (_group != MT_IN_KIT || !_map.referenced[k]);
}
/* Place checked items in source order. Never wrap past H16 / kit 128. */
- (void)place:(NSMenuItem *)sender {
   const int first = (int)sender.tag;
   if (first < -2 || _group == MT_IN_WAVE) return;
   int next = first < 0 ? 0 : first;
   int dst[UI_PATTERNS];
   for (int i = 0; i < _file->count[_group]; ++i) {
      const int k = _rows[i];
      if (![self included:k]) continue;
      if (first == -1) while (next < UI_PATTERNS && ![self available:next]) ++next;
      if (next >= UI_PATTERNS) { NSBeep(); return; }
      dst[k] = first == -2 ? k : next++;
   }
   for (int i = 0; i < _file->count[_group]; ++i) {
      const int k = _rows[i];
      if ([self included:k]) _file->item[_group][k].dest = dst[k];
   }
   [self refreshPlan];
}

- (void)selectionTitles {
   const BOOL multi = _table.numberOfSelectedRows > 1;
   NSString *noun = multi ? @"highlighted" : @[@"kits", @"patterns", @"waves"][_group];
   _all.title = [@"Use " stringByAppendingString:noun];
   _none.title = [@"Skip " stringByAppendingString:noun];
}
- (void)tableViewSelectionDidChange:(NSNotification *)n { (void)n; [self selectionTitles]; }
- (void)refreshPlan {
   _valid = mt_ui_import_map(_file, &_map);
   _action.enabled = _valid;
   for (int g = 0; g < MT_IN_KINDS; ++g) {
      NSString *name = @[@"Kits", @"Patterns", @"Waves"][g];
      BOOL conflict = NO;
      for (int i = 0; i < UI_PATTERNS; ++i) if (_map.conflict[g][i]) { conflict = YES; break; }
      [_tabs setLabel:[NSString stringWithFormat:@"%@  %d/%d%@", name, _map.count[g], _file->count[g], conflict ? @" !" : @""] forSegment:g];
   }
   [self selectionTitles];
   _place.hidden = _group == MT_IN_WAVE;
   _place.enabled = _map.count[_group] > 0;
   if (!_place.hidden) {
      [_place removeAllItems];
      _place.autoenablesItems = NO;
      [_place addItemsWithTitles:@[_group == MT_IN_PATTERN ? @"Place selected patterns" : @"Place selected kits",
                                  @"Original slots", @"First available slots"]];
      int available = 0;
      for (int k = 0; k < UI_PATTERNS; ++k) if ([self available:k]) ++available;
      [_place itemAtIndex:2].enabled = available >= _map.count[_group];
      [_place itemAtIndex:2].toolTip = _group == MT_IN_KIT ? @"Skip saved kits, the playing kit and numbers used by other patterns." : @"Skip occupied patterns.";
      for (int k = 0; k + _map.count[_group] <= UI_PATTERNS && k < UI_PATTERNS; ++k)
         [_place addItemWithTitle:[@"Start at " stringByAppendingString:sxSlot(_group,k)]];
      for (int i = 1; i < _place.numberOfItems; ++i) {
         NSMenuItem *item = [_place itemAtIndex:i];
         item.tag = i-3;    /* -2 original, -1 first available, 0 to 127 start slot */
         item.target = self;
         item.action = @selector(place:);
      }
   }
   _play.enabled = _valid && _map.load >= 0;
   _play.hidden = !_play.enabled;
   _play.title = _play.enabled ? [NSString stringWithFormat:@"Load kit %02d after import (replaces unsaved edits)", _map.load+1] : @"";
   _summary.textColor = _valid ? NSColor.labelColor : NSColor.systemOrangeColor;
   if (!_map.total) _summary.stringValue = @"Select at least one item to import.";
   else if (_map.collision >= 0) _summary.stringValue = [NSString stringWithFormat:
      @"A pattern needs kit %02d. Move kit %02d to another slot or skip it.", _map.collision+1, _map.source[MT_IN_KIT][_map.collision]+1];
   else if (!_valid) _summary.stringValue = @"Conflicting slots. Change the marked destinations or skip the conflicting items.";
   else _summary.stringValue = [NSString stringWithFormat:@"%d selected    ·    %d replacing existing %@    ·    %d missing kit %@",
                                _map.total, _map.replacements, _map.replacements == 1 ? @"slot" : @"slots",
                                _map.unresolved, _map.unresolved == 1 ? @"link" : @"links"];
   NSMutableArray *notes = [NSMutableArray array];
   if (_valid && _map.source[MT_IN_KIT][_file->playing] >= 0 && (!_play.enabled || !_play.state))
      [notes addObject:@"Your sound stays live. Saving or exporting it will overwrite the imported kit in its slot."];
   if (_file->repeats) [notes addObject:[NSString stringWithFormat:@"Ignored %d earlier %@. The last valid dump wins.",_file->repeats, _file->repeats == 1 ? @"duplicate" : @"duplicates"]];
   if (_file->skipped) [notes addObject:[NSString stringWithFormat:@"Skipped %d unsupported or damaged %@.",_file->skipped, _file->skipped == 1 ? @"message" : @"messages"]];
   if (_file->partial) [notes addObject:@"Short dumps update part of a slot."];
   if (_map.affected) [notes addObject:[NSString stringWithFormat:@"%d other %@ these kit slots.",_map.affected, _map.affected == 1 ? @"pattern uses" : @"patterns use"]];
   if (_valid && _map.unresolved) [notes addObject:@"Missing kits keep their link numbers."];
   if (_group == MT_IN_WAVE) [notes addObject:@"Waves use their original slots. Use DigiPRO Manager to move them."];
   else if (!notes.count) [notes addObject:@"Select a range with Shift. Moving a kit updates its links in imported patterns only."];
   _notice.stringValue = [notes componentsJoinedByString:@" "];
   _notice.toolTip = _notice.stringValue;
   [_table reloadData];
}
- (NSInteger)numberOfRowsInTableView:(NSTableView *)table { (void)table; return _file->count[_group]; }
- (NSView *)tableView:(NSTableView *)table viewForTableColumn:(NSTableColumn *)col row:(NSInteger)row {
   const int k = _rows[row];
   const MtImportItem *r = &_file->item[_group][k];
   const int dest = r->dest;
   const BOOL included = [self included:k];
   const BOOL replace = _file->occupied[_group][dest];
   const BOOL needed = _group == MT_IN_KIT && _map.needed[k];
   NSString *code = sxSlot(_group, k);
   NSString *ident = col.identifier;
   if ([ident isEqual:@"Use"]) {
      NSButton *btn = [table makeViewWithIdentifier:ident owner:self];
      if (!btn) {
         btn = [NSButton checkboxWithTitle:@"" target:self action:@selector(toggleItem:)];
         btn.identifier = ident;
      }
      btn.tag = k;
      btn.state = included ? NSControlStateValueOn : NSControlStateValueOff;
      btn.enabled = !needed;
      btn.toolTip = needed ? @"Included by a pattern. Turn off Include linked kits to skip this kit." : nil;
      btn.accessibilityLabel = [@"Include " stringByAppendingString:code];
      return btn;
   }
   if (_group != MT_IN_WAVE && [ident isEqual:@"Destination"]) {
      NSString *reuse = _group == MT_IN_PATTERN ? @"ToPattern" : @"ToKit";
      NSPopUpButton *box = [table makeViewWithIdentifier:reuse owner:self];
      if (!box) {
         box = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
         box.controlSize = NSControlSizeSmall;
         box.identifier = reuse;
         box.target = self;
         box.action = @selector(destination:);
         for (int i = 0; i < UI_PATTERNS; ++i) {
            NSString *slot = sxSlot(_group,i);
            [box addItemWithTitle:_file->occupied[_group][i] ? [slot stringByAppendingString:@"   •"] : slot];
         }
      }
      box.tag = k;
      box.enabled = included;
      box.toolTip = @"A dot marks an occupied destination.";
      box.accessibilityLabel = [@"Destination for " stringByAppendingString:code];
      [box selectItemAtIndex:dest];
      return box;
   }
   NSString *reuse = [ident stringByAppendingString:@"Label"];
   NSTableCellView *cell = [table makeViewWithIdentifier:reuse owner:self];
   if (!cell) {
      cell = [[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,col.width,table.rowHeight)];
      cell.identifier = reuse;
      NSTextField *field = sxLabel(NSMakeRect(0,4,col.width,15), [ident isEqual:@"Source"]);
      field.cell.usesSingleLineMode = YES;
      field.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin | NSViewMaxYMargin;
      [cell addSubview:field];
      cell.textField = field;
   }
   NSTextField *label = cell.textField;
   label.textColor = included ? NSColor.labelColor : NSColor.secondaryLabelColor;
   NSString *value = code;
   if ([ident isEqual:@"Contents"]) {
      if (_group == MT_IN_PATTERN) {
         NSString *kit = r->kit < 0 ? @"No link" : [NSString stringWithFormat:@"Kit %02d",r->kit+1];
         if (r->keep_link) kit = _map.link[k] < 0 ? @"Keep link" : [NSString stringWithFormat:@"Keep kit %02d", _map.link[k]+1];
         else if (included && _map.link[k] >= 0 && _map.link[k] != r->kit)
            kit = [kit stringByAppendingFormat:@" → %02d", _map.link[k]+1];
         NSString *length = r->steps ? [NSString stringWithFormat:@"%d steps",r->steps] : @"Partial";
         value = [NSString stringWithFormat:@"%@   ·   %@", length, kit];
         if (r->version < 6) value = [value stringByAppendingFormat:@"   v%d", r->version];
      } else value = r->name[0] ? @(r->name) : @"Untitled";
   } else if ([ident isEqual:@"Result"]) {
      if (!included) value = @"Skipped";
      else if (_map.conflict[_group][k]) { value = @"Slot conflict"; label.textColor = NSColor.systemRedColor; }
      else {
         value = replace ? @"Replace" : @"Free slot";
         if (replace) label.textColor = NSColor.systemOrangeColor;
         if (_group == MT_IN_PATTERN && _map.missing[k]) {
            value = [value stringByAppendingString:@"  ·  Kit missing"];
            label.textColor = NSColor.systemOrangeColor;
         } else if (_group == MT_IN_PATTERN && _map.existing[k])
            value = [value stringByAppendingString:@"  ·  Uses saved kit"];
         else if (_group == MT_IN_KIT && replace && _file->kit_name[dest][0])
            value = [value stringByAppendingFormat:@" %@", @(_file->kit_name[dest])];
         else if (needed) value = [value stringByAppendingString:@"  ·  Linked"];
         else if (_group == MT_IN_PATTERN && dest == _file->current) value = [value stringByAppendingString:@"  ·  Playing"];
      }
   }
   label.stringValue = value;
   label.toolTip = value;
   return cell;
}
- (int)apply:(const clap_plugin_t *)plugin {
   return _valid ? mt_ui_import_apply(plugin, _file, _play.enabled && _play.state == NSControlStateValueOn) : 0;
}
@end

/* List the omissions in hardware traversal order. Rows are counted even
 * when they belong to the preserved MIDI page or reserve an empty row. */
static NSString *sxNumbers(uint64_t mask) {
   NSMutableArray *out = [NSMutableArray array];
   for (int i = 0; i < 64; ++i) if ((mask >> i) & 1)
      [out addObject:[NSString stringWithFormat:@"%02d", i+1]];
   return [out componentsJoinedByString:@", "];
}
static void sxDroppedLocks(NSMutableString *text, const MtPatternReport *r) {
   if (r->locks <= MT_SX_LOCKS) return;
   [text appendFormat:@"• %d lock rows. The file keeps the first %d and omits the following rows.\n", r->locks, MT_SX_LOCKS];
   NSArray *pages = @[@"SYN", @"AMP", @"FILT", @"EFX", @"LFO1", @"LFO2", @"LFO3", @"MIDI"];
   for (int t = 0; t < SU_TRACKS; ++t) if (r->dropped[t]) {
      NSMutableArray *lost = [NSMutableArray array];
      for (int id = 0; id < 64; ++id) if (r->dropped[t] >> id & 1) {
         const char *label = mt_ui_export_label(r->machine[t], id);
         [lost addObject:[NSString stringWithFormat:@"%@ %d%s%s%@", pages[id/8], id%8+1, *label ? " " : "", label,
                           r->reserved[t] >> id & 1 ? @" (reserved)" : @""]];
      }
      [text appendFormat:@"   Track %d   %@\n", t+1, [lost componentsJoinedByString:@", "]];
   }
}
static void sxDroppedChords(NSMutableString *text, const MtPatternReport *r) {
   if (r->notes <= MT_SX_CHORDS) return;
   [text appendFormat:@"• %d extra chord notes. The file keeps the first %d and omits these notes.\n", r->notes, MT_SX_CHORDS];
   int last = -1;
   for (int i = 0; i < r->notes-MT_SX_CHORDS; ++i) {
      const int e = r->omitted[i], where = e & 511, note = e >> 9;
      if (where != last) {
         [text appendFormat:@"%@   Track %d, step %02d  ", last < 0 ? @"" : @"\n", (where >> 6)+1, (where & 63)+1];
         last = where;
      }
      [text appendFormat:@" %s%d", kNotes[note%12], note/12-1];
   }
   [text appendString:@"\n"];
}
static void sxTiming(NSMutableString *text, const MtPatternReport *r) {
   const int speed = (unsigned)r->speed[0] > 3 ? 0 : r->speed[0];
   NSMutableArray *changed = [NSMutableArray array];
   for (int t = 0; t < SU_TRACKS; ++t)
      if (r->speed[t] != speed || r->length[t] != r->length[0])
         [changed addObject:[NSString stringWithFormat:@"T%d %d steps at %s", t+1, r->length[t],
                      (unsigned)r->speed[t] < 6 ? kSpeed[r->speed[t]] : "?"]];
   if (changed.count)
      [text appendFormat:@"• All tracks will use %d steps at %s. This changes %@.\n",
            r->length[0], kSpeed[speed], [changed componentsJoinedByString:@", "]];
   if (r->rhythm) [text appendFormat:@"• ARP steps after 16 are omitted on tracks %@.\n", sxNumbers(r->rhythm)];
   if (r->used && r->swing != r->file_swing)
      [text appendFormat:@"• Swing changes from %d%% to %d%% in Normal.\n", r->swing, r->file_swing];
   for (int t = 0; t < SU_TRACKS; ++t) {
      if (r->arp_len[t] != r->file_len[t])
         [text appendFormat:@"• T%d ARP length changes from %d to %d steps in Normal.\n", t+1, r->arp_len[t], r->file_len[t]];
      if (r->arp_speed[t] != r->file_speed[t])
         [text appendFormat:@"• T%d ARP speed changes from %d to %d clocks in Normal.\n", t+1, r->arp_speed[t], r->file_speed[t]];
   }
}
static NSString *sxReport(const MtExport *v) {
   NSMutableString *text = [NSMutableString string];
   if (v->extended) {
      [text appendString:@"Extended Ranges\nThe file saves knob and lock positions. It leaves out the range switch and the other set of controls. Normal and a Monomachine can sound different.\n"];
      if (v->tracking) [text appendFormat:@"Filter tracking amounts are omitted on tracks %@.\n", sxNumbers(v->tracking)];
      [text appendString:@"\n"];
   }
   if (v->has_digipro) {
      [text appendString:@"DigiPRO user waveforms\n"];
      if (v->used_waves) [text appendFormat:@"Kits or locks select user %@ %@. ",
                     (v->used_waves & (v->used_waves-1)) ? @"slots" : @"slot", sxNumbers(v->used_waves)];
      else [text appendString:@"DDRW or DENS can reach user slots through modulation. "];
      [text appendString:@"Use Export User Waveforms as SysEx to copy the bank separately.\n\n"];
   }
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const MtPatternReport *r = &v->pattern[k];
      if (!r->included) continue;
      @autoreleasepool {
         NSMutableString *details = [NSMutableString string];
         sxDroppedLocks(details, r);
         sxDroppedChords(details, r);
         sxTiming(details, r);
         if (r->unlinked && r->used)
            [details appendFormat:@"• No kit link. The file assigns the playing kit %02d.\n", r->kit+1];
         if (r->missing)
            [details appendFormat:@"• Kit %02d has no stored sound. %@\n", r->kit+1, v->with_kits ?
               @"The file includes a default kit at that number." : @"The link stays in the file. Export a kit separately if needed."];
         if (r->unsaved)
            [details appendFormat:@"• Kit %02d has unsaved edits. A pattern file contains only the kit number.\n", r->kit+1];
         if (details.length) [text appendFormat:@"%@\n%@\n", patternTitle(k), details];
      }
   }
   return [text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}

static BOOL sxConfirm(NSString *report) {
   if (!report.length) return YES;
   NSAlert *ask = [NSAlert new];
   ask.messageText = @"Review SysEx compatibility";
   ask.informativeText = @"A Super project or preset keeps the complete sound. The SysEx file has these limits.";
   [ask addButtonWithTitle:@"Cancel"];
   [ask addButtonWithTitle:@"Export Anyway"];
   NSScrollView *scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0,0,510,232)];
   scroll.hasVerticalScroller = YES;
   scroll.borderType = NSBezelBorder;
   NSTextView *view = [[NSTextView alloc] initWithFrame:scroll.contentView.bounds];
   view.editable = NO;
   view.selectable = YES;
   view.verticallyResizable = YES;
   view.horizontallyResizable = NO;
   view.maxSize = NSMakeSize(CGFLOAT_MAX,CGFLOAT_MAX);
   view.autoresizingMask = NSViewWidthSizable;
   view.textContainerInset = NSMakeSize(7,8);
   view.textContainer.widthTracksTextView = YES;
   NSMutableAttributedString *body = [[NSMutableAttributedString alloc] initWithString:report attributes:
       @{NSFontAttributeName:[NSFont systemFontOfSize:13], NSForegroundColorAttributeName:NSColor.textColor}];
   NSFont *heading = [NSFont systemFontOfSize:13 weight:NSFontWeightSemibold];
   for (NSUInteger at = 0; at < report.length;) {
      NSRange line = [report lineRangeForRange:NSMakeRange(at,0)];
      [body addAttribute:NSFontAttributeName value:heading range:line];
      NSRange end = [report rangeOfString:@"\n\n" options:0 range:NSMakeRange(at,report.length-at)];
      if (end.location == NSNotFound) break;
      at = NSMaxRange(end);
   }
   [view.textStorage setAttributedString:body];
   view.accessibilityLabel = ask.messageText;
   scroll.documentView = view;
   ask.accessoryView = scroll;
   [view scrollRangeToVisible:NSMakeRange(0,0)];
   return [ask runModal] == NSAlertSecondButtonReturn;
}
