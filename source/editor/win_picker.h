/* The host may use an MTA, and can unload the plug-in while Show is up.
 * A short-lived STA owns the dialog, its strings and a module reference.
 * It never dereferences a view, a plug-in instance or a host callback.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <shobjidl.h>

struct FilePicker {
   HMODULE module;
   HWND owner;
   DWORD thread;
   _Atomic int refs, status;
   _Atomic bool cancel;
   IFileDialog *dialog;
   WCHAR title[64], name[96], folder[PATH_CAP];
   char path[PATH_CAP];
};
static void pickerRelease(FilePicker *q) {
   if (atomic_fetch_sub(&q->refs,1) == 1) free(q);
}
/* Wake the modal shell loop immediately, including while it is still
 * initializing the folder view. Only target this request's own dialog. */
static BOOL CALLBACK cancelPicker(HWND w, LPARAM arg) {
   FilePicker *q = (FilePicker *)arg;
   WCHAR cls[32];
   if (GetWindow(w,GW_OWNER) != q->owner || !GetClassNameW(w,cls,32) || wcscmp(cls,L"#32770")) return TRUE;
   PostMessageW(w,WM_CLOSE,0,0);
   return FALSE;
}
static void pickerDismiss(FilePicker *q) {
   atomic_store(&q->cancel,true);
   if (atomic_load(&q->status) == PICK_WAIT) EnumThreadWindows(q->thread,cancelPicker,(LPARAM)q);
   pickerRelease(q);
}
/* Show runs the STA message loop. Close must run on that same thread. */
static void CALLBACK checkPicker(HWND h, UINT msg, UINT_PTR id, DWORD time) {
   (void)msg; (void)id; (void)time;
   FilePicker *q = (FilePicker *)GetWindowLongPtrW(h,GWLP_USERDATA);
   if (q && (atomic_load(&q->cancel) || !IsWindow(q->owner)))
      q->dialog->lpVtbl->Close(q->dialog,HRESULT_FROM_WIN32(ERROR_CANCELLED));
}
static int showPicker(FilePicker *q) {
   IFileDialog *d = q->dialog;
   const bool save = *q->name != 0;
   static const COMDLG_FILTERSPEC types[] = {{L"MIDI SysEx (*.syx)",L"*.syx"},{L"All files",L"*.*"}};
   /* Keep the shell's recent folder separate from the DAW's dialogs. */
   static const GUID client = {0x1d7bcaae,0x6cc9,0x4ca9,{0x95,0xcb,0x19,0xc0,0x90,0xa4,0xf0,0x3e}};
   d->lpVtbl->SetClientGuid(d,&client);
   FILEOPENDIALOGOPTIONS options;
   if (FAILED(d->lpVtbl->GetOptions(d,&options))) return PICK_ERROR;
   options |= FOS_NOCHANGEDIR | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
              (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST);
   if (FAILED(d->lpVtbl->SetOptions(d,options)) ||
       FAILED(d->lpVtbl->SetTitle(d,q->title)) ||
       FAILED(d->lpVtbl->SetFileTypes(d,2,types)) ||
       FAILED(d->lpVtbl->SetDefaultExtension(d,L"syx")) ||
       (save && FAILED(d->lpVtbl->SetFileName(d,q->name)))) return PICK_ERROR;
   IShellItem *item = NULL;
   if (*q->folder && SUCCEEDED(SHCreateItemFromParsingName(q->folder,NULL,&IID_IShellItem,(void **)&item))) {
      d->lpVtbl->SetFolder(d,item);
      item->lpVtbl->Release(item);
   }
   HWND timer = CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,NULL,NULL);
   if (!timer) return PICK_ERROR;
   SetWindowLongPtrW(timer,GWLP_USERDATA,(LONG_PTR)q);
   HRESULT hr = E_FAIL;
   if (SetTimer(timer,1,50,checkPicker)) {
      if (!atomic_load(&q->cancel) && IsWindow(q->owner)) hr = d->lpVtbl->Show(d,q->owner);
      KillTimer(timer,1);
   }
   DestroyWindow(timer);
   if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return PICK_CANCEL;
   if (FAILED(hr) || FAILED(d->lpVtbl->GetResult(d,&item))) return PICK_ERROR;
   PWSTR path = NULL;
   hr = item->lpVtbl->GetDisplayName(item,SIGDN_FILESYSPATH,&path);
   item->lpVtbl->Release(item);
   bool ok = SUCCEEDED(hr) && path && fromWide(path,q->path);
   CoTaskMemFree(path);
   return ok ? PICK_OK : PICK_ERROR;
}
static DWORD WINAPI runPicker(void *data) {
   FilePicker *q = data;
   HMODULE module = q->module;
   int result = PICK_ERROR;
   if (SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
      if (SUCCEEDED(CoCreateInstance(*q->name ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog,NULL,
                                     CLSCTX_INPROC_SERVER,&IID_IFileDialog,(void **)&q->dialog))) {
         result = showPicker(q);
         q->dialog->lpVtbl->Release(q->dialog);
      }
      CoUninitialize();
   }
   atomic_store(&q->status,result);
   pickerRelease(q);
   FreeLibraryAndExitThread(module,0);
}
static FilePicker *pickerStart(View *v, const char *title, const char *saveAs) {
   Platform *p = v->platform;
   if (!p || !p->window) return NULL;
   if (GetCapture() == p->window) ReleaseCapture();
   FilePicker *q = calloc(1,sizeof *q);
   if (!q) return NULL;
   atomic_init(&q->refs,2);
   atomic_init(&q->status,PICK_WAIT);
   atomic_init(&q->cancel,false);
   q->owner = GetAncestor(p->window,GA_ROOT);
   if (!q->owner || !MultiByteToWideChar(CP_UTF8,0,title,-1,q->title,64) ||
       !MultiByteToWideChar(CP_UTF8,0,saveAs,-1,q->name,96) || !toWide(mt_ui_wave_browser(v->p)->folder,q->folder) ||
       !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)runPicker,&q->module)) {
      free(q);
      return NULL;
   }
   for (WCHAR *s = q->folder; *s; ++s) if (*s == '/') *s = '\\';
   HANDLE thread = CreateThread(NULL,0,runPicker,q,0,&q->thread);
   if (!thread) { FreeLibrary(q->module); free(q); return NULL; }
   CloseHandle(thread);
   return q;
}
static int pickerPoll(View *v, FilePicker *q, char *path) {
   int result = atomic_load(&q->status);
   if (result == PICK_OK) strcpy(path,q->path);
   if (result != PICK_WAIT && GetActiveWindow() == q->owner &&
       (!GetFocus() || GetFocus() == q->owner) && IsWindowEnabled(q->owner))
      SetFocus(v->platform->window);
   return result;
}
