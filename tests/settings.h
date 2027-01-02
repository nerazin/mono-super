/* A fresh settings directory per test, never a user's preferences. */
#pragma once
#include "module.h"

static char test_home[4096], settings[4352];
static int temporary_settings(void) {
#ifdef _WIN32
   char tmp[MAX_PATH];
   if (!GetTempPathA(MAX_PATH, tmp) || !GetTempFileNameA(tmp, "msu", 0, test_home) ||
       !DeleteFileA(test_home) || _mkdir(test_home) || _putenv_s("APPDATA", test_home)) return 0;
#ifdef MT_DIAGNOSTICS
   if (!SetEnvironmentVariableA("LOCALAPPDATA",test_home)) return 0;
#endif
#else
   const char *tmp = getenv("TMPDIR");
   snprintf(test_home, sizeof test_home, "%s/mt_test.XXXXXX", tmp ? tmp : "/tmp");
   if (!mkdtemp(test_home) || setenv("HOME", test_home, 1)) return 0;
#if defined(__APPLE__)
   snprintf(settings, sizeof settings, "%s/Library", test_home);
   if (mkdir(settings, 0700)) return 0;
   snprintf(settings, sizeof settings, "%s/Library/Application Support", test_home);
   if (mkdir(settings, 0700)) return 0;
#else
   if (setenv("XDG_CONFIG_HOME", test_home, 1)) return 0;
#endif
#endif
#if defined(__APPLE__)
   snprintf(settings, sizeof settings, "%s/Library/Application Support/Mono Super.settings", test_home);
#else
   snprintf(settings, sizeof settings, "%s/" MT_NAME ".settings", test_home);
#endif
   return 1;
}
static int clean_settings(void) {
   remove(settings);
#ifdef MT_DIAGNOSTICS
   snprintf(settings,sizeof settings,"%s/Mono Super Test/Mono Super Test.log",test_home);
   remove(settings);
   snprintf(settings,sizeof settings,"%s/Mono Super Test",test_home);
   _rmdir(settings);
#endif
#if defined(__APPLE__)
   snprintf(settings, sizeof settings, "%s/Library/Application Support", test_home);
   if (rmdir(settings)) return 0;
   snprintf(settings, sizeof settings, "%s/Library", test_home);
   if (rmdir(settings)) return 0;
#endif
   return !rmdir(test_home);
}
