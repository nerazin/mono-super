/* Menus and non-modal file review live inside the child window. Nothing
 * waits in a nested event loop while a host can destroy or replace a view.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <stdarg.h>
enum { D_CLOSED, D_MENU, D_KIT, D_TRACK, D_BEND, D_SLOTS, D_WAVES, D_FILES, D_IMPORT,
       D_DEST, D_BULK, D_REPORT, D_WAVE_SOURCE, D_CONFIRM, D_NOTICE };
enum { A_NONE, A_CLOSE, A_SIZE, A_DEFAULT, A_PRECISE, A_EXTENDED, A_TRACK, A_BEND,
       A_KIT, A_SLOT, A_UNLINK, A_APPLY, A_LINK_SAVE, A_WAVES, A_EXPORT_WAVES, A_CLEAR_WAVES,
       A_WAVE, A_PREVIEW, A_AUTO, A_OCTAVE, A_LOAD, A_RENAME, A_MOVE, A_SAVE, A_ERASE,
       A_IMPORT, A_EXPORT, A_BULK, A_TYPE, A_RANGE, A_GROUP, A_INCLUDE, A_LOAD_KIT,
       A_SELECT, A_TOGGLE, A_DEST, A_PLACE, A_BACK, A_HOME, A_UP, A_FILE, A_EDIT,
       A_SCROLL, A_YES, A_NO };
enum { K_LOAD, K_SAVE, K_EMPTY, K_LINK, K_SAVE_LINK };
enum { FILE_IN, FILE_WAVE, FILE_OUT };
enum { E_NONE, E_NAME, E_FOLDER, E_WAVE };
typedef struct { Rect box; int action, arg; } Button;
typedef struct { char (*lines)[144]; int n, cap; bool failed; } Report;
typedef struct {
   int mode, prev, confirm, arg;
   char message[192], notice[192];
   Point anchor, mouse;
   Button buttons[180];
   int count, hot, track, operation, slot, pattern, from;
   bool playing, load, valid, selecting;
   int fileKind, edit, offset, maximum, focus;
   char dir[PATH_CAP], name[PATH_CAP], text[PATH_CAP];
   Listing list;
   int group, first, last, kind, range, destination;
   MtImport *incoming;
   MtImportMap map;
   MtExport *outgoing;
   Report report;
   uint8_t *bytes;
   size_t size;
   uint8_t *waves[MT_WAVE_SLOTS];
} Panel;
