// The XMA frame decoder without FFmpeg's codec interface (xma_frame_decoder.cpp says what it is made from, why, and how it
// stays exact). LGPL-2.1-or-later, as the FFmpeg code it is derived from.
#pragma once

#include <cstdint>

namespace rex::audio {

class XmaFrameDecoder {
 public:
  static constexpr uint32_t kSamples = 512;       // a frame, a channel
  static constexpr uint32_t kPaddingBytes = 16;   // zero bytes the caller keeps behind a frame's last byte

  // The tables all decoders share, made now (else at the first frame: a few ms on the thread that decodes it).
  static void Prepare();

  // As a codec just opened: no frame before. sample_rate: 24000, 32000, 44100 or 48000; channels: 1 or 2.
  void Open(int sample_rate, int channels);

  // One frame: 'frame_bits' bits from bit 'first_bit' (0..7) of data[0] on, the bits behind them in the last byte and
  // kPaddingBytes more bytes zero. True: Plane(c) holds the frame's samples until Carry(). False: a broken frame, no samples
  // (the state is what FFmpeg's decoder keeps then).
  bool Decode(const uint8_t* data, uint32_t first_bit, uint32_t frame_bits);
  const float* Plane(uint32_t channel) const { return channel_[channel].out; }
  // After the samples are taken: the second half of the last block becomes the next frame's overlap.
  void Carry();

 private:
  static constexpr uint32_t kMaxBands = 29;
  struct Bits;
  struct Layout;
  struct Channel {
    int32_t prev_block_len;
    int32_t quant_step;
    int32_t max_scale_factor;
    int32_t scale_factor_step;
    int32_t num_vec_coeffs;
    uint32_t decoded_samples;
    uint16_t subframe_len[8];
    uint8_t num_subframes;
    uint8_t cur_subframe;
    uint8_t reuse_sf;
    uint8_t scale_factor_idx;
    uint8_t table_idx;
    uint8_t transmit_coefs;
    int32_t saved_scale_factors[2][kMaxBands];
    const int32_t* scale_factors;
    float* coeffs;
    // [0, 256): the last frame's overlap; a frame's blocks are decoded from 256 on.
    alignas(64) float out[kSamples + kSamples / 2];
  };

  bool TileHeader(Bits& b);
  bool Subframe(Bits& b, bool& last);
  bool ScaleFactors(Bits& b, Channel& ch, uint32_t table, uint32_t bands);

  const Layout* layout_ = nullptr;
  uint32_t channels_ = 0;
  Channel channel_[2];
};

}  // namespace rex::audio
