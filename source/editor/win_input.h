/* Keys delivered to this child or to its IPlugView. No application-wide
 * event handlers. A release only belongs to us if we took its press.
 * SPDX-License-Identifier: GPL-3.0-only */
enum { KEY_FREE, KEY_HANDLED, KEY_RESERVED, KEY_HOST_SYMBOL, KEY_TOGGLE };

/* A host menu, Alt+Tab or another child can take capture without an up.
 * End edits at the last move. A synthesized mouse-up would also toggle
 * a pad, pick a list entry or drop a lock. */
static void winCancelDrag(View *v) {
   if (v->dragId >= 0) ui_endDrag(v);
   if (v->ownDrag >= 0) ui_endOwn(v);
   if (v->trackingId || v->rhythmDrag || (v->dragCtl >= 0 && v->c[v->dragCtl].kind == C_LEN))
      mt_ui_change_end(v->p);
   if (v->pin >= 0 && !v->pinLoose) ui_endPin(v,false);
   ui_endLane(v);
   v->trackingId = 0;
   v->rhythmDrag = v->listPress = false;
   v->heldMouse = 0;
   v->dragCtl = -1;
   ui_erase(v,false,1);
   ui_rec(v,false,1);
}

static void winFocus(View *v, bool focused) {
   Platform *p = v->platform;
   if (!focused) {
      memset(p->pressed,0,sizeof p->pressed);
      p->surrogate = 0;
      p->wheel = (WinWheel){0};
   }
   if (v->focused != focused) {
#ifdef MT_DIAGNOSTICS
      if (v->diag) {
         if (focused) ++v->diag->ui.focusIn;
         else ++v->diag->ui.focusOut;
      }
#endif
      focusChanged(v,focused);
      if (v->visible && p->window) InvalidateRect(p->window,NULL,FALSE);
   }
}
static bool winKey(View *v, int key, unsigned mods, bool down, bool repeat, bool host, WCHAR ch) {
   if (!v->visible || v->panel.mode == D_PICKER || key < 0 || key > UI_PREV) return false;
   Platform *p = v->platform;
   const unsigned owner = p->pressed[key];
   const bool entry = v->field || v->panel.edit;
   const bool shortcut = key == kSlash && !entry && !v->panel.mode && !mods;
   repeat = down && (repeat || owner != KEY_FREE);
#ifdef MT_DIAGNOSTICS
   if (v->diag) {
      if (down) ++v->diag->ui.presses[host];
      else ++v->diag->ui.releases[host];
      if (repeat) ++v->diag->ui.repeats;
      if (down && shortcut) {
         ++v->diag->ui.shortcutDown;
         if (repeat) ++v->diag->ui.shortcutRepeat;
      }
      if (!down && owner == KEY_TOGGLE) ++v->diag->ui.shortcutUp;
   }
#endif
   if (!down && !owner) return false;
   UiEvent e = {.keyCode = key,.modifierFlags = mods,.isARepeat = repeat};
   /* Reserve the rest of the typing rows while the editor owns them.
    * No command, project edit or redraw for a silent key. Keep ownership
    * through its release even if the user switches capture off first. */
   const bool plain = v->keys && v->focused && !entry && !mods && key > kSpace && key < 127;
   const bool reserve = owner == KEY_RESERVED || (!owner && down && plain &&
      ((!v->panel.mode && !shortcut && ui_padForKey(v,e) < 0) ||
       (v->panel.mode == D_SLOTS && (key < '0' || key > '9'))));
   bool handled = reserve || handleKey(v,e,down);
   if (down && entry && !handled && !(mods & ~KEY_SHIFT)) {
      if (host && ch >= 32 && ch != 127) {
         winChar(v,ch);
         handled = true;
      } else if (!host) handled = true; /* text follows in WM_CHAR */
   }
#ifdef MT_DIAGNOSTICS
   if (v->diag && down && handled) ++v->diag->ui.took[host];
   if (v->diag && down && reserve) ++v->diag->ui.reserved;
#endif
   if (!down) {
      p->pressed[key] = KEY_FREE;
      handled = true;
   } else if (key && handled && !owner) {
      if (reserve) p->pressed[key] = KEY_RESERVED;
      else if (shortcut) p->pressed[key] = KEY_TOGGLE;
      else if (host && key < 127 && ispunct(key)) p->pressed[key] = KEY_HOST_SYMBOL;
      else p->pressed[key] = KEY_HANDLED;
   }
   if (host && handled && !v->focused) winFocus(v,true);
   return handled;
}
#ifdef MT_VST3
/* Steinberg pluginterfaces/base/keycodes.h uses different numbers from
 * virtual keys on Windows. Some hosts supply only the Unicode character. */
static int vstKey(WCHAR ch, int code, unsigned mods) {
   switch (code) {
   case 1: return 8;
   case 2: return '\t';
   case 4: case 19: return '\r';
   case 6: return 27;
   case 7: return kSpace;
   case 9: return UI_END;
   case 10: return UI_HOME;
   case 11: return UI_LEFT;
   case 12: return UI_UP;
   case 13: return UI_RIGHT;
   case 14: return UI_DOWN;
   case 15: return UI_PREV;
   case 16: return UI_NEXT;
   case 22: return UI_DELETE;
   case 39: return kSlash;   /* KEY_DIVIDE */
   }
   if (code >= 24 && code <= 33) return '0' + code - 24;
   if (!ch && code >= 128 && code <= 128 + 'Z' - '0') ch = (WCHAR)('0' + code - 128);
   if (ch >= 'a' && ch <= 'z') ch -= 'a'-'A';
   if (mods & KEY_SHIFT) {
      const char *row = "!@#$%^&*", *digit = ch && ch < 128 ? strchr(row,ch) : NULL;
      if (digit) return '1' + (int)(digit-row);
   }
   if (ch >= 128) {
      SHORT vk = VkKeyScanW(ch);
      if (vk != -1) return keyCode(vk & 255,(LPARAM)MapVirtualKeyW(vk & 255,MAPVK_VK_TO_VSC) << 16);
      return 0;
   }
   return (int)ch;
}
void mt_gui_host_focus(void *gui, bool focused) {
   View *v = gui;
#ifdef MT_DIAGNOSTICS
   if (v && v->diag) ++v->diag->ui.hostFocus;
#endif
   if (v && v->visible && v->platform) winFocus(v,focused);
}
/* The window and the VST3 view can receive different halves of one
 * press. Punctuation has no dedicated main-keyboard virtual code, so
 * the release can carry neither a character nor a code. Prefer the
 * toggle, then a symbol, then a silent key. None has a release action.
 * Never manufacture a trig, REC, ERASE or transport release. */
static int anonymousRelease(const uint8_t *pressed) {
   if (pressed[kSlash] == KEY_TOGGLE) return kSlash;
   int silent = 0;
   for (int i = kSpace+1; i < 127; ++i) {
      if (pressed[i] == KEY_HOST_SYMBOL) return i;
      if (pressed[i] == KEY_RESERVED) {
         if (ispunct(i)) return i;
         silent = i;
      }
   }
   return silent;
}
bool mt_gui_host_key(void *gui, bool down, uint16_t ch, int code, unsigned mods) {
   View *v = gui;
   if (!v || !v->visible || !v->platform) return false;
   unsigned flags = (mods & 1 ? KEY_SHIFT : 0) | (mods & 2 ? KEY_ALT : 0) |
                    (mods & 4 ? KEY_CTRL : 0) | (mods & 8 ? KEY_SUPER : 0);
   if (!down && ch == UINT16_MAX) ch = 0;
   int key = vstKey(ch,code,flags);
   const uint8_t *pressed = v->platform->pressed;
   enum { VST_LAST_SPECIAL = 77 }; /* KEY_SUPER */
   if (!down && !ch && !key && (code <= 0 || code > VST_LAST_SPECIAL)) {
      key = anonymousRelease(pressed);
#ifdef MT_DIAGNOSTICS
      if (v->diag && key) ++v->diag->ui.anonymousUp;
#endif
   } else if (!down && ch == '?' && pressed[kSlash] == KEY_TOGGLE) key = kSlash;
   if (!key && !(ch && (v->field || v->panel.edit))) {
#ifdef MT_DIAGNOSTICS
      if (v->diag) {
         ++v->diag->ui.unknown;
         if (!down) ++v->diag->ui.unknownUp;
      }
#endif
      return false;
   }
   bool took = winKey(v,key,flags,down,false,true,ch);
   if (took && v->dirty) InvalidateRect(v->platform->window,NULL,FALSE);
   return took;
}
#endif
