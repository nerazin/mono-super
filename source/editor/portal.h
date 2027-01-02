/* Linux desktop portal. A private bus belongs to one open chooser.
 * The editor's timer dispatches replies without running a toolkit loop
 * inside the host, or leaving callbacks there when the view is removed.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <systemd/sd-bus.h>
#include <systemd/sd-id128.h>

#define PORTAL "org.freedesktop.portal.Desktop"
#define DESKTOP "/org/freedesktop/portal/desktop"
#define REQUEST "org.freedesktop.portal.Request"
struct FilePicker {
   sd_bus *bus;
   sd_bus_message *pending, *early;
   char token[SD_ID128_STRING_MAX], handle[256], path[PATH_CAP];
   int status;
};
static int hexDigit(char c) {
   if (c >= '0' && c <= '9') return c-'0';
   if (c >= 'A' && c <= 'F') return c-'A'+10;
   if (c >= 'a' && c <= 'f') return c-'a'+10;
   return -1;
}
/* A portal may also return remote URIs. Only local filesystem paths
 * (including document portal mounts) are usable by readDump/writeFile. */
static bool localFile(const char *uri, char *out) {
   if (!strncmp(uri,"file:///",8)) uri += 7;
   else if (!strncmp(uri,"file://localhost/",17)) uri += 16;
   else return false;
   size_t n = 0;
   while (*uri) {
      if (n >= PATH_CAP-1 || *uri == '?' || *uri == '#') return false;
      if (*uri != '%') { out[n++] = *uri++; continue; }
      int a = hexDigit(uri[1]), b = a < 0 ? -1 : hexDigit(uri[2]);
      if (b < 0 || !(a || b) || 16*a+b == '/') return false;
      out[n++] = (char)(16*a+b);
      uri += 3;
   }
   out[n] = 0;
   return n && out[n-1] != '/';
}
static int portalResponse(sd_bus_message *m, void *data, sd_bus_error *error) {
   (void)error;
   FilePicker *q = data;
   /* A quick cancellation can reach this private connection before
    * OpenFile/SaveFile returns the request path. Check it on reply. */
   if (!*q->handle) {
      sd_bus_message_unref(q->early);
      q->early = sd_bus_message_ref(m);
      return 1;
   }
   if (strcmp(q->handle,sd_bus_message_get_path(m))) return 0;
   q->status = PICK_ERROR;
   uint32_t result;
   if (sd_bus_message_read(m,"u",&result) <= 0) return 1;
   /* GTK reports Esc/window close as 2, the Cancel button as 1. */
   if (result == 1 || result == 2) { q->status = PICK_CANCEL; return 1; }
   if (result || sd_bus_message_enter_container(m,'a',"{sv}") <= 0) return 1;
   while (sd_bus_message_enter_container(m,'e',"sv") > 0) {
      const char *key, *uri;
      if (sd_bus_message_read(m,"s",&key) <= 0) break;
      if (!strcmp(key,"uris")) {
         if (sd_bus_message_enter_container(m,'v',"as") > 0 &&
             sd_bus_message_enter_container(m,'a',"s") > 0 &&
             sd_bus_message_read(m,"s",&uri) > 0 && sd_bus_message_at_end(m,0) > 0 &&
             localFile(uri,q->path)) q->status = PICK_OK;
         break;
      }
      if (sd_bus_message_skip(m,"v") < 0 || sd_bus_message_exit_container(m) < 0) break;
   }
   return 1;
}
static int portalReply(sd_bus_message *m, void *data, sd_bus_error *error) {
   FilePicker *q = data;
   const char *path;
   if (sd_bus_message_read(m,"o",&path) <= 0 || strlen(path) >= sizeof q->handle)
      q->status = PICK_ERROR;
   else {
      strcpy(q->handle,path);
      if (q->early) portalResponse(q->early,q,error);
   }
   return 1;
}
static int portalOwner(sd_bus_message *m, void *data, sd_bus_error *error) {
   (void)error;
   FilePicker *q = data;
   const char *name, *old;
   if (sd_bus_message_read(m,"ss",&name,&old) > 0 && *old) q->status = PICK_ERROR;
   return 0;
}
static void pickerDismiss(FilePicker *q) {
   /* Close can overtake OpenFile on a running portal. Give it a bounded
    * chance to export the object on this private connection. Never pump
    * the host loop here or wait for a user's response. */
   const double deadline = seconds() + 0.075;
   while (q->status == PICK_WAIT && !q->pending && !*q->handle) {
      int r = sd_bus_process(q->bus,NULL);
      double left = deadline - seconds();
      if (r < 0 || left <= 0 || (!r && sd_bus_wait(q->bus,(uint64_t)(left * 1e6)) <= 0)) break;
   }
   /* If the host removes the view before the method reply, the request
    * can still be open. The portal defines its path from our bus name
    * and handle_token. Never wait for the connection on teardown. */
   const char *sender;
   if (q->status == PICK_WAIT && !q->pending && !*q->handle && q->bus && sd_bus_is_ready(q->bus) > 0 &&
       sd_bus_get_unique_name(q->bus,&sender) >= 0 && *sender == ':') {
      int n = snprintf(q->handle,sizeof q->handle,DESKTOP "/request/%s/%s",sender+1,q->token);
      if (n < 0 || (size_t)n >= sizeof q->handle) *q->handle = 0;
      for (char *s = q->handle; *s; ++s) if (*s == '.') *s = '_';
   }
   /* The desktop can return the handle before its chooser backend has
    * registered it. Retry only that race within the same teardown limit. */
   for (int i = 0; i < 16 && q->status == PICK_WAIT && *q->handle; ++i) {
      sd_bus_message *m = NULL;
      if (sd_bus_message_new_method_call(q->bus,&m,PORTAL,q->handle,REQUEST,"Close") < 0) break;
      double left = deadline - seconds();
      if (left < 0.001) {
         sd_bus_message_set_expect_reply(m,0);
         sd_bus_send(q->bus,m,NULL);
         sd_bus_message_unref(m);
         break;
      }
      sd_bus_error error = SD_BUS_ERROR_NULL;
      sd_bus_call(q->bus,m,(uint64_t)(left * 1e6),&error,NULL);
      sd_bus_message_unref(m);
      bool retry = sd_bus_error_has_name(&error,SD_BUS_ERROR_UNKNOWN_METHOD) ||
                   sd_bus_error_has_name(&error,SD_BUS_ERROR_UNKNOWN_OBJECT);
      sd_bus_error_free(&error);
      if (!retry || seconds() + 0.005 >= deadline || sd_bus_wait(q->bus,5000) < 0) break;
   }
   sd_bus_message_unref(q->pending);
   sd_bus_message_unref(q->early);
   sd_bus_close_unref(q->bus);
   free(q);
}
static FilePicker *pickerStart(View *v, const char *title, const char *saveAs) {
   Platform *p = v->platform;
   if (!p || !p->parent) return NULL;
   FilePicker *q = calloc(1,sizeof *q);
   if (!q) return NULL;
   sd_bus_message *m = NULL;
   sd_id128_t id;
   char parent[48];
   snprintf(parent,sizeof parent,"x11:%lx",p->parent);
   /* Install the response match before asking the desktop to show anything. */
   if (sd_id128_randomize(&id) < 0 || sd_bus_open_user(&q->bus) < 0 ||
       sd_bus_match_signal_async(q->bus,NULL,PORTAL,NULL,REQUEST,"Response",portalResponse,NULL,q) < 0 ||
       sd_bus_add_match_async(q->bus,NULL,"type='signal',sender='org.freedesktop.DBus',"
          "interface='org.freedesktop.DBus',member='NameOwnerChanged',arg0='" PORTAL "'",
          portalOwner,NULL,q) < 0 ||
       sd_bus_message_new_method_call(q->bus,&m,PORTAL,DESKTOP,"org.freedesktop.portal.FileChooser",
                                      *saveAs ? "SaveFile" : "OpenFile") < 0 ||
       sd_bus_message_append(m,"ss",parent,title) < 0 ||
       sd_bus_message_open_container(m,'a',"{sv}") < 0 ||
       sd_bus_message_append(m,"{sv}","handle_token","s",sd_id128_to_string(id,q->token)) < 0 ||
       sd_bus_message_append(m,"{sv}","filters","a(sa(us))",2,"MIDI SysEx (*.syx)",1,0U,"*.[sS][yY][xX]",
                             "All files",1,0U,"*") < 0 ||
       (*saveAs && sd_bus_message_append(m,"{sv}","current_name","s",saveAs) < 0)) goto fail;
   const char *folder = mt_ui_wave_browser(v->p)->folder;
   if (*folder &&
       (sd_bus_message_open_container(m,'e',"sv") < 0 ||
        sd_bus_message_append(m,"s","current_folder") < 0 ||
        sd_bus_message_open_container(m,'v',"ay") < 0 ||
        sd_bus_message_append_array(m,'y',folder,strlen(folder)+1) < 0 ||
        sd_bus_message_close_container(m) < 0 || sd_bus_message_close_container(m) < 0)) goto fail;
   if (sd_bus_message_close_container(m) < 0) goto fail;
   q->pending = m;
   return q;
fail:
   q->status = PICK_ERROR;
   sd_bus_message_unref(m);
   pickerDismiss(q);
   return NULL;
}
static int pickerPoll(View *v, FilePicker *q, char *path) {
   for (int i = 0; i < 16 && q->status == PICK_WAIT; ++i) {
      /* Do not send a request until we can also address its Close,
       * even if the host tears down the view within this same tick. */
      if (q->pending && sd_bus_is_ready(q->bus) > 0) {
         if (sd_bus_call_async(q->bus,NULL,q->pending,portalReply,q,0) < 0) {
            q->status = PICK_ERROR;
            break;
         }
         q->pending = sd_bus_message_unref(q->pending);
      }
      int r = sd_bus_process(q->bus,NULL);
      if (r < 0) q->status = PICK_ERROR;
      if (r <= 0) break;
   }
   Platform *p = v->platform;
   if (q->status == PICK_OK) strcpy(path,q->path);
   if (q->status != PICK_WAIT && p->child) {
      Window focus;
      int revert;
      XGetInputFocus(p->display,&focus,&revert);
      XWindowAttributes attr;
      if (focus == p->parent && XGetWindowAttributes(p->display,p->child,&attr) && attr.map_state == IsViewable)
         XSetInputFocus(p->display,p->child,RevertToParent,CurrentTime);
   }
   return q->status;
}
#undef PORTAL
#undef DESKTOP
#undef REQUEST
