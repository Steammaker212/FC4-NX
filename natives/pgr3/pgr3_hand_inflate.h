// From pgr3-nx's app/src/cpu/hot/pgr3_hand_inflate.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// ---------------------------------------------------------------------------------------------------------------------
// sub_821B12D0 - inflate(strm = r3, flush = r4), zlib 1.2.1 built with GUNZIP (the modes: HEAD 0, TYPE 11, TYPEDO 12,
// CHECK 24, DONE 26, BAD 27, MEM 28; read from the code: `cmpwi 11` -> 12 at the entry, `li r22,27`, the jump table's
// bound 28). The guest's z_stream (56 bytes, the size inflateInit2_ checks): next_in +0, avail_in +4, total_in +8,
// next_out +12, avail_out +16, total_out +20, msg +24, state +28, zalloc +32, zfree +36, opaque +40, data_type +44,
// adler +48. Its inflate_state (inflateReset / inflateInit2_ write these): mode +0, last +4, wrap +8, havedict +12,
// flags +16, check +20, total +24, wbits +28, wsize +32, whave +36, write +40, window +44, hold +48, bits +52, length
// +56 .. next +100, lens +104, work +744, codes +1320.
//
// Console (London race, play_20261202b): the two loader threads XT@82252AB0 in it about 20 % of a core between them,
// on the cores the game thread uses (Tokyo's route: 0.4 %). Its callers: sub_821A05E0 (inflateReset, a whole block in,
// inflate(Z_FINISH), then all the input must be used: the archives' blocks), sub_824C5F68 (zlib's uncompress()) and
// sub_821A0548 (streaming, Z_FULL_FLUSH, Z_OK accepted).
//
// What the native does: a call on a fresh zlib stream (mode HEAD, wrap 1, no window yet, wbits 8-15) that holds the
// whole stream and room for all of its output is decoded by the host's zlib (app/src/pgr3_inflate.cpp, devkitPro's
// zlib 1.3.1) straight into the guest's output, and the guest's fields are set as 1.2.1 leaves them at DONE: next_in /
// avail_in / total_in by the bytes used (the header, the deflate data and the Adler-32: 1.2.1's CHECK reads exactly
// those, BYTEBITS having dropped the last byte's padding), next_out / avail_out / total_out by the bytes made, adler =
// state->check = the Adler-32, data_type = 64 (bits 0 + last), mode DONE, last 1, flags 0, total += made, hold 0, bits
// 0; return Z_STREAM_END. wsize / whave / write / window stay as they were (1.2.1 calls updatewindow only below CHECK
// or with a window). Everything else declines before writing: a stream in progress (the streaming caller after its
// first call), raw or gzip wrapping, a stream that does not end in this call or is corrupt (the host's decode is
// thrown away; the copy then decodes from the start, so the output bytes it rewrites are the same), overlapping
// ranges.
// INEXACT (hand.txt `inexact`): the decoded bytes, the z_stream and every state field zlib reads after DONE are the
// original's; zlib's own scratch is not rebuilt (length, offset, extra, lencode, distcode, lenbits, distbits, ncode,
// nlen, ndist, have, next, lens[], work[], codes[]: the Huffman tables of the last block), nor the original's stack
// frame. Only zlib reads them, only before DONE, and inflateReset points lencode / distcode / next back at codes.
// pgr3_inflate_verify = N: the next N eligible calls run the original (C::__imp__sub_821B12D0) and the host's decode of
// the same input is compared with what it left (pgr3_inflate.cpp logs "[inflate] verify").
namespace inflate_host {
// app/src/pgr3_inflate.cpp (the Switch build; elsewhere both say no and the copy runs).
struct Done {
  uint32_t consumed, produced, adler;
};
bool Decode(const uint8_t* in, uint32_t in_n, uint8_t* out, uint32_t out_n, uint32_t wbits, Done& d);
bool VerifyTake();
void VerifyCheck(const uint8_t* in, uint32_t in_n, const uint8_t* guest_out, uint32_t avail_out, uint32_t wbits,
                 int32_t guest_ret, const uint32_t* strm_before, const uint32_t* state_before,
                 const uint32_t* strm_after, const uint32_t* state_after);
}  // namespace inflate_host

namespace n_821B12D0 {

inline constexpr uint32_t kHead = 0, kDone = 26;
inline thread_local bool t_inner = false;  // the verify's own call of the original: the copy runs

[[gnu::always_inline]] inline bool Apart(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return uint64_t(a) + n <= b || uint64_t(b) + m <= a;
}

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN821B12D0)) [[unlikely]] return false;
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    return false;
  } else {
    using pgr3::LdW;
    using pgr3::StW;
    if (t_inner) [[unlikely]] return false;
    const uint32_t strm = ctx.r3.u32;
    if (!strm || !detail::Straight(strm, 56)) return false;
    const uint32_t state = LdW(base, strm + 28);
    if (!state || !detail::Straight(state, 56)) return false;
    const uint32_t next_in = LdW(base, strm + 0), avail_in = LdW(base, strm + 4);
    const uint32_t next_out = LdW(base, strm + 12), avail_out = LdW(base, strm + 16);
    if (!next_in || !avail_in || !next_out || !avail_out) return false;
    if (LdW(base, state + 0) != kHead || LdW(base, state + 8) != 1u || LdW(base, state + 32) != 0) return false;
    const uint32_t wbits = LdW(base, state + 28);
    if (wbits < 8 || wbits > 15) return false;
    if (!detail::Straight(next_in, avail_in) || !detail::Straight(next_out, avail_out)) return false;
    if (!Apart(next_in, avail_in, next_out, avail_out) || !Apart(strm, 56, next_out, avail_out) ||
        !Apart(state, 56, next_out, avail_out) || !Apart(strm, 56, state, 56))
      return false;

    if (inflate_host::VerifyTake()) [[unlikely]] {
      uint32_t sb[14], stb[14], sa[14], sta[14];
      for (uint32_t i = 0; i < 14; ++i) {
        sb[i] = LdW(base, strm + 4 * i);
        stb[i] = LdW(base, state + 4 * i);
      }
      t_inner = true;
      C::__imp__sub_821B12D0(ctx, base, s);
      t_inner = false;
      for (uint32_t i = 0; i < 14; ++i) {
        sa[i] = LdW(base, strm + 4 * i);
        sta[i] = LdW(base, state + 4 * i);
      }
      // (inflate never writes its input, and the input and output were found apart above: still the input it had)
      inflate_host::VerifyCheck(::banjo::hot::Raw(base, next_in), avail_in, ::banjo::hot::Raw(base, next_out),
                                avail_out, wbits, int32_t(ctx.r3.u32), sb, stb, sa, sta);
      return true;  // (the original answered)
    }

    inflate_host::Done d;
    if (!inflate_host::Decode(::banjo::hot::Raw(base, next_in), avail_in, ::banjo::hot::Raw(base, next_out),
                              avail_out, wbits, d))
      return false;
    s.Hand(kN821B12D0, d.produced);
    if (d.produced) ::banjo::hot::Card(base, next_out, d.produced);
    StW(base, strm + 0, next_in + d.consumed);
    StW(base, strm + 4, avail_in - d.consumed);
    StW(base, strm + 8, LdW(base, strm + 8) + d.consumed);
    StW(base, strm + 12, next_out + d.produced);
    StW(base, strm + 16, avail_out - d.produced);
    StW(base, strm + 20, LdW(base, strm + 20) + d.produced);
    StW(base, strm + 44, 64);  // data_type: bits 0 + 64 (last), not TYPE
    StW(base, strm + 48, d.adler);
    StW(base, state + 0, kDone);
    StW(base, state + 4, 1);   // last
    StW(base, state + 16, 0);  // flags: a zlib header
    StW(base, state + 20, d.adler);
    StW(base, state + 24, LdW(base, state + 24) + d.produced);
    StW(base, state + 48, 0);  // hold
    StW(base, state + 52, 0);  // bits
    ctx.r3.u64 = 1;            // Z_STREAM_END
    return true;
  }
}

}  // namespace n_821B12D0
