/* Integration helpers for editor_test. Only enabled on an isolated test
 * desktop. No real user's files, keystrokes or dialog automation hooks.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifdef _WIN32
#include <shellapi.h>
/* The system chooser can create shell folders in the disposable
 * USERPROFILE/APPDATA. Check for stray exports before removing those. */
static bool clean_chooser_profile(void) {
   if (clean_settings()) return true;
   if (!getenv("MONO_TEST_DIALOGS")) return false;
   char mask[MAX_PATH+4], profile[MAX_PATH+2] = {0};
   snprintf(mask,sizeof mask,"%s\\*",test_home);
   WIN32_FIND_DATAA item;
   HANDLE search = FindFirstFileA(mask,&item);
   if (search == INVALID_HANDLE_VALUE) return false;
   bool ok = true;
   do {
      if (item.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ||
          (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && strcasecmp(item.cFileName,"desktop.ini"))) ok = false;
   } while (FindNextFileA(search,&item));
   FindClose(search);
   if (!ok || strlen(test_home) >= MAX_PATH) return false;
   strcpy(profile,test_home);  /* double NUL for the shell */
   SHFILEOPSTRUCTA op = {.wFunc=FO_DELETE,.pFrom=profile,.fFlags=FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI};
   return !SHFileOperationA(&op) && !op.fAnyOperationsAborted && GetFileAttributesA(profile) == INVALID_FILE_ATTRIBUTES;
}
static BOOL CALLBACK dialog_window(HWND w, LPARAM arg) {
   DWORD pid = 0;
   WCHAR cls[64];
   GetWindowThreadProcessId(w,&pid);
   if (pid != GetCurrentProcessId() || GetWindow(w,GW_OWNER) != GetAncestor(child_window(),GA_ROOT) ||
       !IsWindowVisible(w) || !GetClassNameW(w,cls,64) || wcscmp(cls,L"#32770")) return TRUE;
   *(HWND *)arg = w;
   return FALSE;
}
static BOOL CALLBACK filename_edit(HWND w, LPARAM arg) {
   WCHAR cls[64];
   if (!GetClassNameW(w,cls,64) || wcscmp(cls,L"Edit") || !IsWindowVisible(w) || !IsWindowEnabled(w)) return TRUE;
   GetClassNameW(GetParent(w),cls,64);
   if (wcscmp(cls,L"ComboBox") && GetDlgCtrlID(w) != 0x480) return TRUE;
   *(HWND *)arg = w;
   return FALSE;
}
static HWND chooser_window(const char *title) {
   HWND w = NULL;
   for (int i = 0; i < 300 && !w; ++i) {
      pump();
      EnumWindows(dialog_window,(LPARAM)&w);
   }
   char actual[128];
   CHECK(w && GetWindowTextA(w,actual,sizeof actual) && !strcmp(actual,title),"expected owned Windows dialog: %s",title);
   return w;
}
static WCHAR selected_name[4352];
static void choose_file(const char *title, const char *suggestion, bool cancel) {
   HWND w = chooser_window(title);
   HWND button = GetDlgItem(w,cancel ? IDCANCEL : IDOK);
   if (!cancel) {
      HWND edit = NULL;
      for (int i = 0; i < 80 && !edit; ++i) {
         pump();
         EnumChildWindows(w,filename_edit,(LPARAM)&edit);
      }
      CHECK(edit,"Windows file name field");
      if (suggestion) {
         /* Explorer can hide the default extension in the edit control.
          * Check the selected file on disk with its full .syx name. */
         char initial[128] = {0};
         size_t n = strlen(suggestion);
         CHECK(GetWindowTextA(edit,initial,sizeof initial) &&
               (!strcmp(initial,suggestion) || (n > 4 && !strcmp(suggestion+n-4,".syx") &&
                strlen(initial) == n-4 && !strncmp(initial,suggestion,n-4))),"save name: %s",initial);
      }
      WCHAR dir[4096];
      CHECK(MultiByteToWideChar(CP_ACP,0,test_home,-1,dir,4096),"test directory");
      swprintf(selected_name,4352,L"%ls\\Kit + \u00c9\u0436.syx",dir);
      WCHAR actual[4352];
      /* Edit the selection as a user would. The shell's ComboBox needs
       * the change notification before activating its default button. */
      SendMessageW(edit,EM_SETSEL,0,-1);
      SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)selected_name);
      pump();
      CHECK(SendMessageW(edit,WM_GETTEXT,4352,(LPARAM)actual) && !wcscmp(actual,selected_name),
            "set Unicode filename for %s (%lu)",title,(unsigned long)GetLastError());
   }
   CHECK(button && IsWindowEnabled(button) && PostMessageW(button,BM_CLICK,0,0),
         "activate %s in %s",cancel ? "Cancel" : "OK",title);
   for (int i = 0; i < 300 && IsWindow(w); ++i) pump();
   CHECK(!IsWindow(w),"%s still open after %s (%s, enabled %d, popup %d)",title,
         cancel ? "Cancel" : "OK",suggestion ? suggestion : "open",
         IsWindowEnabled(w),GetLastActivePopup(w) != w);
   for (int i = 0; i < 4; ++i) pump();
}
static FILE *open_selection(void) { return _wfopen(selected_name,L"rb"); }
static void remove_selection(void) { CHECK(!_wremove(selected_name),"remove kit"); }
#else
#include <systemd/sd-bus.h>
/* Under dbus-run-session, supply just the desktop end of the protocol.
 * The actual plug-in must send and parse the same requests used by GTK/KDE. */
static sd_bus *desktop;
static sd_bus_message *request;
static char selected_name[4352];
static int receive_file(sd_bus_message *m, void *data, sd_bus_error *error) {
   (void)data; (void)error;
   if (!sd_bus_message_is_method_call(m,"org.freedesktop.portal.FileChooser",NULL)) return 0;
   CHECK(!request,"second portal request");
   request = sd_bus_message_ref(m);
   return 1;
}
static void start_desktop(void) {
   CHECK(sd_bus_open_user(&desktop) >= 0 &&
         sd_bus_add_object(desktop,NULL,"/org/freedesktop/portal/desktop",receive_file,NULL) >= 0 &&
         sd_bus_request_name(desktop,"org.freedesktop.portal.Desktop",0) > 0,"use a private dbus-run-session");
   snprintf(selected_name,sizeof selected_name,"%s/Kit + \u00c9\u0436.syx",test_home);
}
static void await_request(void) {
   for (int i = 0; i < 300 && !request; ++i) {
      pump();
      CHECK(sd_bus_process(desktop,NULL) >= 0,"portal connection");
      usleep(3000);
   }
   CHECK(request,"portal request");
}
static bool closed;
static int close_request(sd_bus_message *m, void *data, sd_bus_error *error) {
   (void)data; (void)error;
   closed = sd_bus_message_is_method_call(m,"org.freedesktop.portal.Request","Close") > 0;
   return 1;
}
/* Hold the reply while the editor is destroyed. Close must address
 * the same object that the desktop would return. */
static void hold_request(void) {
   await_request();
   CHECK(sd_bus_message_skip(request,"ss") > 0 &&
         sd_bus_message_enter_container(request,'a',"{sv}") > 0,"held options");
   while (sd_bus_message_enter_container(request,'e',"sv") > 0) {
      const char *key, *token;
      CHECK(sd_bus_message_read(request,"s",&key) > 0,"held key");
      if (!strcmp(key,"handle_token")) {
         char path[256];
         CHECK(sd_bus_message_read(request,"v","s",&token) > 0 && *token,"request token");
         snprintf(path,sizeof path,"/org/freedesktop/portal/desktop/request/%s/%s",
                  sd_bus_message_get_sender(request)+1,token);
         for (char *s = path; *s; ++s) if (*s == '.') *s = '_';
         CHECK(sd_bus_add_object(desktop,NULL,path,close_request,NULL) >= 0,"held request path");
         return;
      }
      CHECK(sd_bus_message_skip(request,"v") > 0 && sd_bus_message_exit_container(request) >= 0,"held value");
   }
   CHECK(false,"missing request token");
}
static void check_request_closed(void) {
   for (int i = 0; i < 300 && !closed; ++i) {
      CHECK(sd_bus_process(desktop,NULL) >= 0,"close connection");
      usleep(3000);
   }
   CHECK(closed,"unanswered portal request survived editor removal");
   request = sd_bus_message_unref(request);
}
static void choose_file(const char *title, const char *suggestion, bool cancel) {
   await_request();
   const char *parent, *actual;
   CHECK(!strcmp(sd_bus_message_get_member(request),suggestion ? "SaveFile" : "OpenFile") &&
         sd_bus_message_read(request,"ss",&parent,&actual) > 0 &&
         !strncmp(parent,"x11:",4) && strtoul(parent+4,NULL,16) && !strcmp(actual,title),"portal: %s",title);
   bool filters = false, name = false, folder = false;
   CHECK(sd_bus_message_enter_container(request,'a',"{sv}") > 0,"options");
   while (sd_bus_message_enter_container(request,'e',"sv") > 0) {
      const char *key, *value;
      CHECK(sd_bus_message_read(request,"s",&key) > 0,"option");
      if (!strcmp(key,"filters")) {
         CHECK(sd_bus_message_enter_container(request,'v',"a(sa(us))") > 0 &&
               sd_bus_message_enter_container(request,'a',"(sa(us))") > 0 &&
               sd_bus_message_read(request,"(sa(us))",&value,1,NULL,&key) > 0 &&
               !strcmp(key,"*.[sS][yY][xX]") && sd_bus_message_skip(request,"(sa(us))") > 0 &&
               sd_bus_message_exit_container(request) >= 0 && sd_bus_message_exit_container(request) >= 0,
               "SysEx and All files filters");
         filters = true;
      } else if (!strcmp(key,"current_name")) {
         CHECK(suggestion && sd_bus_message_read(request,"v","s",&value) > 0 && !strcmp(value,suggestion),"save name");
         name = true;
      } else if (!strcmp(key,"current_folder")) {
         size_t n;
         const void *dir;
         CHECK(sd_bus_message_enter_container(request,'v',"ay") > 0 &&
               sd_bus_message_read_array(request,'y',&dir,&n) > 0 &&
               n == strlen(test_home)+2 && !memcmp(dir,test_home,n-2) && !memcmp((const char *)dir+n-2,"/",2) &&
               sd_bus_message_exit_container(request) >= 0,"remember folder");
         folder = true;
      } else CHECK(sd_bus_message_skip(request,"v") > 0,"skip option");
      CHECK(sd_bus_message_exit_container(request) >= 0,"end option");
   }
   CHECK(filters && name == (suggestion != NULL) && (cancel || suggestion || folder),"missing options");
   const char *handle = "/org/freedesktop/portal/desktop/request/test/selection";
   /* Exercise both possible orders, including immediate cancellation. */
   if (!cancel) CHECK(sd_bus_reply_method_return(request,"o",handle) > 0,"portal handle");
   char uri[4608];
   snprintf(uri,sizeof uri,"file://%s/Kit%%20+%%20%%C3%%89%%D0%%B6.syx",test_home);
   sd_bus_message *response = NULL;
   CHECK(sd_bus_message_new_signal(desktop,&response,handle,"org.freedesktop.portal.Request","Response") >= 0 &&
         sd_bus_message_set_destination(response,sd_bus_message_get_sender(request)) >= 0 &&
         sd_bus_message_append(response,"ua{sv}",cancel ? 1U : 0U,1,"uris","as",1,uri) >= 0 &&
         sd_bus_send(desktop,response,NULL) >= 0,"selection");
   sd_bus_message_unref(response);
   if (cancel) CHECK(sd_bus_reply_method_return(request,"o",handle) > 0,"late portal handle");
   request = sd_bus_message_unref(request);
   for (int i = 0; i < 10; ++i) { pump(); usleep(3000); }
}
static FILE *open_selection(void) { return fopen(selected_name,"rb"); }
static void remove_selection(void) { CHECK(!remove(selected_name),"remove kit"); }
#endif
