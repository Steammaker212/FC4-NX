// fc4-nx (2026-12-24): voice languages the player left out (the installer's choice: about 0.35 GB each). At its start the game
// tells its edition by sound_mexican.dat, sound_german.dat and sound_russian.dat (sub_8241FD48) and takes every voice of that
// edition as present; the American one has English, French, Spanish, Mexican and Brazilian. The installer leaves an empty
// sound_mexican.dat for the check. Here: a language without its sound archive is not offered for the voices, and the game's own
// rule for such a language holds: its texts, with English voices.
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

#include <rex/filesystem.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

REX_EXTERN(__imp__sub_8241F220);  // a language joins the list of voices (its number in the game's table)
REX_EXTERN(__imp__sub_8241FD48);  // the edition's languages, then the one the console is set to

namespace {

constexpr uint32_t kVoice = 0x842119E4;  // the voices' language

// Whether the disc's voices of this language were left out.
bool LeftOut(uint32_t language) {
  const char* name = language == 0x07 ? "french" : language == 0x10 ? "brazilian" : language == 0x12 ? "spanish"
                   : language == 0x13 ? "mexican" : nullptr;
  if (!name)
    return false;
  const auto root = rex::filesystem::GetExecutableFolder() / "game_root";
  std::error_code error;
  return std::filesystem::exists(root / "sound_english.fat", error) &&
         !std::filesystem::exists(root / (std::string("sound_") + name + ".fat"), error);
}

}  // namespace

REX_HOOK_RAW(sub_8241F220) {
  if (LeftOut(ctx.r3.u32)) {
    REXLOG_INFO("[fc4] voices: language {} is not on the card", ctx.r3.u32);
    return;
  }
  __imp__sub_8241F220(ctx, base);
}

REX_HOOK_RAW(sub_8241FD48) {
  __imp__sub_8241FD48(ctx, base);
  auto* voice = rex::memory::GuestPtr<uint32_t*>(base, kVoice);
  const uint32_t language = __builtin_bswap32(*voice);
  if (LeftOut(language))
    *voice = 0;  // English
  REXLOG_INFO("[fc4] voices: language {}{}", language, *voice || !language ? "" : ", left out: English");
}
