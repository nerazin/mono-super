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
#ifdef __linux__
void pointer_focus_transition(void);
#endif
#if !defined(__APPLE__)
void parent_size(int w, int h);
bool child_size(int w, int h);
#endif
#ifdef _WIN32
void *child_window(void);
void child_wheel(int x, int y, int delta, bool fine);
void child_double_click(int x, int y);
#endif
