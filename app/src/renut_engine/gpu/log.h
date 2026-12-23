/**
 * @file    gpu/log.h
 * @brief   Log category for the native renderer.
 */
#pragma once

#include <rex/logging.h>

#include "renut_engine/gpu/backend/black_watch.h"

namespace renut::gpu::log {
inline const rex::LogCategoryId Gpu = rex::RegisterLogCategory("renut_gpu");
}

#define RGPU_TRACE(...) REXLOG_CAT_TRACE(::renut::gpu::log::Gpu, __VA_ARGS__)
#define RGPU_DEBUG(...) REXLOG_CAT_DEBUG(::renut::gpu::log::Gpu, __VA_ARGS__)
#if defined(FC4_BLACK_WATCH)  // (not in the PGO builds: it changes the control flow their profile was taken with)
// fc4-nx (2026-12-23): the lines of a frame go to the black-frame watch while it is on (backend/black_watch.h).
#define RGPU_INFO(...) \
  do { \
    if (::renut::gpu::black_watch::On()) [[unlikely]] \
      ::renut::gpu::black_watch::Line(fmt::format(__VA_ARGS__)); \
    else \
      REXLOG_CAT_INFO(::renut::gpu::log::Gpu, __VA_ARGS__); \
  } while (0)
#else
#define RGPU_INFO(...) REXLOG_CAT_INFO(::renut::gpu::log::Gpu, __VA_ARGS__)
#endif
#define RGPU_WARN(...) REXLOG_CAT_WARN(::renut::gpu::log::Gpu, __VA_ARGS__)
#define RGPU_ERROR(...) REXLOG_CAT_ERROR(::renut::gpu::log::Gpu, __VA_ARGS__)
