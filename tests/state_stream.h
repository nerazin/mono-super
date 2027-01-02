/* Short reads and writes for both test hosts. SPDX-License-Identifier: GPL-3.0-only */
typedef struct { IBStream stream; size_t at, size, capacity; unsigned char *data; } State;
static int64_t write_bytes(const clap_ostream_t *out, const void *src, uint64_t n) {
   State *st = out->ctx;
   if (n > 1493) n = 1493;   /* short writes */
   if (n + st->size > st->capacity) {
      st->capacity = 2 * (n + st->size);
      st->data = realloc(st->data, st->capacity);
      CHECK(st->data, "state allocation");
   }
   memcpy(st->data + st->size, src, (size_t)n);
   st->size += n;
   return (int64_t)n;
}
static int64_t read_bytes(const clap_istream_t *in, void *dst, uint64_t n) {
   State *st = in->ctx;
   if (n > st->size - st->at) n = st->size - st->at;
   if (n > 2029) n = 2029;
   memcpy(dst, st->data + st->at, (size_t)n);
   st->at += n;
   return (int64_t)n;
}
static Result VCALL stream_read(void *p, void *dst, int32_t n, int32_t *done) {
   *done = (int32_t)read_bytes(&(clap_istream_t){p, read_bytes}, dst, n);
   return *done == n ? OK : NO;
}
static Result VCALL stream_write(void *p, void *src, int32_t n, int32_t *done) {
   *done = (int32_t)write_bytes(&(clap_ostream_t){p, write_bytes}, src, n);
   return OK;
}
