// pgr4_fast_crt.h, part 2: the wide printf family (_woutput 828E83E0, _woutput_s 828E8F28, _vswprintf_s_l 828DA2C0,
// _snwprintf 828DBF60, swprintf_s 828DC480, swprintf 828DC358, _vswprintf_l 828E4510).
// Included by pgr4_fast_crt.h only (inside namespace banjo::hand).
//
// The natives of this week (pgr4_sdk_format_natives.h) run every format through RunW, a transcription of the original's state
// machine (a table lookup, a switch and an output check for every character, a 64-bit division for every digit). Here the
// formats the game uses are parsed directly: literal runs are copied as the guest's own big-endian bytes, and a conversion
// %[-0]*[1-9][0-9]*(.[0-9]*)?(h)?{d i u x X} / %[-0]*[1-9][0-9]*(.[0-9]*)? {s c} is formatted (and "%%" gives one '%') into the output buffer in the
// guest's byte order. Anything else (any other flag, '*', size prefix, conversion, a format that ends inside a
// specification, a width or precision of more than 4 digits, a character 0xFFFF, more than 4096 characters, a locale whose
// MB_CUR_MAX is 0, a string argument beyond 4096 characters) makes FastW return false and the SAME call is run again, from the
// start, by the old RunW: the result of a call is therefore the old native's result in every case (the old native is exact, see
// natives-work/pgr4/format/notes.md); FastW only has to agree with RunW where it answers.

namespace pgr4fast {

// The output as the guest wants it: big-endian halfwords.
struct OutB {
  alignas(8) uint8_t b[2 * sdkfmt::kMaxOut + 16];
  uint32_t n = 0;  // characters
};

[[gnu::always_inline]] inline uint32_t G16(const uint8_t* g) {  // a big-endian halfword
  uint16_t v;
  std::memcpy(&v, g, 2);
  return __builtin_bswap16(v);
}

// Decimal digits of v (v != 0 gives at least one): into d[0..nd), most significant first. Returns nd (0 for v == 0).
[[gnu::always_inline]] inline uint32_t DecDigits(uint32_t v, uint8_t* d) {
  uint8_t t[10];
  uint32_t k = 0;
  while (v) {
    const uint32_t q = v / 10u;
    t[k++] = uint8_t('0' + (v - q * 10u));
    v = q;
  }
  for (uint32_t i = 0; i < k; ++i) d[i] = t[k - 1 - i];
  return k;
}
[[gnu::always_inline]] inline uint32_t HexDigits(uint32_t v, uint8_t* d, uint8_t letterBase) {
  uint32_t k = v == 0 ? 0u : uint32_t(8 - (__builtin_clz(v) >> 2));
  for (uint32_t i = 0; i < k; ++i) {
    const uint32_t nib = (v >> (4 * (k - 1 - i))) & 15u;
    d[i] = uint8_t(nib < 10 ? '0' + nib : letterBase + (nib - 10));
  }
  return k;
}

// Returns true when the call is answered (o, rd and va are filled as RunW would fill them); false: run RunW instead.
[[gnu::noinline]] inline bool FastW(uint8_t* base, uint32_t fmtp, sdkfmt::Va& va, bool counting, OutB& o, sdkfmt::Reads& rd) {
  constexpr uint32_t kMax = sdkfmt::kMaxOut;
  uint32_t p = fmtp;  // guest address of the next format character
  uint32_t n = 0;     // characters out
  int mb = -1;        // MB_CUR_MAX test of the wide cores' digit widening, made when the first digit is needed
  for (;;) {
    // ---- a run of ordinary characters ----
    const uint8_t* g = ::banjo::hot::Raw(base, p);
    uint32_t len = 0;
    for (;;) {
      uint16_t c;
      std::memcpy(&c, g + 2 * len, 2);
      if (c == 0 || c == 0x2500u /* '%' */) break;
      if (c == 0xFFFFu && !counting) return false;  // WEOF: the original stops
      ++len;
    }
    if (len) {
      if (n + len > kMax) return false;
      if (!sdkfmt::Straight(p, 2 * len)) return false;
      std::memcpy(o.b + 2 * n, g, 2 * len);
      n += len;
      p += 2 * len;
      g += 2 * len;
    }
    const uint32_t c0 = G16(g);
    if (c0 == 0) break;
    // ---- a conversion: g points at '%' ----
    uint32_t q = p + 2;
    uint32_t flags = 0;  // 4 '-', 8 '0'
    uint32_t c = G16(::banjo::hot::Raw(base, q));
    if (c == '%') {  // "%%": one '%'
      if (n + 1 > kMax) return false;
      o.b[2 * n] = 0;
      o.b[2 * n + 1] = '%';
      ++n;
      p = q + 2;
      continue;
    }
    while (c == '-' || c == '0') {
      flags |= c == '-' ? 4u : 8u;
      q += 2;
      c = G16(::banjo::hot::Raw(base, q));
    }
    uint32_t width = 0;
    if (c >= '1' && c <= '9') {
      uint32_t nd = 0;
      do {
        width = width * 10u + (c - '0');
        if (++nd > 4) return false;
        q += 2;
        c = G16(::banjo::hot::Raw(base, q));
      } while (c >= '0' && c <= '9');
    }
    int32_t prec = -1;
    if (c == '.') {
      prec = 0;
      uint32_t nd = 0;
      q += 2;
      c = G16(::banjo::hot::Raw(base, q));
      while (c >= '0' && c <= '9') {
        prec = prec * 10 + int32_t(c - '0');
        if (++nd > 4) return false;
        q += 2;
        c = G16(::banjo::hot::Raw(base, q));
      }
      if (prec > 512) return false;
    }
    bool half = false;
    if (c == 'h') {
      half = true;
      q += 2;
      c = G16(::banjo::hot::Raw(base, q));
    }
    uint8_t dig[16];
    uint32_t nd = 0;       // digits of a number
    uint32_t pl = 0;       // sign characters
    uint8_t sign = 0;
    uint32_t sp = 0, slen = 0;  // a string
    uint32_t cch = 0;
    uint32_t textLen;
    uint32_t zeros = 0;
    int kind;  // 0 number, 1 string, 2 character
    switch (c) {
      case 'd':
      case 'i': {
        uint32_t w = va.Next32();
        if (half) w = uint32_t(int32_t(int16_t(w)));
        const bool neg = int32_t(w) < 0;
        const uint32_t mag = neg ? 0u - w : w;
        if (neg) {
          sign = '-';
          pl = 1;
        }
        nd = DecDigits(mag, dig);
        kind = 0;
        break;
      }
      case 'u': {
        uint32_t w = va.Next32();
        if (half) w &= 0xFFFFu;
        nd = DecDigits(w, dig);
        kind = 0;
        break;
      }
      case 'x':
      case 'X': {
        uint32_t w = va.Next32();
        if (half) w &= 0xFFFFu;
        nd = HexDigits(w, dig, c == 'x' ? 'a' : 'A');
        kind = 0;
        break;
      }
      case 's': {
        if (half) return false;
        sp = va.Next32();
        if (sp == 0) sp = sdkfmt::R32(base, sdkfmt::Cfg::kWNullStringPtr);
        const int32_t lim = prec == -1 ? 0x7FFFFFFF : prec;
        const uint8_t* sg = ::banjo::hot::Raw(base, sp);
        uint32_t k = 0;
        while (int32_t(k) < lim) {
          uint16_t ch;
          std::memcpy(&ch, sg + 2 * k, 2);
          if (ch == 0) break;
          if (ch == 0xFFFFu && !counting) return false;
          ++k;
          if (k > kMax) return false;
        }
        if (k && !sdkfmt::Straight(sp, 2 * k)) return false;
        slen = k;
        rd.Add(sp, 2ull * k + 2u);
        kind = 1;
        break;
      }
      case 'c': {
        if (half) return false;
        cch = va.Next32() & 0xFFFFu;
        if (cch == 0xFFFFu && !counting) return false;
        kind = 2;
        break;
      }
      default:
        return false;
    }
    if (kind == 0) {
      if (prec >= 0) flags &= ~8u;
      const uint32_t pe = prec < 0 ? 1u : uint32_t(prec);
      textLen = nd > pe ? nd : pe;
      zeros = textLen - nd;
      if (textLen > 0) {
        if (mb < 0) {
          const uint32_t locRec = sdkfmt::R32(base, sdkfmt::Cfg::kLocaleHolder);
          mb = (locRec != 0 && sdkfmt::R32(base, locRec + 172u) != 0) ? 1 : 0;
        }
        if (!mb) return false;
      }
    } else if (kind == 1) {
      textLen = slen;
    } else {
      textLen = 1;
    }
    const int32_t pad = int32_t(width - textLen - pl);
    uint32_t total = textLen + pl;
    if (pad > 0) total += uint32_t(pad);
    if (n + total > kMax) return false;
    uint8_t* d = o.b + 2 * n;
    if (!(flags & 12u) && pad > 0) {
      for (int32_t i = 0; i < pad; ++i) {
        d[0] = 0;
        d[1] = ' ';
        d += 2;
      }
    }
    if (pl) {
      d[0] = 0;
      d[1] = sign;
      d += 2;
    }
    if ((flags & 8u) && !(flags & 4u) && pad > 0) {
      for (int32_t i = 0; i < pad; ++i) {
        d[0] = 0;
        d[1] = '0';
        d += 2;
      }
    }
    if (kind == 0) {
      for (uint32_t i = 0; i < zeros; ++i) {
        d[0] = 0;
        d[1] = '0';
        d += 2;
      }
      for (uint32_t i = 0; i < nd; ++i) {
        d[0] = 0;
        d[1] = dig[i];
        d += 2;
      }
    } else if (kind == 1) {
      if (slen) std::memcpy(d, ::banjo::hot::Raw(base, sp), 2 * slen);
      d += 2 * slen;
    } else {
      d[0] = uint8_t(cch >> 8);
      d[1] = uint8_t(cch);
      d += 2;
    }
    if ((flags & 4u) && pad > 0) {
      for (int32_t i = 0; i < pad; ++i) {
        d[0] = 0;
        d[1] = ' ';
        d += 2;
      }
    }
    n += total;
    p = q + 2;
  }
  rd.Add(fmtp, uint64_t(p - fmtp) + 2u);
  o.n = n;
  return !rd.full && !va.bad;
}

// The old RunW with its own 8 KB buffer (kept out of line so that the entry natives' frames do not carry it).
[[gnu::noinline]] inline bool RunOldW(uint8_t* base, uint32_t fmtp, sdkfmt::Va& va, bool secure, bool counting, OutB& o, sdkfmt::Reads& rd) {
  sdkfmt::OutW ow;
  ow.counting = counting;
  if (!sdkfmt::RunW(base, fmtp, va, secure, ow, rd)) return false;
  for (uint32_t i = 0; i < ow.n; ++i) {
    o.b[2 * i] = uint8_t(ow.b[i] >> 8);
    o.b[2 * i + 1] = uint8_t(ow.b[i]);
  }
  o.n = ow.n;
  return true;
}

// FastW, or (when it does not answer) RunW from the start with fresh state; the result in o as big-endian halfwords.
template <int Bit>
[[gnu::always_inline]] inline bool RunAnyW(uint8_t* base, uint32_t fmtp, sdkfmt::Va& va, bool secure, bool counting, OutB& o,
                                           sdkfmt::Reads& rd) {
  const sdkfmt::Va va0 = va;
  if (FastW(base, fmtp, va, counting, o, rd)) [[likely]] {
    PGR4_FAST_STAT(Bit * 100 + 0);
    return true;
  }
  va = va0;
  rd.n = 0;
  rd.full = false;
  if (!RunOldW(base, fmtp, va, secure, counting, o, rd)) {
    PGR4_FAST_STAT(Bit * 100 + 2);
    return false;
  }
  PGR4_FAST_STAT(Bit * 100 + 1);
  return true;
}

template <class S>
[[gnu::always_inline]] inline bool StoreWB(uint8_t* base, S& s, uint32_t dst, const OutB& o, bool term) {
  const uint32_t bytes = 2u * o.n + (term ? 2u : 0u);
  if (!s.Note(dst, bytes)) [[unlikely]] return false;
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  std::memcpy(d, o.b, 2u * o.n);
  if (term) {
    d[2 * o.n] = 0;
    d[2 * o.n + 1] = 0;
  }
  ::banjo::hot::Card(base, dst, bytes);
  return true;
}

template <class S>
[[gnu::always_inline]] inline bool WideTailB(PPCContext& ctx, uint8_t* base, S& s, const sdkfmt::Reads& rd, const sdkfmt::Va& va, uint32_t buf,
                                             const OutB& out, uint32_t cap, uint32_t r1, uint32_t lowGuard, uint32_t highGuard,
                                             uint32_t spillAt, uint32_t spillWords, const uint64_t* ov) {
  const uint32_t n = out.n;
  if (n >= cap) return false;
  if (!sdkfmt::Straight(buf, 2u * n + 2u)) return false;
  if (spillWords) {
    if (!sdkfmt::Straight(spillAt, 8u * spillWords) || rd.Hits(spillAt, 8u * spillWords)) return false;
  }
  if (!sdkfmt::Clear(rd, va, buf, 2ull * n + 2u, r1, lowGuard, highGuard)) return false;
  if (spillWords) {
    if (!s.Note(spillAt, 8u * spillWords)) [[unlikely]] return true;
    for (uint32_t i = 0; i < spillWords; ++i) sdkfmt::W64(base, spillAt + 8u * i, ov[i]);
  }
  if (!StoreWB(base, s, buf, out, true)) [[unlikely]] return true;
  ctx.r3.u64 = n;
  return true;
}

template <class S, int Bit>
[[gnu::always_inline]] inline bool WideCoreV2(PPCContext& ctx, uint8_t* base, S& s, bool secure) {
  const uint32_t strm = ctx.r3.u32, fmtp = ctx.r4.u32;
  if (fmtp == 0 || !sdkfmt::Straight(strm, 16) || strm == sdkfmt::Cfg::kIobStdout || strm == sdkfmt::Cfg::kIobStderr) return false;
  const uint32_t flag = sdkfmt::R32(base, strm + 12);
  if (!(flag & 0x40u)) return false;
  const uint32_t ptr = sdkfmt::R32(base, strm + 0), basep = sdkfmt::R32(base, strm + 8);
  const uint32_t cnt = sdkfmt::R32(base, strm + 4);
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  OutB out;
  if (!RunAnyW<Bit>(base, fmtp, va, secure, basep == 0, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (basep == 0) {
    ctx.r3.u64 = n;
    return true;
  }
  if (n != 0) {
    if (cnt > 0x80000001u || 2ull * n > cnt || ptr == 0 || !sdkfmt::Straight(ptr, 2u * n)) return false;
    if (!sdkfmt::Clear(rd, va, ptr, 2ull * n, ctx.r1.u32, 3000, 0)) return false;
    if (sdkfmt::Overlap(ptr, 2ull * n, strm, 16)) return false;
    if (!StoreWB(base, s, ptr, out, false)) [[unlikely]] return true;
    if (!s.Note(strm, 8)) [[unlikely]] return true;
    sdkfmt::W32(base, strm + 0, ptr + 2u * n);
    sdkfmt::W32(base, strm + 4, cnt - 2u * n);
    ::banjo::hot::Card(base, strm, 8);
  }
  ctx.r3.u64 = n;
  return true;
}

}  // namespace pgr4fast

// sub_828E8F28 _woutput_s (bit 9) and sub_828E83E0 _woutput (bit 8): the wide printf cores for string streams.
namespace n_828E8F28_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(9)) [[unlikely]] return n_828E8F28::Native(ctx, base, s);
  return pgr4fast::WideCoreV2<S, 9>(ctx, base, s, true);
}
}  // namespace n_828E8F28_v2
namespace n_828E83E0_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(8)) [[unlikely]] return n_828E83E0::Native(ctx, base, s);
  return pgr4fast::WideCoreV2<S, 8>(ctx, base, s, false);
}
}  // namespace n_828E83E0_v2

// sub_828DA2C0 _vswprintf_s_l(buf, size, fmt, locale, va_list) (bit 10)
namespace n_828DA2C0_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(10)) [[unlikely]] return n_828DA2C0::Native(ctx, base, s);
  const uint32_t buf = ctx.r3.u32, size = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || size == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r7.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  pgr4fast::OutB out;
  if (!pgr4fast::RunAnyW<10>(base, fmtp, va, true, false, out, rd) || va.bad) return false;
  return pgr4fast::WideTailB(ctx, base, s, rd, va, buf, out, size > 0x3FFFFFFFu ? 0x3FFFFFFFu : size, r1, 3000, 0, 0, 0, nullptr);
}
}  // namespace n_828DA2C0_v2

// sub_828DBF60 _snwprintf(buf, count, fmt, ...) (bit 11)
namespace n_828DBF60_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(11)) [[unlikely]] return n_828DBF60::Native(ctx, base, s);
  const uint32_t buf = ctx.r3.u32, count = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || count == 0) return false;
  const uint64_t ov[5] = {ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 40u, ov, r1 + 40u, 5, &rd, 0xFFFFFFFFu, 0};
  pgr4fast::OutB out;
  if (!pgr4fast::RunAnyW<11>(base, fmtp, va, false, false, out, rd) || va.bad) return false;
  return pgr4fast::WideTailB(ctx, base, s, rd, va, buf, out, count > 0x3FFFFFFFu ? 0x3FFFFFFFu : count, r1, 3000, 80, r1 + 40u, 5, ov);
}
}  // namespace n_828DBF60_v2

// sub_828DC480 swprintf_s(buf, size, fmt, ...) (bit 12)
namespace n_828DC480_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(12)) [[unlikely]] return n_828DC480::Native(ctx, base, s);
  const uint32_t buf = ctx.r3.u32, size = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || size == 0) return false;
  const uint64_t ov[5] = {ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 40u, ov, r1 + 40u, 5, &rd, 0xFFFFFFFFu, 0};
  pgr4fast::OutB out;
  if (!pgr4fast::RunAnyW<12>(base, fmtp, va, true, false, out, rd) || va.bad) return false;
  return pgr4fast::WideTailB(ctx, base, s, rd, va, buf, out, size > 0x3FFFFFFFu ? 0x3FFFFFFFu : size, r1, 3000, 80, r1 + 40u, 5, ov);
}
}  // namespace n_828DC480_v2

// sub_828DC358 swprintf(buf, fmt, ...) (bit 13)
namespace n_828DC358_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(13)) [[unlikely]] return n_828DC358::Native(ctx, base, s);
  const uint32_t buf = ctx.r3.u32, fmtp = ctx.r4.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0) return false;
  const uint64_t ov[6] = {ctx.r5.u64, ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 32u, ov, r1 + 32u, 6, &rd, 0xFFFFFFFFu, 0};
  pgr4fast::OutB out;
  if (!pgr4fast::RunAnyW<13>(base, fmtp, va, false, false, out, rd) || va.bad) return false;
  return pgr4fast::WideTailB(ctx, base, s, rd, va, buf, out, 0x3FFFFFFFu, r1, 3000, 80, r1 + 32u, 6, ov);
}
}  // namespace n_828DC358_v2

// sub_828E4510 _vswprintf_l(buf, fmt, locale, va_list) (bit 14)
namespace n_828E4510_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(14)) [[unlikely]] return n_828E4510::Native(ctx, base, s);
  const uint32_t buf = ctx.r3.u32, fmtp = ctx.r4.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  pgr4fast::OutB out;
  if (!pgr4fast::RunAnyW<14>(base, fmtp, va, false, false, out, rd) || va.bad) return false;
  return pgr4fast::WideTailB(ctx, base, s, rd, va, buf, out, 0x40000000u, r1, 3000, 0, 0, 0, nullptr);
}
}  // namespace n_828E4510_v2
