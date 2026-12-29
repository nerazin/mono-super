/* UTF-8 filenames in the editor, native filenames at the OS boundary.
 * No shell commands or changes to the host's working directory.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <direct.h>
#include <io.h>
#else
#include <dirent.h>
#include <strings.h>
#include <unistd.h>
#endif

enum { PATH_CAP = 4096 };
typedef struct { char *name; bool dir; } Entry;
typedef struct { Entry *entries; int count, cap; } Listing;
static bool joinPath(char *dest, const char *dir, const char *leaf) {
   size_t n = strlen(dir), m = strlen(leaf);
   bool sep = n && dir[n-1] != '/';
   if (!n || n + sep + m >= PATH_CAP) return false;
   memcpy(dest, dir, n);
   if (sep) dest[n++] = '/';
   memcpy(dest+n, leaf, m+1);
   return true;
}
static bool isSyx(const char *s) {
   size_t n = strlen(s);
   return n > 4 && !strcasecmp(s+n-4, ".syx");
}
static void freeListing(Listing *l) {
   for (int i = 0; i < l->count; ++i) free(l->entries[i].name);
   free(l->entries);
   *l = (Listing){0};
}
static bool addEntry(Listing *l, const char *name, bool dir) {
   if (name[0] == '.' || (!dir && !isSyx(name))) return true;
   if (l->count == l->cap) {
      if (l->cap >= 65536) return false;
      int next = l->cap ? l->cap * 2 : 64;
      Entry *v = realloc(l->entries, (size_t)next * sizeof(*v));
      if (!v) return false;
      l->entries = v;
      l->cap = next;
   }
   size_t n = strlen(name) + 1;
   char *copy = malloc(n);
   if (!copy) return false;
   memcpy(copy, name, n);
   l->entries[l->count++] = (Entry){copy,dir};
   return true;
}
static int entryOrder(const void *a, const void *b) {
   const Entry *x = a, *y = b;
   return x->dir == y->dir ? strcasecmp(x->name, y->name) : x->dir ? -1 : 1;
}
#ifdef _WIN32
static bool toWide(const char *s, WCHAR *w) {
   return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, w, PATH_CAP) > 0;
}
static bool fromWide(const WCHAR *w, char *s) {
   if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, s, PATH_CAP, NULL, NULL)) return false;
   for (char *p = s; *p; ++p) if (*p == '\\') *p = '/';
   return true;
}
static bool homeDir(char *out, bool config) {
   const WCHAR *p = _wgetenv(config ? L"APPDATA" : L"USERPROFILE");
   return p && *p && fromWide(p,out);
}
static FILE *openFile(const char *name, const char *mode) {
   WCHAR w[PATH_CAP], m[8];
   if (!toWide(name,w) || !MultiByteToWideChar(CP_UTF8,0,mode,-1,m,8)) return NULL;
   return _wfopen(w,m);
}
static bool fileExists(const char *path) {
   WCHAR w[PATH_CAP];
   return toWide(path,w) && GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES;
}
static bool listDir(const char *path, Listing *l) {
   char temp[PATH_CAP];
   WCHAR w[PATH_CAP];
   if (!joinPath(temp,path,"*") || !toWide(temp,w)) return false;
   WIN32_FIND_DATAW data;
   HANDLE h = FindFirstFileW(w,&data);
   if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
   bool ok = true;
   do {
      if (fromWide(data.cFileName,temp) && !addEntry(l,temp,(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)) { ok = false; break; }
   } while (FindNextFileW(h,&data));
   FindClose(h);
   return ok;
}
#else
static bool homeDir(char *out, bool config) {
   const char *home = getenv("HOME"), *xdg = config ? getenv("XDG_CONFIG_HOME") : NULL;
   if (xdg && xdg[0] == '/') home = xdg;
   else if (config) return home && joinPath(out,home,".config");
   if (!home || home[0] != '/' || strlen(home) >= PATH_CAP) return false;
   strcpy(out,home);
   return true;
}
static FILE *openFile(const char *name, const char *mode) { return fopen(name,mode); }
static bool fileExists(const char *path) { struct stat s; return !lstat(path,&s); }
static bool listDir(const char *path, Listing *l) {
   DIR *d = opendir(path);
   if (!d) return false;
   struct dirent *e;
   bool ok = true;
   while ((e = readdir(d))) {
      if (e->d_name[0] == '.') continue;
      char name[PATH_CAP];
      struct stat s;
      if (!joinPath(name,path,e->d_name) || stat(name,&s) || !(S_ISDIR(s.st_mode) || S_ISREG(s.st_mode))) continue;
      if (!addEntry(l,e->d_name,S_ISDIR(s.st_mode))) { ok = false; break; }
   }
   closedir(d);
   return ok;
}
#endif
/* Write a complete sibling before replacing the destination. A cancelled
 * export never changes a file or stores the working kit. */
static bool writeFile(const char *path, const void *bytes, size_t size, bool replace) {
   if (strlen(path) + 30 >= PATH_CAP || !size || !bytes) return false;
   char tmp[PATH_CAP];
   FILE *f = NULL;
   for (unsigned i = 0; !f && i < 16; ++i) {
      snprintf(tmp, sizeof tmp, "%s.%08x-%u.tmp", path, (unsigned)time(NULL), i);
      f = openFile(tmp, "wbx");
      if (!f && errno != EEXIST) return false;
   }
   if (!f) return false;
   bool ok = fwrite(bytes,1,size,f) == size;
   if (fclose(f)) ok = false;
#ifdef _WIN32
   WCHAR a[PATH_CAP], b[PATH_CAP];
   if (!toWide(tmp,a)) return false;
   if (ok && toWide(path,b) && MoveFileExW(a,b,replace ? MOVEFILE_REPLACE_EXISTING : 0)) return true;
   DeleteFileW(a);
#else
   if (ok && replace && !rename(tmp,path)) return true;
   ok = ok && !replace && !link(tmp,path);
   unlink(tmp);
   return ok;
#endif
   return false;
}
static uint8_t *readDump(const char *path, size_t *size) {
   FILE *f = openFile(path, "rb");
   if (!f) return NULL;
   long n = fseek(f,0,SEEK_END) ? 0 : ftell(f);
   uint8_t *data = NULL;
   if (n > 0 && n <= 64 * 1024 * 1024 && !fseek(f,0,SEEK_SET)) {
      data = malloc((size_t)n);
      if (data && fread(data,1,(size_t)n,f) != (size_t)n) { free(data); data = NULL; }
   }
   fclose(f);
   *size = data ? (size_t)n : 0;
   return data;
}
static bool preferencesPath(char *out, bool create) {
   char home[PATH_CAP];
   if (!homeDir(home,true)) return false;
   if (create) {
#ifdef _WIN32
      WCHAR path[PATH_CAP];
      if (!toWide(home,path)) return false;
      _wmkdir(path);
#else
      mkdir(home,0700);
#endif
   }
   return joinPath(out,home,"Mono Super.settings");
}
void mt_gui_read_settings(void) {
   char path[PATH_CAP], line[256];
   FILE *f = preferencesPath(path,false) ? openFile(path,"r") : NULL;
   int size = 0, hidden = 0;
   if (f) {
      while (fgets(line,sizeof line,f)) {
         if (!strncmp(line,"editor_width ",13)) size = atoi(line+13);
         if (!strncmp(line,"hide_precise ",13)) hidden = atoi(line+13);
      }
      fclose(f);
   }
   defaultWidth = size > 0 ? (uint32_t)size : MT_GUI_W;
   mt_ui_hide_precise(hidden > 0);
}
uint32_t mt_gui_default_width(void) { mt_gui_read_settings(); return defaultWidth; }
static void followSettings(void) { mt_gui_read_settings(); }
static bool savePreferences(uint32_t width, bool hidden) {
   char path[PATH_CAP], bytes[8192], line[512];
   if (!preferencesPath(path,true)) return false;
   size_t n = (size_t)snprintf(bytes,sizeof bytes,"editor_width %u\nhide_precise %d\n",width,(int)hidden);
   FILE *f = openFile(path,"r");
   if (f) {
      while (fgets(line,sizeof line,f)) {
         if (!strncmp(line,"editor_width ",13) || !strncmp(line,"hide_precise ",13)) continue;
         size_t len = strlen(line);
         if (n+len >= sizeof bytes) { fclose(f); return false; }
         memcpy(bytes+n,line,len);
         n += len;
      }
      fclose(f);
   }
   if (!writeFile(path,bytes,n,true)) return false;
   mt_gui_read_settings();
   return true;
}
