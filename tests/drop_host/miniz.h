#pragma once
// Host adapter for the ESP32-S3 mask ROM's streaming miniz API. zlib validates
// the same streams here. The actual ROM inflater still needs a board test.
#include <zlib.h>
#define TINFL_LZ_DICT_SIZE 32768
#define TINFL_FLAG_PARSE_ZLIB_HEADER 1
#define TINFL_FLAG_HAS_MORE_INPUT 2
#define TINFL_STATUS_DONE 0
#define TINFL_STATUS_NEEDS_MORE_INPUT 1
#define TINFL_STATUS_HAS_MORE_OUTPUT 2
#define mz_crc32 crc32

struct tinfl_decompressor {
  z_stream stream{};
  void clear() {
    if (stream.state) inflateEnd(&stream);
    stream = {};
  }
  ~tinfl_decompressor() { clear(); }
};

inline void tinfl_init(tinfl_decompressor *c) { c->clear(); }

inline int tinfl_decompress(tinfl_decompressor *c, const uint8_t *in, size_t *used,
                           uint8_t *, uint8_t *out, size_t *produced, uint32_t flags) {
  z_stream &s = c->stream;
  if (!s.state && inflateInit2(&s, flags & TINFL_FLAG_PARSE_ZLIB_HEADER ? 15 : -15) != Z_OK)
    return -1;
  s.next_in = const_cast<uint8_t *>(in);
  s.avail_in = *used;
  s.next_out = out;
  s.avail_out = *produced;
  int rc = inflate(&s, Z_NO_FLUSH);
  *used -= s.avail_in;
  *produced -= s.avail_out;
  if (rc == Z_STREAM_END) return TINFL_STATUS_DONE;
  if (rc != Z_OK) return -1;
  return s.avail_out ? TINFL_STATUS_NEEDS_MORE_INPUT : TINFL_STATUS_HAS_MORE_OUTPUT;
}
