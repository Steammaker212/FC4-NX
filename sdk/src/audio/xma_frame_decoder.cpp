/*
 * XMA frame decoder.
 *
 * Derived from FFmpeg's WMA Pro / XMA decoder (libavcodec/wmaprodec.c, wma.c):
 *   Copyright (c) 2007 Baptiste Coudurier, Benjamin Larsson, Ulion
 *   Copyright (c) 2008 - 2011 Sascha Sommer, Benjamin Larsson
 *   Copyright (c) 2002 The FFmpeg Project
 * FFmpeg is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either version 2.1 of the License, or (at your option) any later
 * version. This file is under the same licence. It is distributed WITHOUT ANY WARRANTY; see the licence for details.
 *
 * Why (console samples, Far Cry 4's village, stock clocks): about 1,500 XMA frames a second are decoded, 9 ms of the XMA
 * thread a rendered frame. Some 2 ms went into FFmpeg's interface around the decoder (each frame a reference-counted packet,
 * a frame with new buffers, side data: a dozen allocations), 0.5 into copying the frame's bits three times and its samples
 * once, and 2.5 into the bit parsing, which loads and stores the reader's position in memory for each symbol.
 * Here: the frame's bits are read where the caller put them; one 64-bit load serves a whole vector symbol with its signs, or
 * two or more run-level symbols; a symbol's level, run and length lie in one table entry; the four values and signs of a
 * vector symbol are two table entries and an exclusive or. A new sound clears 7 KB instead of opening a codec (450 KB).
 *
 * Exact: the same float operations in the same order. The IMDCT and the window are FFmpeg's own functions (its NEON ones on
 * AArch64); the products with a scale and the stereo sums are single operations. What FFmpeg keeps from one frame to the
 * next (overlap, block lengths, old scale factors) is kept here too. Only a broken frame that reads past its own end may
 * differ: FFmpeg then reads what older frames left in its buffer, this reads zeros. The Huffman codes are complete, so every
 * bit pattern has a symbol. xma_frame_decoder = 2 (xma_context.cpp) decodes with both and compares.
 */
#include <rex/audio/xma/frame_decoder.h>

#include <algorithm>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstring>
#include <memory>

extern "C" {
#include "config.h"
#undef av_restrict  // (config.h: C's restrict, which C++ does not have)
#define av_restrict __restrict
#include "libavcodec/fft.h"
#include "libavutil/float_dsp.h"
#include "libavcodec/sinewin.h"
#include "libavcodec/wmaprodata.h"
}

namespace rex::audio {

namespace {

constexpr uint32_t kSizes = 3;      // blocks of 512, 256 and 128 samples
constexpr uint32_t kPrimary = 9;    // bits of a table's first look
constexpr uint32_t kSecondary = 6;  // and of the next ones at most
constexpr int kQuantMin = -1024, kQuantMax = 1023;

// FFmpeg's ff_exp10 (libavutil/ffmath.h, fastexp2), the same operations.
double Exp10(double x) {
  double a = 3.32192809488736234787 * x;
  a = a > -1022 ? a : -1022;
  double c = 4.8425778448581696;
  const double d = 27.728333711624146;
  double b = std::floor(a);
  a = a - b;
  b = b + 1017.2740579843521;
  c = c - a;
  b += (a * -0.49013227410614491);
  c = d / c;
  a = b + c;
  a = a * 4503599627370496.0;
  return std::bit_cast<double>(int64_t(a));
}
float QuantFormula(int exp) { return float(Exp10(exp / 20.0)); }

// A symbol's entry: value and aux (what the symbol means to its reader), the code's length. A code longer than the table's
// index: kind kLink, value the next table's start, aux its index bits.
enum Kind : uint8_t { kNormal = 0, kEnd = 1, kEscape = 2, kLink = 3 };
struct Entry {
  uint32_t value;
  uint16_t aux;
  uint8_t bits;
  uint8_t kind;
};
static_assert(sizeof(Entry) == 8);

template <uint32_t kCapacity>
struct Table {
  Entry entry[kCapacity];
  uint32_t used = 0;

  // 'meaning(symbol)': the entry without its length.
  template <typename Code, typename Meaning>
  void Build(const Code* codes, const uint8_t* lengths, uint32_t count, Meaning meaning) {
    used = 1u << kPrimary;
    Fill(codes, lengths, count, meaning, 0, kPrimary, 0, 0);
  }

  // The symbol at the top of w (its first bit is bit 63).
  Entry Look(uint64_t w) const {
    Entry e = entry[w >> (64 - kPrimary)];
    if (e.kind == kLink) [[unlikely]] {
      w <<= kPrimary;
      do {
        const uint32_t bits = e.aux;
        e = entry[e.value + uint32_t(w >> (64 - bits))];
        w <<= bits;
      } while (e.kind == kLink);
    }
    return e;
  }

 private:
  // The table at 'start', indexed by the 'bits' bits behind the first 'skip' ones, which are 'prefix'.
  template <typename Code, typename Meaning>
  void Fill(const Code* codes, const uint8_t* lengths, uint32_t count, Meaning meaning, uint32_t start, uint32_t bits,
            uint32_t skip, uint64_t prefix) {
    uint8_t longest[1u << kPrimary] = {};
    for (uint32_t s = 0; s < count; ++s) {
      const uint32_t length = lengths[s];
      const uint64_t code = uint64_t(codes[s]);
      if (length <= skip || code >> (length - skip) != prefix) continue;
      const uint32_t rest = length - skip;
      const uint64_t tail = code & ((uint64_t(1) << rest) - 1);
      if (rest <= bits) {
        Entry e = meaning(s);
        e.bits = uint8_t(length);
        std::fill_n(entry + start + (tail << (bits - rest)), size_t(1) << (bits - rest), e);
      } else {
        uint8_t& l = longest[tail >> (rest - bits)];
        l = std::max<uint8_t>(l, uint8_t(rest - bits));
      }
    }
    for (uint32_t i = 0; i < (1u << bits); ++i) {
      if (!longest[i]) continue;
      const uint32_t more = std::min<uint32_t>(longest[i], kSecondary), at = used;
      used += 1u << more;
      assert(used <= kCapacity);
      entry[start + i] = Entry{at, uint16_t(more), 0, kLink};
      Fill(codes, lengths, count, meaning, at, more, skip + bits, prefix << bits | i);
    }
  }
};

struct alignas(16) Vec4 {
  uint32_t v[4];
};

}  // namespace

// Scale factor bands of the three block sizes at one sample rate (decode_init).
struct XmaFrameDecoder::Layout {
  uint8_t num_sfb[kSizes];
  int16_t sfb_offsets[kSizes][kMaxBands];
  int8_t sf_offsets[kSizes][kSizes][kMaxBands];

  void Make(int rate) {
    for (uint32_t i = 0; i < kSizes; ++i) {
      const int subframe_len = int(kSamples) >> i;
      int band = 1;
      sfb_offsets[i][0] = 0;
      for (uint32_t x = 0; x < kMaxBands - 1 && sfb_offsets[i][band - 1] < subframe_len; ++x) {
        int offset = (subframe_len * 2 * critical_freq[x]) / rate + 2;
        offset &= ~3;
        if (offset > sfb_offsets[i][band - 1]) sfb_offsets[i][band++] = int16_t(offset);
        if (offset >= subframe_len) break;
      }
      sfb_offsets[i][band - 1] = int16_t(subframe_len);
      num_sfb[i] = uint8_t(band - 1);
    }
    for (uint32_t i = 0; i < kSizes; ++i)
      for (uint32_t b = 0; b < num_sfb[i]; ++b) {
        const int offset = ((sfb_offsets[i][b] + sfb_offsets[i][b + 1] - 1) << i) >> 1;
        for (uint32_t x = 0; x < kSizes; ++x) {
          int v = 0;
          while (sfb_offsets[x][v + 1] << x < offset) ++v;
          sf_offsets[i][x][b] = int8_t(v);
        }
      }
  }
};

namespace {

struct Tables {
  Table<1536> coef[2];       // run level: value the level's float bits, aux the run
  Table<640> vec4;           // value: the four nibbles' index into vec4_value (the symbol), aux: which of them are not zero
  Table<640> vec2, vec1;     // value: the symbol
  Table<704> scale;          // value: the symbol
  Table<1024> scale_rl;      // value: the symbol
  Vec4 vec4_value[HUFF_VEC4_SIZE];
  Vec4 sign[16][16];         // [which are not zero][the next four bits]: the sign bits
  uint8_t zeros_first[16], zeros_last[16], zeros_run[16];
  float quant[kQuantMax - kQuantMin + 1];
  FFTContext mdct[kSizes];
  const float* window[kSizes];
  AVFloatDSPContext* dsp = nullptr;

  Tables() {
    const auto plain = [](uint32_t s) { return Entry{s, 0, 0, kNormal}; };
    const auto run_level = [](const uint16_t* run, const float* level) {
      return [run, level](uint32_t s) {
        if (s == 0) return Entry{0, 0, 0, kEscape};
        if (s == 1) return Entry{0, 0, 0, kEnd};
        return Entry{std::bit_cast<uint32_t>(level[s]), run[s], 0, kNormal};
      };
    };
    coef[0].Build(coef0_huffcodes, coef0_huffbits, HUFF_COEF0_SIZE, run_level(coef0_run, coef0_level));
    coef[1].Build(coef1_huffcodes, coef1_huffbits, HUFF_COEF1_SIZE, run_level(coef1_run, coef1_level));
    vec4.Build(vec4_huffcodes, vec4_huffbits, HUFF_VEC4_SIZE, [&](uint32_t s) {
      if (s == HUFF_VEC4_SIZE - 1) return Entry{s, 0, 0, kEscape};
      uint16_t mask = 0;
      for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t n = (symbol_to_vec4[s] >> (12 - 4 * i)) & 0xF;
        vec4_value[s].v[i] = std::bit_cast<uint32_t>(float(n));
        mask = uint16_t(mask | (n ? 1u << i : 0u));
      }
      return Entry{s, mask, 0, kNormal};
    });
    vec2.Build(vec2_huffcodes, vec2_huffbits, HUFF_VEC2_SIZE, plain);
    vec1.Build(vec1_huffcodes, vec1_huffbits, HUFF_VEC1_SIZE, plain);
    scale.Build(scale_huffcodes, scale_huffbits, HUFF_SCALE_SIZE, plain);
    scale_rl.Build(scale_rl_huffcodes, scale_rl_huffbits, HUFF_SCALE_RL_SIZE, plain);
    for (uint32_t mask = 0; mask < 16; ++mask) {
      for (uint32_t bits = 0; bits < 16; ++bits)
        for (uint32_t i = 0, at = 8; i < 4; ++i) {
          const bool set = mask >> i & 1;
          sign[mask][bits].v[i] = set && !(bits & at) ? 0x80000000u : 0u;  // a 0 bit: negative
          if (set) at >>= 1;
        }
      uint8_t run = 0, longest = 0, first = 4;
      for (uint32_t i = 0; i < 4; ++i) {
        run = mask >> i & 1 ? 0 : uint8_t(run + 1);
        longest = std::max(longest, run);
        if (first == 4 && (mask >> i & 1)) first = uint8_t(i);
      }
      zeros_first[mask] = first;
      zeros_last[mask] = run;
      zeros_run[mask] = longest;
    }
    for (int i = kQuantMin; i <= kQuantMax; ++i) quant[i - kQuantMin] = QuantFormula(i);
    for (uint32_t i = 0; i < kSizes; ++i) {  // 2^(9 - i) samples: decode_init's ff_mdct_init for that block size
      const int block_bits = 9 - int(i);
      ff_mdct_init(&mdct[i], block_bits + 1, 1, 1.0 / (1 << (block_bits - 1)) / (1ll << 15));
      ff_init_ff_sine_windows(block_bits);
      window[i] = ff_sine_windows[block_bits];
    }
    dsp = avpriv_float_dsp_alloc(0);
  }
};

const Tables& T() {
  static const Tables* const tables = new Tables();  // (never freed: a decoder may run while the process ends)
  return *tables;
}

}  // namespace

// The reader: a position in bits. A read past the end stays within 8 bits of it, as FFmpeg's checked reader.
struct XmaFrameDecoder::Bits {
  const uint8_t* data;
  uint32_t pos;
  uint32_t end;

  // The next 57 bits or more, the first at bit 63.
  uint64_t Load() {
    pos = std::min(pos, end + 8);
    uint64_t w;
    std::memcpy(&w, data + (pos >> 3), 8);
    if constexpr (std::endian::native == std::endian::little) w = __builtin_bswap64(w);
    return w << (pos & 7);
  }
  uint32_t Get(uint32_t n) {  // 1..32
    const uint64_t w = Load();
    pos += n;
    return uint32_t(w >> (64 - n));
  }
  uint32_t Get1() { return Get(1); }
  template <typename Table>
  uint32_t Symbol(const Table& t) {
    const Entry e = t.Look(Load());
    pos += e.bits;
    return e.value;
  }
  uint32_t LargeValue() {  // ff_wma_get_large_val
    uint32_t n = 8;
    if (Get1()) {
      n += 8;
      if (Get1()) {
        n += 8;
        if (Get1()) n += 7;
      }
    }
    return Get(n);
  }
};

namespace {

// ff_wma_run_level_decode, version 1. False: broken (FFmpeg's caller goes on with what was decoded, as here).
template <typename Bits>
void RunLevel(Bits& b, const Table<1536>& table, uint32_t* coeffs, uint32_t offset, uint32_t count, uint32_t escape_bits) {
  const uint32_t mask = count - 1;
  uint64_t w = b.Load();
  uint32_t left = 57;
  for (; offset < count; ++offset) {
    if (left < 23) {  // a code (22 at most) and its sign
      w = b.Load();
      left = 57;
    }
    const Entry e = table.Look(w);
    if (e.kind == kNormal) [[likely]] {
      offset += e.aux;
      w <<= e.bits;
      coeffs[offset & mask] = e.value ^ (uint32_t(~w >> 32) & 0x80000000u);
      w <<= 1;
      b.pos += e.bits + 1u;
      left -= e.bits + 1u;
      continue;
    }
    b.pos += e.bits;
    if (e.kind == kEnd) return;
    const int32_t level = int32_t(b.LargeValue());
    if (b.Get1()) {
      if (b.Get1()) {
        if (b.Get1()) return;  // "broken escape sequence"
        offset += b.Get(escape_bits) + 4;
      } else {
        offset += b.Get(2) + 1;
      }
    }
    const int32_t sign = int32_t(b.Get1()) - 1;
    coeffs[offset & mask] = std::bit_cast<uint32_t>(float((level ^ sign) - sign));
    w = b.Load();
    left = 57;
  }
}

// decode_coeffs' vector coded part. kCounted: their number was in the stream (no switch to run level on zeros).
template <bool kCounted, typename Bits>
uint32_t Vectors(Bits& b, const Tables& t, uint32_t* coeffs, uint32_t count, uint32_t zeros_allowed) {
  uint32_t at = 0, zeros = 0;
  bool run_level = false;
  while ((kCounted || !run_level) && at + 3 < count) {
    uint64_t w = b.Load();
    const Entry e = t.vec4.Look(w);
    b.pos += e.bits;
    uint32_t mask;
    if (e.kind == kNormal) [[likely]] {
      mask = e.aux;
      const Vec4& value = t.vec4_value[e.value];
      const Vec4& sign = t.sign[mask][(w << e.bits) >> 60];
      for (uint32_t i = 0; i < 4; ++i) coeffs[at + i] = value.v[i] ^ sign.v[i];
      b.pos += uint32_t(std::popcount(mask));
    } else {
      uint32_t v[4];
      for (uint32_t i = 0; i < 4; i += 2) {
        const uint32_t s = b.Symbol(t.vec2);
        if (s == HUFF_VEC2_SIZE - 1) {
          for (uint32_t k = 0; k < 2; ++k) {
            uint32_t n = b.Symbol(t.vec1);
            if (n == HUFF_VEC1_SIZE - 1) n += b.LargeValue();
            v[i + k] = std::bit_cast<uint32_t>(float(n));
          }
        } else {
          v[i] = std::bit_cast<uint32_t>(float(symbol_to_vec2[s] >> 4));
          v[i + 1] = std::bit_cast<uint32_t>(float(symbol_to_vec2[s] & 0xF));
        }
      }
      mask = 0;
      for (uint32_t i = 0; i < 4; ++i) {
        if (v[i]) {
          mask |= 1u << i;
          v[i] ^= (b.Get1() - 1u) << 31;
        }
        coeffs[at + i] = v[i];
      }
    }
    if constexpr (!kCounted) {
      run_level = zeros + t.zeros_first[mask] > zeros_allowed || t.zeros_run[mask] > zeros_allowed;
      zeros = mask ? t.zeros_last[mask] : zeros + 4;
    }
    at += 4;
  }
  return at;
}

void Scale(float* __restrict dst, const float* __restrict src, float by, uint32_t count) {  // count: a multiple of 4
  for (uint32_t i = 0; i < count; ++i) dst[i] = src[i] * by;
}

}  // namespace

void XmaFrameDecoder::Prepare() { T(); }

void XmaFrameDecoder::Open(int sample_rate, int channels) {
  static const Layout* const layouts = [] {
    Layout* l = new Layout[4]();
    static constexpr int kRates[4] = {24000, 32000, 44100, 48000};
    for (uint32_t i = 0; i < 4; ++i) l[i].Make(kRates[i]);
    return l;
  }();
  layout_ = &layouts[sample_rate > 44100 ? 3 : sample_rate > 32000 ? 2 : sample_rate > 24000 ? 1 : 0];
  channels_ = channels == 2 ? 2 : 1;
  std::memset(static_cast<void*>(channel_), 0, sizeof(channel_));
  for (Channel& ch : channel_) ch.prev_block_len = int32_t(kSamples);
}

void XmaFrameDecoder::Carry() {
  for (uint32_t c = 0; c < channels_; ++c)
    std::memcpy(channel_[c].out, channel_[c].out + kSamples, kSamples / 2 * sizeof(float));
}

// decode_tilehdr: how each channel's 512 samples are split into blocks.
bool XmaFrameDecoder::TileHeader(Bits& b) {
  constexpr uint32_t kShortest = 128;
  uint32_t samples[2] = {};
  bool contains[2] = {};
  uint32_t channels_for_block = channels_, least = 0;
  for (uint32_t c = 0; c < channels_; ++c) channel_[c].num_subframes = 0;
  const bool fixed = b.Get1() != 0;
  do {
    for (uint32_t c = 0; c < channels_; ++c)
      contains[c] = samples[c] == least &&
                    (fixed || channels_for_block == 1 || least == kSamples - kShortest || b.Get1() != 0);
    uint32_t length = kShortest;
    if (least != kSamples - kShortest) {
      if (b.pos >= b.end) return false;
      length = kSamples >> (b.Get1() ? 1 + b.Get1() : 0);
    }
    least += length;
    for (uint32_t c = 0; c < channels_; ++c) {
      Channel& ch = channel_[c];
      if (contains[c]) {
        if (ch.num_subframes >= std::size(ch.subframe_len)) return false;  // (cannot be: 512 / 128 is 4)
        ch.subframe_len[ch.num_subframes++] = uint16_t(length);
        samples[c] += length;
        if (samples[c] > kSamples) return false;
      } else if (samples[c] <= least) {
        if (samples[c] < least) {
          channels_for_block = 0;
          least = samples[c];
        }
        ++channels_for_block;
      }
    }
  } while (least < kSamples);
  return true;
}

// decode_scale_factors, one channel.
bool XmaFrameDecoder::ScaleFactors(Bits& b, Channel& ch, uint32_t table, uint32_t bands) {
  const Tables& t = T();
  int32_t* const sf = ch.saved_scale_factors[!ch.scale_factor_idx];
  ch.scale_factors = sf;
  if (ch.reuse_sf) {
    const int8_t* from = layout_->sf_offsets[table][ch.table_idx];
    const int32_t* old = ch.saved_scale_factors[ch.scale_factor_idx];
    for (uint32_t i = 0; i < bands; ++i) sf[i] = old[from[i]];
  }
  if (!ch.cur_subframe || b.Get1()) {
    if (!ch.reuse_sf) {
      ch.scale_factor_step = int32_t(b.Get(2)) + 1;
      int32_t value = 45 / ch.scale_factor_step;
      for (uint32_t i = 0; i < bands; ++i) {
        value += int32_t(b.Symbol(t.scale)) - 60;
        sf[i] = value;
      }
    } else {
      for (uint32_t i = 0; i < bands; ++i) {
        const uint32_t s = b.Symbol(t.scale_rl);
        uint32_t skip;
        int32_t value, sign;
        if (s == 0) {
          const uint32_t code = b.Get(14);
          value = int32_t(code >> 6);
          sign = int32_t(code & 1) - 1;
          skip = (code & 0x3F) >> 1;
        } else if (s == 1) {
          break;
        } else {
          skip = scale_rl_run[s];
          value = scale_rl_level[s];
          sign = int32_t(b.Get1()) - 1;
        }
        i += skip;
        if (i >= bands) return false;
        sf[i] += (value ^ sign) - sign;
      }
    }
    ch.scale_factor_idx = !ch.scale_factor_idx;
    ch.table_idx = uint8_t(table);
    ch.reuse_sf = 1;
  }
  int32_t most = sf[0];
  for (uint32_t i = 1; i < bands; ++i) most = std::max(most, sf[i]);
  ch.max_scale_factor = most;
  return true;
}

// decode_subframe: the next block, of one channel or of both.
bool XmaFrameDecoder::Subframe(Bits& b, bool& last) {
  const Tables& t = T();
  uint32_t offset = kSamples, length = kSamples, total = kSamples * channels_;
  for (uint32_t c = 0; c < channels_; ++c)
    if (offset > channel_[c].decoded_samples) {
      offset = channel_[c].decoded_samples;
      length = channel_[c].subframe_len[channel_[c].cur_subframe];
    }
  Channel* in[2];
  uint32_t count = 0;
  for (uint32_t c = 0; c < channels_; ++c) {
    Channel& ch = channel_[c];
    if (offset == ch.decoded_samples && length == ch.subframe_len[ch.cur_subframe]) {
      ch.decoded_samples += length;
      in[count++] = &ch;
    }
    total -= ch.decoded_samples;
  }
  if (!total) last = true;

  const uint32_t table = uint32_t(std::countr_zero(kSamples / length));
  const uint32_t bands = layout_->num_sfb[table];
  const int16_t* const sfb = layout_->sfb_offsets[table];
  for (uint32_t i = 0; i < count; ++i) in[i]->coeffs = in[i]->out + kSamples / 2 + offset;

  if (b.Get1()) {  // fill bits
    uint32_t fill = b.Get(2);
    if (!fill) {
      const uint32_t n = b.Get(4);
      fill = (n ? b.Get(n) : 0) + 1;
    }
    if (std::min(b.pos, b.end + 8) + fill > b.end) return false;
    b.pos += fill;
  }
  if (b.Get1()) return false;  // reserved

  // decode_channel_transform: of the two channels of a stereo frame, per band.
  bool transform = false;
  uint8_t transform_band[kMaxBands];
  if (channels_ > 1) {
    if (b.Get1()) return false;
    if (count == 2) {
      if (b.Get1()) {
        if (b.Get1()) return false;
      } else {
        transform = true;
        if (!b.Get1()) {
          for (uint32_t i = 0; i < bands; ++i) transform_band[i] = uint8_t(b.Get1());
        } else {
          std::memset(transform_band, 1, bands);
        }
      }
    }
  }

  bool transmit = false;
  for (uint32_t i = 0; i < count; ++i) {
    in[i]->transmit_coefs = uint8_t(b.Get1());
    transmit |= in[i]->transmit_coefs != 0;
  }
  bool counted = false;
  if (transmit) {
    counted = b.Get1() != 0;
    if (counted) {
      const uint32_t bits = 8 - table;  // av_log2((length + 3) / 4) + 1
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t n = b.Get(bits) << 2;
        if (n > length) return false;
        in[i]->num_vec_coeffs = int32_t(n);
      }
    } else {
      for (uint32_t i = 0; i < count; ++i) in[i]->num_vec_coeffs = int32_t(length);
    }
    int32_t step = int32_t(b.Get(6) << 26) >> 26;
    int32_t quant_step = (90 * 16 >> 4) + step;
    if (step == -32 || step == 31) {
      const int32_t sign = (step == 31) - 1;
      int32_t quant = 0;
      while (b.pos + 5 < b.end && (step = int32_t(b.Get(5))) == 31) quant += 31;
      quant_step += ((quant + step) ^ sign) - sign;
    }
    if (count == 1) {
      in[0]->quant_step = quant_step;
    } else {
      const uint32_t modifier = b.Get(3);
      for (uint32_t i = 0; i < count; ++i) {
        in[i]->quant_step = quant_step;
        if (b.Get1()) in[i]->quant_step += modifier ? int32_t(b.Get(modifier)) + 1 : 1;
      }
    }
    for (uint32_t i = 0; i < count; ++i)
      if (!ScaleFactors(b, *in[i], table, bands)) return false;
  }

  for (uint32_t i = 0; i < count; ++i) {
    // The coefficients as float bits (built with integer operations, as FFmpeg's).
    uint32_t* const coeffs = reinterpret_cast<uint32_t*>(in[i]->coeffs);
    if (in[i]->transmit_coefs && b.pos < b.end) {
      const Table<1536>& run_level = t.coef[b.Get1()];
      const uint32_t vectors = uint32_t(in[i]->num_vec_coeffs);
      const uint32_t at = counted ? Vectors<true>(b, t, coeffs, vectors, 0)
                                  : Vectors<false>(b, t, coeffs, vectors, length >> 8);
      if (at < length) {
        std::memset(coeffs + at, 0, (length - at) * sizeof(float));
        RunLevel(b, run_level, coeffs, at, length, 9 - table);
      }
    } else {
      std::memset(coeffs, 0, length * sizeof(float));
    }
  }

  if (transmit) {
    if (transform) {  // inverse_channel_transform
      float* __restrict const left = in[0]->coeffs;
      float* __restrict const right = in[1]->coeffs;
      for (uint32_t i = 0; i < bands; ++i) {
        const uint32_t from = uint32_t(sfb[i]), to = std::min<uint32_t>(uint32_t(sfb[i + 1]), length);
        if (transform_band[i]) {
          for (uint32_t k = from; k < to; ++k) {
            const float sum = 0.0f + left[k];  // (FFmpeg's sum starts at 0: a -0 becomes +0)
            const float other = right[k];
            left[k] = sum - other;
            right[k] = sum + other;
          }
        } else {
          for (uint32_t k = from; k < to; ++k) left[k] *= float(181.0 / 128);
          for (uint32_t k = from; k < to; ++k) right[k] *= float(181.0 / 128);
        }
      }
    }
    alignas(64) float scaled[kSamples];
    FFTContext* const mdct = const_cast<FFTContext*>(&t.mdct[table]);  // (read only: its tables)
    for (uint32_t i = 0; i < count; ++i) {
      const Channel& ch = *in[i];
      for (uint32_t k = 0; k < bands; ++k) {
        const uint32_t from = uint32_t(sfb[k]), to = std::min<uint32_t>(uint32_t(sfb[k + 1]), length);
        const int32_t exp = ch.quant_step - (ch.max_scale_factor - ch.scale_factors[k]) * ch.scale_factor_step;
        const float by = exp >= kQuantMin && exp <= kQuantMax ? t.quant[exp - kQuantMin] : QuantFormula(exp);
        Scale(scaled + from, ch.coeffs + from, by, to - from);
      }
      mdct->imdct_half(mdct, ch.coeffs, scaled);
    }
  }

  // wmapro_window: the overlap with the block before.
  for (uint32_t i = 0; i < count; ++i) {
    Channel& ch = *in[i];
    int32_t window_len = ch.prev_block_len;
    float* start = ch.coeffs - (window_len >> 1);
    if (int32_t(length) < window_len) {
      start += (window_len - int32_t(length)) >> 1;
      window_len = int32_t(length);
    }
    const float* window = t.window[std::countr_zero(kSamples / uint32_t(window_len))];
    window_len >>= 1;
    t.dsp->vector_fmul_window(start, start, start + window_len, window, window_len);
    ch.prev_block_len = int32_t(length);
  }
  for (uint32_t i = 0; i < count; ++i) {
    if (in[i]->cur_subframe >= in[i]->num_subframes) return false;
    ++in[i]->cur_subframe;
  }
  return true;
}

bool XmaFrameDecoder::Decode(const uint8_t* data, uint32_t first_bit, uint32_t frame_bits) {
  Bits b{data, first_bit, first_bit + frame_bits};
  if (b.Get(15) != frame_bits) return false;  // xmaframes_decode_packet's check of the size
  if (!TileHeader(b)) return false;
  if (channels_ > 1 && b.Get1() && b.Get1()) b.pos += 4 * channels_ * channels_;
  b.pos += 8;  // the dynamic range gain (not applied by FFmpeg either)
  if (b.Get1()) {
    if (b.Get1()) b.pos += 10;
    if (b.Get1()) b.pos += 10;
  }
  for (uint32_t c = 0; c < channels_; ++c) {
    channel_[c].decoded_samples = 0;
    channel_[c].cur_subframe = 0;
    channel_[c].reuse_sf = 0;
  }
  for (bool last = false; !last;)
    if (!Subframe(b, last)) return false;
  return true;
}

}  // namespace rex::audio
