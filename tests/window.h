/* Off-screen or test-display parent for a real plug-in editor.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
enum { DOWN, DRAG, UP, RIGHT_DOWN, RIGHT_UP, KEY_DOWN, KEY_UP };
void *parent_open(void);
void parent_close(void);
void parent_idle(void);
void parent_input(int type, int x, int y);
void parent_capture(const char *file);
int child_count(void);
#if !defined(__APPLE__)
void parent_size(int w, int h);
bool child_size(int w, int h);
#endif
