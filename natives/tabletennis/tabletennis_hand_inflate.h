// tabletennis-nx (2026-12-12): zlib 1.2.1's inflate() (sub_823F8240; inflate_fast is sub_823F9B28) on the host's zlib,
// from pgr3-nx's native of sub_821B12D0 in the natives library (its pgr3_hand_inflate.h: the same zlib, 0.96 of the same
// instructions). Included inside `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// PGR3 hands inflate() whole blocks, and its native decodes a block in one call. This game's archives (RPF0: one raw
// deflate stream an entry) are read by sub_822E57A8, which feeds 4 KB of the file at a time and stops when the reader's
// buffer is full, so a stream takes many calls. Here the host keeps a stream of its own for each guest z_stream
// (app/src/tabletennis_inflate.cpp, by the z_stream's address: the archives' file slots, a fixed array) and every call of
// that stream continues it.
//
// The guest's z_stream (inflateInit2_'s 56 bytes): next_in +0, avail_in +4, total_in +8, next_out +12, avail_out +16,
// total_out +20, msg +24, state +28, data_type +44, adler +48. Its inflate_state: mode +0, last +4, wrap +8, total +24, wbits
// +28, window +44, hold +48, bits +52.
//   - A call on a fresh raw stream (mode HEAD, wrap 0, no window) starts a host stream; the guest's mode becomes kOurs, a
//     value zlib does not have, so a later call is known. inflateReset and inflateInit2 set the mode back to HEAD: a fresh
//     stream again. inflateEnd frees the state (it looks at the window only, which stays 0).
//   - After a call next_in / avail_in / total_in, next_out / avail_out / total_out and the state's total move by what the
//     host used and made; the return value is the host's. At the stream's end the mode is DONE, as zlib leaves it, and the
//     host's stream goes.
//   - Everything else (a zlib or gzip header, a window already there) declines: the copy decodes as before.
// INEXACT (hand.txt `inexact`): the decoded bytes are the original's (deflate has one decoding); zlib's scratch in the
// state (the tables, hold and bits in mid-stream) and its 32 KB window are not made. Only zlib reads them, and with kOurs
// in the mode it does not.
// The PC check (tabletennis_hand_check) feeds the same input to the game's own inflate() on a guest stream of its own and
// compares every decoded byte.
namespace tt_inflate {
struct Io {
  const uint8_t* in;
  uint32_t avail_in;
  uint8_t* out;
  uint32_t avail_out;
  int32_t ret;  // zlib's return value
};
// One inflate() call on the host stream of the guest z_stream `strm` (fresh: from its start). false: no host stream could
// be made (only with fresh; nothing used).
bool Step(uint32_t strm, bool fresh, int32_t flush, Io& io);
// No guard is set up (banjo_cpu_verify, banjo_hot_guard_calls, banjo_hot_guard_period): the guard replays calls, which a
// host stream cannot follow, and the copy cannot take over a stream of the host's.
bool Allowed() noexcept;
// cpu/tabletennis_hand_check.cpp (the PC): the same input through the game's own inflate().
void Check(PPCContext& ctx, uint8_t* base, uint32_t strm, bool fresh, const uint8_t* in, uint32_t used,
           const uint8_t* out, uint32_t made);
}  // namespace tt_inflate

namespace n_823F8240 {

inline constexpr uint32_t kHead = 0, kDone = 26, kBad = 27, kOurs = 0x54540001u;

template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using tt::LdW;
  using tt::StW;
  const uint32_t strm = ctx.r3.u32;
  if (!strm || !detail::Straight(strm, 56)) [[unlikely]] return false;
  const uint32_t state = LdW(base, strm + 28);
  if (!state || !detail::Straight(state, 56)) [[unlikely]] return false;
  const bool ours = LdW(base, state) == kOurs;
  if (!ours) {
    if (!tt::On(kN823F8240) || !tt::Runs<S>() || !tt_inflate::Allowed()) [[unlikely]] return false;
    if (LdW(base, state) != kHead || LdW(base, state + 8) != 0 || LdW(base, state + 44) != 0 ||
        LdW(base, state + 28) != 15u)
      return false;
  }
  const uint32_t next_in = LdW(base, strm), avail_in = LdW(base, strm + 4);
  const uint32_t next_out = LdW(base, strm + 12), avail_out = LdW(base, strm + 16);
  const bool plain = next_out && (next_in || !avail_in) && detail::Straight(next_in, avail_in ? avail_in : 1) &&
                     detail::Straight(next_out, avail_out ? avail_out : 1) &&
                     !tt::Overlap(next_in, avail_in, next_out, avail_out) &&
                     !tt::Overlap(strm, 56, next_out, avail_out) && !tt::Overlap(state, 56, next_out, avail_out);
  if (!plain) [[unlikely]] {
    if (!ours) return false;
    ctx.r3.s64 = -2;  // Z_STREAM_ERROR (a stream of ours cannot go back to the copy)
    return true;
  }
  tt_inflate::Io io{::banjo::hot::Raw(base, next_in), avail_in, ::banjo::hot::Raw(base, next_out), avail_out, 0};
  // Z_SYNC_FLUSH always: link-time code generation saw its one caller pass 2 and dropped the parameter (the original never
  // reads r4, so the copies do not hand it over).
  if (!tt_inflate::Step(strm, !ours, 2, io)) [[unlikely]] {
    if (!ours) return false;
    ctx.r3.s64 = -2;
    return true;
  }
  const uint32_t used = avail_in - io.avail_in, made = avail_out - io.avail_out;
  s.Hand(kN823F8240, made);
#if TT_HAND_CHECK
  if (tt::CheckWanted(kN823F8240)) [[unlikely]]
    tt_inflate::Check(ctx, base, strm, !ours, ::banjo::hot::Raw(base, next_in), used, ::banjo::hot::Raw(base, next_out),
                      made);
#endif
  if (made) ::banjo::hot::Card(base, next_out, made);
  StW(base, strm, next_in + used);
  StW(base, strm + 4, io.avail_in);
  StW(base, strm + 8, LdW(base, strm + 8) + used);
  StW(base, strm + 12, next_out + made);
  StW(base, strm + 16, io.avail_out);
  StW(base, strm + 20, LdW(base, strm + 20) + made);
  StW(base, state + 24, LdW(base, state + 24) + made);
  const bool done = io.ret == 1, bad = io.ret < 0 && io.ret != -5;  // Z_STREAM_END; not Z_BUF_ERROR
  StW(base, strm + 44, done ? 64u : 0u);                          // data_type: no bits left, the last block
  StW(base, state, done ? kDone : bad ? kBad : kOurs);
  if (done) {
    StW(base, state + 4, 1);   // last
    StW(base, state + 48, 0);  // hold
    StW(base, state + 52, 0);  // bits
  }
  ctx.r3.s64 = io.ret;
  return true;
}

}  // namespace n_823F8240
