/* Included by gui_test.m. Exercise Super through the editor and its actual CLAP ports. */
static void followEditor(void) {
   P->on_main_thread(P);
   V = W.contentView.subviews.firstObject;
   pump();
}
static BOOL capturing(void) { return [[V valueForKey:@"_keys"] boolValue]; }
static void slash(BOOL repeat) {
   [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
      windowNumber:W.windowNumber context:nil characters:@"/" charactersIgnoringModifiers:@"/" isARepeat:repeat keyCode:44]];
   pump();
}
static void testCapture(const clap_plugin_factory_t *f, const char *dir) {
   const clap_plugin_gui_t *g = openSuper(f);
   enum { OWN = 6 * 256, KEY_1 = 18, KEY_2 = 19, KEY_3 = 20 };
   CHECK(P->activate(P, 44100, 1, 256) && P->start_processing(P), "capture playback");
   CHECK(capturing() && W.firstResponder == V, "initial capture");
   click(1344, 336);   /* the old shortcut beside the heading */
   CHECK(capturing(), "clicking the heading toggled capture");
   click(1280, 359);   /* the slash is part of the ON/OFF button */
   CHECK(!capturing() && W.firstResponder != V, "the keycap did not turn capture off");
   click(1280, 359);
   CHECK(capturing() && W.firstResponder == V, "the keycap did not turn capture on");
   CHECK(editorKey(44, NSEventModifierFlagCommand) && editorKey(44, NSEventModifierFlagOption) &&
         editorKey(44, NSEventModifierFlagControl) && editorKey(44, NSEventModifierFlagShift), "modified slash was taken");
   NSWindow *other = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000,-5000,100,100)
       styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
   other.releasedWhenClosed = NO;
   NSEvent *e = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
      windowNumber:other.windowNumber context:nil characters:@"/" charactersIgnoringModifiers:@"/" isARepeat:NO keyCode:44];
   CHECK([V performSelector:@selector(escape:) withObject:e] == e && capturing(), "other window's slash");
   [other close];
   dbl(kx(4, 5), ky(5) + 37);
   NSTextField *field = [V valueForKey:@"_field"];
   CHECK(field && editorKey(44, 0) && capturing(), "slash was taken from a rhythmic value");
   [(NSTextView *)field.currentEditor doCommandBySelector:@selector(cancelOperation:)];
   pump();
   /* Even if capture changes halfway through a press, letting go cannot make a trig. */
   key(NSEventTypeKeyDown, KEY_1);
   slash(NO);
   CHECK(!capturing() && W.firstResponder != V && ![[V valueForKey:@"_heldKey"] unsignedIntValue], "slash did not give up keys");
   slash(YES);
   CHECK(!capturing(), "repeat re-enabled capture");
   const clap_event_note_t sharp = {{sizeof sharp,61,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_NOTE_ON,CLAP_EVENT_IS_LIVE},-1,0,0,61,0.75};
   clap_event_note_t release = sharp;
   release.header.type = CLAP_EVENT_NOTE_OFF;
   const int history = undoSteps;
   process(&sharp.header, 0, false);
   process(&release.header, 0, false);
   slash(NO);
   slash(YES);
   key(NSEventTypeKeyUp, KEY_1);
   MtPattern *q = &ui_of()->pat[0];
   CHECK(capturing() && W.firstResponder == V && !atomic_load(&q->mask[UI_AMP]) && undoSteps == history,
         "keys, repeat, or learning wrote a step before placement");
   tap(KEY_1);
   CHECK(atomic_load(&q->mask[UI_AMP]) == 1 && atomic_load(&q->pitch[0]) == 61, "C#4 lost on re-enable");
   shot(dir, "capture_c_sharp");

   /* Track 3, host keyboard on channel 1, AUTO disabled. The note plays
    * its normal destination. Learn its pitch without editing the held list. */
   setp(OWN + SU_AUTO, 0);
   setp(OWN + SU_EDIT, 2);
   followEditor();
   q = &ui_of()->pat[0];
   const uint32_t count = atomic_load(&ui_of()->keys_count);
   const clap_event_midi_t note = {{sizeof note,43,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_MIDI,0},0,{0x90,73,100}};
   clap_event_midi_t midi = note;
   process(&note.header, 0, false);
   midi.data[2] = 0;
   process(&midi.header, 0, false);
   CHECK(atomic_load(&ui_of()->trig_pitch) == 60, "other track overwrote C4 with capture on");
   click(1250, 359);
   CHECK(!capturing(), "mouse off");
   process(&note.header, 0, false);
   midi.data[1] = 42;   /* note-on with velocity zero is a release */
   process(&midi.header, 0, false);
   midi.data[1] = 73;
   process(&midi.header, 0, false);
   process(&sharp.header, 0, false);
   process(&release.header, 0, false);
   CHECK(atomic_load(&ui_of()->keys_count) == count && !atomic_load(&q->mask[UI_AMP]), "learning rerouted notes");
   slash(NO);
   tap(KEY_2);
   CHECK(atomic_load(&q->mask[UI_AMP]) == 2 && atomic_load(&q->pitch[1]) == 61, "fixed channel, last key wins");

   /* An arpeggiator consumes the note before a voice hears it. Its
    * generated notes must never become the pitch for the next trig. */
   setp(OWN + SU_ARP + 2 * SU_ARP_PER + A_MODE, 1);
   setp(OWN + SU_TR_TRACK + 2, 76);
   followEditor();
   slash(NO);
   midi = note;
   midi.data[0] = 0x92;
   process(&midi.header, 0, false);
   for (int i = 0; i < 80; ++i) process(NULL, 0, false);
   midi.data[0] = 0x82;
   process(&midi.header, 0, false);
   click(1250, 359);
   tap(KEY_3);
   CHECK(atomic_load(&q->pitch[2]) == 73 && atomic_load(&q->pitch[1]) == 61, "ARP, transpose or note-off replaced the input pitch");
   slash(NO);
   CHECK(g->hide(P), "hide capture");
   process(&sharp.header, 0, false);
   process(&release.header, 0, false);
   CHECK(g->show(P) && !capturing() && atomic_load(&ui_of()->trig_pitch) == 73, "hidden editor learned a foreign key");
   process(&sharp.header, 0, false);
   process(&release.header, 0, false);
   slash(NO);
   CHECK(atomic_load(&ui_of()->trig_pitch) == 61, "show did not resume learning");
   P->stop_processing(P);
   P->deactivate(P);
   closeSuper(g);
}

static void typeDial(int k, NSString *input) {
   dbl(kx(0, k), ky(k) + 37);
   NSTextField *field = [V valueForKey:@"_field"];
   NSTextView *ed = (NSTextView *)field.currentEditor;
   CHECK(ed, "no field for SYN %d", k);
   if (input) {
      [ed selectAll:nil];
      [ed insertText:input replacementRange:ed.selectedRange];
   }
   [ed doCommandBySelector:@selector(insertNewline:)];
   flush();
   pump();
   CHECK(![V valueForKey:@"_field"], "SYN %d did not accept %s", k, input.UTF8String);
}
static void testSwitches(const clap_plugin_factory_t *f, const char *dir) {
   const clap_plugin_gui_t *g = openSuper(f);
   enum { OWN = 6 * 256 };
   const int machines[] = {1, 3, 15, 16, 17}, slots[] = {2, 6, 2, 2, 3};
   for (int wide = 0; wide < 2; ++wide) {
      const int lane = wide ? 2048 : 0;
      if (wide) [V performSelector:@selector(toggleExtended:) withObject:nil];
      natural = wide;
      for (int i = 0; i < 5; ++i) @autoreleasepool {
         const int k = slots[i], id = lane + k;
         const CGFloat x = kx(0,k), y = ky(k);
         const NSRect knob = NSMakeRect(x - 26, y - 25, 52, 73);
         setp(lane + OWN + SU_MACHINE, machines[i]);
         followEditor();
         setp(id, 0); pump();
         const uint64_t off = rectHash(knob);
         setp(id, 127); pump();
         const uint64_t on = rectHash(knob);
         CHECK(on != off, "machine %d, no visible change", machines[i]);
         /* Legacy, automated and factory values keep their original numbers.
          * Only two needle positions and two words are ever drawn. */
         for (int n = 0; n < 128; ++n) @autoreleasepool {
            setp(id, n);
            CHECK(val(id) == n && rectHash(knob) == (n < 64 ? off : on), "machine %d drew a third stop at %d", machines[i], n);
         }
         setp(id, 63.75);
         CHECK(rectHash(knob) == off, "early switch");
         atomic_store(&ui_of()->mod[k], 0.125);
         CHECK(rectHash(knob) == off, "small modulation moved OFF");
         atomic_store(&ui_of()->mod[k], 0.25);
         const uint64_t mod = rectHash(knob);
         atomic_store(&ui_of()->mod[k], 50);
         CHECK(mod != off && mod == rectHash(knob) && val(id) == 63.75, "modulation did not use the raw threshold");
         atomic_store(&ui_of()->mod[k], 0);
         atomic_store(&ui_of()->active[k], 64);
         const uint64_t active = rectHash(knob);
         atomic_store(&ui_of()->active[k], 96);
         CHECK(active != mod && active == rectHash(knob), "sounding lock at a third position");
         atomic_store(&ui_of()->active[k], -1);
         /* A pink LFO sweep over the threshold. Compare the nearest two
          * DSP words with a sweep between the extreme words. */
         setp(lane + P_LFO, 1);
         setp(lane + P_LFO + 1, k);
         setp(lane + P_LFO + 7, 42);
         const uint64_t route = ((uint64_t)(8 + k) << 49) | (1ull << 46);
         atomic_store(&ui_of()->lfo_motion[0], route | (0x3fffffull << 23) | 0x400000);
         pump();
         const uint64_t crossing = rectHash(knob);
         atomic_store(&ui_of()->lfo_motion[0], route | 0x7f0000);
         pump();
         CHECK(crossing == rectHash(knob), "LFO motion still continuous");
         atomic_store(&ui_of()->lfo_motion[0], 0);
         pump();
         CHECK(crossing != rectHash(knob), "LFO motion missing");
         setp(lane + P_LFO + 7, 0);
         setp(lane + P_LFO, 0);
         pump();
         setp(id, 96);
         typeDial(k, nil);
         CHECK(val(id) == 96, "opening a field rewrote the raw value");
         typeDial(k, @"off"); CHECK(val(id) == 0, "OFF");
         typeDial(k, @"ON"); CHECK(val(id) == 127, "ON");
         typeDial(k, @"63"); CHECK(val(id) == 0, "63 not OFF");
         typeDial(k, @"64"); CHECK(val(id) == 127, "64 not ON");
         dbl(x, y); flush();
         CHECK(val(id) == (i < 2 ? 0 : 127), "machine %d default stop %g", machines[i], val(id));
         setp(id, 0);
         begins = ends = values = 0;
         mouse(NSEventTypeLeftMouseDown, x, y, 0, 1);
         for (int j = 1; j <= 16; ++j) {
            mouse(NSEventTypeLeftMouseDragged, x, y - j, NSEventModifierFlagShift, 1);
            flush();
            CHECK(val(id) == (j < 4 ? 0 : 127), "fine drag, distance %d produced %g", j, val(id));
         }
         mouse(NSEventTypeLeftMouseDragged, x, y - 14, 0, 1);
         CHECK(val(id) == 127, "small reversal switched OFF");
         mouse(NSEventTypeLeftMouseDragged, x, y - 10, 0, 1);
         mouse(NSEventTypeLeftMouseUp, x, y - 10, 0, 1);
         flush();
         CHECK(val(id) == 0 && begins == 1 && ends == 1 && values == 2 && editedParam == id,
               "machine %d drag sent %d starts, %d values, %d ends", machines[i], begins, values, ends);
         scroll(x, y, 1, 0, 0, NO);
         CHECK(val(id) == 127, "one wheel notch");
         scroll(x, y, -3, 1, 0, YES);
         CHECK(val(id) == 127, "trackpad jitter");
         scroll(x, y, -5, 2, 0, YES);
         CHECK(val(id) == 0, "trackpad motion");
         scroll(x, y, 12, 0, 1, YES);
         CHECK(val(id) == 0, "momentum flipped switch");
         scroll(x, y, 0, 4, 0, YES);
         later(0.3); pump(); flush();
         setp(id, 96);
         right(padx(6), PADY);
         click(x,y);
         CHECK(heard(6,k) == 127, "machine %d lock click stored %d", machines[i], heard(6,k));
         click(x,y);
         CHECK(heard(6,k) == -1, "unlock click failed");
         right(padx(7), PADY);
         drag(x,y,12);
         CHECK(heard(6,k) == 0 && heard(7,k) == 0 && val(id) == 96, "two OFF locks");
         typeDial(k, @"74");
         CHECK(heard(6,k) == 127 && heard(7,k) == 127 && val(id) == 96, "two ON locks");
         if (!wide && i == 3) shot(dir, "binary_sid");
         click(x,y);
         CHECK(heard(6,k) == -1 && heard(7,k) == -1, "clear both locks");
         right(padx(6), PADY);
         right(padx(7), PADY);
         setp(lane + OWN + SU_MACHINE, machines[i] == 3 ? 2 : 5);
         followEditor();
         setp(id, 10.25);
         drag(x,y,-10); flush();
         CHECK(fabs(val(id) - 16.6) < 0.001, "continuous SYN %d stuck at %g", k, val(id));
      }
   }
   /* A press with REC running must lock the ON stop even before a turn. */
   setp(2048 + OWN + SU_MACHINE, 16);
   followEditor();
   setp(2048 + 2, 96);
   CHECK(P->activate(P,44100,1,256) && P->start_processing(P), "binary REC playback");
   process(NULL, 0, true); pump();
   click(1153,333);
   mouse(NSEventTypeLeftMouseDown, kx(0,2), ky(2), 0, 1);
   CHECK(atomic_load(&ui_of()->rec_hold) == (2 << 8 | 127), "press did not take ON");
   mouse(NSEventTypeLeftMouseDragged, kx(0,2), ky(2) + 8, 0, 1);
   CHECK(atomic_load(&ui_of()->rec_hold) == (2 << 8) && heard(atomic_load(&ui_of()->rec_step),2) == 0,
         "REC turn did not write OFF");
   mouse(NSEventTypeLeftMouseUp, kx(0,2), ky(2) + 8, 0, 1);
   CHECK(val(2048 + 2) == 96 && atomic_load(&ui_of()->rec_hold) == -1, "REC moved the kit");
   process(NULL, 0, false);
   P->stop_processing(P);
   P->deactivate(P);
   closeSuper(g);
}
