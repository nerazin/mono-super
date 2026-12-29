/* Mono Super editor for Win32 and X11. SPDX-License-Identifier: GPL-3.0-only */
static void ui_add(View *view, int kind, int ident, int section, Rect r, const char *label) {
   view->c[view->n++] = (Ctl){kind, ident, section, r, label};
}

static void ui_initWithPlugin(View *view, const clap_plugin_t * plugin, MtUi *ui) {
   view->p = plugin;
   view->ui = ui;
   view->params = plugin->get_extension(plugin, CLAP_EXT_PARAMS);
   for (int i = 0; i < NPARAM; ++i) view->params->get_info(plugin, (clap_id)i, &view->info[i]);
   view->dragCtl = view->dragId = view->scrollId = view->flashCtl = view->setup = view->hover = view->fieldCtl = view->pin = view->list = view->gridHover = view->ownDrag = view->ownScroll = view->laneDrag = -1;
   view->arpAt = view->arpHover = view->rhythmScroll = -1;
   view->track = mt_ui_track(plugin);
   const int page = mt_ui_scale_page(plugin);
   view->page = page <= ui_lastPage(view) ? page : 0;   /* a shorter track leaves the window's choice intact */
   if (view->track >= 0 && keepSetup >= 0 && seconds() - keepAt < 2) view->setup = keepSetup;
   keepSetup = -1;
   if (view->track >= 0 && *mt_ui_grid_cursor(view->p) >= 0) {
      view->setup = W_PAT;
      view->cursor = *mt_ui_grid_cursor(view->p);
   }
   view->keys = !mt_ui_keys_off(plugin);   /* on, unless DEFAULT kept it off in this instance */
   view->keySeen = atomic_load_explicit(&ui->keys_count, memory_order_acquire);

   for (int s = 0; s < 5; ++s) {
      const double x = 16 + 240 * s;
      /* SUPER: the machine's name is the button that picks it */
      if (s < 4) ui_add(view, s == 0 && view->track >= 0 ? C_MACHINE : C_TITLE, 0, s, rect(x, 12, 228, 30), s ? kSection[s] : mt_ui_machine_name(mt_ui_machine(plugin)));
      for (int k = 0; k < 8; ++k)
         ui_add(view, C_KNOB, s < 4 ? s * 8 + k : k, s, rect(x + 6 + (k % 4) * 54, 52 + (k / 4) * 106, 54, 104), NULL);
   }
   static const char *const tabs[3] = {"LFO1", "LFO2", "LFO3"};
   for (int l = 0; l < 3; ++l) ui_add(view, C_TAB, l, 4, rect(976 + 76 * l, 16, 76, 28), tabs[l]);

   ui_add(view, C_MENU, 0, 0, kMenuBox, NULL);

   const double rx = 1224, rw = 128;
   double ry = 12;
   const double rowH = 53;
   ui_add(view, C_SLIDER, P_LEVEL, 0, rect(rx, ry, rw, 44), "TRK LV"); ry += rowH;
   if (view->track < 0) {
      ui_add(view, C_SETUP, W_VEL, 0, rect(rx, ry, 62, 44), "VEL");   /* the first is titled ASSIGN for all */
      ui_add(view, C_SETUP, W_KEY, 0, rect(rx + 66, ry, 62, 44), "KEY");
   } else {   /* SUPER has the joystick's rows too, as the unit's ASSIGN window has its six sources */
      ui_add(view, C_SETUP, W_JOY, 0, rect(rx, ry, 40, 44), "JOY");
      ui_add(view, C_SETUP, W_VEL, 0, rect(rx + 44, ry, 40, 44), "VEL");
      ui_add(view, C_SETUP, W_KEY, 0, rect(rx + 88, ry, 40, 44), "KEY");
   }
   ry += rowH;
   ui_add(view, C_PATTERN, 0, 0, rect(rx, ry, rw, 44), "PATTERN"); ry += rowH;
   ui_add(view, C_SLIDER, P_BEND, 0, rect(rx, ry, rw, 44), "BEND"); ry += rowH;
   ui_add(view, C_SLIDER, P_MTUNE, 0, rect(rx, ry, rw, 44), "MAST TUN"); ry += rowH;
   if (view->track < 0) ui_add(view, C_SWITCH, P_POLY, 0, rect(rx, ry, rw, 44), "POLY");
   else ui_add(view, C_KIT, 0, 0, rect(rx, ry, rw, 44), "KIT");   /* SUPER: POLY and the six tracks are in the band below; here the kit and its memory */
   ry += rowH;
   ui_add(view, C_KEEP, 0, 0, rect(rx + rw - 52, ry + 17, 52, 24), "DEFAULT");   /* first: a click there is its own */
   ui_add(view, C_KEYS, 0, 0, rect(rx, ry, rw, 44), "KEYBOARD CAPTURE");

   for (int i = 0; i < 16; ++i) {
      const double cx = i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8);
      ui_add(view, C_PAD, i, 0, rect(cx - 24, kPadY, 48, 84), kPadKey[i]);
      ui_add(view, C_COPY, i, 0, rect(cx - 26, kPadY + 84, 25, 20), "CPY");
      ui_add(view, C_PASTE, i, 0, rect(cx + 1, kPadY + 84, 25, 20), "PST");
   }
   static const char *const lanes[3] = {"AMP", "FILT", "LFO"};   /* each a row of 16 cells, one over each pad */
   for (int k = 0; k < 3; ++k) ui_add(view, C_LANE, k, 0, rect(19, kLaneY + kLaneH * k, 888, kLaneH - 1), lanes[k]);
   if (view->track >= 0) {   /* SUPER: the lanes as the trigs, or as the slide and swing tracks, and the pattern's swing */
      ui_add(view, C_LANES, 0, 0, rect(936, 398, 54, 20), "TRIGS");
      ui_add(view, C_LANES, 1, 0, rect(994, 398, 96, 20), "SLIDE SWING");
      ui_add(view, C_OBOX, SU_SWING, 0, rect(1136, 398, 76, 20), NULL);
   }
   ui_add(view, C_SWITCH, P_TRIG_SYN, 1, rect(936, 294, 60, 26), "AMP");   /* SYN before 0.23.0: the machine with the AMP envelope, the unit's AMP trig */
   ui_add(view, C_SWITCH, P_TRIG_FILT, 1, rect(1000, 294, 60, 26), "FILT");
   ui_add(view, C_SWITCH, P_TRIG_LFO, 1, rect(1064, 294, 60, 26), "LFO");
   ui_add(view, C_SWITCH, P_LOCK_END, 1, rect(1136, 294, 76, 26), "NOTE ENDS");
   ui_add(view, C_CLEAR, 0, 0, rect(1136, 346, 76, 26), "CLR LOCKS");
   ui_add(view, C_REC, 0, 0, rect(1136, 324, 32, 18), "REC");
   ui_add(view, C_ERASE, 0, 0, rect(1171, 324, 41, 18), "ERASE");
   ui_add(view, C_LEN, 0, 0, rect(936, 346, 48, 26), "LEN");
   ui_add(view, C_SPEED, 0, 0, rect(988, 346, 38, 26), NULL);
   static const char *const pages[4] = {"1", "2", "3", "4"};
   for (int k = 0; k < 4; ++k) ui_add(view, C_PAGE, k, 0, rect(1030 + 24 * k, 346, 22, 26), pages[k]);
   ui_add(view, C_PCOPY, 0, 0, rect(994, 325, 30, 18), "CPY");
   ui_add(view, C_PPASTE, 0, 0, rect(1028, 325, 30, 18), "PST");
   ui_add(view, C_PLOCKS, 0, 0, rect(1062, 325, 62, 18), "PST LOCKS");
   /* the setup windows, as the unit's ASSIGN window lays out its tabs: rows 1 and 2 of PAGE DEST ADD; KEY TRK adds HPF and LPF */
   for (int w = 0; w < 2; ++w) {
      const Rect r = ui_setupRect(view, w);
      for (int k = 0; k < 6; ++k)
         ui_add(view, C_KNOB, P_ASSIGN + 6 * w + k, S_VEL + w, rect(r.origin.x + 8 + 54 * (k % 3), r.origin.y + 42 + 104 * (k / 3), 54, 104), NULL);
      ui_add(view, C_CLOSE, w, S_VEL + w, rect(maxX(r) - 28, r.origin.y + 4, 22, 22), NULL);
   }
   /* the patterns' grid: banks A-H down, 1-16 across, CPY and PST under it */
   const Rect pw = ui_setupRect(view, 2);
   ui_add(view, C_CLOSE, 2, S_PAT, rect(maxX(pw) - 28, pw.origin.y + 4, 22, 22), NULL);
   view->grid = view->n;
   ui_add(view, C_GRID, 0, S_PAT, rect(pw.origin.x + 8, pw.origin.y + 38, 22 + 16 * kCellW, 8 * kCellH), NULL);
   ui_add(view, C_GCOPY, 0, S_PAT, rect(pw.origin.x + 32, maxY(pw) - 30, 30, 18), "CPY");
   ui_add(view, C_GPASTE, 0, S_PAT, rect(pw.origin.x + 66, maxY(pw) - 30, 30, 18), "PST");
   if (view->track >= 0) ui_add(view, C_GCLEAR, 0, S_PAT, rect(pw.origin.x + 100, maxY(pw) - 30, 30, 18), "CLR");
   if (view->track >= 0) ui_add(view, C_GKIT, 0, S_PAT, rect(pw.origin.x + 156, maxY(pw) - 31, 136, 20), NULL);
   ui_add(view, C_PCHANGE, 0, S_PAT, rect(maxX(pw) - 106, maxY(pw) - 30, 54, 18), "AT END");   /* PATTERN CHANGE, named beside them */
   ui_add(view, C_PCHANGE, 1, S_PAT, rect(maxX(pw) - 48, maxY(pw) - 30, 40, 18), "NOW");
   const Rect key = ui_setupRect(view, 1);
   ui_add(view, C_SWITCH, P_HPKEY, S_KEY, rect(key.origin.x + 180, key.origin.y + 70, 64, 44), "HPF");
   ui_add(view, C_SWITCH, P_LPKEY, S_KEY, rect(key.origin.x + 180, key.origin.y + 174, 64, 44), "LPF");
   if (view->track >= 0) ui_addUnit(view);
   if (view->setup == W_PAT) ui_followPatterns(view);
   ui_followRoutes(view);
   view->dirty = true;
}
/* Mono Super's own: the six tracks' band, the unit's settings beside it, and the windows of what is not one knob. */
static void ui_addUnit(View *view) {
   static const char *const bus[3] = {"AB", "CD", "EF"}, *const three[3] = {"PAGE", "DEST", "ADD"}, *const trig[3] = {"AMP", "FILT", "LFO"};
   view->bandPoly = mt_ui_own(view->p, SU_POLY) != 0;
   if (view->bandPoly) view->polyNotes = atomic_load_explicit(&view->ui->poly_notes, memory_order_relaxed);
   for (int t = 0; t < SU_TRACKS; ++t) {
      const double x = 16 + kStrip * t, y = kBandY;
      ui_add(view, C_STRIP, t, S_TRACKS, rect(x + 2, y + 1, 136, 26), NULL);
      ui_add(view, C_OSW, SU_MUTE + t, S_TRACKS, rect(x + 142, y + 5, 32, 18), "MUTE");
      for (int b = 0; b < 3; ++b) ui_add(view, C_OSW, SU_PER * t + SU_OUT_AB + b, S_TRACKS, rect(x + 40 + 33 * b, y + 28, 30, 18), bus[b]);
      ui_add(view, C_ARP, t, S_TRACKS, rect(x + 142, y + 28, 32, 18), "ARP");
      ui_add(view, C_OBOX, SU_PER * t + SU_INPUT, S_TRACKS, rect(x + 40, y + 49, 96, 18), NULL);
      ui_add(view, C_FADER, t, S_TRACKS, rect(x + 36, y + 68, 140, 20), NULL);
      ui_add(view, C_STRIP, t, S_POLY, rect(x + 2, y + kPolyRow + kPolyGap + 1, 178, 23), NULL);
      ui_add(view, C_METER, t, 0, rect(x + 8, y + 89, 166, 10), NULL);
   }
   /* In POLY all six voices take this track's sound and routing. The source track
    * changes by replacing the editor, so the existing controls can use its IDs. */
   ui_add(view, C_OSW, SU_MUTE + view->track, S_POLY, rect(185, kBandY + 4, 64, 20), "MUTE");
   ui_add(view, C_ARP, view->track, S_POLY, rect(255, kBandY + 4, 64, 20), "ARP");
   for (int b = 0; b < 3; ++b) ui_add(view, C_OSW, SU_PER * view->track + SU_OUT_AB + b, S_POLY, rect(379 + 57 * b, kBandY + 4, 52, 20), bus[b]);
   ui_add(view, C_OBOX, SU_PER * view->track + SU_INPUT, S_POLY, rect(594, kBandY + 4, 110, 20), NULL);
   ui_add(view, C_FADER, view->track, S_POLY, rect(754, kBandY + 4, 260, 20), NULL);
   const double gx = 16 + kStrip * SU_TRACKS, gy = kBandY;   /* the unit's own cell: 208 wide */
   static const int unit[4] = {SU_ROUTING, SU_PAT_LINK, SU_POLY, SU_AUTO};
   for (int k = 0; k < 4; ++k) ui_add(view, C_OBOX, unit[k], 0, rect(gx + 84, gy + 6 + 24 * k, 116, 20), NULL);
   /* the windows of the track's and the pattern's functions, and of the kit's, under KEYBOARD CAPTURE */
   ui_add(view, C_WIN, W_ARP, 0, rect(1224, 386, 44, 20), "ARP");
   ui_add(view, C_WIN, W_TRN, 0, rect(1272, 386, 80, 20), "TRANSPOSE");
   ui_add(view, C_WIN, W_TRIG, 0, rect(1224, 410, 44, 20), "TRIG");
   ui_add(view, C_WIN, W_MULTI, 0, rect(1272, 410, 80, 20), "MULTI TRIG");
   for (int w = W_JOY; w < W_COUNT; ++w) {
      const Rect r = ui_setupRect(view, w);
      ui_add(view, C_CLOSE, w, S_VEL + w, rect(maxX(r) - 28, r.origin.y + 4, 22, 22), NULL);
   }
   /* JOY: the stick's four ways, each two rows of PAGE DEST ADD as VEL's and KEY's; MIRR in the window's bar */
   const Rect j = ui_setupRect(view, W_JOY);
   const int joy = SU_JOY + SU_JOY_PER * view->track;
   for (int src = 0; src < 4; ++src)
      for (int row = 0; row < 2; ++row)
         for (int k = 0; k < 3; ++k)
            ui_add(view, C_OKNOB, joy + 6 * src + 3 * row + k, S_JOY, rect(j.origin.x + 12 + 170 * src + 54 * k, j.origin.y + 50 + 98 * row, 54, 104), three[k]);
   ui_add(view, C_OSW, joy + SU_JOY_MIRR, S_JOY, rect(j.origin.x + 250, j.origin.y + 5, 80, 20), "MIRR R/L");
   ui_add(view, C_OSW, joy + SU_JOY_MIRR + 1, S_JOY, rect(j.origin.x + 336, j.origin.y + 5, 80, 20), "MIRR U/D");
   /* MULTI TRIG: its envelope and the split, then where its notes come from and go */
   const Rect m = ui_setupRect(view, W_MULTI);
   static const char *const env[5] = {"ATK", "DEC", "SUS", "REL", "KEY"};
   for (int k = 0; k < 5; ++k)
      ui_add(view, C_OKNOB, k < 4 ? SU_MENV + k : SU_SPLIT_KEY, S_MULTI, rect(m.origin.x + 12 + 55 * k, m.origin.y + 50, 54, 104), env[k]);
   ui_add(view, C_OBOX, SU_MULTI_CH, S_MULTI, rect(m.origin.x + 12, m.origin.y + 196, 84, 22), "CHANNEL");
   ui_add(view, C_OBOX, SU_MULTI_MODE, S_MULTI, rect(m.origin.x + 104, m.origin.y + 196, 100, 22), "MODE");
   ui_add(view, C_OBOX, SU_SPLIT_TRACK, S_MULTI, rect(m.origin.x + 212, m.origin.y + 196, 76, 22), "SPLIT TRACK");
   /* TRIG: the six tracks down, as the unit's KIT > TRIG has them one at a time */
   const Rect g = ui_setupRect(view, W_TRIG);
   for (int t = 0; t < SU_TRACKS; ++t) {
      const double y = g.origin.y + 54 + 32 * t;
      ui_add(view, C_OBOX, SU_TRIG_POS + t, S_TRIG, rect(g.origin.x + 40, y, 64, 22), NULL);
      ui_add(view, C_OBOX, SU_PORTA + t, S_TRIG, rect(g.origin.x + 112, y, 100, 22), NULL);
      for (int k = 0; k < 3; ++k) ui_add(view, C_OSW, SU_LEGATO + SU_TRACKS * k + t, S_TRIG, rect(g.origin.x + 222 + 40 * k, y, 36, 22), trig[k]);
   }
   /* ARP: this track's arpeggiator */
   const Rect a = ui_setupRect(view, W_ARP);
   const int arp = SU_ARP + SU_ARP_PER * view->track;
   static const char *const dial[4] = {"SPD", "RNGE", "OJMP", "LEN"};
   static const int which[4] = {A_SPD, A_RNGE, A_OJMP, A_LEN};
   ui_add(view, C_OBOX, arp + A_MODE, S_ARP, rect(a.origin.x + 12, a.origin.y + 52, 108, 22), "MODE");
   ui_add(view, C_OBOX, arp + A_PLAY, S_ARP, rect(a.origin.x + 132, a.origin.y + 52, 110, 22), "PLAY");
   for (int k = 0; k < 4; ++k) ui_add(view, C_OKNOB, arp + which[k], S_ARP, rect(a.origin.x + 12 + 58 * k, a.origin.y + 82, 54, 104), dial[k]);
   for (int k = 0; k < 3; ++k) ui_add(view, C_OSW, arp + A_TRIG + k, S_ARP, rect(a.origin.x + 60 + 62 * k, a.origin.y + 208, 58, 22), trig[k]);
   ui_add(view, C_RHYTHM, 0, S_ARP, rect(a.origin.x + 290, a.origin.y + 52, 16 * kStepW, kLaneH2 + 42), NULL);   /* the offsets' lane, the steps' cells under it, their numbers */
   /* TRANSPOSE: the pattern's, then each track's with its scale and key */
   const Rect n = ui_setupRect(view, W_TRN);
   for (int t = 0; t < SU_TRACKS; ++t) {
      const double y = n.origin.y + 54 + 32 * t;
      ui_add(view, C_OBOX, SU_TR_TRACK + t, S_TRN, rect(n.origin.x + 40, y, 76, 22), NULL);
      ui_add(view, C_OBOX, SU_TR_SCALE + t, S_TRN, rect(n.origin.x + 124, y, 60, 22), NULL);
      ui_add(view, C_OBOX, SU_TR_KEY + t, S_TRN, rect(n.origin.x + 192, y, 52, 22), NULL);
   }
   ui_add(view, C_OKNOB, SU_TR, S_TRN, rect(n.origin.x + 262, n.origin.y + 86, 54, 104), "PATTERN");
}

/* ---- what the controls show --------------------------------------------------- */
