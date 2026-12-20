// Project Gotham Racing 4: speed rewrites of C runtime natives (namespace banjo::hand::n_<ADDRESS>_v2). See notes.md.
//   PGR4_FAST_ON(bit): the A/B switch of a native (default true); PGR4_FAST_STAT(k): a counter (default nothing), keys in notes.md.
// Test harnesses define PGR4_FAST_CRT_NO_INCLUDES (they include the base headers themselves) and one of PGR4_FAST_CRT_NO_POW /
// _NO_FMT / _NO_STR to leave a part out.
#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#ifndef PGR4_FAST_CRT_NO_INCLUDES
#include "cpu/banjo_hot_common.h"
#include "cpu/hot/sdk/pgr4_sdk_math_natives.h"
#include "cpu/hot/sdk/pgr4_sdk_format_natives.h"
#include "cpu/hot/sdk/pgr4_sdk_crt_natives.h"
#endif

#ifndef PGR4_FAST_ON
#define PGR4_FAST_ON(bit) true
#endif
#ifndef PGR4_FAST_STAT
#define PGR4_FAST_STAT(k) ((void)0)
#endif

namespace banjo::hand {
#ifndef PGR4_FAST_CRT_NO_POW
#include "pgr4_fast_crt_pow.inc"
#endif
#ifndef PGR4_FAST_CRT_NO_FMT
#include "pgr4_fast_crt_wfmt.inc"
#endif
}  // namespace banjo::hand
