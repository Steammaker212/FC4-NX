# Hand-written natives

Every hand-written native of the ports made from this base and of the ports around it: guest functions of an Xbox 360
game replaced by C++ written for the Switch's CPU. 1759 natives from 30 games, 1560 of them of XDK library code (the C
runtime, Direct3D, XAudio2) that every game links, 199 of the games' own code.

**This is a reference library. Nothing in this folder is built.** The natives in use are in the port's own
`app/src/cpu/hot`; the base's are Katamari's, with the natives its shared header already carries.

## Find what your game can use

```text
python tools/natives_find.py out/renut_image.bin --xdk 2.0.6132 --csv out/natives_found.csv
```

`out/renut_image.bin` is the image dump `tools/codegen.ps1` writes. The tool looks for each native's original function by
signature and prints its address in your game, the native, the registers it leaves exact and where its code is. A match is the
same function, instruction for instruction, at another address: the native serves, once the table addresses inside it are
your game's (step 3). With `--xdk` it then lists the
library functions it did not find with the nearest XDK build that has a native, to adapt by hand. Six ports with no native of
their own (Halo 3, Wik, ilomilo, Pac-Man CE DX, Viva Pinata, World of Keflings) had 7 to 14 matches each. The natives of
the PopCap ports, F3NX, nier-nx and blacklight_reswitch have no signature (no image here): look those up by function.

## Put one in

1. Check that the base's `app/src/cpu/hot/banjo_hand_natives.h` does not have it: the code column of `natives.csv` then names
   that file, and steps 2 and 4 are enough.
2. Add its line to `app/src/cpu/hot/hand.txt`: the address in **your** game, `id=` the native's id when it differs, `exact=` as
   `natives.csv` gives it, and in the comment which game it came from.
3. Copy its `namespace n_<id>` block, and the helpers it calls from the top of the same file, to the end of
   `banjo_hand_natives.h`. A native of another tree's form (a file with its own `Native(ctx, base)` and `Writes`) gets the base's
   form: `template <class S> ... bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s)`, false to decline. Constants and
   table addresses inside a native are its own game's: change each to yours.
4. Give it a key in `app/src/cpu/banjo_hot_guest.cpp`, then run `tools/localize_native.py`.
5. Check it: `tools/run_pc_verify.ps1` with 0 differences and counts that show it ran, then the guard build on the console.
   Then run the game without the guard too (`banjo_hot_guard_calls = 0`, the Switch's default) and play for a few minutes: a
   native that calls guest code declines under the guard, so the guard never checks it. One of Blur's passed every guarded
   run and stopped the music on the Switch; it is not in this library. docs/optimising-functions.md has the whole method. One that a console A/B shows to be slower comes out again.

A native declines what it does not cover exactly, and the machine copy runs. Step 5 is what shows that it is right: no native
is on without it.

Three things a match does not show (banjo-nx's port of 92 natives to Nuts & Bolts, 2026-12-19; 34 of the 111 matches it was
given were right there):

- **The callees.** A match compares the function only. A native that does its callees' work itself (PGR3's `sprintf_s`, the
  formatter; PGR4's `getbits`, the refill) is wrong where your game's callees differ: check them too (port 907's call-closure
  rule), and let the guard compare it before it stays on.
- **The frame.** Some calling natives write only the back chain (`G*_ENTER`) where their function also saves LR and r30 / r31
  below r1 (PGR3's scalar deleting destructors, `FlushPackets`, `ProcessEffects`, the unwind funclets; PGR4's
  `GetMasteringVoice`). The guard cannot compare those (they stop at their calls), so port 907's frame-words rule is the only
  check: such a native writes the saves too, or is refused where the function makes them.
- **Dead results.** The headers set results with `REX_DEAD_DEF` where their own game's caller never read them. A build that
  leaves dead definitions out (renut_pch.h's default) then hands garbage to a game whose caller does read them (N&B's
  `GetMasteringVoice`: r3, a fatal call at the device release). Put the ported natives inside a wrapper that turns
  `REX_DEAD_DEF` on, as Beautiful Katamari's `katamari_sdk_natives.h` does.

## What is here

- `natives.csv`: one row a native: game, port, XDK, address, id, kind, function, exact registers, what it is with its evidence,
  and where its code is.
- `<game>/`: that port's native headers, only what they hold beyond the base's header and the folders before them.
- `signatures.json`: for `tools/natives_find.py`. Hashes of the original functions with their addresses masked out; no game
  code (the form of `tools/crt_signatures.py`).

**39 of the 1759 have a row and no code.** Their code is the game's own, recompiled, with a few lines changed, and this
repository holds no code generated from a game. Their rows say what was slow and what the change was. They are made from your
own copy with the port's tools, or written anew.

Title updates move addresses: each address is in the executable its port was built from (the `title_update` column).

## Licence and credits

GPL-3.0, as the ports they come from. By ChanseyIsTheBest's ports, and:

- [F3NX](https://github.com/YottaImoto/F3NX) by YottaImoto: Fallout 3's rows (its code is the base's own natives).
- [nier-nx](https://github.com/LoLrD/nier-nx) by LoLrD: NieR's rows (the same).
- [blacklight_reswitch](https://github.com/lemasterxar5/blacklight_reswitch) by lemasterxar5: `blacklight/`.

## By game

| Game | XDK | Natives | With code here | Of XDK library code | Where |
|---|---|---|---|---|---|
| A Kingdom for Keflings | 2.0.7645 | 16 | 16 | 4 | `natives/keflings/` |
| Bangai-O HD: Missile Fury | 2.0.20209 | 5 | 5 | 5 | `natives/bangai-o/` |
| Banjo-Kazooie: Nuts & Bolts | 2.0.7645 | 8 | 8 | 8 | `app/src/cpu/hot/`, `natives/banjo/` |
| Beautiful Katamari | 2.0.5632 | 129 | 129 | 111 | `app/src/cpu/hot/` |
| Bejeweled 3 | 2.0.20764 | 6 | 5 | 2 | `natives/bejeweled-3/` |
| Bejeweled Blitz LIVE | 2.0.20209 | 12 | 7 | 4 | `natives/bejeweled-blitz/` |
| Blacklight: Tango Down | not read | 1 | 1 | 0 | `natives/blacklight/` |
| Blur | 2.0.11164 | 38 | 37 | 3 | `natives/blur/` |
| Culdcept Saga | 2.0.3424 | 2 | 2 | 0 | `natives/culdcept/` |
| Fallout 3 | not read | 4 | 4 | 4 | `app/src/cpu/hot/` |
| Feeding Frenzy | 2.0.2571 | 6 | 6 | 5 | `natives/feeding-frenzy/` |
| Feeding Frenzy 2: Shipwreck Showdown | 2.0.6534 | 7 | 7 | 4 | `natives/feeding-frenzy-2/` |
| Hexic 2 | 2.0.5426 | 5 | 5 | 0 | `natives/hexic-2/` |
| Hexic HD | 2.0.1884 | 5 | 5 | 2 | `natives/hexic-hd/` |
| Kameo: Elements of Power | 2.0.2099 | 6 | 6 | 4 | `natives/kameo/` |
| Ketsui: Kizuna Jigoku Tachi | 2.0.9328 | 16 | 0 | 0 | - |
| NieR | 2.0.9328 | 2 | 2 | 2 | `app/src/cpu/hot/` |
| NiGHTS into Dreams... | 2.0.21173 | 5 | 5 | 2 | `natives/nights/` |
| Peggle | 2.0.7776 | 2 | 2 | 2 | `natives/peggle/` |
| Peggle 2 | 2.0.21256 | 2 | 2 | 2 | `natives/peggle-2/` |
| Poker Smash | 2.0.6534 | 14 | 14 | 0 | `app/src/cpu/hot/`, `natives/poker-smash/` |
| Project Gotham Racing 3 | 2.0.2099 | 623 | 621 | 609 | `app/src/cpu/hot/`, `natives/pgr3/`, `natives/pgr3/sdk/`, `natives/pgr3/v2/` |
| Project Gotham Racing 4 | 2.0.6132 | 660 | 655 | 629 | `natives/pgr4/`, `natives/pgr4/fast/`, `natives/pgr4/sdk/` |
| Ridge Racer 6 | 2.0.2135 | 4 | 4 | 1 | `natives/ridge-racer-6/` |
| Rockstar Games Presents Table Tennis | 2.0.2417 | 146 | 146 | 143 | `natives/tabletennis/`, `natives/tabletennis/sdk/` |
| Sonic & All-Stars Racing Transformed | 2.0.21119 | 5 | 2 | 0 | `natives/sasrt/` |
| Sonic & SEGA All-Stars Racing | 2.0.9328 | 13 | 7 | 1 | `natives/ssasr/` |
| Sonic Adventure 2 | 2.0.21076 | 5 | 5 | 5 | `natives/sonic-adventure-2/` |
| Zuma | 2.0.2135 | 6 | 6 | 4 | `natives/zuma/` |
| Zuma's Revenge! | 2.0.20871 | 6 | 6 | 4 | `natives/zumas-revenge/` |

## XDK library code, by function

The first ones to look for in a new game: every game links this code from its XDK.

| Function | Library | XDK builds (game) |
|---|---|---|
| "C" locale name check | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime __ld12tod | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime __mtold12 | C runtime | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| C runtime __strgtold12 | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _chvalidator | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _copysign | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _finite | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _fltin2 | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _fpclass | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _itoa/_ultoa core | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _output | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _output_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _snprintf | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _snwprintf | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _stricmp | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _strnicmp | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _strnicmp with null checks | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _strtoxl core of strtol 8247EE68 / strtoul 8247EE88 | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _vsnprintf_l | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _vsprintf_l | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _vsprintf_s_l | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _vswprintf_l | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _vswprintf_s_l | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _wcsicmp with null checks | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _wcstoxl core of wcstol 8248B848 / _wtol 8247DBC8 | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _woutput | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime _woutput_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime asin | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime atan | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime atan2 | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime atan2(f1, f2) | C runtime | 2417 (Rockstar Games Presents Table Tennis) |
| C runtime atof core | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime cos | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime div | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime exception-flag word to status code | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime exp | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime exponent adder | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime exponent setter | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime float classifier | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime fmod | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime frexp | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime frexp exponent | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime integer classifier for pow | C runtime | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| C runtime isdigit | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime isspace | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime isxdigit | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime lead-byte test | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime log / log10 wrapper | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime mbtowc of the C locale | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime memchr | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime modf | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime operating-system error to errno map | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime pow | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime pow's infinity-case helper | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime round to nearest even by the 2^52 trick | C runtime | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| C runtime sin | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime sprintf | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime sprintf_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strcat_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strchr | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strcspn | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strlen | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strncat | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strncmp | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strncpy | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strncpy_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strrchr | C runtime | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| C runtime strspn | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime strtod | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime swprintf_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime tan, matherr-style wrapper | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime tolower | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime toupper | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime unsigned 64-bit integer to double | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcscat | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcscat_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcscmp | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcscpy | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcscpy_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcslen | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcsncat | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcsncat_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcsncmp | C runtime | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| C runtime wcsncpy | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcsncpy_s | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wcsstr | C runtime | 2099 (Project Gotham Racing 3) |
| C runtime wide-character lower-case map | C runtime | 2099 (Project Gotham Racing 3) |
| XMemCpy | C runtime | 2417 (Rockstar Games Presents Table Tennis) |
| XMemSet vector fill | C runtime | 2417 (Rockstar Games Presents Table Tennis) |
| [sdk 0 C runtime] "C" locale name check: r3 = the address... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime _chvalidator (locale ctype ta... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime _copysign (three stack stores) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime _strnicmp | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime _strnicmp  [ported from PGR4... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime ceil(double) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime floor(double) by fctidz and fsel | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime frexp exponent (hi halfword -... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime frexp(x, int*) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime isdigit (ctype table, mask 0x4) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime isspace (mask 0x8) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime isxdigit (mask 0x80) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime lead-byte test (locale ctype... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime mbtowc of the C locale (one b... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime memchr | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strcat_s, success path; frame... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strchr (r6 = last byte) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strchr (r6 = last byte)  [por... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime strcspn (256-bit set in the 3... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strncat | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strncat  [ported from PGR4 82... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime strncat_s, success and _TRUNC... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strncmp | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strncmp  [ported from PGR4 82... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime strncpy (n bytes written, zer... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strncpy_s, success and _TRUNC... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strrchr (last occurrence) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime strrchr (last occurrence)  [p... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime strspn (the same set) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime tolower (A-Z + 32) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime tolower (A-Z + 32)  [ported f... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime toupper (a-z - 32) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime toupper (a-z - 32)  [ported f... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime wcscat_s, success path; frame... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime wcscpy (UTF-16) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime wcscpy_s, success path; frame... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime wcsncat_s, success and _TRUNC... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime wcsncpy (UTF-16) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime wcsncpy (UTF-16)  [ported fro... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] C runtime wcsncpy_s, success and _TRUNC... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] C runtime wcsstr (UTF-16) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _itoa core: C runtime _itoa/_ultoa core | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _itoa core: C runtime _itoa/_ultoa core... | C runtime | 5632 (Beautiful Katamari) |
| [sdk 0 C runtime] _strlwr: lower-cases a string in place... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _strlwr_s: lower-cases in place when st... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _strnicmp with null checks: calls 828E1... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _wcsicmp with null checks: frame stores... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _wcslwr_s: the same with 16-bit characters | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] _wcsnicmp with null checks: n == 0 give... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] byte compare with null checks: r3 = a[i... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] control word translation: flag word to... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] float classifier: 1 +inf, 2 -inf, 3 qui... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] ge_zero: r3 = (double at *r3 >= 0.0) by... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] ldexp helper (add to exponent): C runti... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] ldexp helper (set exponent): C runtime... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] masked word exchange: replaces the word... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] operating-system error to errno map (45... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] rint: round to nearest even by the 2^52... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] status word to code: exception-flag wor... | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] strnlen(s, n) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] strpbrk (256-bit set in the 32 bytes be... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] u64 to double: unsigned 64-bit integer... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wcschr | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wcscspn (index of the first character o... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wcsnlen(s, n) | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wide case map through the locale table:... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wide ctype lookup (twice masked): c < 2... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wide ctype lookup: as 828F3068, masked... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 0 C runtime] wide digit value: the decimal digit val... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime acos (19 callers): li r4,1 then t... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime asin (17 callers; table 0x82A7E8A... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime asin / acos kernel (r4 = 0 / 1; a... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime atan (40 callers; table 0x82A7E92... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime atan2(f1, f2) (30 callers), same... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime cos (144 callers), same instructi... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime exp (72 callers; table 0x82A7E9F0... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime fmod(f1, f2), integer shift-and-s... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime integer classifier used by pow (2... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime natural log (13 callers; table 0x... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime sin (152 callers; table 0x82A7E82... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] C runtime tan (16 callers), same instructio... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 1 maths] [faster native of 2026-12-16] C runtime pow... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime __ld12tod (12-byte l... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime __ld12tof (the same... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime __mtold12 (digit val... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime __strgtold12 (decima... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _fltin2 (string to {... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _output (printf core... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _output_s (secure pr... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _snprintf(buf, count... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _strtoxl core of str... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _vsnprintf_l(buf, co... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _vsprintf_l(buf, fmt... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _vsprintf_s_l(buf, s... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime _wcstoxl core of wcs... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime atof core (828DB168... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime sprintf(buf, fmt, ..... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime sprintf_s(buf, size,... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] C runtime strtod (no-errno res... | C runtime | 6132 (Project Gotham Racing 4) |
| [sdk 2 printf and parsing] [faster native of 2026-12-16]... | C runtime | 6132 (Project Gotham Racing 4) |
| _finite | C runtime | 6132 (Project Gotham Racing 4) |
| _stricmp | C runtime | 2135 (Zuma), 2417 (Rockstar Games Presents Table Tennis), 2571 (Feeding Frenzy), 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4), 6534 (Feeding Frenzy 2: Shipwreck Showdown), 20209 (Bejeweled Blitz LIVE), 20871 (Zuma's Revenge!) |
| masked exchange of the word at 0x825429F4 | C runtime | 2099 (Project Gotham Racing 3) |
| memcmp | C runtime | 6132 (Project Gotham Racing 4) |
| memcpy | C runtime | ? (Fallout 3), 1884 (Hexic HD), 2099 (Kameo: Elements of Power), 2099 (Project Gotham Racing 3), 2135 (Ridge Racer 6), 2135 (Zuma), 2417 (Rockstar Games Presents Table Tennis), 2571 (Feeding Frenzy), 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4), 6534 (Feeding Frenzy 2: Shipwreck Showdown), 7645 (A Kingdom for Keflings), 7645 (Banjo-Kazooie: Nuts & Bolts), 7776 (Peggle), 9328 (NieR), 9328 (Sonic & SEGA All-Stars Racing), 11164 (Blur), 20209 (Bangai-O HD: Missile Fury), 20209 (Bejeweled Blitz LIVE), 20764 (Bejeweled 3), 20871 (Zuma's Revenge!), 21076 (Sonic Adventure 2), 21173 (NiGHTS into Dreams...), 21256 (Peggle 2) |
| memmove | C runtime | 2099 (Project Gotham Racing 3), 2135 (Zuma), 2417 (Rockstar Games Presents Table Tennis), 2571 (Feeding Frenzy), 6132 (Project Gotham Racing 4), 6534 (Feeding Frenzy 2: Shipwreck Showdown), 20209 (Bangai-O HD: Missile Fury), 20209 (Bejeweled Blitz LIVE), 20871 (Zuma's Revenge!), 21076 (Sonic Adventure 2) |
| memset | C runtime | ? (Fallout 3), 1884 (Hexic HD), 2099 (Kameo: Elements of Power), 2099 (Project Gotham Racing 3), 2135 (Zuma), 2417 (Rockstar Games Presents Table Tennis), 2571 (Feeding Frenzy), 5632 (Beautiful Katamari), 6534 (Feeding Frenzy 2: Shipwreck Showdown), 7645 (A Kingdom for Keflings), 7645 (Banjo-Kazooie: Nuts & Bolts), 7776 (Peggle), 9328 (NieR), 11164 (Blur), 20209 (Bangai-O HD: Missile Fury), 20209 (Bejeweled Blitz LIVE), 20764 (Bejeweled 3), 20871 (Zuma's Revenge!), 21076 (Sonic Adventure 2), 21173 (NiGHTS into Dreams...), 21256 (Peggle 2) |
| r3 = | C runtime | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| rint with floating-point mode save/restore | C runtime | 2099 (Project Gotham Racing 3) |
| rint with floating-point mode save/restore, +0 for a rounded zero | C runtime | 2099 (Project Gotham Racing 3) |
| sin | C runtime | 2417 (Rockstar Games Presents Table Tennis) |
| small copy | C runtime | 2417 (Rockstar Games Presents Table Tennis) |
| small memcpy | C runtime | 2099 (Project Gotham Racing 3), 6132 (Project Gotham Racing 4) |
| strcmp | C runtime | 6132 (Project Gotham Racing 4) |
| strcpy | C runtime | 6132 (Project Gotham Racing 4) |
| strlen | C runtime | 6132 (Project Gotham Racing 4) |
| strstr | C runtime | 2417 (Rockstar Games Presents Table Tennis), 2571 (Feeding Frenzy), 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| wcscmp | C runtime | 6132 (Project Gotham Racing 4), 7645 (A Kingdom for Keflings) |
| wcslen | C runtime | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| word copy | C runtime | 5632 (Beautiful Katamari) |
| xaudio glue | C runtime | 6132 (Project Gotham Racing 4) |
| *this = a new critical section | C++ runtime | 2099 (Project Gotham Racing 3) |
| IsClassBit0 | C++ runtime | 2099 (Project Gotham Racing 3) |
| PushExit | C++ runtime | 2099 (Project Gotham Racing 3) |
| Register | C++ runtime | 2099 (Project Gotham Racing 3) |
| Register this in the 8-slot table at 0x82949D54 | C++ runtime | 2099 (Project Gotham Racing 3) |
| Release | C++ runtime | 2099 (Project Gotham Racing 3) |
| RunExits | C++ runtime | 2099 (Project Gotham Racing 3) |
| SetClassic | C++ runtime | 2099 (Project Gotham Racing 3) |
| SetNames | C++ runtime | 2099 (Project Gotham Racing 3) |
| Throw | C++ runtime | 2099 (Project Gotham Racing 3) |
| XAudio glue | C++ runtime | 2099 (Project Gotham Racing 3) |
| _Lockit | C++ runtime | 2099 (Project Gotham Racing 3) |
| deletes the critical section *this | C++ runtime | 2099 (Project Gotham Racing 3) |
| deleting destructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| exception copy constructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| exception object constructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| facet-list destructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| for each of the 8-byte records | C++ runtime | 2099 (Project Gotham Racing 3) |
| locale | C++ runtime | 2099 (Project Gotham Racing 3) |
| locale data constructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| locale data destructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| locale registry destructor | C++ runtime | 2099 (Project Gotham Racing 3) |
| r = | C++ runtime | 2099 (Project Gotham Racing 3) |
| release of a facet | C++ runtime | 2099 (Project Gotham Racing 3) |
| tail jump to sub_8219A738. | C++ runtime | 2099 (Project Gotham Racing 3) |
| the same for bit 1 -> sub_8247B9D0 | C++ runtime | 2099 (Project Gotham Racing 3) |
| when the count at +80 is above zero | C++ runtime | 2099 (Project Gotham Racing 3) |
| with a _Lockit | C++ runtime | 2099 (Project Gotham Racing 3) |
| 128-byte chunk copy | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| 128-byte chunk copy as 823C7E70 with dcbf after each source line | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| MatrixMultiply | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| MatrixMultiplyTranspose | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| MatrixScaling | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| MatrixTranslation | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| MatrixTranspose | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| PlaneFromPointNormal | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| PlaneFromPoints | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| SetPixelShaderConstantF (the float constants' writer) | Direct3D / XGraphics | ? (Fallout 3), 2099 (Kameo: Elements of Power), 6132 (Project Gotham Racing 4), 7645 (Banjo-Kazooie: Nuts & Bolts), 20209 (Bangai-O HD: Missile Fury), 21076 (Sonic Adventure 2) |
| SetPixelShaderConstantF, registers 0-19 (two arguments fixed by LTCG) | Direct3D / XGraphics | 2417 (Rockstar Games Presents Table Tennis) |
| SetVertexShaderConstantF (the float constants' writer) | Direct3D / XGraphics | ? (Fallout 3), 2099 (Kameo: Elements of Power), 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis), 6132 (Project Gotham Racing 4), 7645 (Banjo-Kazooie: Nuts & Bolts), 20209 (Bangai-O HD: Missile Fury), 21076 (Sonic Adventure 2) |
| Vec2Transform | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| Vec3Normalize | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| Vec3Transform | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| Vec3TransformCoord | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| Vec4Normalize | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| Vec4Transform | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| [sdk 5 Direct3D-side] BitWriter: bit writer: the low bits... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] BlockCopy128: block copy by 128-byt... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] BlockFill128: block fill by 128-byt... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] ChunkCopyAligned: 128-byte chunk co... | Direct3D / XGraphics | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] ChunkCopyAlignedZ: 128-byte chunk c... | Direct3D / XGraphics | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] ChunkCopyAnySrc: 128-byte chunk cop... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] ChunkCopyAnySrcZ: 128-byte chunk co... | Direct3D / XGraphics | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] ColorKeyClear: colour-key clear ove... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Float32To16: float array to half-fl... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Float32To16Strided: float array to... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] FlushRange: data cache flush of a r... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Half16To32: half-float array to flo... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Half16To32Strided: half-float array... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] MatrixMultiplyTranspose: transposed... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] MatrixScaling: diagonal matrix from... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] MatrixTranslation: identity with a... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] PlaneFromPointNormal: plane from a... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] SetLastError: stores r3 as the thre... | Direct3D / XGraphics | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] SetLastErrorThunk: one branch to 82... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] StatusToError: kernel status code t... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec2Normalize: 2-vector normalise (... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec3Normalize: 3-vector normalise (... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec3Transform: 3-vector times 4x4 m... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec3TransformCoord: 3-vector times... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec3TransformNormal: 3-vector times... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec4Norm3: normalise of a four-word... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec4Normalize: 4-vector normalise (... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] Vec4Transform: 4-vector times 4x4 m... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| [sdk 5 Direct3D-side] [faster native of 2026-12-16] [fast... | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| descriptor byte swap | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| memcpy | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| memset | Direct3D / XGraphics | 6132 (Project Gotham Racing 4) |
| normalise with the three-component length, four words stored | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| state flush: register words into packets | Direct3D / XGraphics | 2417 (Rockstar Games Presents Table Tennis) |
| the block copy the texture tiling routines use | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| the byte-order conversion of a buffer in place | Direct3D / XGraphics | 2099 (Project Gotham Racing 3) |
| the state flush: dirty float constants into packets | Direct3D / XGraphics | 7645 (Banjo-Kazooie: Nuts & Bolts) |
| the state flush: dirty register words into packets | Direct3D / XGraphics | 7645 (A Kingdom for Keflings), 7645 (Banjo-Kazooie: Nuts & Bolts) |
| the texture tiling code's block copy | Direct3D / XGraphics | 2417 (Rockstar Games Presents Table Tennis) |
| 16-bit PCM source, mono | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| 16-bit PCM source, stereo | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| AddEntries | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| AddOffsets | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| AddOffsets(this, a, b) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| AddRef | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| AddRef of the interface at +4 | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| Adjust | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| AllocateBuffers | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| ApplyEntry | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| ClearEntries | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| ClearEntries(this, list) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| Close | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Command | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Command under the spin lock | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Configure | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Create | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateAdaptor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateBuffer | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateBuffer factory | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateEngine | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateObject | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateSink factory | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateSource | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| CreateVoice | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Dequeue | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Dequeue under the spin lock | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| DescribeFormat | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| DescribeFormat(src, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| DescriptorBytes | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Detach | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Dispatch | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| DrainList | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| DrainList(this) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| Enqueue | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| FillDescriptor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| FillDescriptor(out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| Flush | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Flush under the spin lock | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetBufferSize | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetByte12 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetByte152 | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| GetByte168 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetByte168(this, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetByte32 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetByte61 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetByteSize | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetEntryByte5 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetEntryByte5(this, index | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetField8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFlags | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFloat108 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFloat108(this, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetFloat112 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFloat92 | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| GetFloat96 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFormat | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| GetFormat from an interface pointer | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| GetFormatRecord | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFormatRecord(this, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetFrames | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetFrames(this, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetInfo | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetInfo(this, out, outByte) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetObjField16 through vtable[18] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetObjField92 through vtable[18] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetOrCreateAllocator | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetRecord48 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetSelf | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetSize | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetSize268 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetValues | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetValues(r3, out1*, out2*) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetValues3 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetWord12 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetWord164 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetWord164(this, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| GetWord48 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetWords52 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| GetWords52(this, out) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| Init | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Init(this, src, a, b) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| InitPool | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| KeSetEvent | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| LookupEntry | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| LookupEntry(this, id) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| NextPrime | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| NextPrime(n) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| Notify | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Pump | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Queue | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Refresh | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Refresh2 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Release | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| Release of the interface at +4 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Release2 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Reset | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| ResolveEntry | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| RunCallbacks | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetBuffer | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetByte32 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetEffectParameter | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetEffective | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetEffective(this) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| SetEntries | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetEntry | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetEntryByte5 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetEntryX | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetFlags | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetFlags under nested takes of the spin lock 0x82949C80 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetFloat92 | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| SetFloat96 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetFormat | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetFormat(this, src, flag) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| SetFrames | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetFrames(this, *in) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| SetGain | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetObjField16 through vtable[18] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetPosition | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetProperty by kinds | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetRate | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetRenderClient | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetScaledFloat92 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetValue by kinds | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| SetValues | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetValues2 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetWord100 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetupEntries | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SetupEntry | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Start | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Stop | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SubmitFrame | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| SumSize | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Teardown | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Tick | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Update | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Update under the spin lock | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| UpdateVoice | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Wait | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio 16-bit PCM SRC source, 4 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio 16-bit PCM SRC source, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio 2x-rate source kernel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio float SRC aligned kernel, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio float SRC aligned kernel, 2 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio float SRC aligned kernel, 4 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio float SRC aligned kernel, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio float SRC source, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio float SRC source, 2 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio float SRC source, 4 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio float SRC source, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio float source: 4-channel deinterleave with a gain ramp | XAudio / XMA | 6132 (Project Gotham Racing 4) |
| XAudio general sample-rate converter kernel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio glue | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio reverb process (256 samples) | XAudio / XMA | 6132 (Project Gotham Racing 4) |
| XAudio source voice, 2x rate, float, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, 2x rate, int16, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, 2x rate, uint8, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, float, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, float, 2 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, float, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, int16, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, int16, 2 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, int16, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio source voice, unity rate, uint8, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio timing estimator | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| XAudio uint8 SRC aligned kernel, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio uint8 SRC aligned kernel, 2 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio uint8 SRC aligned kernel, 4 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio uint8 SRC aligned kernel, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XAudio uint8 SRC source, 1 channel | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio uint8 SRC source, 2 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio uint8 SRC source, 4 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio uint8 SRC source, 6 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| XAudio unity-rate source kernel | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| XMA input-buffer manager | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| Xenos fetch-constant builders | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| a bump allocation out of a buffer | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| a mip-chain length | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| a read-out of the reverb object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| a source's per-block step | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+16 to sub_824172D8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+16 to sub_82417430 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+16 to sub_82417640 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+16 to sub_82417770 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+16, tail call of sub_824179A8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+16, tail call of sub_82417B40 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+4, tail call of sub_824131F0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3+4, tail call of sub_824132B8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-12 to sub_82413B98 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16 to sub_82412BC8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16 to sub_82412BD0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16 to sub_82412BD8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16 to sub_82412BE0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16 to sub_82412FD8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418080 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_824183C8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418420 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418470 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_824184C8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418510 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418558 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418650 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418A68 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82418BA8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82419308 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_82419468 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A4B0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A4B8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A558 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A5B0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A610 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A6D0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A830 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241A930 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, tail call of sub_8241AA60 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, then the body of sub_8241A4C0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, then the body of sub_8241A4D0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-16, then the body of sub_8241A4E0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4 to sub_824125A0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4 to sub_824127A0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4 to sub_82412FD8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4 to sub_8241A4A0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, tail call of sub_82412B40 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, tail call of sub_82418BA8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, tail call of sub_8241A548 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, tail call of sub_8241A550 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, tail call of sub_8241A558 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, then the body of sub_82412B28 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| adjustor r3-4, then the body of sub_824183A0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| base class constructor | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| base vtable word | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| buffer object destructor body | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| buffer object from the interface | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| calls sub_824182B8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| calls sub_8241BB70 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| calls sub_8241CE80 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| calls sub_8241DB80 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| calls vtable[5] of the object at this | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| calls vtable[5] of the object at this - 8 | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| calls vtable[6] of the object at this | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| calls vtable[6] of the object at this - 8 | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| channel layout table lookup | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| clear word 4 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| constructor body of a voice object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor body of the source object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor from a descriptor record | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor of the effect parameter block | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor of the engine object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor of the entry table object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor of the single-voice stream object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| constructor of the stream object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| copies 10 words from r3 to the frame | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| copy of 14 words and a flag byte | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| copy of two words | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| copy two words, tail call sub_82417938 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + sub_8241CA70 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + sub_8241D878 with an out word | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + sub_8241D978 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + sub_8241DE60 with an out word | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[10] + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[12] + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[12] of the object at +76 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[13] of the object at +76 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[14] of the object at +76 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[15] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[16] of the object at +76 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[1] + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[2] + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[7] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[7] of the object at +76 + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[8] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section + vtable[9] + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section, float at +140 = f1, vtable[22] + leave | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| critical section, vtable[22] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| cursor | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| decoder stream update | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| default effect parameters | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| deinterleave with a gain ramp, 1 channel | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| deinterleave with a gain ramp, 2 channels | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| deinterleave with a gain ramp, 4 channels | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| deinterleave with a gain ramp, 6 channels | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 128 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 16 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 2048 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 256 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 32 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 512 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delay line preload 64 groups | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| delete object | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| deleting destructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| deleting destructor of the adjustor-52 interface | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| deleting destructor of the sink object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| deleting destructors | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| deleting thunk of the interface at +4 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| deleting-release glue | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| descriptor fill | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| destructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| destructor body | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| destructor body of the engine object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| destructor body of the entry table object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| destructor body of the sink object | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| destructor body of the source object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| destructor body of the stream object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| destructor body of the voice object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| dispatch by kind byte to sub_8241AB50 / sub_82418B80 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| dispatch by kind byte to sub_8241B2F0 / sub_8241A3E0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| empty method | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| every sub-entry's object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| for each of the entries of the array at this+72 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| for each of the r4's byte count | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| frame buffer format change | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| frame buffer object constructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| frame buffer size 36 + 4 * | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| free if not null | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| glue to sub_8219A170 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| glue to sub_8219A778 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| glue to sub_82414310 with r4 = 0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| glue to sub_8241C248 with r5 = 0x82949CA0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| initialises two circular list heads | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| interface pointer from an object pointer | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| library lock command entry | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| list head allocation | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| list node byte distance from its anchor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| mixer block size 12* | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| mono 16-bit PCM source | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| out = this-4 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| property dispatch | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| property dispatch with floats | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| r = sub_8242DF98 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| r = sub_8242EAB8 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| r3 = the library object | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| refresh | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| render client destructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| returns E_FAIL | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| reverb render pass (mono or stereo in, 5.0 out) | XAudio / XMA | 2099 (Project Gotham Racing 3), no code |
| reverb wrapper | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| reverb, with its ten members | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| router (ramp mix into the output channels, under the spin lock) | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| router (the ramped mix) | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| sets the vtable word of this | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| single-voice stream update | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| sink destructor | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| sink object constructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| sink object destructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| state size 0x4CA58 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| stereo 16-bit PCM source | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| sub_8242C5F0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| sub_8242DBE0 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| submix destructor body | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| tail call of a call record | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| tail call of sub_8242D750 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| tail-like glue | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| take / put a node of an object under the spin lock 0x82949C80. obj = s | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| the design of one of the reverb's shelving filters | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| the engine's timing estimator | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| the reverb effect's default state | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| the reverb's parameter set-up | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| the reverb's parameters from the caller's form | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| the table of an object from a query | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| this->+16 | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| through the object at this+16's vtable[18] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| unity-rate float source, 4 channels | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| voice Start step | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| voice destructor body | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| voice object constructor | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| voice sink constructor | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| voice-list pass of the engine | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| vtable[1] of the object | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| vtable[2] of the object | XAudio / XMA | 2099 (Project Gotham Racing 3), 2417 (Rockstar Games Presents Table Tennis) |
| vtable[7] | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| vtable[7](this, *(r4+8)) tail call | XAudio / XMA | 2417 (Rockstar Games Presents Table Tennis) |
| zlib huft_build | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| zlib inflate_fast | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| zlib inflate_flush | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| zlib inflate_trees_bits | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| zlib inflate_trees_dynamic | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| zlib inflate_trees_fixed | XAudio / XMA | 2099 (Project Gotham Racing 3) |
| xaudio glue | XAudio2 / XMA | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| xaudio per-voice state-variable filter | XAudio2 / XMA | 7645 (Banjo-Kazooie: Nuts & Bolts) |
| xaudio routine | XAudio2 / XMA | 6132 (Project Gotham Racing 4) |
| xaudio sample loops | XAudio2 / XMA | 5632 (Beautiful Katamari), 6132 (Project Gotham Racing 4) |
| xaudio submix effect | XAudio2 / XMA | 6132 (Project Gotham Racing 4), no code |
| xaudio's ramped channel mix | XAudio2 / XMA | 7645 (Banjo-Kazooie: Nuts & Bolts) |

## Game code, by game

What each one does; natives.csv has the registers and the evidence.

<details><summary>A Kingdom for Keflings (12)</summary>

| Address | What | Code |
|---|---|---|
| 820BC7A8 | a font's advance width of one character (code-table search, scale * size * width + 0.5) | banjo_hand_natives.h |
| 820BCB70 | a font's glyph index of one character | banjo_hand_natives.h |
| 820BF340 | box against six planes | banjo_hand_natives.h |
| 820C96C0 | animation track time step | banjo_hand_natives.h |
| 820CC0E0 | sum of a word over 88-byte records | banjo_hand_natives.h |
| 820D9A48 | sphere against the six planes of a frustum | banjo_hand_natives.h |
| 8213AA78 | scalar 4x4 matrix product | banjo_hand_natives.h |
| 82149560 | bounding sphere merge: no merge or a copy of the other sphere; a real merge runs the copy | banjo_hand_natives.h |
| 82149B08 | bounding box merge (min / max of an object's box or centre) | banjo_hand_natives.h |
| 8214A1D0 | collision pair test: flag, group-id and sphere exits; touching spheres run the copy | banjo_hand_natives.h |
| 82180D78 | index of the n-th list element with a given id | banjo_hand_natives.h |
| 821FCD50 | VMX128 4x4 matrix product | banjo_hand_natives.h |

</details>

<details><summary>Beautiful Katamari (18)</summary>

| Address | What | Code |
|---|---|---|
| 8223A970 | translate then multiply: copy, translation and product in registers | banjo_hand_natives.h |
| 82265C08 | visibility manager's box test (sub_822683D0's hot loop): no stack round trip per corner, the next object pr... | banjo_hand_natives.h |
| 82277E70 | objects' world transform: the matrix chain in registers, the next object prefetched (checks itself: no guar... | banjo_hand_natives.h |
| 82316A78 | sphere test against a box (job threads, 1.3 % of the console's guest samples) | banjo_hand_natives.h |
| 824E97F0 | sine (range reduction and polynomial) | banjo_hand_natives.h |
| 8266AF60 | string hash, Jenkins' one-at-a-time [ARM 187] | banjo_hand_natives.h |
| 8270FE40 | four vectors, a scale and a flag into an object | banjo_hand_natives.h |
| 8271FAD0 | 4-float parameter set with change detection [ARM 157] | banjo_hand_natives.h |
| 827595D0 | identity matrix [ARM 27] | banjo_hand_natives.h |
| 827596B0 | 4x4 matrix product, three operands | banjo_hand_natives.h |
| 82759780 | 4x4 matrix multiply, three operands | banjo_hand_natives.h |
| 827598C0 | 4x4 matrix multiply in place (ARM 81) | banjo_hand_natives.h |
| 82759A00 | matrix comparison within a tolerance (PC hot) | banjo_hand_natives.h |
| 82759C98 | 4x4 matrix copy (PC rank 1; ARM 141) | banjo_hand_natives.h |
| 82759D20 | translation matrix | banjo_hand_natives.h |
| 8275A828 | N vectors turned by a 3x3 matrix | banjo_hand_natives.h |
| 8275AA88 | N points by a 4x4 matrix with the divide by w (job threads, 1.1 %) | banjo_hand_natives.h |
| 8276E3D8 | integration step of N bodies (positions, rotations normalised) | banjo_hand_natives.h |

</details>

<details><summary>Bejeweled 3 (4)</summary>

| Address | What | Code |
|---|---|---|
| 822DFF80 | hand-written native app/src/cpu/hot/h_822DFF80.h (tools/hand_natives.py form) | h_822DFF80.h |
| 82453938 | hand-written native app/src/cpu/hot/h_82453938.h (tools/hand_natives.py form) | h_82453938.h |
| 824D8FF8 | hand-written native app/src/cpu/hot/h_824D8FF8.h (tools/hand_natives.py form) | - |
| 8255EF98 | hand-written native app/src/cpu/hot/h_8255EF98.h (tools/hand_natives.py form) | h_8255EF98.h |

</details>

<details><summary>Bejeweled Blitz LIVE (8)</summary>

| Address | What | Code |
|---|---|---|
| 8225FD48 | hand-written native app/src/cpu/hot/h_8225FD48.h (tools/hand_natives.py form) | - |
| 82262CB8 | hand-written native app/src/cpu/hot/h_82262CB8.h (tools/hand_natives.py form) | - |
| 82304C90 | hand-written native app/src/cpu/hot/h_82304C90.h (tools/hand_natives.py form) | - |
| 8230B9D0 | hand-written native app/src/cpu/hot/h_8230B9D0.h (tools/hand_natives.py form) | h_8230B9D0.h |
| 8232AA58 | hand-written native app/src/cpu/hot/h_8232AA58.h (tools/hand_natives.py form) | h_8232AA58.h |
| 8235E5E0 | hand-written native app/src/cpu/hot/h_8235E5E0.h (tools/hand_natives.py form) | h_8235E5E0.h |
| 82405930 | hand-written native app/src/cpu/hot/h_82405930.h (tools/hand_natives.py form) | - |
| 82B343D0 | hand-written native app/src/cpu/hot/h_82B343D0.h (tools/hand_natives.py form) | - |

</details>

<details><summary>Blacklight: Tango Down (1)</summary>

| Address | What | Code |
|---|---|---|
| 8281B940 | prototype-nx (2026-12-06, the goal of 30 fps at 50 % crowd): the crowd's four-bone CPU skinning (run108: ~6... | prototype_natives.cpp |

</details>

<details><summary>Blur (35)</summary>

| Address | What | Code |
|---|---|---|
| 82244170 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, JQ Worker 4 33 %, 0 22 %, 2 22 %, 0.56% of a core:... | blur_hand_natives_batch2.h |
| 822BEDD0 | nx race: 2.3 ms a frame with its inlined effects on JQ3/4, the effect stage: the dispatch over the 14 effec... | blur_hand_natives_audio.h |
| 822CBAD0 | 2026-11-17 (24-hour run, audio native 1): the sound update's child walk, 0.8-1.0 ms a frame on its XThread... | blur_hand_natives_audio2.h |
| 822CD2B0 | 2026-11-17 (audio native 2): the 8-byte entry list, 0.6-1.0 ms a frame on JQ3 / JQ4; entries read whole fir... | blur_hand_natives_audio2.h |
| 822D79A8 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 3 and 4, 0.74% of a core: 64 passes of... | blur_hand_natives_batch3b.h |
| 822D7DF0 | nx race (2026-11-13 abN5_1), JQ3/4, ~16 of the resampler copy's samples: int16 stereo -> two float rows x 2... | blur_hand_natives_resampler.h |
| 822D9040 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 3 and 4, 0.80% of a core: 32 passes of... | blur_hand_natives_batch3b.h |
| 822D92D8 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 3 and 4, 1.42% of a core: int16 -> flo... | blur_hand_natives_batch3b.h |
| 822DA210 | nx race (2026-11-13 abN5_1): the hottest code in the effect stage 822BEDD0 copy (its fmadds chain at +0x32d... | blur_hand_natives_audio.h |
| 822E17C8 | nx race: 2.2 ms a frame on JQ3/4, the voice node; 47 % on a vtable load (a cache miss); the native runs its... | blur_hand_natives_audio.h |
| 822E29A8 | nx race (2026-11-13 abN5_1), JQ3/4, ~51 of the resampler copy's 221 samples (2.06 ms a frame): a recursive... | blur_hand_natives_resampler.h |
| 822E4698 | console 2026-11-11 race, job workers 3/4, 4.4 % of a core: 91 % on the dcbzl zero stores (each line read be... | blur_hand_natives_jq34.h |
| 822E48F8 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, JQ Worker 3 78 %, 4 22 %, 1.42% of a core: the ind... | blur_hand_natives_batch2.h |
| 822E4CE0 | console 2026-11-11 race, job workers 3/4, 3.0 % of a core: 65 % on the lwz after fctiwz / stfd (no store fo... | - |
| 822E98B0 | nx race: 1.2 ms a frame with its inlined callees on JQ3/4, the convolution reverb; the steady-state call (t... | blur_hand_natives_audio.h |
| 822E9F20 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, JQ Worker 3 64 %, 4 36 %, 0.68% of a core: 64 byte... | blur_hand_natives_batch2.h |
| 822EA3C0 | console 2026-11-11 race, job workers 3/4, 5.5 % of a core: a 1 KB vector copy, 17 % on a store-card mark af... | blur_hand_natives_jq34.h |
| 822EA500 | console 2026-11-11 race, job workers 3/4, 7.6 % of a core (the hottest game function): dst = s*b + a over 1... | blur_hand_natives_jq34.h |
| 822EB500 | 2026-11-17 (audio native 5): a gain from two parameters (exp through 82954F28), ~0.45 ms a frame | blur_hand_natives_audio2.h |
| 822EE628 | console 2026-11-11 race, an XThread, 4.8 % of a core: a job of 1 KB vector adds, 21 % on address arithmetic... | blur_hand_natives_jq34.h |
| 82302950 | 2026-11-17 (audio native 4): the frame-kept parameter product, ~0.45 ms a frame; the parameters' modulators... | blur_hand_natives_audio2.h |
| 8230A4D8 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 3 and 4, 1.42% of a core: a loop of n... | blur_hand_natives_batch3b.h |
| 8230AD50 | nx race (2026-11-13 abN5_1), JQ Worker 3 64 % / 4 35 %, 5.0 ms a frame: flat (node fields missing the cache... | blur_hand_natives_audio.h |
| 8230B5E8 | 2026-11-17 (audio native 3): a node's four sends (through 823016D0 / 823040B8), ~0.4 ms a frame; 822EEF78's... | blur_hand_natives_audio2.h |
| 8230B778 | nx race: 1.0 ms a frame on JQ3/4, the output node: dispatch and the row copy loop; the native copies all ro... | blur_hand_natives_audio.h |
| 8230CBB8 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, JQ Worker 3 61 %, 4 39 %, 2.04% of a core, 166 ins... | blur_hand_natives_batch2.h |
| 82432918 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers, 0.56% of a core: hot path only (slot... | blur_hand_natives_batch3c.h |
| 82500AC0 | caller of sub_82954478 (the sine, 2.3% of a core, JQ Worker 4 37%/0/1): console 2026-11-11 15:18 (rebased b... | blur_hand_natives_batch3a.h |
| 8251D238 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 0-2, 3.8% of a core: flat profile (no... | blur_hand_natives_jq012.h |
| 8251E438 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers, 0.80% of a core: a card mark after ea... | blur_hand_natives_batch3c.h |
| 82520D78 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, JQ Worker 4 33 %, Game Master 22 %, 1 22 %, 0.56%... | blur_hand_natives_batch2.h |
| 82521E68 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 0, 1, 4, 2.5% of a core: the hand-over... | blur_hand_natives_jq012.h |
| 82526568 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers, 0.8% of a core: four inlined callees... | blur_hand_natives_batch3c.h |
| 82954478 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, job workers 4, 0, 1, 2.3% of a core: the sine's 12... | blur_hand_natives_jq012.h |
| 82954F28 | console 2026-11-11 15:18 (rebased build 46b3f6d6), race, JQ Worker 3 58 %, 4 37 %, 1.17% of a core: stfd/lh... | blur_hand_natives_batch2.h |

</details>

<details><summary>Culdcept Saga (2)</summary>

| Address | What | Code |
|---|---|---|
| 8234DED8 | rc4 console (prof1, the board replay), main thread in its slow frames 9.5 % here and 1.2 % in its | banjo_hand_natives.h |
| 82353820 | rc4 console (out/console_runs/prof1, the board replay), main thread in its slow frames (40 ms or more of | banjo_hand_natives.h |

</details>

<details><summary>Feeding Frenzy (1)</summary>

| Address | What | Code |
|---|---|---|
| 82256198 | hand-written native app/src/cpu/hot/h_82256198.h (tools/hand_natives.py form) | h_82256198.h |

</details>

<details><summary>Feeding Frenzy 2: Shipwreck Showdown (3)</summary>

| Address | What | Code |
|---|---|---|
| 820B00B8 | wmemcmp: hand-written native n_820B00B8.h (reads r3, r4, r5; returns r3) | n_820B00B8.h |
| 82106E48 | hand-written native app/src/cpu/hot/h_82106E48.h (tools/hand_natives.py form) | h_82106E48.h |
| 821E7AC8 | hand-written native app/src/cpu/hot/h_821E7AC8.h (tools/hand_natives.py form) | h_821E7AC8.h |

</details>

<details><summary>Hexic 2 (5)</summary>

| Address | What | Code |
|---|---|---|
| 9211A0A0 | inside sub_923BA9B8, main thread 3.1 %, and sub_923B54C8: vertex constants, each vector through lvlx + lvrx... | banjo_hand_natives.h |
| 9211A1A8 | the same, pixel constants | banjo_hand_natives.h |
| 923B8E00 | inside sub_923B54C8: a matrix copied word by word through float registers; removable | banjo_hand_natives.h |
| 923B9060 | inside sub_923B54C8, main thread 15.0 %: 16 dot products one by one, 32 pairwise adds and result merges; re... | banjo_hand_natives.h |
| 923B9148 | the same, the transposed result | banjo_hand_natives.h |

</details>

<details><summary>Hexic HD (3)</summary>

| Address | What | Code |
|---|---|---|
| 92055D00 | main thread 2.5 %, 2,300 calls a frame: a hook and every register handed over for one decrement; removable | banjo_hand_natives.h |
| 9206C070 | main thread 9.1 %: 60 % of its samples on the loads of each child and its object, cache misses; read ahead... | banjo_hand_natives.h |
| 9206C9F8 | main thread 2.7 %: 80 % of its samples on the same loads; read ahead, the copy unchanged | banjo_hand_natives.h |

</details>

<details><summary>Kameo: Elements of Power (2)</summary>

| Address | What | Code |
|---|---|---|
| 820E0CE0 | The same multiply with the result in row order. Same statements, same evidence | banjo_hand_natives.h |
| 820E0DC8 | 4x4 matrix multiply, transposed result, the bone palette's loop inside sub_820E7F10. At least 67 of that fu... | banjo_hand_natives.h |

</details>

<details><summary>Ketsui: Kizuna Jigoku Tachi (16)</summary>

| Address | What | Code |
|---|---|---|
| 82341900 | hand-written native app/src/cpu/hot/h_82341900.h (tools/hand_natives.py form) | - |
| 82392478 | hand-written native app/src/cpu/hot/h_82392478.h (tools/hand_natives.py form) | - |
| 828C8A28 | hand-written native app/src/cpu/hot/h_828C8A28.h (tools/hand_natives.py form) | - |
| 828C9AA8 | hand-written native app/src/cpu/hot/h_828C9AA8.h (tools/hand_natives.py form) | - |
| 828C9BB8 | hand-written native app/src/cpu/hot/h_828C9BB8.h (tools/hand_natives.py form) | - |
| 828C9EC8 | hand-written native app/src/cpu/hot/h_828C9EC8.h (tools/hand_natives.py form) | - |
| 828CB248 | hand-written native app/src/cpu/hot/h_828CB248.h (tools/hand_natives.py form) | - |
| 829DC0F0 | hand-written native app/src/cpu/hot/h_829DC0F0.h (tools/hand_natives.py form) | - |
| 829DEC00 | hand-written native app/src/cpu/hot/h_829DEC00.h (tools/hand_natives.py form) | - |
| 82BF52B0 | hand-written native app/src/cpu/hot/h_82BF52B0.h (tools/hand_natives.py form) | - |
| 82BF5460 | hand-written native app/src/cpu/hot/h_82BF5460.h (tools/hand_natives.py form) | - |
| 82BF6AF8 | hand-written native app/src/cpu/hot/h_82BF6AF8.h (tools/hand_natives.py form) | - |
| 82C0D218 | hand-written native app/src/cpu/hot/h_82C0D218.h (tools/hand_natives.py form) | - |
| 82C0E4E8 | hand-written native app/src/cpu/hot/h_82C0E4E8.h (tools/hand_natives.py form) | - |
| 82C68600 | hand-written native app/src/cpu/hot/h_82C68600.h (tools/hand_natives.py form) | - |
| 82C687A0 | hand-written native app/src/cpu/hot/h_82C687A0.h (tools/hand_natives.py form) | - |

</details>

<details><summary>NiGHTS into Dreams... (3)</summary>

| Address | What | Code |
|---|---|---|
| 822D9CB0 | matrix-stack point transform with the divide by w (main thread) | banjo_hand_natives.h |
| 822D9DD8 | matrix-stack direction transform, 3x3 (main thread) | banjo_hand_natives.h |
| 823EAFD8 | float-buffer reset (second game thread) | banjo_hand_natives.h |

</details>

<details><summary>Poker Smash (14)</summary>

| Address | What | Code |
|---|---|---|
| 820E1188 | 682 / 685: 32 % on the cset after the store-exclusive; the count's line asked for with intent to write (no... | banjo_hand_natives.h |
| 820E25C0 | rc4 console, gameplay, threads 685 / 682: 30 % on the cset after a store-exclusive (the reference counts);... | banjo_hand_natives.h |
| 821A1450 | main 6.4 %: +264 first (16.5 %), then the lines +192 after 3 calls and +0 / +48 after 19; key banjo_hand_st... | banjo_hand_natives.h |
| 821AA1B8 | rc4 console, gameplay, main thread 5.0 %: the keys' loads (+96 10.9 %, +224 4.5 %, +272 3.8 %) made twice,... | banjo_hand_natives.h |
| 821AA498 | rc4 console, gameplay, main thread 6.0 %: 28.9 % on one load, the owner word at +8, waiting behind the firs... | banjo_hand_natives.h |
| 821AAA08 | 685 3.7 %: its object's line +2176 after 2 calls; key banjo_hand_draw_object_prefetch | banjo_hand_natives.h |
| 821AB518 | rc4 console, gameplay, main thread: 74.6 % of its samples on loads; the weak-reference list's 16-byte entri... | banjo_hand_natives.h |
| 821AEA68 | 685 8.9 %: its object's lines +192, +256, +320 after 2, 25, 27 calls, the second argument's +320 / +640 aft... | banjo_hand_natives.h |
| 821B2D10 | main 7.0 %: the 16-bit entry and the 6-byte table it reads through two words of its object, after calls; ke... | banjo_hand_natives.h |
| 821E4C60 | 705 31.9 % with its memcpy: its object's line +128 after a call; the matrix it writes (+48 of the object at... | banjo_hand_natives.h |
| 821E5F50 | rc4 console, gameplay, thread 705 39.5 % (18.8 % of a core): 85 % of its samples on loads, the element fiel... | banjo_hand_natives.h |
| 8221F790 | rc4 console, gameplay: 11.6 % of a core over all threads (thread 705 16.8 %, main 3.2 %, draw submission 1.... | banjo_hand_natives.h |
| 822D94A8 | 685 4.4 %: its object's line +0 after 3 calls, the resource and the copy's source; key banjo_hand_resource_... | banjo_hand_natives.h |
| 822D9E48 | 685 4.0 %: its object's line +192 after 11 calls, the second argument's +64 after 4; key banjo_hand_draw_se... | banjo_hand_natives.h |

</details>

<details><summary>Project Gotham Racing 3 (14)</summary>

| Address | What | Code |
|---|---|---|
| 821B12D0 | zlib 1.2.1 inflate(): the archives' blocks (.stream2 .pak ...); a whole stream on a fresh state decoded by... | pgr3_hand_inflate.h |
| 82233B40 | con4_stereo race, Main XThread, 213 of 3840 thread samples, 1.7 % of a core (its hottest game function): ~1... | pgr3_hand_main.h |
| 82251088 | con44 Tokyo driving, Main XThread: 148 of 3673 thread samples (4.0 %, 2.2 % of a core), its hottest guest f... | - |
| 8227BE80 | con4_stereo race, XT@822819E8, 45 of 758 thread samples, 1.7 % of a core (in the sub_8227D090 copy): the hi... | pgr3_hand_worker.h |
| 8227D090 | con4_stereo race, XT@822819E8, 2.1 % of a core (report below 20 fps): the skin palette; 19 stvx of intermed... | pgr3_hand_worker.h |
| 8227D688 | con4_stereo race, XT@822819E8, 37 of 758 thread samples, 1.3 % of a core: a pose set; flat over the per-rec... | pgr3_hand_worker.h |
| 823974B0 | in the file but NOT used: -0.02 ms on the console, within noise; n_823974B0 stays | pgr3_audio_fast_effects.h |
| 8239A5D0 | faster form of n_8239A5D0, the same idea with one pole; -0.10 ms (console in-run A/B, parked 8-car grid, CP... | pgr3_audio_fast_effects.h |
| 8239A990 | NEW: one pass of unsigned maxima over the absolute-value bit patterns, exact; NaN samples take the scalar path | pgr3_audio_fast_effects.h |
| 8239AA98 | the serial fmadds chain of 256 x channels steps as about 10 to 20 exact jumps; bit-exact; with the peak met... | pgr3_audio_fast_effects.h |
| 8239BCF8 | rear-channel matrix + level follower: con2 race 1.1 % (57 of 582 from report 1), con4 115 samples; slot acc... | pgr3_hand_audio_fx.h |
| 8239D0E0 | faster form of n_8239D0E0: taps, recursion and gain folded into 8 multiply-adds a block, channels in pairs;... | pgr3_audio_fast_effects.h |
| 823C9EF8 | SetPixelShaderConstantF (kameo-nx's n_820C9D80): 26 functions call it | pgr3_hand_library.h |
| 82414798 | con4_stereo race: 122 of 3277 Audio Worker samples (1.0 % of a core), 114 in the inlined memset (four word... | pgr3_hand_audio.h |

</details>

<details><summary>Project Gotham Racing 4 (31)</summary>

| Address | What | Code |
|---|---|---|
| 822BFEA8 | Main XThread, 5 [16]: world-to-screen projection; user's request | - |
| 822C18E0 | Main XThread, 4 [12]: six frustum planes of a matrix; user's request | banjo_hand_natives.h |
| 822C2198 | Main XThread, 14: twelve-plane test; user's request | banjo_hand_natives.h |
| 822C2278 | Main XThread, 131 (11 % of it in the front end): six-plane test; removable: the planes reloaded and byte-sw... | banjo_hand_natives.h |
| 822C31D0 | Main XThread, 4: 4x4 copy with its w column made (0, 0, 0, 1); removable: each lane through a stack slot an... | banjo_hand_natives.h |
| 82343198 | Main XThread, 3: a texture stage's filter setter; user's request | banjo_hand_natives.h |
| 82343348 | Main XThread, 3: its other filter; user's request | banjo_hand_natives.h |
| 823C64A0 | Main XThread, 24: per-slot table refresh; user's request | - |
| 824B1BC8 | XT@828A05F8, 12 [20]: constraint solver passes; user's request | - |
| 826A4B88 | e50 race, the audio threads about 45 (inside n_82801120 24, n_82805820 15, n_827EB728 / n_827EC6E0 5) and m... | pgr4_hand_audio2.h |
| 826A50F0 | XT@82938C60, 5 [51]: the game's VMX memset; removable: a card check per store and the line loops -> one fil... | banjo_hand_natives.h |
| 826E1EB8 | Main XThread, 18: unaligned 4x4 product; user's request | banjo_hand_natives.h |
| 826E2048 | Main XThread, 6 [25]: unaligned 4x4 transpose; user's request | banjo_hand_natives.h |
| 827E35D0 | e50 race, XT@827FF688, 61 inside the node copy n_827E5CD0 (2.1 % of the thread), on the reloads after each... | pgr4_hand_audio.h |
| 827E3878 | XT@827FF688, 7 [158]: 1 KB add; removable: a card check per 16-byte store | banjo_hand_natives.h |
| 827E3AC0 | XT@827FF688, 11 [250]: 1 KB multiply-add; removable: a card check per 16-byte store | banjo_hand_natives.h |
| 827E3D10 | e50 race, XT@827FF688, 18 inside n_827E5CD0: a 1 KB gain ramp storing its eight indices to the stack each p... | pgr4_hand_audio.h |
| 827FF840 | XT@827FF688, 78: 1 KB copy behind eight dcbz; removable: a card check per 16-byte store -> one copy and one... | banjo_hand_natives.h |
| 828057D0 | e50 race, XT@827FF688, 19 in its generated function (no copy until this round's localized.txt line): a voic... | pgr4_hand_audio3.h |
| 82805FC0 | e50 race, XT@827FF688, 22 (its in-place symbol), 13 in the position step: 6 on the lwz of the stack word it... | pgr4_hand_audio3.h |
| 8280B878 | e50 race, XT@827FF688, 476 (16.6 % of the thread, 12 % of a core), all in the sample loop: the clamps' fsel... | - |
| 8280C500 | e50 race, XT@827FF688, 13 inside n_827E45A8 (322 in earlier profiles' bulk list): a 1 KB block's finite / /... | pgr4_hand_audio.h |
| 8280F230 | XT@827FF688, 49: 1 KB block clears; removable: eight dcbz128 a block with the base and counter stored to an... | banjo_hand_natives.h |
| 82816A40 | e50 race, XT@827FF688, 31 (its in-place symbol): 22 in its 5 KB clear, the KB address and number stored to... | pgr4_hand_audio3.h |
| 82817EA0 | XT@827FF688, 11: one-pole audio filter; removable: a guard note per float store; the filter chain stays | banjo_hand_natives.h |
| 82818178 | e50 race, XT@827FF688, 30 (its in-place symbol): 9 of the 28 in its 32-sample loop on the eight vector stor... | pgr4_hand_audio2.h |
| 82855030 | Main XThread, 17: 112-byte record update; user's request | banjo_hand_natives.h |
| 828550E8 | Main XThread, 15: record integration step; user's request | banjo_hand_natives.h |
| 828551B8 | Main XThread, 127 (3.3-4.4 % of it in the races): distance constraints; user's request (the estimates' exac... | banjo_hand_natives.h |
| 828CCA40 | XT@828A05F8, 3 [6]: red-black tree iterator step; user's request (pointer chasing) | banjo_hand_natives.h |
| 828D8CA0 | XT@8291DA20, 27 [427]: byte fill; removable: a card check per byte / word store, byte and word loops -> one... | banjo_hand_natives.h |

</details>

<details><summary>Ridge Racer 6 (3)</summary>

| Address | What | Code |
|---|---|---|
| 820E33B0 | 4x4 matrix product: both operands stored to the red zone as doublewords and reloaded as vectors (not forwar... | banjo_hand_natives.h |
| 8213EAB0 | vector by a 4x4 matrix: the same red-zone round trip [4 calls in sub_82218290] | banjo_hand_natives.h |
| 82153688 | 4x4 matrix transpose: the same red-zone round trip [7 calls in sub_82218290] | banjo_hand_natives.h |

</details>

<details><summary>Rockstar Games Presents Table Tennis (3)</summary>

| Address | What | Code |
|---|---|---|
| 820C3AD8 | the same in place, 66 samples. Checked: PC self-test 20,000 random calls (router 5,000, reverb 2,000, infla... | tabletennis_hand_natives.h |
| 820DECA8 | a 3x4 matrix product, 4,552 samples: kameo-nx's n_820E0CE0, for this engine's matrices. Checked: PC self-te... | tabletennis_hand_natives.h |
| 823F8240 | zlib 1.2.1's inflate(): pgr3-nx's n_821B12D0, a host stream kept for each file (this game feeds it 4 KB at... | tabletennis_hand_inflate.h |

</details>

<details><summary>Sonic & All-Stars Racing Transformed (5)</summary>

| Address | What | Code |
|---|---|---|
| 82720840 | audio resampler (0.8 %): 20 of 64 samples in the stvlx / stvrx byte loops | - |
| 8279A888 | bounding sphere fit (SlRenderer, 0.6 %): 17 of 57 samples on two msr fpcr a point | - |
| 8286C230 | water simulation step (the hottest, 2.3 %): about 70 of 207 samples in four misaligned vector stores a step | - |
| 82872180 | water table lookup (2nd hottest, 1.9 %): 22 of 143 samples on its two msr fpcr | banjo_hand_natives.h |
| 82C92CC8 | stack cookie check: the equal path writes nothing (r11, cr6 are locals); 73 copies made a real call to it | banjo_hand_natives.h |

</details>

<details><summary>Sonic & SEGA All-Stars Racing (12)</summary>

| Address | What | Code |
|---|---|---|
| 8212EAC0 | ssasr-nx (2026-11-26, the second batch: "10 more hand natives ... on the main game thread"; rc7's console r... | - |
| 8237BE40 | race (out/console_runs/gpu1/rex_profile_race.log, windows 19-38): 6.45 ms a game frame, 62 % of the audio t... | banjo_hand_natives.h |
| 8244F008 | an animation sampler: 0.38 / 0.85 ms; 4 stack reloads forwarded, 6 vector copies | - |
| 824507D8 | an animation sampler: 0.32 ms; 24 stack reloads forwarded (the integers' conversions), 6 vector copies | - |
| 82456A70 | an object's draw preparation: 0.60 / 0.84 ms; its vector copies as bytes | - |
| 82456D90 |  | banjo_hand_natives.h |
| 82468C28 | and the eight tools/ssasr_native_gen.py makes from their copies (app/src/cpu/hot/ssasr_natives.txt has the... | banjo_hand_natives.h |
| 82469D78 | the matrix builder: 0.69 / 1.04 ms (generated code in rc7: a copy now); its vector copies as bytes | - |
| 82508480 | vector state copies: 0.16 ms; 10 vector copies as bytes, 2 stack reloads forwarded | banjo_hand_natives.h |
| 825405D8 | an object update: 0.18 ms; 4 vector copies, 2 stack reloads forwarded | banjo_hand_natives.h |
| 8262A918 | ssasr-nx (2026-11-26): the trail vertex writer (1.14 ms a frame on the main thread in rc7's race; its sampl... | banjo_hand_natives.h |
| 8263C5A0 | a culling loop: 0.25 ms; its vector copies as bytes | - |

</details>

<details><summary>Zuma (2)</summary>

| Address | What | Code |
|---|---|---|
| 82073B70 | hand-written native app/src/cpu/hot/h_82073B70.h (tools/hand_natives.py form) | h_82073B70.h |
| 820E4300 | hand-written native app/src/cpu/hot/h_820E4300.h (tools/hand_natives.py form) | h_820E4300.h |

</details>

<details><summary>Zuma's Revenge! (2)</summary>

| Address | What | Code |
|---|---|---|
| 821C5098 | hand-written native app/src/cpu/hot/h_821C5098.h (tools/hand_natives.py form) | h_821C5098.h |
| 826067D8 | hand-written native app/src/cpu/hot/h_826067D8.h (tools/hand_natives.py form) | h_826067D8.h |

</details>
