/* Expose the same automation tree as CLAP. One unit per path component,
 * from the range and track down to the machine data page.
 * SPDX-License-Identifier: GPL-3.0-only */
static int unit_path(Instrument *s, const char *path, bool create) {
   int parent = 0;
   while (*path) {
      size_t length = strcspn(path,"/");
      if (!length || length >= sizeof s->units[0].name) return -1;
      int i = 1;
      while (i < s->unit_count) {
         const Group *g = &s->units[i];
         if (g->parent == parent && !strncmp(g->name,path,length) && !g->name[length]) break;
         ++i;
      }
      if (i == s->unit_count) {
         if (!create || i == V_UNITS) return -1;
         Group *g = &s->units[s->unit_count++];
         g->parent = parent;
         memcpy(g->name,path,length);
         g->name[length] = 0;
      }
      parent = i;
      path += length;
      if (*path == '/') ++path;
   }
   return parent;
}
static int32_t VCALL group_count(void *ptr) { return OWNER(Instrument,ptr,groups)->unit_count; }
static Result VCALL group_info(void *ptr, int32_t i, UnitInfo *info) {
   Instrument *s = OWNER(Instrument,ptr,groups);
   if (!info || i < 0 || i >= s->unit_count) return INVALID;
   *info = (UnitInfo){.id = i, .parentUnitId = s->units[i].parent, .programListId = Steinberg_Vst_kNoProgramListId};
   to_utf16(info->name,s->units[i].name);
   return OK;
}
static int32_t VCALL selected_group(void *ptr) { return OWNER(Instrument,ptr,groups)->selected; }
static Result VCALL select_group(void *ptr, int32_t id) {
   Instrument *s = OWNER(Instrument,ptr,groups);
   if (id < 0 || id >= s->unit_count) return INVALID;
   s->selected = id;
   return OK;
}
/* Routing is determined by the kit. Buses have no per-track program lists. */
static Result VCALL bus_group(void *ptr, int32_t type, int32_t dir, int32_t bus, int32_t channel, int32_t *id) {
   (void)ptr; (void)type; (void)dir; (void)bus; (void)channel; (void)id;
   return NO;
}
static int32_t VCALL no_programs(void *ptr) { (void)ptr; return 0; }
static Result VCALL no_list(void *ptr, int32_t index, ProgramListInfo *info) {
   (void)ptr; (void)index; (void)info;
   return NO;
}
static Result VCALL no_program(void *ptr, int32_t list, int32_t index, String128 name) {
   (void)ptr; (void)list; (void)index; (void)name;
   return NO;
}
static Result VCALL no_attribute(void *ptr, int32_t list, int32_t index, const char *key, String128 value) {
   (void)key;
   return no_program(ptr,list,index,value);
}
static Result VCALL no_pitches(void *ptr, int32_t list, int32_t index) {
   return no_program(ptr,list,index,NULL);
}
static Result VCALL no_pitch(void *ptr, int32_t list, int32_t index, int16_t midi, String128 name) {
   (void)midi;
   return no_program(ptr,list,index,name);
}
static Result VCALL no_unit_data(void *ptr, int32_t list, int32_t index, IBStream *data) {
   (void)data;
   return no_program(ptr,list,index,NULL);
}
