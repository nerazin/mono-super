/* Load the actual module. On macOS keep accepting the bundle path used by
 * tests/check.sh. On Windows and Linux accept a VST3 bundle, too.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdio.h>
#include "../source/mono_version.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define INPUT WIN32_INPUT
#define SID WIN32_SID
#include <windows.h>
#undef SID
#undef INPUT
#include <direct.h>
#undef near
#undef far
static void *module_symbol(void *handle, const char *name) { return (void *)GetProcAddress((HMODULE)handle, name); }
#else
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
static void *module_symbol(void *handle, const char *name) { return dlsym(handle, name); }
#endif
static void *module_open(const char *arg) {
   size_t n = strlen(arg);
   const char *suffix = "";
   if (n >= 5 && (!strcmp(arg + n - 5, ".clap") || !strcmp(arg + n - 5, ".vst3"))) {
#if defined(__APPLE__)
      suffix = "/Contents/MacOS/Mono Super";
#elif defined(_WIN32)
      if (!strcmp(arg+n-5, ".vst3")) suffix = "/Contents/x86_64-win/" MT_NAME ".vst3";
#else
      if (!strcmp(arg+n-5, ".vst3")) suffix = "/Contents/x86_64-linux/Mono Super.so";
#endif
   }
   char path[8192];
   if (snprintf(path, sizeof path, "%s%s", arg, suffix) >= (int)sizeof path) return NULL;
#ifdef _WIN32
   void *handle = LoadLibraryA(path);
   if (!handle) fprintf(stderr, "LoadLibrary %s failed (%lu)\n", path, (unsigned long)GetLastError());
#else
   void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
   if (!handle) fprintf(stderr, "dlopen %s failed (%s)\n", path, dlerror());
#endif
   return handle;
}
