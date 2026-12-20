// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9) - hand-written natives of the statically linked C runtime's
// FORMATTED OUTPUT (sprintf and its family, narrow AND wide, and the _output / _woutput cores they all share) and NUMBER
// PARSING (strtol / strtoul / wcstol, and strtod / atof down to the decimal-string-to-double conversion, reproduced step for
// step: the guest's result, which is not always the correctly rounded one). Ported from the Beautiful Katamari natives
// (XDK 2.0.5632) and the Project Gotham Racing 3 natives (XDK 2.0.2099) after an instruction-by-instruction comparison
// with this game's functions; where the builds differ (the stream counts of the _snprintf / sprintf_s / swprintf_s
// family, the wide cores' mbtowc call) the natives follow THIS game.
//
// Form: banjo_hand_natives.h's (namespace banjo::hand::n_<ADDR>, template <class S> bool Native(PPCContext&, uint8_t*,
// S&)); false declines before anything has been written and the recompiled copy runs. notes.md has the identity, the
// evidence, what each one covers and declines, every guest write and register it sets.
//
// How to put it in: include after banjo_hand_natives.h (or append the namespaces to it). Nothing here depends on that
// file: the helpers it needs (Raw, Card, PhysOff) come from banjo_hot_common.h. SDKFMT_ON(key) is the kill switch (default
// "on"); define it before the include, e.g.
//     #define SDKFMT_ON(k) ::banjo::hand::pgr4::KOn(<the key of the same name>)
// and add one key per sdkfmt::FmtKey. No native here calls s.Hand.
//
// The addresses of THIS image's globals are in sdkfmt::kCfg below.
//
// Conventions (the originals' own):
//   * every guest address is the 32-bit part of its register; values read from the varargs are the low word of an
//     8-byte, 8-aligned slot (a 64-bit value is the whole slot): the PowerPC varargs area the callers' prologues spill
//     r5..r10 into (std rN, 32..72(r1)) and the stack arguments that follow;
//   * a native formats into a local buffer first and writes the guest only when nothing was declined and no byte the
//     original reads can be changed by the bytes it writes (overlap checks);
//   * the guest stores are noted (s.Note) before they happen and their cards marked as the originals' stores do; the
//     frames the original's callees build below r1 are dead after the return and are not written;
//   * a string stream's count is tested the way the recompiled code tests it: the word is decremented and its LOW WORD's
//     sign is looked at (cr0.compare<int32_t>), so counts 1 .. 0x80000000 all work as positive counts;
//   * what the originals leave in r4-r10 / cr / ctr / xer as scratch is not reproduced (hand_lines.txt exact= names
//     what is).
#pragma once

#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#include "cpu/banjo_hot_common.h"

#ifndef SDKFMT_ON
#define SDKFMT_ON(k) true
#endif

namespace banjo::hand {
namespace sdkfmt {

enum FmtKey : uint32_t { kLd12f, kSwprintf, kOutput, kOutputS, kSprintf, kSnprintf, kVsnprintf, kVsprintf, kSprintfS, kStrtoxl, kLd12, kMtOld12, kStrgtold12, kFltin2, kAtof, kStrtod,
                         kWOutput, kWOutputS, kSwprintfS, kVswprintfS, kSnwprintf, kVswprintf, kVsprintfS, kWcstoxl };

// This image's addresses (XDK 2.0.6132, Project Gotham Racing 4).
struct Cfg {
  static constexpr uint32_t kIobStdout = 0x82A7EC30u;      // &_iob[1] (828DD878 returns the _iob base 0x82A7EC10; +32): _output sends such a stream to the debug port
  static constexpr uint32_t kIobStderr = 0x82A7EC50u;      // &_iob[2] (+64)
  static constexpr uint32_t kLocaleHolder = 0x82A7F1C8u;   // word: the locale record; its word at +200 is the ctype table, at +172 MB_CUR_MAX
  static constexpr uint32_t kNullStringPtr = 0x82243774u;  // word: the narrow "(null)" string's address
  static constexpr uint32_t kWNullStringPtr = 0x82243778u; // word: the wide L"(null)" string's address
  static constexpr uint32_t kWctypeHolder = 0x82A7EE94u;   // word: the wide ctype table (halfwords, indexed by the character < 256)
  static constexpr uint32_t kDecPtrHolder = 0x82A7EA98u;   // word -> word -> the decimal point character (locale)
  static constexpr uint32_t kFpDesc = 0x82A7FB2Cu;         // the double format's descriptor (6 words), used by __ld12tod 828F4F68
  static constexpr uint32_t kFpDescF = 0x82A7FB44u;        // the float format's descriptor (6 words), used by __ld12tof 828F5680
  static constexpr uint32_t kPow10Pos = 0x82A7FB60u;       // 12-byte long doubles 10^1 .. 10^7, 10^8 .. (7 a group)
  static constexpr uint32_t kPow10Neg = 0x82A7FCC0u;       // 10^-1 ...
};

constexpr uint32_t kMaxOut = 4096;    // the longest output a native stages (longer: declined)
constexpr uint32_t kMaxReads = 48;    // guest ranges read (format, strings, argument slots)

// _output's lookup tables (state machine), 0x82243780 and (secure) 0x82243870 in the image: high nibble = next state,
// low nibble = character class; class of a character = table[c - 32] & 15 (32 <= c <= 120, else 0); next state =
// table[class * stride + state] (stride 8, the secure one 9 with state 8 = bad format).
alignas(8) constexpr uint8_t kTab[96] = {
    0x06, 0x00, 0x00, 0x06, 0x00, 0x01, 0x00, 0x00, 0x10, 0x00, 0x03, 0x06, 0x00, 0x06, 0x02, 0x10, 0x04, 0x45, 0x45, 0x45,
    0x05, 0x05, 0x05, 0x05, 0x05, 0x35, 0x30, 0x00, 0x50, 0x00, 0x00, 0x00, 0x00, 0x28, 0x20, 0x38, 0x50, 0x58, 0x07, 0x08,
    0x00, 0x37, 0x30, 0x30, 0x57, 0x50, 0x07, 0x00, 0x00, 0x20, 0x20, 0x08, 0x00, 0x00, 0x00, 0x00, 0x08, 0x60, 0x68, 0x60,
    0x60, 0x60, 0x60, 0x00, 0x00, 0x78, 0x70, 0x78, 0x78, 0x78, 0x78, 0x08, 0x07, 0x08, 0x00, 0x00, 0x07, 0x00, 0x08, 0x08,
    0x08, 0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0x07, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
alignas(8) constexpr uint8_t kTabS[96] = {
    0x06, 0x80, 0x80, 0x86, 0x80, 0x81, 0x80, 0x00, 0x00, 0x10, 0x03, 0x86, 0x80, 0x86, 0x82, 0x80, 0x14, 0x05, 0x05, 0x45,
    0x45, 0x45, 0x85, 0x85, 0x85, 0x05, 0x00, 0x00, 0x30, 0x30, 0x80, 0x50, 0x80, 0x88, 0x00, 0x08, 0x00, 0x28, 0x27, 0x38,
    0x50, 0x57, 0x80, 0x00, 0x07, 0x00, 0x37, 0x30, 0x30, 0x50, 0x50, 0x88, 0x00, 0x00, 0x00, 0x20, 0x28, 0x80, 0x88, 0x80,
    0x80, 0x00, 0x00, 0x00, 0x60, 0x68, 0x60, 0x68, 0x68, 0x68, 0x08, 0x08, 0x07, 0x78, 0x70, 0x70, 0x77, 0x70, 0x70, 0x08,
    0x08, 0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0x07, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// ---- guest memory (big-endian) --------------------------------------------------------------------------------------
[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline uint32_t R16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t R32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint64_t R64(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline void W32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void W64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}
// n >= 1 bytes from a on one side of the physical-address split of the PC build (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
// Do [a, a + an) and [b, b + bn) share a byte? (64-bit, no wrap; an, bn >= 1)
[[gnu::always_inline]] inline bool Overlap(uint64_t a, uint64_t an, uint64_t b, uint64_t bn) {
  return a < b + bn && b < a + an;
}

// The guest ranges one formatting run reads, kept to test the bytes it will write against them.
struct Reads {
  uint64_t lo[kMaxReads], len[kMaxReads];
  uint32_t n = 0;
  bool full = false;
  void Add(uint32_t a, uint64_t l) {
    if (n == kMaxReads) { full = true; return; }
    lo[n] = a;
    len[n] = l;
    ++n;
  }
  bool Hits(uint64_t a, uint64_t l) const {
    for (uint32_t i = 0; i < n; ++i)
      if (Overlap(lo[i], len[i], a, l)) return true;
    return false;
  }
};

// The varargs: 8-byte slots from `va`. Slots inside [ovAddr, ovAddr + 8 * ovN) are the registers the entry point spills
// there first (they are written only when the native commits): `ov` holds them.
struct Va {
  uint8_t* base;
  uint32_t p;
  const uint64_t* ov;
  uint32_t ovAddr, ovN;
  Reads* rd;
  uint32_t first, last;
  bool bad = false;
  uint64_t Slot() {
    const uint64_t q = ((uint64_t(p) + 7) & ~uint64_t(7));
    if (q + 8 > 0xFFFFFFF0ull) { bad = true; return 0; }
    const uint32_t a = uint32_t(q);
    p = a + 8;
    if (a < first) first = a;
    if (p > last) last = p;
    if (ov && a >= ovAddr && a < ovAddr + 8 * ovN) return ov[(a - ovAddr) >> 3];
    return R64(base, a);
  }
  uint32_t Next32() { return uint32_t(Slot()); }  // lwz -4(r26): the low word of the slot
  uint64_t Next64() { return Slot(); }            // ld -8(r26)
};

struct Out {
  uint8_t b[kMaxOut];
  uint32_t n = 0;
  bool bad = false;
  [[gnu::always_inline]] void Put(uint8_t c) {
    if (n >= kMaxOut) { bad = true; return; }
    b[n++] = c;
  }
  void Fill(uint8_t c, int32_t k) {
    if (k > int32_t(kMaxOut)) { bad = true; return; }
    while (k-- > 0) Put(c);
  }
};

// _output / _output_s (sub_828E6958 / sub_828E77E0) for a string stream: formats `fmtp` with the varargs into `out`.
// false: a conversion or a condition not covered (the caller declines; nothing has been written). On true out.n is the
// number of characters _output returns. `secure` selects the _output_s tables and its two extra error conditions.
[[gnu::noinline]] inline bool Run(uint8_t* base, uint32_t fmtp, Va& va, bool secure, Out& out, Reads& rd) {
  const uint8_t* const tab = secure ? kTabS : kTab;
  const uint32_t stride = secure ? 9u : 8u;
  uint32_t p = fmtp;
  uint32_t flags = 0;
  int32_t prec = -1, width = 0, prefixLen = 0;
  uint32_t hexAdd = 0;
  uint8_t pre[2] = {0, 0};
  uint32_t st = 0;
  uint32_t c = R8(base, p);
  uint32_t scanned = 0;
  // Normal state: the character itself; a lead byte takes the next one with it (a lead byte before the terminator is the
  // original's error return: declined).
  auto Normal = [&](uint32_t ch) -> bool {
    const uint32_t loc = R32(base, Cfg::kLocaleHolder);
    const uint32_t tbl = R32(base, loc + 200u);
    const bool lead = (R16(base, tbl + ((ch << 1) & 0x1FEu)) & 0x8000u) != 0;
    out.Put(uint8_t(ch));
    if (lead) {
      const uint32_t c2 = R8(base, p);
      ++p;
      if (c2 == 0) return false;
      out.Put(uint8_t(c2));
    }
    return !out.bad;
  };
  if (int8_t(c) == 0) {
    rd.Add(fmtp, 1);
    return true;
  }
  for (;;) {
    ++p;
    const int32_t ch = int8_t(c);
    const uint32_t cls = (ch >= 32 && ch <= 120) ? (tab[ch - 32] & 0xFu) : 0u;
    const uint32_t t = tab[cls * stride + st];
    uint32_t nst = secure ? (t >> 4) : uint32_t(int32_t(int8_t(t)) >> 4);
    if (nst > 7) return false;  // _output_s state 8: bad format (invalid-parameter path)
    st = nst;
    switch (st) {
      case 0:
        if (!Normal(c)) return false;
        break;
      case 1:
        flags = 0;
        prec = -1;
        width = 0;
        prefixLen = 0;
        break;
      case 2:
        if (ch == 32) flags |= 2;
        else if (ch == 35) flags |= 128;
        else if (ch == 43) flags |= 1;
        else if (ch == 45) flags |= 4;
        else if (ch == 48) flags |= 8;
        break;
      case 3:
        if (ch == 42) {
          const int32_t v = int32_t(va.Next32());
          width = v;
          if (v < 0) {
            flags |= 4;
            width = int32_t(0u - uint32_t(v));
          }
        } else {
          width = int32_t(uint32_t(width) * 10u + uint32_t(ch) - 48u);
        }
        break;
      case 4:
        prec = 0;
        break;
      case 5:
        if (ch == 42) {
          const int32_t v = int32_t(va.Next32());
          prec = v < 0 ? -1 : v;
        } else {
          prec = int32_t(uint32_t(prec) * 10u + uint32_t(ch) - 48u);
        }
        break;
      case 6: {
        if (ch == 73) {  // 'I'
          const int32_t n1 = int8_t(R8(base, p));
          if (n1 == 54 && R8(base, p + 1) == 52) {
            p += 2;
            flags |= 0x8000;
          } else if (n1 == 51 && R8(base, p + 1) == 50) {
            p += 2;
            flags &= ~0x8000u;
          } else if (n1 == 100 || n1 == 105 || n1 == 111 || n1 == 117 || n1 == 120 || n1 == 88) {
            // the conversion follows: nothing to do
          } else {
            st = 0;  // not a size prefix: the 'I' is an ordinary character
            if (!Normal(c)) return false;
          }
        } else if (ch == 104) {
          flags |= 32;
        } else if (ch == 108) {
          if (R8(base, p) == 108) {
            ++p;
            flags |= 4096;
          } else {
            flags |= 16;
          }
        } else if (ch == 119) {
          flags |= 2048;
        }
        break;
      }
      case 7: {
        // The type character. Only the conversions below are covered; everything else (floats, %n, wide strings and
        // characters, %Z, characters the original sends to its default) is declined.
        uint32_t radix = 0;
        const uint8_t* text = nullptr;  // local digits / character
        uint32_t gptr = 0;              // or a guest string
        int32_t textLen = 0;
        uint8_t digs[528];
        uint8_t cbuf[1];
        bool signedConv = false;
        switch (ch) {
          case 'c':
            if (flags & 0x810u) return false;  // wide
            cbuf[0] = uint8_t(va.Next32());
            text = cbuf;
            textLen = 1;
            break;
          case 's': {
            if (flags & 0x810u) return false;  // wide
            int32_t lim = prec == -1 ? 0x7FFFFFFF : prec;
            if (prec < -1) return false;
            uint32_t sp = va.Next32();
            if (sp == 0) sp = R32(base, Cfg::kNullStringPtr);
            uint32_t len = 0;
            while (lim != 0) {
              const uint32_t b = R8(base, sp + len);
              --lim;
              if (b == 0) break;
              ++len;
              if (len > kMaxOut) return false;
            }
            gptr = sp;
            textLen = int32_t(len);
            rd.Add(sp, uint64_t(len) + 1u);
            break;
          }
          case 'd':
          case 'i':
            flags |= 0x40;
            radix = 10;
            break;
          case 'u':
            radix = 10;
            break;
          case 'p':
            prec = 8;
            hexAdd = 7;
            radix = 16;
            break;
          case 'X':
            hexAdd = 7;
            radix = 16;
            break;
          case 'x':
            hexAdd = 39;
            radix = 16;
            break;
          case 'o':
            radix = 8;
            if (flags & 0x80u) flags |= 0x200u;
            break;
          default:
            return false;
        }
        if (radix) {
          if (radix == 16 && (flags & 0x80u)) {
            pre[0] = '0';
            pre[1] = uint8_t(hexAdd + 81u);
            prefixLen = 2;
          }
          const bool is64 = (flags & 0x8000u) || (flags & 0x1000u);
          uint64_t v;
          if (is64) {
            v = va.Next64();
          } else if (flags & 0x20u) {
            const uint32_t w = va.Next32();
            v = (flags & 0x40u) ? uint64_t(int64_t(int16_t(w))) : uint64_t(w & 0xFFFFu);
          } else {
            const uint32_t w = va.Next32();
            v = (flags & 0x40u) ? uint64_t(int64_t(int32_t(w))) : uint64_t(w);
          }
          signedConv = (flags & 0x40u) != 0;
          if (signedConv && int64_t(v) < 0) {
            v = 0 - v;
            flags |= 0x100u;
          }
          if (!is64) v &= 0xFFFFFFFFull;
          if (prec < 0) {
            prec = 1;
          } else {
            flags &= ~8u;
            if (prec > 512) prec = 512;
          }
          if (v == 0) prefixLen = 0;
          uint8_t* d = digs + 520;  // r1 + 655: the digits are written backwards from here
          uint8_t* const dEnd = d;
          int32_t pr = prec;
          for (;;) {
            const bool more = pr > 0;
            --pr;
            if (!more && v == 0) break;
            const uint32_t dig = uint32_t(v % radix);
            v /= radix;
            uint32_t chd = dig + 48u;
            if (int32_t(chd) > 57) chd += hexAdd;
            *d-- = uint8_t(chd);
          }
          textLen = int32_t(dEnd - d);
          uint8_t* dt = d + 1;
          if (flags & 0x200u) {
            if (textLen == 0 || *dt != '0') {
              --dt;
              *dt = '0';
              ++textLen;
            }
          }
          text = dt;
        }
        // ---- the output stage (_output's output stage) ----
        uint32_t pl = uint32_t(prefixLen);
        uint8_t sign = 0;
        if (flags & 0x40u) {
          if (flags & 0x100u) sign = '-';
          else if (flags & 1u) sign = '+';
          else if (flags & 2u) sign = ' ';
          if (sign) {
            pl = 1;
            prefixLen = 1;
          }
        }
        const int32_t pad = int32_t(uint32_t(width) - uint32_t(textLen) - pl);
        if (!(flags & 0xCu) && pad > 0) out.Fill(' ', pad);
        if (sign) out.Put(sign);
        else
          for (uint32_t i = 0; i < pl; ++i) out.Put(pre[i]);
        if ((flags & 8u) && !(flags & 4u) && pad > 0) out.Fill('0', pad);
        if (gptr) {
          for (int32_t i = 0; i < textLen; ++i) out.Put(uint8_t(R8(base, gptr + uint32_t(i))));
        } else {
          for (int32_t i = 0; i < textLen; ++i) out.Put(text[i]);
        }
        if ((flags & 4u) && pad > 0) out.Fill(' ', pad);
        if (out.bad) return false;
        break;
      }
    }
    if (out.bad) return false;
    c = R8(base, p);
    if (int8_t(c) == 0) break;
    if (++scanned > (1u << 20)) return false;
  }
  rd.Add(fmtp, uint64_t(p - fmtp) + 1u);
  if (secure && st != 0 && st != 7) return false;  // _output_s: the format ended inside a specification
  return !rd.full;
}

// Wide output: 16-bit characters (big-endian halfwords in guest memory), counted in characters.
struct OutW {
  uint16_t b[kMaxOut];
  uint32_t n = 0;
  bool bad = false;
  bool counting = false;  // a stream without a buffer: putwc only counts, whatever the character is
  [[gnu::always_inline]] void Put(uint32_t c) {
    // the guest's putwc returns the character: 0xFFFF is WEOF, and the formatter stops there with an error (declined)
    if (n >= kMaxOut || ((c & 0xFFFFu) == 0xFFFFu && !counting)) { bad = true; return; }
    b[n++] = uint16_t(c);
  }
  void Fill(uint16_t c, int32_t k) {
    if (k > int32_t(kMaxOut)) { bad = true; return; }
    while (k-- > 0) Put(c);
  }
};

// _woutput / _woutput_s (sub_828E83E0 / sub_828E8F28) for a string stream: the wide twin of Run. The format is 16-bit
// characters; the default %c / %s take WIDE arguments (a narrow one, %hc %hs %C %S without l / w, is converted through
// mbtowc by the original: declined); numbers are built as narrow digits and widened one byte each (the guest's mbtowc,
// sub_828F4E30, is a plain zero-extension for the non-zero ASCII bytes digits are, when MB_CUR_MAX is non-zero). Returns false for anything not covered.
[[gnu::noinline]] inline bool RunW(uint8_t* base, uint32_t fmtp, Va& va, bool secure, OutW& out, Reads& rd) {
  const uint8_t* const tab = secure ? kTabS : kTab;
  const uint32_t stride = secure ? 9u : 8u;
  uint32_t p = fmtp;
  uint32_t flags = 0;
  int32_t prec = -1, width = 0, prefixLen = 0;
  uint32_t hexAdd = 0;
  uint16_t pre[2] = {0, 0};
  uint32_t st = 0;
  // This build's wide cores widen each digit byte with mbtowc(&wc, byte, MB_CUR_MAX, locale): [[holder] + 172] must be
  // non-zero (the C locale has 1), else the original's call returns 0 and it stops with an error: declined.
  const uint32_t locRec = R32(base, Cfg::kLocaleHolder);
  const bool mbOk = locRec != 0 && R32(base, locRec + 172u) != 0;
  uint32_t c = R16(base, p);
  uint32_t scanned = 0;
  if (c == 0) {
    rd.Add(fmtp, 2);
    return true;
  }
  for (;;) {
    p += 2;
    const uint32_t cls = (c >= 32 && c <= 120) ? (tab[c - 32] & 0xFu) : 0u;
    const uint32_t t = tab[cls * stride + st];
    const uint32_t nst = secure ? (t >> 4) : uint32_t(int32_t(int8_t(t)) >> 4);
    if (nst > 7) return false;  // _woutput_s state 8: bad format (invalid-parameter path)
    st = nst;
    switch (st) {
      case 0:
        out.Put(c);
        break;
      case 1:
        flags = 0;
        prec = -1;
        width = 0;
        prefixLen = 0;
        break;
      case 2:
        if (c == 32) flags |= 2;
        else if (c == 35) flags |= 128;
        else if (c == 43) flags |= 1;
        else if (c == 45) flags |= 4;
        else if (c == 48) flags |= 8;
        break;
      case 3:
        if (c == 42) {
          const int32_t v = int32_t(va.Next32());
          width = v;
          if (v < 0) {
            flags |= 4;
            width = int32_t(0u - uint32_t(v));
          }
        } else {
          width = int32_t(uint32_t(width) * 10u + c - 48u);
        }
        break;
      case 4:
        prec = 0;
        break;
      case 5:
        if (c == 42) {
          const int32_t v = int32_t(va.Next32());
          prec = v < 0 ? -1 : v;
        } else {
          prec = int32_t(uint32_t(prec) * 10u + c - 48u);
        }
        break;
      case 6: {
        if (c == 73) {  // 'I'
          const uint32_t n1 = R16(base, p);
          if (n1 == 54 && R16(base, p + 2) == 52) {
            p += 4;
            flags |= 0x8000;
          } else if (n1 == 51 && R16(base, p + 2) == 50) {
            p += 4;
            flags &= ~0x8000u;
          } else if (n1 == 100 || n1 == 105 || n1 == 111 || n1 == 117 || n1 == 120 || n1 == 88) {
            // the conversion follows: nothing to do
          } else {
            st = 0;  // not a size prefix: the 'I' is an ordinary character
            out.Put(c);
          }
        } else if (c == 104) {
          flags |= 32;
        } else if (c == 108) {
          if (R16(base, p) == 108) {
            p += 2;
            flags |= 4096;
          } else {
            flags |= 16;
          }
        } else if (c == 119) {
          flags |= 2048;
        }
        break;
      }
      case 7: {
        uint32_t radix = 0;
        const uint8_t* text = nullptr;  // narrow digits
        uint32_t gptr = 0;              // or a guest wide string
        int32_t textLen = 0;
        uint8_t digs[528];
        uint16_t cbuf[1];
        switch (c) {
          case 'C':
            if (!(flags & 0x830u)) return false;  // the default %C is a narrow character
            [[fallthrough]];
          case 'c':
            if (flags & 0x20u) return false;  // %hc: narrow
            cbuf[0] = uint16_t(va.Next32());
            textLen = 1;
            gptr = 0xFFFFFFFFu;  // the local one-character buffer
            break;
          case 'S':
            if (!(flags & 0x830u)) return false;  // narrow
            [[fallthrough]];
          case 's': {
            if (flags & 0x20u) return false;  // narrow string: converted by mbtowc
            if (prec < -1) return false;
            int32_t lim = prec == -1 ? 0x7FFFFFFF : prec;
            uint32_t sp = va.Next32();
            if (sp == 0) sp = R32(base, Cfg::kWNullStringPtr);
            uint32_t len = 0;
            while (lim != 0) {
              const uint32_t ch = R16(base, sp + 2u * len);
              --lim;
              if (ch == 0) break;
              ++len;
              if (len > kMaxOut) return false;
            }
            gptr = sp;
            textLen = int32_t(len);
            rd.Add(sp, 2ull * len + 2u);
            break;
          }
          case 'd':
          case 'i':
            flags |= 0x40;
            radix = 10;
            break;
          case 'u':
            radix = 10;
            break;
          case 'p':
            prec = 8;
            hexAdd = 7;
            radix = 16;
            break;
          case 'X':
            hexAdd = 7;
            radix = 16;
            break;
          case 'x':
            hexAdd = 39;
            radix = 16;
            break;
          case 'o':
            radix = 8;
            if (flags & 0x80u) flags |= 0x200u;
            break;
          default:
            return false;  // floats, %n, %Z, anything else
        }
        if (radix) {
          if (radix == 16 && (flags & 0x80u)) {
            pre[0] = '0';
            pre[1] = uint16_t(hexAdd + 81u);
            prefixLen = 2;
          }
          const bool is64 = (flags & 0x8000u) || (flags & 0x1000u);
          uint64_t v;
          if (is64) {
            v = va.Next64();
          } else if (flags & 0x20u) {
            const uint32_t w = va.Next32();
            v = (flags & 0x40u) ? uint64_t(int64_t(int16_t(w))) : uint64_t(w & 0xFFFFu);
          } else {
            const uint32_t w = va.Next32();
            v = (flags & 0x40u) ? uint64_t(int64_t(int32_t(w))) : uint64_t(w);
          }
          if ((flags & 0x40u) && int64_t(v) < 0) {
            v = 0 - v;
            flags |= 0x100u;
          }
          if (!is64) v &= 0xFFFFFFFFull;
          if (prec < 0) {
            prec = 1;
          } else {
            flags &= ~8u;
            if (prec > 512) prec = 512;
          }
          if (v == 0) prefixLen = 0;
          uint8_t* d = digs + 520;
          uint8_t* const dEnd = d;
          int32_t pr = prec;
          for (;;) {
            const bool more = pr > 0;
            --pr;
            if (!more && v == 0) break;
            const uint32_t dig = uint32_t(v % radix);
            v /= radix;
            uint32_t chd = dig + 48u;
            if (int32_t(chd) > 57) chd += hexAdd;
            *d-- = uint8_t(chd);
          }
          textLen = int32_t(dEnd - d);
          uint8_t* dt = d + 1;
          if (flags & 0x200u) {
            if (textLen == 0 || *dt != '0') {
              --dt;
              *dt = '0';
              ++textLen;
            }
          }
          text = dt;
        }
        // ---- the output stage ----
        uint32_t pl = uint32_t(prefixLen);
        uint16_t sign = 0;
        if (flags & 0x40u) {
          if (flags & 0x100u) sign = '-';
          else if (flags & 1u) sign = '+';
          else if (flags & 2u) sign = ' ';
          if (sign) {
            pl = 1;
            prefixLen = 1;
          }
        }
        const int32_t pad = int32_t(uint32_t(width) - uint32_t(textLen) - pl);
        if (!(flags & 0xCu) && pad > 0) out.Fill(' ', pad);
        if (sign) out.Put(sign);
        else
          for (uint32_t i = 0; i < pl; ++i) out.Put(pre[i]);
        if ((flags & 8u) && !(flags & 4u) && pad > 0) out.Fill('0', pad);
        if (gptr == 0xFFFFFFFFu) {
          for (int32_t i = 0; i < textLen; ++i) out.Put(cbuf[i]);
        } else if (gptr) {
          for (int32_t i = 0; i < textLen; ++i) out.Put(R16(base, gptr + 2u * uint32_t(i)));
        } else {
          if (textLen > 0 && !mbOk) return false;
          for (int32_t i = 0; i < textLen; ++i) out.Put(text[i]);  // narrow digit bytes, widened
        }
        if ((flags & 4u) && pad > 0) out.Fill(' ', pad);
        if (out.bad) return false;
        break;
      }
    }
    if (out.bad) return false;
    c = R16(base, p);
    if (c == 0) break;
    if (++scanned > (1u << 20)) return false;
  }
  rd.Add(fmtp, uint64_t(p - fmtp) + 2u);
  if (secure && st != 0 && st != 7) return false;  // _woutput_s: the format ended inside a specification
  return !rd.full;
}

// ---- the shared tail of every entry point ----------------------------------------------------------------------------
// The bytes [dst, dst + len) must not touch anything the run read, nor the frames of the original's callees.
[[gnu::always_inline]] inline bool Clear(const Reads& rd, const Va& va, uint32_t dst, uint64_t len, uint32_t r1, uint32_t lowGuard,
                                         uint32_t highGuard) {
  if (rd.full) return false;
  if (rd.Hits(dst, len)) return false;
  if (va.last > va.first && Overlap(dst, len, va.first, uint64_t(va.last) - va.first)) return false;
  if (Overlap(dst, len, uint64_t(r1) - lowGuard, uint64_t(lowGuard) + highGuard)) return false;
  return true;
}

}  // namespace sdkfmt

// ---------------------------------------------------------------------------------------------------------------------
// The core: _output(stream, format, locale, va_list) and _output_s, for a string stream (flag 0x40) only.

// sub_828E6958 - _output (the printf core): r3 = FILE-like stream {ptr, cnt, base, flag}, r4 = format, r5 = locale (unused),
// r6 = va_list (the address of the first 8-byte slot). Returns the number of characters in r3. A string stream with a
// buffer takes the characters at ptr (ptr advanced, cnt lowered: the stream's two words are the only other stores);
// base == 0 is the counting mode (snprintf(NULL, 0, ...)): nothing is written. Declined: any other stream, the debug
// streams, a null format, every conversion not in %c %s %d %i %u %x %X %o %p (narrow, 32 and 64 bit, h, l, ll, I64, I32,
// flags - + space # 0, widths and precisions with * too), output of more than 4096 characters or more than cnt allows.
namespace n_828E6958 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kOutput)) [[unlikely]] return false;
  const uint32_t strm = ctx.r3.u32, fmtp = ctx.r4.u32;
  if (fmtp == 0 || !sdkfmt::Straight(strm, 16) || strm == sdkfmt::Cfg::kIobStdout || strm == sdkfmt::Cfg::kIobStderr) return false;
  const uint32_t flag = sdkfmt::R32(base, strm + 12);
  if (!(flag & 0x40u)) return false;  // not a string stream
  const uint32_t ptr = sdkfmt::R32(base, strm + 0), basep = sdkfmt::R32(base, strm + 8);
  const uint32_t cnt = sdkfmt::R32(base, strm + 4);  // the original decrements it and tests the low word's sign: 1 .. 0x80000000 works
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, false, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (basep == 0) {  // counting only
    ctx.r3.u64 = n;
    return true;
  }
  if (n != 0) {
    if (cnt > 0x80000000u || n > cnt || ptr == 0 || !sdkfmt::Straight(ptr, n)) return false;
    if (!sdkfmt::Clear(rd, va, ptr, n, ctx.r1.u32, 1600, 0)) return false;
    if (sdkfmt::Overlap(ptr, n, strm, 16)) return false;
    if (!s.Note(ptr, n)) [[unlikely]] return true;
    std::memcpy(::banjo::hot::Raw(base, ptr), out.b, n);
    ::banjo::hot::Card(base, ptr, n);
    if (!s.Note(strm, 8)) [[unlikely]] return true;
    sdkfmt::W32(base, strm + 0, ptr + n);
    sdkfmt::W32(base, strm + 4, cnt - n);
    ::banjo::hot::Card(base, strm, 8);
  }
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828E6958

// sub_828E77E0 - _output_s: the same with the secure tables (a format that ends inside a specification, or has a state
// the secure table calls bad, is the original's error return: declined).
namespace n_828E77E0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kOutputS)) [[unlikely]] return false;
  const uint32_t strm = ctx.r3.u32, fmtp = ctx.r4.u32;
  if (fmtp == 0 || !sdkfmt::Straight(strm, 16) || strm == sdkfmt::Cfg::kIobStdout || strm == sdkfmt::Cfg::kIobStderr) return false;
  const uint32_t flag = sdkfmt::R32(base, strm + 12);
  if (!(flag & 0x40u)) return false;
  const uint32_t ptr = sdkfmt::R32(base, strm + 0), basep = sdkfmt::R32(base, strm + 8);
  const uint32_t cnt = sdkfmt::R32(base, strm + 4);  // the original decrements it and tests the low word's sign: 1 .. 0x80000000 works
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, true, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (basep == 0) {
    ctx.r3.u64 = n;
    return true;
  }
  if (n != 0) {
    if (cnt > 0x80000000u || n > cnt || ptr == 0 || !sdkfmt::Straight(ptr, n)) return false;
    if (!sdkfmt::Clear(rd, va, ptr, n, ctx.r1.u32, 1600, 0)) return false;
    if (sdkfmt::Overlap(ptr, n, strm, 16)) return false;
    if (!s.Note(ptr, n)) [[unlikely]] return true;
    std::memcpy(::banjo::hot::Raw(base, ptr), out.b, n);
    ::banjo::hot::Card(base, ptr, n);
    if (!s.Note(strm, 8)) [[unlikely]] return true;
    sdkfmt::W32(base, strm + 0, ptr + n);
    sdkfmt::W32(base, strm + 4, cnt - n);
    ::banjo::hot::Card(base, strm, 8);
  }
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828E77E0

// ---------------------------------------------------------------------------------------------------------------------
// The entry points. Each does what its prologue and epilogue do around the core: the argument registers spilled to the
// caller's varargs area (r1 + 32 / + 40, noted as 8-byte stores), the characters, and the terminating zero.

// sub_828DA748 - sprintf(buf, fmt, ...): r3 = buf, r4 = fmt; the varargs are r5..r10 spilled at r1 + 32 and the caller's
// stack arguments after them. Writes 6 words at r1 + 32, then n + 1 bytes at buf. r3 = n. Declined: buf or fmt null
// (the original calls the invalid-parameter handler), everything Run declines, any overlap of the output with a byte the
// run reads, with the argument area or with the frames below r1.
namespace n_828DA748 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kSprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, fmtp = ctx.r4.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0) return false;
  const uint64_t ov[6] = {ctx.r5.u64, ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 32u, ov, r1 + 32u, 6, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, false, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (!sdkfmt::Straight(buf, n + 1u) || !sdkfmt::Straight(r1 + 32u, 48)) return false;
  if (!sdkfmt::Clear(rd, va, buf, uint64_t(n) + 1u, r1, 2000, 80) || rd.Hits(r1 + 32u, 48)) return false;
  if (!s.Note(r1 + 32u, 48)) [[unlikely]] return true;
  for (uint32_t i = 0; i < 6; ++i) sdkfmt::W64(base, r1 + 32u + 8u * i, ov[i]);
  if (!s.Note(buf, n + 1u)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, buf), out.b, n);
  *::banjo::hot::Raw(base, buf + n) = 0;
  ::banjo::hot::Card(base, buf, n + 1u);
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828DA748

// sub_828DADE0 - _snprintf(buf, count, fmt, ...): r3 = buf, r4 = count, r5 = fmt; the varargs r6..r10 spilled at r1 + 40.
// This build's copy stores min(count, 0x7FFFFFFF) in the stream. Covers the result that fits: n < min(count, 0x7FFFFFFF)
// (the characters and the terminator); r3 = n; writes 5 words at r1 + 40 and n + 1 bytes at buf. Declined: buf, fmt or count
// zero (the zero count with a null buffer, the size query, is covered by _vsnprintf_l below), n >= count (the original
// truncates through _flsbuf and sets errno), plus everything the sprintf native declines.
namespace n_828DADE0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kSnprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, count = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || count == 0) return false;
  const uint64_t ov[5] = {ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 40u, ov, r1 + 40u, 5, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, false, out, rd) || va.bad) return false;
  const uint32_t n = out.n, lim = count > 0x7FFFFFFFu ? 0x7FFFFFFFu : count;
  if (n >= lim) return false;
  if (!sdkfmt::Straight(buf, n + 1u) || !sdkfmt::Straight(r1 + 40u, 40)) return false;
  if (!sdkfmt::Clear(rd, va, buf, uint64_t(n) + 1u, r1, 2000, 80) || rd.Hits(r1 + 40u, 40)) return false;
  if (!s.Note(r1 + 40u, 40)) [[unlikely]] return true;
  for (uint32_t i = 0; i < 5; ++i) sdkfmt::W64(base, r1 + 40u + 8u * i, ov[i]);
  if (!s.Note(buf, n + 1u)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, buf), out.b, n);
  *::banjo::hot::Raw(base, buf + n) = 0;
  ::banjo::hot::Card(base, buf, n + 1u);
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828DADE0

// sub_828E18F8 - _vsnprintf_l(buf, count, fmt, locale, va_list): r3 = buf, r4 = count, r5 = fmt, r6 = locale (unused),
// r7 = va_list (also reached through sub_828E19F0, _vsnprintf, which tail-calls with r6 = 0, r7 = its r6). Covers
// buf != 0 with n < min(count, 0x7FFFFFFF) (n + 1 bytes written, r3 = n), and the size query buf == 0, count == 0 (nothing
// written, r3 = n). Declined: fmt null, count != 0 with buf == 0, count == 0 with a buffer, n >= count.
namespace n_828E18F8 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kVsnprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, count = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (fmtp == 0) return false;
  if (buf == 0 ? count != 0 : count == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r7.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, false, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (buf == 0) {
    ctx.r3.u64 = n;
    return true;
  }
  const uint32_t lim = count > 0x7FFFFFFFu ? 0x7FFFFFFFu : count;
  if (n >= lim || !sdkfmt::Straight(buf, n + 1u)) return false;
  if (!sdkfmt::Clear(rd, va, buf, uint64_t(n) + 1u, r1, 2000, 0)) return false;
  if (!s.Note(buf, n + 1u)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, buf), out.b, n);
  *::banjo::hot::Raw(base, buf + n) = 0;
  ::banjo::hot::Card(base, buf, n + 1u);
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828E18F8

// sub_828DB478 - _vsprintf_l(buf, fmt, locale, va_list): r3 = buf, r4 = fmt, r5 = locale (unused), r6 = va_list (also
// reached through sub_828DB538, vsprintf, which tail-calls with r6 = its r5). n + 1 bytes at buf, r3 = n. Declined: buf or
// fmt null, and what the sprintf native declines.
namespace n_828DB478 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kVsprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, fmtp = ctx.r4.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, false, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (!sdkfmt::Straight(buf, n + 1u)) return false;
  if (!sdkfmt::Clear(rd, va, buf, uint64_t(n) + 1u, r1, 2000, 0)) return false;
  if (!s.Note(buf, n + 1u)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, buf), out.b, n);
  *::banjo::hot::Raw(base, buf + n) = 0;
  ::banjo::hot::Card(base, buf, n + 1u);
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828DB478

// sub_828DA838 - sprintf_s(buf, size, fmt, ...): r3 = buf, r4 = size, r5 = fmt; varargs r6..r10 spilled at r1 + 40; the
// secure core. n < min(size, 0x7FFFFFFF): n + 1 bytes at buf, r3 = n. Declined: any of buf, fmt, size zero, n >= size
// (the original's overflow path: buf[size - 1] = 0, errno, invalid-parameter handler), a format the secure core rejects.
namespace n_828DA838 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kSprintfS)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, size = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || size == 0) return false;
  const uint64_t ov[5] = {ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 40u, ov, r1 + 40u, 5, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, true, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (n >= (size > 0x7FFFFFFFu ? 0x7FFFFFFFu : size)) return false;  // (the stream's cnt is min(size, 0x7FFFFFFF))
  if (!sdkfmt::Straight(buf, n + 1u) || !sdkfmt::Straight(r1 + 40u, 40)) return false;
  if (!sdkfmt::Clear(rd, va, buf, uint64_t(n) + 1u, r1, 2000, 80) || rd.Hits(r1 + 40u, 40)) return false;
  if (!s.Note(r1 + 40u, 40)) [[unlikely]] return true;
  for (uint32_t i = 0; i < 5; ++i) sdkfmt::W64(base, r1 + 40u + 8u * i, ov[i]);
  if (!s.Note(buf, n + 1u)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, buf), out.b, n);
  *::banjo::hot::Raw(base, buf + n) = 0;
  ::banjo::hot::Card(base, buf, n + 1u);
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828DA838

// ---------------------------------------------------------------------------------------------------------------------
// The wide printf: _woutput_s / _woutput and the entries that build a wide string stream (cnt in BYTES, two per character;
// the terminator is two zero bytes). Wide characters are big-endian halfwords.

namespace sdkfmt {

// The characters of `out` at `dst` as halfwords, then (term) a zero halfword. Noted and carded.
template <class S>
[[gnu::always_inline]] inline bool StoreW(uint8_t* base, S& s, uint32_t dst, const OutW& out, bool term) {
  const uint32_t bytes = 2u * out.n + (term ? 2u : 0u);
  if (!s.Note(dst, bytes)) [[unlikely]] return false;
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  for (uint32_t i = 0; i < out.n; ++i) {
    d[2 * i] = uint8_t(out.b[i] >> 8);
    d[2 * i + 1] = uint8_t(out.b[i]);
  }
  if (term) {
    d[2 * out.n] = 0;
    d[2 * out.n + 1] = 0;
  }
  ::banjo::hot::Card(base, dst, bytes);
  return true;
}

// The core native's body for a wide string stream.
template <class S>
[[gnu::always_inline]] inline bool WideCore(PPCContext& ctx, uint8_t* base, S& s, bool secure) {
  const uint32_t strm = ctx.r3.u32, fmtp = ctx.r4.u32;
  if (fmtp == 0 || !Straight(strm, 16) || strm == Cfg::kIobStdout || strm == Cfg::kIobStderr) return false;
  const uint32_t flag = R32(base, strm + 12);
  if (!(flag & 0x40u)) return false;
  const uint32_t ptr = R32(base, strm + 0), basep = R32(base, strm + 8);
  const uint32_t cnt = R32(base, strm + 4);
  Reads rd;
  Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  OutW out;
  out.counting = (basep == 0);
  if (!RunW(base, fmtp, va, secure, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (basep == 0) {
    ctx.r3.u64 = n;
    return true;
  }
  if (n != 0) {
    if (cnt > 0x80000001u || 2ull * n > cnt || ptr == 0 || !Straight(ptr, 2u * n)) return false;
    if (!Clear(rd, va, ptr, 2ull * n, ctx.r1.u32, 3000, 0)) return false;
    if (Overlap(ptr, 2ull * n, strm, 16)) return false;
    if (!StoreW(base, s, ptr, out, false)) [[unlikely]] return true;
    if (!s.Note(strm, 8)) [[unlikely]] return true;
    W32(base, strm + 0, ptr + 2u * n);
    W32(base, strm + 4, cnt - 2u * n);
    ::banjo::hot::Card(base, strm, 8);
  }
  ctx.r3.u64 = n;
  return true;
}

// The shared tail of the wide entry points: the characters and the zero halfword at buf. `cap` characters are available
// (the stream's cnt / 2); the original reaches _flsbuf when 2n + 2 > 2 * cap.
template <class S>
[[gnu::always_inline]] inline bool WideTail(PPCContext& ctx, uint8_t* base, S& s, const Reads& rd, const Va& va, uint32_t buf,
                                            const OutW& out, uint32_t cap, uint32_t r1, uint32_t lowGuard, uint32_t highGuard,
                                            uint32_t spillAt, uint32_t spillWords, const uint64_t* ov) {
  const uint32_t n = out.n;
  if (n >= cap) return false;
  if (!Straight(buf, 2u * n + 2u)) return false;
  if (spillWords) {
    if (!Straight(spillAt, 8u * spillWords) || rd.Hits(spillAt, 8u * spillWords)) return false;
  }
  if (!Clear(rd, va, buf, 2ull * n + 2u, r1, lowGuard, highGuard)) return false;
  if (spillWords) {
    if (!s.Note(spillAt, 8u * spillWords)) [[unlikely]] return true;
    for (uint32_t i = 0; i < spillWords; ++i) W64(base, spillAt + 8u * i, ov[i]);
  }
  if (!StoreW(base, s, buf, out, true)) [[unlikely]] return true;
  ctx.r3.u64 = n;
  return true;
}

}  // namespace sdkfmt

// sub_828E8F28 - _woutput_s(stream, format, locale, va_list): the wide secure printf core for a string stream. Writes 2n
// bytes at the stream's ptr (ptr += 2n, cnt -= 2n) or nothing when base == 0 (counting); r3 = n characters. Declines what
// the narrow core declines, plus %hc %hs %C %S in their narrow forms, floats, %n, %Z.
namespace n_828E8F28 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kWOutputS)) [[unlikely]] return false;
  return sdkfmt::WideCore(ctx, base, s, true);
}
}  // namespace n_828E8F28

// sub_828E83E0 - _woutput: the same with the non-secure tables.
namespace n_828E83E0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kWOutput)) [[unlikely]] return false;
  return sdkfmt::WideCore(ctx, base, s, false);
}
}  // namespace n_828E83E0

// sub_828DC480 - swprintf_s(buf, size, fmt, ...): r3 = buf (wchar_t), r4 = size in characters, r5 = fmt; varargs r6..r10
// spilled at r1 + 40. The stream's cnt is 2 * size (0x7FFFFFFF when size > 0x3FFFFFFF). Covers buf, fmt, size != 0 and
// n < min(size, 0x3FFFFFFF): n characters and a zero character at buf, r3 = n; writes 5 words at r1 + 40. Declined: the
// original's error paths (zero parameters, results that do not fit: buf[0] = 0 or buf[size - 1] = 0, errno, the
// invalid-parameter handler).
namespace n_828DC480 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kSwprintfS)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, size = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || size == 0) return false;
  const uint64_t ov[5] = {ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 40u, ov, r1 + 40u, 5, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::OutW out;
  if (!sdkfmt::RunW(base, fmtp, va, true, out, rd) || va.bad) return false;
  return sdkfmt::WideTail(ctx, base, s, rd, va, buf, out, size > 0x3FFFFFFFu ? 0x3FFFFFFFu : size, r1, 3000, 80, r1 + 40u, 5, ov);
}
}  // namespace n_828DC480

// sub_828DA2C0 - _vswprintf_s_l(buf, size, fmt, locale, va_list): r3 = buf, r4 = size, r5 = fmt, r6 = locale (unused),
// r7 = va_list. As swprintf_s without the argument spill.
namespace n_828DA2C0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kVswprintfS)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, size = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || size == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r7.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::OutW out;
  if (!sdkfmt::RunW(base, fmtp, va, true, out, rd) || va.bad) return false;
  return sdkfmt::WideTail(ctx, base, s, rd, va, buf, out, size > 0x3FFFFFFFu ? 0x3FFFFFFFu : size, r1, 3000, 0, 0, 0, nullptr);
}
}  // namespace n_828DA2C0

// sub_828DBF60 - _snwprintf(buf, count, fmt, ...): r3 = buf, r4 = count in characters, r5 = fmt; varargs r6..r10 spilled
// at r1 + 40. The stream's cnt is count * 2 (0x7FFFFFFF when count > 0x3FFFFFFF); the zero character is stored without a
// buffer test. Covers buf, fmt != 0, count != 0 and n < min(count, 0x3FFFFFFF). Declined: everything else (including count 0).
namespace n_828DBF60 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kSnwprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, count = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || count == 0) return false;
  const uint64_t ov[5] = {ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 40u, ov, r1 + 40u, 5, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::OutW out;
  if (!sdkfmt::RunW(base, fmtp, va, false, out, rd) || va.bad) return false;
  return sdkfmt::WideTail(ctx, base, s, rd, va, buf, out, count > 0x3FFFFFFFu ? 0x3FFFFFFFu : count, r1, 3000, 80, r1 + 40u, 5, ov);
}
}  // namespace n_828DBF60

// sub_828DC358 - swprintf(buf, fmt, ...): r3 = buf, r4 = fmt; varargs r5..r10 spilled at r1 + 32 (six words). The stream's
// cnt is 0x7FFFFFFF; n characters and a zero character at buf, r3 = n. Declined: buf or fmt null.
namespace n_828DC358 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kSwprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, fmtp = ctx.r4.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0) return false;
  const uint64_t ov[6] = {ctx.r5.u64, ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, r1 + 32u, ov, r1 + 32u, 6, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::OutW out;
  if (!sdkfmt::RunW(base, fmtp, va, false, out, rd) || va.bad) return false;
  return sdkfmt::WideTail(ctx, base, s, rd, va, buf, out, 0x3FFFFFFFu, r1, 3000, 80, r1 + 32u, 6, ov);
}
}  // namespace n_828DC358

// sub_828E4510 - _vswprintf_l(buf, fmt, locale, va_list): r3 = buf, r4 = fmt, r5 = locale (unused), r6 = va_list (also
// reached through sub_828E4610, vswprintf, which tail-calls with r6 = its r5). n characters and a zero character at buf.
namespace n_828E4510 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kVswprintf)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, fmtp = ctx.r4.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r6.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::OutW out;
  if (!sdkfmt::RunW(base, fmtp, va, false, out, rd) || va.bad) return false;
  return sdkfmt::WideTail(ctx, base, s, rd, va, buf, out, 0x40000000u, r1, 3000, 0, 0, 0, nullptr);
}
}  // namespace n_828E4510

// sub_828D9F18 - _vsprintf_s_l(buf, size, fmt, locale, va_list): r3 = buf, r4 = size, r5 = fmt, r6 = locale (unused),
// r7 = va_list (sprintf_s 828DA838 calls it). n + 1 bytes at buf, r3 = n; n < min(size, 0x7FFFFFFF).
namespace n_828D9F18 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kVsprintfS)) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32, size = ctx.r4.u32, fmtp = ctx.r5.u32, r1 = ctx.r1.u32;
  if (buf == 0 || fmtp == 0 || size == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::Va va{base, ctx.r7.u32, nullptr, 0, 0, &rd, 0xFFFFFFFFu, 0};
  sdkfmt::Out out;
  if (!sdkfmt::Run(base, fmtp, va, true, out, rd) || va.bad) return false;
  const uint32_t n = out.n;
  if (n >= (size > 0x7FFFFFFFu ? 0x7FFFFFFFu : size) || !sdkfmt::Straight(buf, n + 1u)) return false;
  if (!sdkfmt::Clear(rd, va, buf, uint64_t(n) + 1u, r1, 2000, 0)) return false;
  if (!s.Note(buf, n + 1u)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, buf), out.b, n);
  *::banjo::hot::Raw(base, buf + n) = 0;
  ::banjo::hot::Card(base, buf, n + 1u);
  ctx.r3.u64 = n;
  return true;
}
}  // namespace n_828D9F18

// ---------------------------------------------------------------------------------------------------------------------
// Integer parsing.

// sub_828DDCE0 - _strtoxl(locale, nptr, endptr, base, flags): r4 = nptr, r5 = endptr (or 0), r6 = base (0 or 2..36),
// r7 = flags (0: signed, as strtol sub_828DDFD8; 1: unsigned, as strtoul sub_828DDFF8). r3 is ignored by the original (it
// reads the locale from 0x82543138). Leading white space (ctype flag 8), an optional sign, the 0x / 0 prefix rules, digits
// (ctype digit flag 4, letters by the table's 0x103) -> r3 = the value as the original leaves it in the 64-bit register
// (zero-extended; a '-' negates the 64-bit value). endptr gets the address after the last digit, or nptr with no digit.
// Declined: nptr null, base not 0 / 2..36, r7 not 0 or 1, any overflow (the original sets errno through the TLS pointer
// and returns a limit), endptr aliasing the text it parses.
namespace n_828DDCE0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kStrtoxl)) [[unlikely]] return false;
  const uint32_t nptr = ctx.r4.u32, endptr = ctx.r5.u32;
  const int32_t radix0 = ctx.r6.s32;
  const uint64_t flagsIn = ctx.r7.u64;
  if (nptr == 0 || flagsIn > 1) return false;
  if (radix0 != 0 && (radix0 < 2 || radix0 > 36)) return false;
  const uint32_t loc = sdkfmt::R32(base, sdkfmt::Cfg::kLocaleHolder);
  const uint32_t tbl = sdkfmt::R32(base, loc + 200u);
  auto Ct = [&](uint32_t c) { return sdkfmt::R16(base, tbl + ((c << 1) & 0x1FEu)); };
  uint32_t p = nptr;
  uint32_t c = sdkfmt::R8(base, p++);
  uint32_t guard = 0;
  while (Ct(c) & 8u) {
    c = sdkfmt::R8(base, p++);
    if (++guard > (1u << 20)) return false;
  }
  bool neg = false;
  if (int8_t(c) == 45) {
    neg = true;
    c = sdkfmt::R8(base, p++);
  } else if (int8_t(c) == 43) {
    c = sdkfmt::R8(base, p++);
  }
  uint32_t radix = uint32_t(radix0);
  if (radix == 0) {
    if (int8_t(c) != 48) {
      radix = 10;
    } else {
      const int32_t nx = int8_t(sdkfmt::R8(base, p));
      radix = (nx == 120 || nx == 88) ? 16u : 8u;
    }
  }
  if (radix == 16 && int8_t(c) == 48) {
    const int32_t nx = int8_t(sdkfmt::R8(base, p));
    if (nx == 120 || nx == 88) {
      c = sdkfmt::R8(base, p + 1);
      p += 2;
    }
  }
  const uint32_t maxv = 0xFFFFFFFFu / radix, rem = 0xFFFFFFFFu % radix;
  uint32_t acc = 0;
  bool digits = false;
  for (;;) {
    const uint32_t t = Ct(c);
    int64_t d;
    if (t & 4u) {
      d = int64_t(int8_t(c)) - 48;
    } else if (t & 0x103u) {
      int32_t x = int8_t(c);
      if (x >= 97 && x <= 122) x -= 32;
      d = int64_t(x) - 55;
    } else {
      break;
    }
    if (uint32_t(d) >= radix) break;
    digits = true;
    if (acc < maxv || (acc == maxv && uint32_t(d) <= rem)) {
      acc = acc * radix + uint32_t(d);
    } else {
      return false;  // overflow: ERANGE and a limit value (errno is a thread-local)
    }
    c = sdkfmt::R8(base, p++);
    if (++guard > (1u << 20)) return false;
  }
  --p;  // one past the last character consumed
  uint64_t result;
  uint32_t endv;
  if (!digits) {
    endv = nptr;  // (only stored when endptr != 0)
    result = 0;
  } else {
    if (flagsIn == 0) {
      if (neg ? acc > 0x80000000u : acc > 0x7FFFFFFFu) return false;
    }
    endv = p;
    result = acc;
  }
  if (neg) result = 0 - result;
  if (endptr != 0) {
    if (!sdkfmt::Straight(endptr, 4)) return false;
    if (sdkfmt::Overlap(endptr, 4, nptr, uint64_t(p) - nptr + 2u)) return false;
    if (!s.Note(endptr, 4)) [[unlikely]] return true;
    sdkfmt::W32(base, endptr, endv);
    ::banjo::hot::Card(base, endptr, 4);
  }
  ctx.r3.u64 = result;
  return true;
}
}  // namespace n_828DDCE0

// sub_828E2E30 - _wcstoxl(locale, nptr, endptr, base, flags): the wide twin of _strtoxl (wcstol sub_828E30D8 passes flags 0;
// sub_828E47E0 is _wtol(s) = wcstol(s, 0, 10), 10 call sites). r4 = nptr (16-bit characters), r5 = endptr (or 0), r6 = base
// (0 or 2..36), r7 = flags (0 signed, 1 unsigned). White space is the wide ctype table's flag 8 for characters below 256
// (the table the word at 0x82542A44 points to), an optional sign, the 0x / 0X prefix rules (a character whose digit value is
// 0 counts as the leading zero, as in the original), digits by the original's _wchartodigit (ASCII, the Arabic-Indic /
// Devanagari ... / fullwidth ranges) and the ASCII letters. r3 = the value exactly as the original leaves it (zero-extended
// 32 bits; a '-' negates the 64-bit value); *endptr = the character after the last digit, or nptr when there is none.
// Declined: nptr null, base not 0 / 2..36, flags not 0 / 1, any overflow (ERANGE through the thread's errno), endptr aliasing
// the text.
namespace sdkfmt {
// _wchartodigit (sub_828F2EA8): the decimal digit value of a wide character, -1 if none.
inline int32_t WcDigit(uint32_t c16) {
  if (c16 < 48) return -1;
  if (c16 < 58) return int32_t(c16) - 48;
  if (c16 >= 65296u) return c16 < 65306u ? int32_t(c16) - 65296 : -1;
  static const uint16_t kStarts[] = {1632, 1776, 2406, 2534, 2662, 2790, 2918, 3174, 3302, 3430, 3664, 3792, 3872, 4160, 6112, 6160};
  for (uint16_t b : kStarts)
    if (c16 >= b && c16 < b + 10u) return int32_t(c16 - b);
  return -1;
}
}  // namespace sdkfmt

namespace n_828E2E30 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kWcstoxl)) [[unlikely]] return false;
  const uint32_t nptr = ctx.r4.u32, endptr = ctx.r5.u32;
  const int32_t radix0 = ctx.r6.s32;
  const uint64_t flagsIn = ctx.r7.u64;
  if (nptr == 0 || flagsIn > 1) return false;
  if (radix0 != 0 && (radix0 < 2 || radix0 > 36)) return false;
  const uint32_t tbl = sdkfmt::R32(base, sdkfmt::Cfg::kWctypeHolder);
  auto Space = [&](uint32_t c) -> bool {
    if (c == 0xFFFFu || c >= 256u) return false;
    return (sdkfmt::R16(base, tbl + 2u * c) & 8u) != 0;
  };
  uint32_t p = nptr;  // the address of the character after c
  uint32_t c = sdkfmt::R16(base, p);
  p += 2;
  uint32_t guard = 0;
  while (Space(c)) {
    c = sdkfmt::R16(base, p);
    p += 2;
    if (++guard > (1u << 20)) return false;
  }
  bool neg = false;
  if (c == 45) {
    neg = true;
    c = sdkfmt::R16(base, p);
    p += 2;
  } else if (c == 43) {
    c = sdkfmt::R16(base, p);
    p += 2;
  }
  uint32_t radix = uint32_t(radix0);
  if (radix == 0) {
    if (sdkfmt::WcDigit(c) != 0) {
      radix = 10;
    } else {
      const uint32_t nx = sdkfmt::R16(base, p);
      radix = (nx == 120 || nx == 88) ? 16u : 8u;
    }
  }
  if (radix == 16 && sdkfmt::WcDigit(c) == 0) {
    const uint32_t nx = sdkfmt::R16(base, p);
    if (nx == 120 || nx == 88) {
      c = sdkfmt::R16(base, p + 2);
      p += 4;
    }
  }
  const uint32_t maxv = 0xFFFFFFFFu / radix, rem = 0xFFFFFFFFu % radix;
  uint32_t acc = 0;
  bool digits = false;
  for (;;) {
    const int32_t dv = sdkfmt::WcDigit(c);
    uint32_t d;
    if (dv >= 0) {
      d = uint32_t(dv);
    } else {
      uint32_t u = c & 0xFFFFu;
      if (!((u >= 65 && u <= 90) || (u >= 97 && u <= 122))) break;
      if (u >= 97) u -= 32;
      d = u - 55;
    }
    if (d >= radix) break;
    digits = true;
    if (acc < maxv || (acc == maxv && d <= rem)) {
      acc = acc * radix + d;
    } else {
      return false;  // overflow: ERANGE and a limit value
    }
    c = sdkfmt::R16(base, p);
    p += 2;
    if (++guard > (1u << 20)) return false;
  }
  p -= 2;  // the character after the last one consumed
  uint64_t result;
  uint32_t endv;
  if (!digits) {
    endv = nptr;
    result = 0;
  } else {
    if (flagsIn == 0) {
      if (neg ? acc > 0x80000000u : acc > 0x7FFFFFFFu) return false;
    }
    endv = p;
    result = acc;
  }
  if (neg) result = 0 - result;
  if (endptr != 0) {
    if (!sdkfmt::Straight(endptr, 4)) return false;
    if (sdkfmt::Overlap(endptr, 4, nptr, uint64_t(p) - nptr + 4u)) return false;
    if (!s.Note(endptr, 4)) [[unlikely]] return true;
    sdkfmt::W32(base, endptr, endv);
    ::banjo::hot::Card(base, endptr, 4);
  }
  ctx.r3.u64 = result;
  return true;
}
}  // namespace n_828E2E30
// ---------------------------------------------------------------------------------------------------------------------
// Floating-point parsing: the long-double (12-byte) to double conversion, sub_828F4F68.

namespace sdkfmt {

constexpr uint32_t Slw(uint32_t x, uint32_t n) { return (n & 63u) < 32u ? x << (n & 31u) : 0u; }  // PowerPC slw: a count of 32..63 gives 0
constexpr uint32_t Srw(uint32_t x, uint32_t n) { return (n & 63u) < 32u ? x >> (n & 31u) : 0u; }

// The descriptor of the double format the conversion reads (0x82AF3D44: max exponent 1024, min exponent -1023, 53
// mantissa bits, 11 exponent bits, 64 bits, bias 1023).
struct FpDesc {
  int32_t maxE, minE, mant, expBits, total, bias;
};

// One rounding step of sub_828F4F68 on a three-word mantissa w (most significant first): the bit at index M (counted from
// the top) is the round bit; it, and anything below it that is not zero, adds one unit to bit M - 1 (an exact tie is NOT
// rounded: the original truncates it), carries ripple up to w[0], and everything below the round bit's word position is
// cleared. Returns the carry out of w[0].
inline uint32_t RoundMantissa(uint32_t w[3], int32_t M) {
  const int32_t r26 = M - 1;
  const int32_t r31 = M / 32;
  const uint32_t r29 = uint32_t(31 - (M - 32 * r31));
  uint32_t r5 = 0;
  bool up = false;
  if (Slw(1u, r29) & w[r31]) {
    if ((w[r31] & ~Slw(0xFFFFFFFFu, r29)) != 0) {
      up = true;
    } else {
      for (int32_t i = r31 + 1; i < 3; ++i)
        if (w[i] != 0) { up = true; break; }
    }
  }
  if (up) {
    const int32_t idx = r26 / 32;
    const uint32_t add = Slw(1u, uint32_t(31 - (r26 - 32 * idx)));
    const uint32_t old = w[idx], nw = old + add;
    r5 = (nw < old || nw < add) ? 1u : 0u;
    w[idx] = nw;
    int32_t r11 = idx - 1;
    if (r11 >= 0) {
      while (r5 != 0) {
        const uint32_t o = w[r11], n = o + 1u;
        r5 = (n < o || n < 1u) ? 1u : 0u;
        w[r11] = n;
        if (--r11 < 0) break;
      }
    }
  }
  w[r31] &= Slw(0xFFFFFFFFu, r29);
  for (int32_t i = r31 + 1; i < 3; ++i) w[i] = 0;
  return r5;
}

// Right shift of the 96-bit mantissa by `bits` (the original's carry chain over the three words, then a move by whole words).
inline void ShiftRight(uint32_t w[3], int32_t bits) {
  const int32_t words = bits / 32;
  const uint32_t r = uint32_t(bits - 32 * words);
  const uint32_t lowMask = ~Slw(0xFFFFFFFFu, r), back = 32u - r;
  uint32_t carry = 0;
  for (int i = 0; i < 3; ++i) {
    const uint32_t x = w[i], lost = x & lowMask;
    w[i] = Srw(x, r) | carry;
    carry = Slw(lost, back);
  }
  for (int32_t j = 2; j >= 0; --j) w[j] = (j < words) ? 0u : w[j - words];
}

struct Ld12Out {
  uint32_t hi, lo, status;
};

// sub_828F4F68: the 12-byte long double (halfword sign/exponent, 64-bit mantissa with its leading bit, a spare halfword) to
// a double: hi/lo are the two words the original stores, status 0 normal / zero, 1 overflow (infinity), 2 underflow or
// denormal result.
inline Ld12Out Ld12ToDouble(uint32_t hw0, uint32_t m0, uint32_t m1, uint32_t hw10, const FpDesc& T) {
  uint32_t w[3] = {m0, m1, hw10 << 16};
  const uint32_t sign = hw0 & 0x8000u;
  const int32_t e = int32_t(hw0 & 0x7FFFu) - 16383;
  uint32_t r31 = 0, status = 0;
  const uint32_t expShift = uint32_t(31 - T.expBits);
  auto Compose = [&]() { return Ld12Out{Slw(r31, expShift) | (sign ? 0x80000000u : 0u) | w[0], w[1], status}; };
  if (e == -16383) {
    if (w[0] | w[1] | w[2]) {
      w[0] = w[1] = w[2] = 0;
      status = 2;
    }
    return Compose();
  }
  const uint32_t backup[3] = {w[0], w[1], w[2]};
  int32_t r30 = e;
  if (RoundMantissa(w, T.mant)) ++r30;
  if (r30 < T.minE - T.mant) {
    w[0] = w[1] = w[2] = 0;
    status = 2;
    return Compose();
  }
  if (r30 > T.minE) {
    if (r30 < T.maxE) {  // normal
      r31 = uint32_t(T.bias + r30);
      w[0] &= 0x7FFFFFFFu;
      ShiftRight(w, T.expBits);
      status = 0;
    } else {  // overflow: infinity
      w[0] = 0x80000000u;
      w[1] = w[2] = 0;
      ShiftRight(w, T.expBits);
      r31 = uint32_t(T.bias + T.maxE);
      status = 1;
    }
    return Compose();
  }
  w[0] = backup[0];
  w[1] = backup[1];
  w[2] = backup[2];
  ShiftRight(w, T.minE - e);
  RoundMantissa(w, T.mant);
  ShiftRight(w, T.expBits + 1);
  r31 = 0;
  status = 2;
  return Compose();
}

}  // namespace sdkfmt

namespace sdkfmt {
// The body of __ld12tod / __ld12tof (the same instructions, two descriptors): `desc` is the address of the format's six words,
// (maxE, minE, mant, expBits, total, bias) and `want` the values this native was checked against.
template <class S>
[[gnu::always_inline]] inline bool Ld12Native(PPCContext& ctx, uint8_t* base, S& s, uint32_t desc, const int32_t (&want)[6]) {
  const uint32_t src = ctx.r3.u32, dst = ctx.r4.u32;
  if (!Straight(dst, 8) || !Straight(src, 12)) return false;
  FpDesc T;
  T.maxE = int32_t(R32(base, desc + 0));
  T.minE = int32_t(R32(base, desc + 4));
  T.mant = int32_t(R32(base, desc + 8));
  T.expBits = int32_t(R32(base, desc + 12));
  T.total = int32_t(R32(base, desc + 16));
  T.bias = int32_t(R32(base, desc + 20));
  if (T.maxE != want[0] || T.minE != want[1] || T.mant != want[2] || T.expBits != want[3] || T.total != want[4] || T.bias != want[5]) return false;
  const uint32_t hw0 = R16(base, src), m0 = R32(base, src + 2), m1 = R32(base, src + 6), hw10 = R16(base, src + 10);
  const Ld12Out o = Ld12ToDouble(hw0, m0, m1, hw10, T);
  // the original stores the low word only when the format is 64 bits wide, the first word when it is 64 or 32 bits wide
  const uint32_t nbytes = T.total == 64 ? 8u : 4u;
  if (!s.Note(dst, nbytes)) [[unlikely]] return true;
  if (T.total == 64) W32(base, dst + 4, o.lo);
  W32(base, dst + 0, o.hi);
  ::banjo::hot::Card(base, dst, nbytes);
  ctx.r3.u64 = o.status;
  return true;
}
}  // namespace sdkfmt

// sub_828F4F68 - __ld12tod: r3 = the 12-byte long double, r4 = the 8 bytes to write (hi word at +0, low word at +4);
// r3 = the status (0, 1 overflow, 2 underflow / denormal). Declined: a descriptor table that is not the double's.
namespace n_828F4F68 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kLd12)) [[unlikely]] return false;
  static constexpr int32_t kWant[6] = {1024, -1023, 53, 11, 64, 1023};
  return sdkfmt::Ld12Native(ctx, base, s, sdkfmt::Cfg::kFpDesc, kWant);
}
}  // namespace n_828F4F68

// sub_828F5680 - __ld12tof: the same instructions as __ld12tod with the float format's descriptor (max exponent 128, min
// exponent -127, 24 mantissa bits, 8 exponent bits, 32 bits, bias 127): r3 = the 12-byte long double, r4 = the bytes to
// write (the float's bits are the one word stored, at r4; the original stores no second word); r3 = the status
// (0, 1 overflow, 2 underflow / denormal). Declined: a descriptor table that is not the float's.
namespace n_828F5680 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kLd12f)) [[unlikely]] return false;
  static constexpr int32_t kWant[6] = {128, -127, 24, 8, 32, 127};
  return sdkfmt::Ld12Native(ctx, base, s, sdkfmt::Cfg::kFpDescF, kWant);
}
}  // namespace n_828F5680

// ---------------------------------------------------------------------------------------------------------------------
// Decimal string to 12-byte long double: __mtold12 (sub_828F5D98) and __strgtold12 (sub_828E9BC8), then _fltin2
// (sub_828E9AE0), atof (sub_828DB068) and strtod (sub_828E0AE0) on top of them with __ld12tod above.

namespace sdkfmt {

// Big-endian access to a local byte array standing for the original's stack frame (offsets are r1-relative).
inline uint32_t Lhz(const uint8_t* b, uint32_t o) { return (uint32_t(b[o]) << 8) | b[o + 1]; }
inline uint32_t Lwz(const uint8_t* b, uint32_t o) {
  return (uint32_t(b[o]) << 24) | (uint32_t(b[o + 1]) << 16) | (uint32_t(b[o + 2]) << 8) | b[o + 3];
}
inline void Sth(uint8_t* b, uint32_t o, uint32_t v) { b[o] = uint8_t(v >> 8); b[o + 1] = uint8_t(v); }
inline void Stw(uint8_t* b, uint32_t o, uint32_t v) {
  b[o] = uint8_t(v >> 24); b[o + 1] = uint8_t(v >> 16); b[o + 2] = uint8_t(v >> 8); b[o + 3] = uint8_t(v);
}

// sub_828F5D98 (__mtold12): the `count` digit values (one byte each, 0..9; the strgtold12 rounding makes one of them 10) in dig[] become the integer 10-ary N, normalised
// into the 12-byte long double at out[0..11]: halfword exponent (starts at 0x404E, minus the shifts), the 80 mantissa bits
// (top bit set), as the original builds them in its three words (the exponent halfword over the top of the first word).
// false: the original would not return (N == 0) or a digit byte is 128 or more.
inline bool MtOld12(const uint8_t* dig, int32_t count, uint8_t out[12]) {
  uint32_t A = 0, B = 0, C = 0;
  uint32_t exp = 16462;
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t d = dig[i];
    if (d > 127) return false;  // (a byte the original sign-extends)
    // N = N * 10 + d on the three words (the original: ((N << 1) << 1) + N, << 1, + d, with carry tests)
    uint64_t c = uint64_t(C) * 10u + d;
    uint64_t b = uint64_t(B) * 10u + (c >> 32);
    uint64_t a = uint64_t(A) * 10u + (b >> 32);
    if (a >> 32) return false;  // more than 96 bits: not reachable with 25 digits
    C = uint32_t(c);
    B = uint32_t(b);
    A = uint32_t(a);
  }
  if ((A | B | C) == 0) return false;
  while (A == 0) {  // 16 bits at a time
    A = B >> 16;
    B = (B << 16) | (C >> 16);
    C = C << 16;
    exp = (exp - 16) & 0xFFFFu;
  }
  while (!(A & 0x8000u)) {
    A = (A << 1) | (B >> 31);
    B = (B << 1) | (C >> 31);
    C = C << 1;
    exp = (exp - 1) & 0xFFFFu;
  }
  Stw(out, 0, A);
  Stw(out, 4, B);
  Stw(out, 8, C);
  Sth(out, 0, exp);
  return true;
}

struct Ld12Str {
  uint32_t status;  // r3: 0, 1 underflow, 2 overflow, 4 no digits
  uint32_t endp;    // the end pointer stored through r4
  uint8_t ld[12];
};

// The multiplication of the long double at S[96..107] by the 12-byte B (the original's inline code at 827F2E68 .. 827F3194).
inline void MulLd12(uint8_t* S, const uint8_t* B) {
  uint32_t sticky = 0;
  Stw(S, 88, 0); Stw(S, 84, 0); Stw(S, 80, 0);
  const uint32_t bExp = Lhz(B, 0), aExp = Lhz(S, 96);
  const uint32_t signBit = (aExp ^ bExp) & 0x8000u;
  const uint32_t ea = aExp & 0x7FFFu, eb = bExp & 0x7FFFu;
  uint32_t sum = (ea + eb) & 0xFFFFu;
  enum { kGo, kZero, kOvf, kDone } flow = kGo;
  if (ea >= 32767u || eb >= 32767u) flow = kOvf;
  else if (sum > 49149u) flow = kOvf;
  else if (sum <= 16319u) flow = kZero;
  if (flow == kGo) {
    if (ea == 0) {
      sum = (sum + 1) & 0xFFFFu;
      if ((Lwz(S, 96) & 0x7FFFFFFFu) == 0 && Lwz(S, 100) == 0 && Lwz(S, 104) == 0) {
        Sth(S, 96, 0);
        flow = kDone;
      }
    }
  }
  if (flow == kGo) {
    if (eb == 0) {
      sum = (sum + 1) & 0xFFFFu;
      if ((Lwz(B, 0) & 0x7FFFFFFFu) == 0 && Lwz(B, 4) == 0 && Lwz(B, 8) == 0) flow = kZero;
    }
  }
  if (flow == kZero) {
    Stw(S, 96, 0);
    Stw(S, 104, 0);
    Stw(S, 100, 0);
    return;
  }
  if (flow == kDone) return;
  uint32_t e16 = 0;
  if (flow == kGo) {
    // the triangle of 16 x 16 bit products (index sum 0..4) accumulated into the 12 bytes at S[80..91]
    int32_t i = 0;
    for (int32_t cnt = 5; cnt > 0; --cnt, ++i) {
      const uint32_t r8 = uint32_t(86 - 2 * i);
      uint32_t bo = 2, ao = uint32_t(106 - 2 * i);
      for (int32_t k = cnt; k > 0; --k, bo += 2, ao -= 2) {
        const uint32_t prod = Lhz(B, bo) * Lhz(S, ao);
        const uint32_t old = Lwz(S, r8 + 2), nw = old + prod;
        Stw(S, r8 + 2, nw);
        if (nw < old || nw < prod) Sth(S, r8, Lhz(S, r8) + 1u);
      }
    }
    e16 = ((sum & 0xFFFFu) + 0x10000u - 16382u) & 0xFFFFu;
    uint32_t P2 = Lwz(S, 88);
    auto S16 = [](uint32_t v) { return int32_t(int16_t(uint16_t(v))); };
    if (S16(e16) > 0) {
      for (;;) {
        const uint32_t P0 = Lwz(S, 80);
        if (P0 & 0x80000000u) break;
        const uint32_t P1 = Lwz(S, 84);
        const uint32_t nP1 = (P1 << 1) | (P2 >> 31), nP0 = (P0 << 1) | (P1 >> 31);
        P2 <<= 1;
        e16 = (e16 + 0xFFFFu) & 0xFFFFu;
        Stw(S, 84, nP1);
        Stw(S, 88, P2);
        Stw(S, 80, nP0);
        if (!(S16(e16) > 0)) break;
      }
    }
    bool toRound = true;
    if (!(S16(e16) > 0)) {
      e16 = (e16 + 0xFFFFu) & 0xFFFFu;
      if (S16(e16) < 0) {
        uint32_t P1 = Lwz(S, 84), P0 = Lwz(S, 80);
        do {
          if (Lhz(S, 90) & 1u) ++sticky;
          const uint32_t c0 = (P0 & 1u) ? 0x80000000u : 0u, c1 = (P1 & 1u) ? 0x80000000u : 0u;
          e16 = (e16 + 1u) & 0xFFFFu;
          P2 = (P2 >> 1) | c1;
          P1 = (P1 >> 1) | c0;
          P0 = P0 >> 1;
          Stw(S, 88, P2);
        } while (S16(e16) < 0);
        Stw(S, 84, P1);
        Stw(S, 80, P0);
        if (sticky) {
          Sth(S, 90, Lhz(S, 90) | 1u);
          P2 = Lwz(S, 88);
        }
      }
    }
    (void)toRound;
    // rounding
    bool up = Lhz(S, 90) > 0x8000u;
    if (!up) up = (P2 & 0x1FFFFu) == 0x18000u;
    if (up) {
      uint32_t w = Lwz(S, 86);
      if (w != 0xFFFFFFFFu) {
        Stw(S, 86, w + 1u);
      } else {
        w = Lwz(S, 82);
        Stw(S, 86, 0);
        if (w != 0xFFFFFFFFu) {
          Stw(S, 82, w + 1u);
        } else {
          const uint32_t h = Lhz(S, 80);
          Stw(S, 82, 0);
          if (h != 65535u) {
            Sth(S, 80, h + 1u);
          } else {
            Sth(S, 80, 0x8000u);
            e16 = ((e16 & 0xFFFFu) + 1u) & 0xFFFFu;
          }
        }
      }
    }
    e16 &= 0xFFFFu;
    if (e16 < 32767u) {
      Sth(S, 106, Lhz(S, 88));
      Stw(S, 102, Lwz(S, 84));
      Sth(S, 96, e16 | signBit);
      Stw(S, 98, Lwz(S, 80));
      return;
    }
    flow = kOvf;
  }
  // overflow (3184)
  Stw(S, 96, 0xFFFF8000u);
  if (signBit == 0) Stw(S, 96, 0x7FFF8000u);
  Stw(S, 104, 0);
  Stw(S, 100, 0);
}

// sub_828E9BC8 (__strgtold12) as _fltin2 calls it (scale, decimal-point and mult arguments 0): parses the decimal string at
// `str` (white space, sign, digits with one decimal point, an e/E/d/D exponent) into the 12-byte long double. The decimal
// point character is the first byte of the string [[kDecimalPoint]] points to. false: decline (a string of more than
// kMaxScan bytes between the first and last character parsed).
inline bool StrgtoLd12(uint8_t* base, uint32_t str, uint32_t dpAddr, Ld12Str& o, Reads& rd) {
  uint8_t S[160];
  std::memset(S, 0, sizeof S);
  uint32_t p = str;
  const uint32_t r5start = str;
  uint32_t r5 = str;
  const int32_t dp = int8_t(R8(base, dpAddr));
  uint32_t guard = 0;
  for (;;) {  // white space (2938)
    const int32_t c = int8_t(R8(base, p));
    if (c == 32 || c == 9 || c == 10 || c == 13) {
      ++p;
      if (++guard > 4096) return false;
    } else {
      break;
    }
  }
  int32_t r31 = 0, r6 = 0, r30 = 0, r26 = 0, r28 = 0;
  int32_t r29 = 0, r27 = 1;
  uint32_t r18 = 0;
  uint32_t r3 = 128;
  uint32_t state = 0;
  uint32_t r9 = 0;
  uint32_t c = 0;
  bool finishNow = false;
  auto Fetch = [&]() { c = R8(base, p); ++p; };
  // the exponent-letter test shared by 827F2A74 and 827F2B7C
  auto ExpLetter = [&](int32_t sc) {  // returns the next state or -1 for "finish at p - 1"
    if (sc <= 67) { --p; return -1; }
    if (sc <= 69) return 6;
    if (uint32_t(sc - 100) <= 1u) return 6;
    --p;
    return -1;
  };
  while (!finishNow) {
    if (++guard > (1u << 16)) return false;
    Fetch();
    if (state > 11) { if (state == 10) break; continue; }
    const int32_t sc = int8_t(c);
    switch (state) {
      case 0:
        if (sc >= 49 && sc <= 57) { state = 3; --p; }
        else if (sc == dp) state = 5;
        else if (sc == 43) { state = 2; r18 = 0; }
        else if (sc == 45) { state = 2; r18 = 0x8000; }
        else if (sc == 48) state = 1;
        else { --p; finishNow = true; }
        break;
      case 1: {
        r30 = 1;
        if (sc >= 49 && sc <= 57) { state = 3; --p; }
        else if (sc == dp) state = 4;
        else if (sc == 43 || sc == 45) { --p; state = 11; }
        else if (sc == 48) state = 1;
        else {
          const int32_t ns = ExpLetter(sc);
          if (ns < 0) finishNow = true; else state = uint32_t(ns);
        }
        break;
      }
      case 2:
        if (sc >= 49 && sc <= 57) { state = 3; --p; }
        else if (sc == dp) state = 5;
        else if (sc == 48) state = 1;
        else { p = r5; finishNow = true; }
        break;
      case 3: {
        r30 = 1;
        for (;;) {
          const int32_t x = int8_t(c);
          if (x >= 48 && x <= 57) {
            if (r6 >= 25) { ++r31; }
            else { ++r6; S[r3++] = uint8_t(x - 48); }
            Fetch();
            continue;
          }
          break;
        }
        const int32_t x = int8_t(c);
        if (x == dp) { state = 4; break; }
        if (x == 43 || x == 45) { --p; state = 11; break; }
        const int32_t ns = ExpLetter(x);
        if (ns < 0) finishNow = true; else state = uint32_t(ns);
        break;
      }
      case 4: {
        r30 = 1;
        r26 = 1;
        if (r6 == 0 && sc == 48) {
          do {
            c = R8(base, p);
            --r31;
            ++p;
            if (++guard > (1u << 20)) return false;
          } while (c == 48);
        }
        for (;;) {
          const int32_t x = int8_t(c);
          if (x >= 48 && x <= 57) {
            if (r6 < 25) { ++r6; --r31; S[r3++] = uint8_t(x - 48); }
            Fetch();
            continue;
          }
          break;
        }
        const int32_t x = int8_t(c);
        if (x == 43 || x == 45) { --p; state = 11; break; }
        const int32_t ns = ExpLetter(x);
        if (ns < 0) finishNow = true; else state = uint32_t(ns);
        break;
      }
      case 5:
        r26 = 1;
        if (sc < 48 || sc > 57) { p = r5; finishNow = true; }
        else { state = 4; --p; }
        break;
      case 6:
        r5 = p - 2u;
        if (sc >= 49 && sc <= 57) { state = 9; --p; }
        else if (sc == 43) state = 7;
        else if (sc == 45) { state = 7; r27 = -1; }
        else if (sc == 48) state = 8;
        else { p = r5; finishNow = true; }
        break;
      case 7:
        if (sc >= 49 && sc <= 57) { state = 9; --p; }
        else if (sc == 48) state = 8;
        else { p = r5; finishNow = true; }
        break;
      case 8: {
        r28 = 1;
        int32_t x = sc;
        if (x == 48) {
          do { Fetch(); if (++guard > (1u << 20)) return false; } while (c == 48);
          x = int8_t(c);
        }
        if (x >= 49 && x <= 57) { state = 9; --p; }
        else { --p; finishNow = true; }
        break;
      }
      case 9: {
        r28 = 1;
        r9 = 0;
        for (;;) {
          const int32_t x = int8_t(c);
          if (x >= 48) {
            if (x > 57) break;
            r9 = r9 * 10u + uint32_t(x) - 48u;
            if (int32_t(r9) > 5200) { r9 = 5201; break; }
            Fetch();
            continue;
          }
          break;
        }
        r29 = int32_t(r9);
        int32_t x = int8_t(c);
        while (x >= 48) {
          if (x > 57) break;
          Fetch();
          if (++guard > (1u << 20)) return false;
          x = int8_t(c);
        }
        --p;
        finishNow = true;
        break;
      }
      case 11:
        --p;  // the original's r9 argument is 0: the sign belongs to no exponent
        finishNow = true;
        break;
      default:
        break;
    }
  }
  rd.Add(str, uint64_t(p) - str + 2u);
  o.endp = p;
  (void)r5start;
  auto Emit = [&](uint32_t hw0, uint32_t hi, uint32_t lo, uint32_t extra, uint32_t status) {
    Sth(o.ld, 0, (hw0 & 0xFFFFu) | (r18 & 0xFFFFu));
    Stw(o.ld, 2, hi);
    Stw(o.ld, 6, lo);
    Sth(o.ld, 10, extra);
    o.status = status;
    return true;
  };
  if (!r30) return Emit(0, 0, 0, 0, 4);
  if (r6 > 24) {
    const int32_t d = int8_t(S[151]);
    if (d >= 5) S[151] = uint8_t(d + 1);
    r6 = 24;
    --r3;
    ++r31;
  }
  if (r6 == 0) return Emit(0, 0, 0, 0, 0);
  {
    uint32_t r11 = r3 - 1u;
    while (S[r11] == 0) {
      --r11;
      --r6;
      ++r31;
    }
  }
  if (!MtOld12(S + 128, r6, S + 96)) return false;
  if (r27 < 0) r29 = -r29;
  int32_t r11 = r31 + r29;
  if (r28 == 0) r11 += 0;
  if (r26 == 0) r11 -= 0;
  if (r11 > 5200) return Emit(32767, 0x80000000u, 0, 0, 2);
  if (r11 < -5200) return Emit(0, 0, 0, 0, 1);
  uint32_t tableBase = Cfg::kPow10Pos - 96u;
  int32_t r24 = r11;
  if (r11 != 0) {
    if (r11 < 0) {
      r24 = -r11;
      tableBase = Cfg::kPow10Neg - 96u;
    }
    Sth(S, 106, 0);
    do {
      const uint32_t low3 = uint32_t(r24) & 7u;
      tableBase += 84u;
      r24 >>= 3;
      if (low3 != 0) {
        const uint32_t ent = tableBase + low3 * 12u;
        uint8_t B[12];
        for (int k = 0; k < 12; ++k) B[k] = uint8_t(R8(base, ent + uint32_t(k)));
        if (Lhz(B, 10) >= 0x8000u) Stw(B, 6, Lwz(B, 6) - 1u);
        MulLd12(S, B);
      }
    } while (r24 != 0);
  }
  return Emit(Lhz(S, 96) & 0xFFFFu, Lwz(S, 98), Lwz(S, 102), Lhz(S, 106), 0);
}

}  // namespace sdkfmt

namespace sdkfmt {

inline bool ReadDesc(uint8_t* base, FpDesc& T) {
  T.maxE = int32_t(R32(base, Cfg::kFpDesc + 0));
  T.minE = int32_t(R32(base, Cfg::kFpDesc + 4));
  T.mant = int32_t(R32(base, Cfg::kFpDesc + 8));
  T.expBits = int32_t(R32(base, Cfg::kFpDesc + 12));
  T.total = int32_t(R32(base, Cfg::kFpDesc + 16));
  T.bias = int32_t(R32(base, Cfg::kFpDesc + 20));
  return T.total == 64 && T.mant == 53 && T.expBits == 11 && T.maxE == 1024 && T.minE == -1023 && T.bias == 1023;
}

struct FltResult {
  uint32_t flags, consumed, hi, lo;
};

// sub_828E9AE0 (_fltin2): the number at `str` -> flags (128 overflow, 256 underflow, 512 no number), the characters
// consumed and the double's two words (the original's result record at +0, +4 and +16).
inline bool FltIn2(uint8_t* base, uint32_t str, FltResult& r, Reads& rd) {
  const uint32_t holder = R32(base, Cfg::kDecPtrHolder);
  const uint32_t dpAddr = R32(base, holder);
  Ld12Str ls;
  if (!StrgtoLd12(base, str, dpAddr, ls, rd)) return false;
  FpDesc T;
  uint32_t flags = 0, hi = 0, lo = 0;
  if (ls.status & 4u) {
    flags = 512;
  } else {
    if (!ReadDesc(base, T)) return false;
    const Ld12Out o = Ld12ToDouble(Lhz(ls.ld, 0), Lwz(ls.ld, 2), Lwz(ls.ld, 6), Lhz(ls.ld, 10), T);
    if ((ls.status & 2u) || o.status == 1) flags = 128;
    if ((ls.status & 1u) || o.status == 2) flags |= 256;
    hi = o.hi;
    lo = o.lo;
  }
  r.flags = flags;
  r.consumed = ls.endp - str;
  r.hi = hi;
  r.lo = lo;
  return true;
}

// Skip white space the way atof / strtod do (the locale's ctype table, flag 8).
inline uint32_t SkipSpace(uint8_t* base, uint32_t p) {
  const uint32_t loc = R32(base, Cfg::kLocaleHolder);
  const uint32_t tbl = R32(base, loc + 200u);
  uint32_t guard = 0;
  while ((R16(base, tbl + ((R8(base, p) << 1) & 0x1FEu)) & 8u) != 0 && ++guard < (1u << 20)) ++p;
  return guard >= (1u << 20) ? 0u : p;
}

}  // namespace sdkfmt

// sub_828F5D98 - __mtold12(digits, count, out): r3 = the digit values (bytes 0..9), r4 = how many (1..28), r5 = the 12 bytes
// to fill (the normalised long double). Declined: a digit byte of 128 or more, count 0 or above 28, an all-zero number (the original
// never returns), the output overlapping the digits. No register of the original is meant to survive (no exact=).
namespace n_828F5D98 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kMtOld12)) [[unlikely]] return false;
  const uint32_t dig = ctx.r3.u32, count = ctx.r4.u32, out = ctx.r5.u32;
  if (count == 0 || count > 28 || !sdkfmt::Straight(out, 12) || !sdkfmt::Straight(dig, count)) return false;
  if (sdkfmt::Overlap(dig, count, out, 12)) return false;
  uint8_t d[28], o[12];
  for (uint32_t i = 0; i < count; ++i) d[i] = uint8_t(sdkfmt::R8(base, dig + i));
  if (!sdkfmt::MtOld12(d, int32_t(count), o)) return false;
  if (!s.Note(out, 12)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, out), o, 12);
  ::banjo::hot::Card(base, out, 12);
  return true;
}
}  // namespace n_828F5D98

// sub_828E9BC8 - __strgtold12(out12, endp, str, mult12, scale, decpt, flag, locale): r3 = the 12 bytes, r4 = where the end
// pointer goes, r5 = the string, r6 = r7 = r8 = r9 = 0 (the only form _fltin2 calls), r10 = locale (non-zero). r3 = 0 / 1
// underflow / 2 overflow / 4 no digits. Declined: any of r6..r9 non-zero, a null locale, more than 65,536 characters, the
// outputs overlapping each other or the text.
namespace n_828E9BC8 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kStrgtold12)) [[unlikely]] return false;
  const uint32_t outp = ctx.r3.u32, endp = ctx.r4.u32, str = ctx.r5.u32;
  if (ctx.r6.u64 != 0 || ctx.r7.u64 != 0 || ctx.r8.u64 != 0 || ctx.r9.u64 != 0 || ctx.r10.u32 == 0) return false;
  if (!sdkfmt::Straight(outp, 12) || !sdkfmt::Straight(endp, 4)) return false;
  sdkfmt::Reads rd;
  sdkfmt::Ld12Str ls;
  const uint32_t holder = sdkfmt::R32(base, sdkfmt::Cfg::kDecPtrHolder);
  if (!sdkfmt::StrgtoLd12(base, str, sdkfmt::R32(base, holder), ls, rd) || rd.full) return false;
  if (rd.Hits(outp, 12) || rd.Hits(endp, 4) || sdkfmt::Overlap(outp, 12, endp, 4)) return false;
  if (!s.Note(endp, 4)) [[unlikely]] return true;
  sdkfmt::W32(base, endp, ls.endp);
  ::banjo::hot::Card(base, endp, 4);
  if (!s.Note(outp, 12)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, outp), ls.ld, 12);
  ::banjo::hot::Card(base, outp, 12);
  ctx.r3.u64 = ls.status;
  return true;
}
}  // namespace n_828E9BC8

// sub_828E9AE0 - _fltin2(record, str, len, scale, decpt, locale): r3 = the 24-byte result record, r4 = the string,
// r8 = locale (non-zero). Writes flags (+0: 128 overflow, 256 underflow, 512 no number), the characters consumed (+4) and
// the double (+16, 8 bytes); r3 stays the record's address. Declined: as the strgtold12 native.
namespace n_828E9AE0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kFltin2)) [[unlikely]] return false;
  const uint32_t rec = ctx.r3.u32, str = ctx.r4.u32;
  if (ctx.r8.u32 == 0 || !sdkfmt::Straight(rec, 24)) return false;
  sdkfmt::Reads rd;
  sdkfmt::FltResult r;
  if (!sdkfmt::FltIn2(base, str, r, rd) || rd.full) return false;
  if (!s.Note(rec, 8)) [[unlikely]] return true;
  sdkfmt::W32(base, rec + 0, r.flags);
  sdkfmt::W32(base, rec + 4, r.consumed);
  ::banjo::hot::Card(base, rec, 8);
  if (!s.Note(rec + 16, 8)) [[unlikely]] return true;
  sdkfmt::W32(base, rec + 16, r.hi);
  sdkfmt::W32(base, rec + 20, r.lo);
  ::banjo::hot::Card(base, rec + 16, 8);
  return true;
}
}  // namespace n_828E9AE0

// sub_828DB068 - atof core: r3 = the string; f1 = the double (the original reads it from its own result record; the
// record and the other stack words are dead after the return). Skips white space by the ctype table, then _fltin2's
// result whatever its flags (atof sets no errno). Declined: a null string.
namespace n_828DB068 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!SDKFMT_ON(sdkfmt::kAtof)) [[unlikely]] return false;
  const uint32_t str = ctx.r3.u32;
  if (str == 0) return false;
  const uint32_t p = sdkfmt::SkipSpace(base, str);
  if (p == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::FltResult r;
  if (!sdkfmt::FltIn2(base, p, r, rd) || rd.full) return false;
  ctx.f1.u64 = (uint64_t(r.hi) << 32) | r.lo;
  return true;
}
}  // namespace n_828DB068

// sub_828E0AE0 - strtod(nptr, endptr): r3 = nptr, r4 = endptr or 0; f1 = the value, *endptr = the end (nptr when there is no
// number). Covers the results without errno: declined are overflow (HUGE_VAL, ERANGE), underflow to zero (ERANGE), a null
// nptr, endptr aliasing the text.
namespace n_828E0AE0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kStrtod)) [[unlikely]] return false;
  const uint32_t nptr = ctx.r3.u32, endptr = ctx.r4.u32;
  if (nptr == 0) return false;
  const uint32_t p = sdkfmt::SkipSpace(base, nptr);
  if (p == 0) return false;
  sdkfmt::Reads rd;
  sdkfmt::FltResult r;
  if (!sdkfmt::FltIn2(base, p, r, rd) || rd.full) return false;
  uint64_t bits = (uint64_t(r.hi) << 32) | r.lo;
  uint32_t endv = p + r.consumed;
  if (r.flags & 0x240u) {
    bits = 0;
    endv = nptr;
  } else if (r.flags & 0x81u) {
    return false;
  } else if ((r.flags & 0x100u) && (bits << 1) == 0) {
    return false;
  }
  if (endptr != 0) {
    if (!sdkfmt::Straight(endptr, 4) || sdkfmt::Overlap(endptr, 4, nptr, uint64_t(p) - nptr + uint64_t(r.consumed) + 2u) || rd.Hits(endptr, 4)) return false;
    if (!s.Note(endptr, 4)) [[unlikely]] return true;
    sdkfmt::W32(base, endptr, endv);
    ::banjo::hot::Card(base, endptr, 4);
  }
  ctx.f1.u64 = bits;
  return true;
}
}  // namespace n_828E0AE0


}  // namespace banjo::hand
