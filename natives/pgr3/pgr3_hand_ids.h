// From pgr3-nx's app/src/cpu/hot/pgr3_hand_ids.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
namespace banjo::hand {

enum : uint32_t {
  kPgr3First = 24,
  // The Audio Worker, XAudio's mixer (pgr3_hand_audio.h, its first part).
  kN82410420 = kPgr3First,
  kN82412BF8,
  kN82412378,
  kN82414798,
  kN82414610,
  // The Audio Worker, XAudio's voice effects (pgr3_hand_audio.h, its second part).
  kN8239D0E0,
  kN823974B0,
  kN8242A3A8,
  kN8239AA98,
  kN8239BCF8,
  kN8239A5D0,
  kN8242A488,
  kN8242DF98,
  kN82419730,
  // The game's worker threads and the Main XThread (pgr3_hand_worker.h, pgr3_hand_main.h).
  kN821B12D0,
  kN8226E568,
  kN8227D090,
  kN8227BE80,
  kN82282810,
  kN8227D688,
  kN823BBE18,
  kN823BB6E0,
  kN82246730,
  kN82233B40,
  kN82248128,
  kN82349870,
  kN821CD0B0,
  // The 2026-12-02 batch (the user: "write a whole bunch of hand natives"): the Main XThread, the race's
  // streaming on it, the worker threads, the Audio Worker. An id whose function has no hand.txt line is unused.
  kN822291F0,
  kN82249D70,
  kN82246A88,
  kN8222E470,
  kN82251088,
  kN8222A1B0,
  kN821D4958,
  kN82156F28,
  kN82156DA0,
  kN821CE950,
  kN82279B78,
  kN82250090,
  kN82233480,
  kN82235888,
  kN82157EF8,
  kN8224B2C0,
  kN8224B550,
  kN8233F580,
  kN8233F800,
  kN8233FA18,
  kN824F7F48,
  kN821E2818,
  kN8219FA18,
  kN8225FA20,
  kN8225F8A8,
  kN8225E2B8,
  kN8225E058,
  kN82263078,
  kN822797B0,
  kN82278588,
  kN823A2B10,
  kN8238B378,
  kN823B5C68,
  kN8239E4D0,
  kN8241AC98,
  kN8241B728,
  kN8242D818,
  kN8241DA20,
  kN8241CBC0,
  // Room for more (their addresses 0 below).
  // 2026-12-14, from the base's natives library (natives/, tools/natives_find.py): pgr3_hand_library.h.
  kN823C9DB0,
  kN823C9EF8,
  kN82478CF0,
  kN8247E910,
  kPgr3Spare4,
  kPgr3Spare5,
  kPgr3Spare6,
  kPgr3Spare7,
  kPgr3Spare8,
  kPgr3Spare9,
  kPgr3End
};

// The guest address each id stands for (for the log line and pgr3_hand_off), in the enum's order.
inline constexpr uint32_t kPgr3Address[kPgr3End - kPgr3First] = {
    0x82410420, 0x82412BF8, 0x82412378, 0x82414798, 0x82414610, 0x8239D0E0, 0x823974B0, 0x8242A3A8, 0x8239AA98,
    0x8239BCF8, 0x8239A5D0, 0x8242A488, 0x8242DF98, 0x82419730, 0x821B12D0, 0x8226E568, 0x8227D090, 0x8227BE80,
    0x82282810, 0x8227D688, 0x823BBE18, 0x823BB6E0, 0x82246730, 0x82233B40, 0x82248128, 0x82349870, 0x821CD0B0,
    0x822291F0, 0x82249D70, 0x82246A88, 0x8222E470, 0x82251088, 0x8222A1B0, 0x821D4958, 0x82156F28, 0x82156DA0,
    0x821CE950, 0x82279B78, 0x82250090, 0x82233480, 0x82235888, 0x82157EF8, 0x8224B2C0, 0x8224B550, 0x8233F580,
    0x8233F800, 0x8233FA18, 0x824F7F48, 0x821E2818, 0x8219FA18, 0x8225FA20, 0x8225F8A8, 0x8225E2B8, 0x8225E058,
    0x82263078, 0x822797B0, 0x82278588, 0x823A2B10, 0x8238B378, 0x823B5C68, 0x8239E4D0, 0x8241AC98, 0x8241B728,
    0x8242D818, 0x8241DA20, 0x8241CBC0,
    0x823C9DB0, 0x823C9EF8, 0x82478CF0, 0x8247E910,
    0, 0, 0, 0, 0, 0};

}  // namespace banjo::hand
