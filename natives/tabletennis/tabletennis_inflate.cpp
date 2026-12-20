// tabletennis-nx (2026-12-12): the host side of the inflate native (app/src/cpu/hot/tabletennis_hand_inflate.h,
// sub_823F8240): one host stream for each guest z_stream. The Switch: devkitPro's portlibs zlib (1.3.1), as pgr3-nx's. The
// PC has no zlib in this SDK: miniz (public domain), the copy already in the tree under smol-v's tests.
#include <rex/logging.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

#if defined(__SWITCH__)
#include <zlib.h>
#else
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "../thirdparty/reblue-XenosRecomp/thirdparty/smol-v/testing/external/miniz/miniz.c"
#endif

namespace banjo::hand::tt_inflate {

struct Io {
  const uint8_t* in;
  uint32_t avail_in;
  uint8_t* out;
  uint32_t avail_out;
  int32_t ret;
};

namespace {

#if defined(__SWITCH__)
struct Stream {
  z_stream z{};
  bool made = false;
  bool Start() {
    if (made) return inflateReset(&z) == Z_OK;
    return made = inflateInit2(&z, -15) == Z_OK;
  }
  int Run(int flush) { return inflate(&z, flush); }
  ~Stream() {
    if (made) inflateEnd(&z);
  }
};
#else
struct Stream {
  mz_stream z{};
  bool made = false;
  bool Start() {
    if (made) mz_inflateEnd(&z);
    z = {};
    return made = mz_inflateInit2(&z, -15) == MZ_OK;
  }
  int Run(int flush) { return mz_inflate(&z, flush); }
  ~Stream() {
    if (made) mz_inflateEnd(&z);
  }
};
#endif

std::mutex g_mutex;
std::unordered_map<uint32_t, std::unique_ptr<Stream>> g_streams;

}  // namespace

bool Step(uint32_t strm, bool fresh, int32_t flush, Io& io) {
  Stream* stream = nullptr;
  {
    // The map only: a stream belongs to the thread reading its file, as the guest's z_stream does.
    std::lock_guard lock(g_mutex);
    auto& slot = g_streams[strm];
    if (!slot) {
      if (!fresh) {
        g_streams.erase(strm);
        return false;
      }
      slot = std::make_unique<Stream>();
    }
    stream = slot.get();
  }
  if (fresh && !stream->Start()) return false;
  stream->z.next_in = const_cast<uint8_t*>(io.in);
  stream->z.avail_in = io.avail_in;
  stream->z.next_out = io.out;
  stream->z.avail_out = io.avail_out;
  io.ret = stream->Run(flush);
  if (io.ret < 0 && io.ret != -5) {  // a stream the host cannot read: said, the first few times
    static std::atomic<uint32_t> told{0};
    if (told.fetch_add(1) < 8)
      REXLOG_ERROR("[inflate] z_stream {:08X}{}: the host's decoder returned {} ({} bytes in, {} left; {} out, {} left; flush "
                   "{}; the input starts {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} {:02X})",
                   strm, fresh ? " (fresh)" : "", io.ret, io.avail_in, uint32_t(stream->z.avail_in), io.avail_out,
                   uint32_t(stream->z.avail_out), flush, io.in[0], io.in[1], io.in[2], io.in[3], io.in[4], io.in[5],
                   io.in[6], io.in[7]);
  }
  io.avail_in = uint32_t(stream->z.avail_in);
  io.avail_out = uint32_t(stream->z.avail_out);
  if (io.ret == 1) {
    std::lock_guard lock(g_mutex);
    g_streams.erase(strm);
  }
  return true;
}

}  // namespace banjo::hand::tt_inflate
