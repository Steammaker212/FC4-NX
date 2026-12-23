// fc4-nx (2026-12-22): the scene renderer's lists, read ahead of their loops.
//
// The scene renderer costs 23 ms a frame in the village, and most of it is waiting for memory: guest loads are about a
// tenth of its instructions and take 55 to 100 % of its samples (console, stock clocks, ms a frame on loads / in all):
//   the draw item loop 3.45 / 6.24, the instance loop 1.28 / 1.44, the program lookup 0.78 / 0.98, the vegetation loop
//   0.58 / 0.70, the element callbacks 0.45 / 0.45, the component walk 0.42 / 0.42.
// Every one follows pointers, one miss after the other (item -> parameter block -> texture -> its Direct3D object: some
// 15 a draw item). The game fetches one item ahead and nothing behind its pointers.
//
// 1. The program lookup (827DD5A0), rewritten: for each draw item its key, masked, is searched in a sorted table. Items
//    come ahead, and a key found before in the same call is not searched again.
// 2. For the five loops, a pass before the loop that follows the same pointers for eight entries at a time: the misses of
//    eight entries overlap. It only reads and prefetches. The machine-made copy of the function runs after it, unchanged
//    (the call is in app/src/cpu/hot/banjo_hand_natives.h: a REX_HOOK_RAW here would drop that copy).
//
// Exactness: 2 writes nothing. It reads the pointers the loop reads, behind the same tests for "none"; also those of the few
// entries the loop then leaves out (a program not ready, an instance too far), which are complete objects all the same.
// 1 answers itself only when the program is found, made and valid; every other case (missing, not ready, counted) goes to
// the game's own lookup with the same arguments, in the same order.
#include "native/fc4_native.h"

#include <algorithm>

#include <rex/cvar.h>

REXCVAR_DEFINE_INT32(fc4_scene_prefetch, 31, "FC4/Switch",
                     "Scene lists read ahead of their loops, a sum: 1 draw items, 2 instances, 4 vegetation, 8 element "
                     "callbacks, 16 component walks (0: none)")
    .range(0, 31)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_827DD5A0);  // (list, key bits): the program of every draw item
REX_EXTERN(__imp__sub_827B7290);  // (programs, key, 1, 0, 0): one program, 0 when it is not ready
REX_EXTERN(__imp__sub_8316CF30);  // (array, size, 0): resizes an array

namespace fc4::scene {

using namespace fc4::native;

namespace {

bool On(int32_t bit) {
  static const int32_t wanted = REXCVAR_GET(fc4_scene_prefetch);
  return (wanted & bit) != 0;
}

// Near: lines the pass itself reads next. Far (second level cache): lines only the loop reads.
[[gnu::always_inline]] inline void Near(uint8_t* base, uint32_t at) { __builtin_prefetch(At<const uint8_t>(base, at), 0, 3); }
[[gnu::always_inline]] inline void Far(uint8_t* base, uint32_t at) { __builtin_prefetch(At<const uint8_t>(base, at), 0, 2); }
[[gnu::always_inline]] inline void NearLines(uint8_t* base, uint32_t at, uint32_t bytes) {
  for (uint32_t line = at & ~63u, end = at + bytes; line < end; line += 64)
    Near(base, line);
}
[[gnu::always_inline]] inline void FarLines(uint8_t* base, uint32_t at, uint32_t bytes) {
  for (uint32_t line = at & ~63u, end = at + bytes; line < end; line += 64)
    Far(base, line);
}

// Below it no object of the game (the first MB of the guest window is the port's).
constexpr uint32_t kLowest = 0x100000u;

// Pointers followed for many entries at once. Each Step says where in the object the next pointer is; the last object
// (path 0) is only prefetched.
constexpr uint64_t Step(uint32_t offset, uint64_t rest = 0) { return (rest << 16) | (offset + 1); }
constexpr uint64_t kHere = 0x8000;  // the object itself is the last: only the 32 bytes at the offset are read
constexpr uint64_t End(uint32_t offset) { return kHere | (offset + 1); }

class Chase {
 public:
  explicit Chase(uint8_t* base) : base_(base) {}

  [[gnu::always_inline]] void Add(uint32_t at, uint64_t path) {
    if (count_ == kMost)
      return;
    Near(base_, at);
    entries_[count_++] = {at, path};
  }
  void Run() {
    while (count_) {
      uint32_t left = 0;
      for (uint32_t i = 0; i < count_; ++i) {
        const Entry e = entries_[i];
        const uint32_t object = Load32(base_, e.at);
        if (object < kLowest)
          continue;
        if (!e.path) {
          Far(base_, object);
          Far(base_, object + 48);
          continue;
        }
        if (e.path & kHere) {
          const uint32_t part = object + uint32_t(e.path & 0x7FFF) - 1;
          Far(base_, part);
          Far(base_, part + 28);
          continue;
        }
        const uint32_t next = object + uint32_t(e.path & 0xFFFF) - 1;
        Near(base_, next);
        entries_[left++] = {next, e.path >> 16};
      }
      count_ = left;
    }
  }

 private:
  static constexpr uint32_t kMost = 256;
  struct Entry {
    uint32_t at;
    uint64_t path;
  };
  uint8_t* const base_;
  uint32_t count_ = 0;
  Entry entries_[kMost];
};

constexpr uint32_t kGroup = 8;

// The game's handles: id << 8, an index into a table of objects; an object's first word is its table of components, by
// type (from 1).
constexpr uint32_t kNoId = 0xFFFFFFu;
uint32_t Table(uint8_t* base, uint32_t root) {
  const uint32_t table = Load32(base, root);
  return table < kLowest ? 0 : Load32(base, table);
}
uint32_t Component(uint8_t* base, uint32_t type) { return 4 * (Load32(base, type) + 1); }

}  // namespace

// ---- the draw items ----

// The loop's arguments: r3 the list (items at 0, their number << 14 at 4, programs at 12), r10 the first item, the count on
// the stack. An item, 128 bytes: 8 state block, 12 geometry, 16 and 20 two objects, 24 its number of parameter blocks,
// 36 their addresses. A program: 0 and 4 its two shaders, each with a table at 4: ids (halfword), where the lists begin
// (halfword), data; data: a byte for each id (255: not used), then 14 bytes for each used one: pairs (count, first) of
// lists of (offset in the block (halfword), register, number).
void PrefetchDrawItems(PPCContext& ctx, uint8_t* base) {
  if (!On(1))
    return;
  constexpr uint32_t kMostItems = 512, kMostBlocks = 16;
  const uint32_t list = ctx.r3.u32, first = ctx.r10.u32, size = Load32(base, list + 4) >> 14;
  if (first >= size)
    return;
  const uint32_t count = std::min({Load32(base, ctx.r1.u32 + 0x54), size - first, kMostItems});
  const uint32_t items = Load32(base, list) + 4 * first, programs = Load32(base, list + 12) + 4 * first;
  const uint32_t states = Load32(base, 0x8423B034u);
  const uint32_t state_table = states ? Load32(base, states + 32) : 0;
  const uint32_t state_count = states ? Load32(base, states + 36) >> 14 : 0;
  // The two geometry classes by the function in slot 2 of their table (written so that the tools, which take a function's
  // address in a source for a hook, leave these alone).
  constexpr uint32_t kStreams = 0x82000000u + 0x7BEF30u, kInstancedStreams = 0x82000000u + 0x7BF028u;

  bool usable = false;  // the last program has its two shaders
  uint32_t last_program = 0, last_geometry = 0, last_objects[2] = {}, last_blocks[kMostBlocks] = {};
  Chase chase(base);
  for (uint32_t from = 0; from < count; from += kGroup) {
    const uint32_t n = std::min(kGroup, count - from);
    uint32_t item[kGroup], program[kGroup], geometry[kGroup];
    bool fresh[kGroup];  // another program than the item before
    struct Block {
      uint32_t at, program;
    } block[kGroup * kMostBlocks];
    uint32_t blocks = 0;

    for (uint32_t i = 0; i < n; ++i) {
      item[i] = Load32(base, items + 4 * (from + i));
      program[i] = Load32(base, programs + 4 * (from + i));
      fresh[i] = program[i] && program[i] != last_program;
      if (!program[i])
        continue;  // not drawn
      NearLines(base, item[i], 128);
      if (fresh[i]) {
        last_program = program[i];
        Near(base, program[i]);
        FarLines(base, program[i] + 312, 88);
      }
    }
    for (uint32_t i = 0; i < n; ++i) {
      geometry[i] = 0;
      if (!program[i])
        continue;
      if (fresh[i]) {
        const uint32_t shaders[2] = {Load32(base, program[i]), Load32(base, program[i] + 4)};
        usable = shaders[0] >= kLowest && shaders[1] >= kLowest;
        for (uint32_t k = 0; usable && k < 2; ++k)
          NearLines(base, shaders[k], 36);
      }
      if (!usable) {
        program[i] = 0;
        fresh[i] = false;
        continue;
      }
      if (const uint32_t g = Load32(base, item[i] + 12); g != last_geometry && g >= kLowest) {
        geometry[i] = last_geometry = g;
        NearLines(base, g, 48);
      }
      if (const uint32_t state = Load32(base, item[i] + 8); state && state < state_count)
        Far(base, state_table + 16 * state);
      for (uint32_t k = 0; k < 2; ++k)
        if (const uint32_t object = Load32(base, item[i] + 16 + 4 * k); object != last_objects[k] && object >= kLowest) {
          last_objects[k] = object;
          Far(base, object);
        }
      const uint32_t used = std::min(Load32(base, item[i] + 24), kMostBlocks);
      for (uint32_t k = 0; k < used; ++k) {
        const uint32_t at = Load32(base, item[i] + 36 + 4 * k);
        if ((at == last_blocks[k] && !fresh[i]) || at < kLowest)
          continue;
        last_blocks[k] = at;
        Near(base, at);
        block[blocks++] = {at, program[i]};
      }
    }
    for (uint32_t i = 0; i < n; ++i) {
      if (fresh[i])
        for (uint32_t k = 0; k < 2; ++k) {
          const uint32_t shader = Load32(base, program[i] + 4 * k);
          NearLines(base, Load32(base, shader + 8), std::min<uint32_t>(Load16(base, shader + 12), 512));
        }
      if (geometry[i])
        Near(base, Load32(base, geometry[i]) + 8);
    }
    for (uint32_t b = 0; b < blocks; ++b) {
      const uint32_t at = block[b].at, id = Load32(base, at);
      uint32_t end = 64;
      for (uint32_t k = 0; k < 2; ++k) {
        const uint32_t shader = Load32(base, block[b].program + 4 * k), ids = Load16(base, shader + 4);
        if (id >= ids)
          continue;
        const uint32_t data = Load32(base, shader + 8), index = Load8(base, data + id);
        if (index == 0xFF)
          continue;
        const uint32_t entry = data + ids + 14 * index, lists = data + Load16(base, shader + 6);
        const uint32_t constants = lists + 4 * Load8(base, entry + 1);
        for (uint32_t c = Load8(base, entry), j = 0; j < c; ++j)
          end = std::max<uint32_t>(end, Load16(base, constants + 4 * j) + 16 * Load8(base, constants + 4 * j + 3));
        // Textures: list 6 holds them, 8 and 10 an object with the texture at 12 and at 0. The Direct3D one is at 8 of each.
        constexpr uint64_t kPaths[] = {Step(8), Step(12, Step(8)), Step(0, Step(8))};
        for (uint32_t kind = 6; kind <= 10; kind += 2) {
          const uint32_t textures = lists + 4 * Load8(base, entry + kind + 1);
          for (uint32_t c = Load8(base, entry + kind), j = 0; j < c; ++j)
            chase.Add(at + Load16(base, textures + 4 * j), kPaths[kind / 2 - 3]);
        }
      }
      FarLines(base, at + 64, std::min<uint32_t>(end, 1024) - 64);
    }
    // The geometry: vertex streams of 16 bytes (buffer, or its wrapper at 4), an index buffer at 16 (or its wrapper at 12).
    uint32_t streams[kGroup];
    for (uint32_t i = 0; i < n; ++i) {
      streams[i] = 0;
      if (!geometry[i])
        continue;
      const uint32_t setup = Load32(base, Load32(base, geometry[i]) + 8);
      if (setup == kStreams) {
        streams[i] = geometry[i];
        chase.Add(geometry[i] + 40, 0);
      } else if (setup == kInstancedStreams) {
        streams[i] = Load32(base, geometry[i] + 4);
        NearLines(base, streams[i], 20);
        chase.Add(geometry[i] + 24, 0);
        chase.Add(geometry[i] + 12, Step(4));
        chase.Add(geometry[i] + 32, Step(4));
      }
    }
    for (uint32_t i = 0; i < n; ++i)
      if (streams[i])
        NearLines(base, Load32(base, streams[i] + 4), 16 * std::min(Load32(base, streams[i] + 8), 4u));
    for (uint32_t i = 0; i < n; ++i) {
      if (!streams[i])
        continue;
      const uint32_t array = Load32(base, streams[i] + 4), used = std::min(Load32(base, streams[i] + 8), 4u);
      for (uint32_t k = 0; k < used; ++k) {
        const bool buffer = Load32(base, array + 16 * k) != 0;
        chase.Add(array + 16 * k + (buffer ? 0 : 4), buffer ? Step(12, Step(4)) : Step(4));
      }
      const bool buffer = Load32(base, streams[i] + 16) != 0;
      chase.Add(streams[i] + (buffer ? 16 : 12), buffer ? Step(12, Step(4)) : Step(4));
    }
    chase.Run();
  }
}

// ---- the instances ----

// The loop's arguments: r4 the view (44: its frame), r7 the instances' addresses, r8 their number. An instance: 0 an object,
// 4, 8 and 24 handles, 72 the frame it was drawn in already.
void PrefetchInstances(PPCContext& ctx, uint8_t* base) {
  if (!On(2))
    return;
  const uint32_t list = ctx.r7.u32, count = std::min(ctx.r8.u32, 256u);
  if (!count)
    return;
  const uint32_t frame = Load32(base, ctx.r4.u32 + 44);
  const uint32_t meshes = Table(base, 0x84236104u), places = Table(base, 0x84236234u), groups = Table(base, 0x84238660u);
  if (!meshes || !places || !groups)
    return;
  const uint32_t of_mesh = Component(base, 0x8423FB14u), of_place = Component(base, 0x84128E40u);
  const uint32_t of_group = Component(base, 0x84128E2Cu), of_object = Component(base, 0x84128AA0u);
  const uint64_t mesh_path = Step(0, Step(of_mesh)), place_path = Step(0, Step(of_place));
  const uint64_t group_path = Step(0, Step(of_group)), object_path = Step(of_object);

  Chase chase(base);
  for (uint32_t from = 0; from < count; from += kGroup) {
    const uint32_t n = std::min(kGroup, count - from);
    uint32_t instance[kGroup], slot[kGroup], levels[kGroup];
    for (uint32_t i = 0; i < n; ++i) {
      instance[i] = Load32(base, list + 4 * (from + i));
      NearLines(base, instance[i], 88);
    }
    for (uint32_t i = 0; i < n; ++i) {
      slot[i] = 0;
      if (Load32(base, instance[i] + 72) == frame)
        continue;
      const uint32_t mesh = Load32(base, instance[i] + 8) >> 8, place = Load32(base, instance[i] + 24) >> 8;
      const uint32_t group = Load32(base, instance[i] + 4) >> 8;
      if (mesh == kNoId || place == kNoId)
        continue;
      slot[i] = meshes + 4 * mesh;
      chase.Add(slot[i], mesh_path);
      chase.Add(places + 4 * place, place_path);
      if (group != kNoId)
        chase.Add(groups + 4 * group, group_path);
      chase.Add(instance[i], object_path);
    }
    chase.Run();
    // All but the last objects are near now. The mesh's levels (120 and up), the place's matrix (16 to 79), and of the
    // mesh's component the level it drew last (8) with that level's parts: 40 bytes each, from the array at 12.
    for (uint32_t i = 0; i < n; ++i) {
      levels[i] = 0;
      if (!slot[i])
        continue;
      const uint32_t mesh = Load32(base, slot[i]);
      if (mesh < kLowest)
        continue;
      FarLines(base, mesh + 64, 128);
      if (const uint32_t place = Load32(base, places + 4 * (Load32(base, instance[i] + 24) >> 8)); place >= kLowest)
        Far(base, place + 64);
      if (const uint32_t c = Load32(base, Load32(base, mesh) + of_mesh); c >= kLowest) {
        levels[i] = c;
        NearLines(base, c, 152);
      }
    }
    for (uint32_t i = 0; i < n; ++i) {
      if (!levels[i])
        continue;
      const uint32_t level = Load32(base, levels[i] + 8);
      if (level >= 8)
        continue;
      const uint32_t range = levels[i] + 16 * level + 20;  // first part, how many, an object
      const uint32_t parts = Load32(base, levels[i] + 12), used = std::min(Load32(base, range + 4), 6u);
      if (parts < kLowest)
        continue;
      if (const uint32_t object = Load32(base, range + 8); object >= kLowest)
        Far(base, object);
      for (uint32_t k = 0; k < used; ++k) {
        const uint32_t part = parts + 40 * (Load32(base, range) + k);
        Far(base, part);
        Far(base, part + 36);
      }
    }
  }
}

// ---- the vegetation ----

// The loop's arguments: r4 the view; at 12 its list, whose array is at 8 and its number << 14 at 12. An entry: 8 and 24 two
// handles, 16 to 67 its values.
void PrefetchVegetation(PPCContext& ctx, uint8_t* base) {
  if (!On(4))
    return;
  const uint32_t list = Load32(base, ctx.r4.u32 + 12);
  const uint32_t array = Load32(base, list + 8), count = std::min(Load32(base, list + 12) >> 14, 256u);
  if (!count)
    return;
  const uint32_t meshes = Table(base, 0x84236104u), clusters = Table(base, 0x84236898u);
  if (!meshes || !clusters)
    return;
  const uint64_t mesh_path = Step(0, Step(Component(base, 0x84128F18u), End(92)));
  const uint64_t cluster_path = Step(0, Step(Component(base, 0x84128F14u), Step(4)));
  Chase chase(base);
  for (uint32_t from = 0; from < count; from += kGroup) {
    const uint32_t n = std::min(kGroup, count - from);
    uint32_t entry[kGroup];
    for (uint32_t i = 0; i < n; ++i) {
      entry[i] = Load32(base, array + 4 * (from + i));
      NearLines(base, entry[i], 68);
    }
    for (uint32_t i = 0; i < n; ++i) {
      const uint32_t mesh = Load32(base, entry[i] + 8) >> 8, cluster = Load32(base, entry[i] + 24) >> 8;
      if (mesh == kNoId || cluster == kNoId)
        continue;
      chase.Add(meshes + 4 * mesh, mesh_path);
      chase.Add(clusters + 4 * cluster, cluster_path);
    }
    chase.Run();
  }
}

// ---- the elements with a callback ----

// The loop's argument: r3 an object with [160] sets of 160 bytes from 192: 0 a list of indices, 16 how many. The elements,
// 48 bytes each, are at **[152]; 28 the object handed to the callback, 47 "skip".
void PrefetchElements(PPCContext& ctx, uint8_t* base) {
  if (!On(8))
    return;
  const uint32_t object = ctx.r3.u32, sets = std::min(Load32(base, object + 160), 16u);
  if (!sets)
    return;
  const uint32_t elements = Table(base, object + 152);
  if (!elements)
    return;
  uint32_t left = 1024;
  for (uint32_t s = 0; s < sets && left; ++s) {
    const uint32_t set = object + 160 * s + 192, list = Load32(base, set), count = std::min(Load32(base, set + 16), left);
    left -= count;
    for (uint32_t from = 0; from < count; from += kGroup) {
      const uint32_t n = std::min(kGroup, count - from);
      uint32_t element[kGroup];
      for (uint32_t i = 0; i < n; ++i) {
        element[i] = elements + 48 * Load32(base, list + 4 * (from + i));
        Near(base, element[i]);
        Near(base, element[i] + 47);
      }
      for (uint32_t i = 0; i < n; ++i)
        if (!Load8(base, element[i] + 47))
          if (const uint32_t target = Load32(base, element[i] + 28); target >= kLowest)
            Far(base, target);
    }
  }
}

// ---- the walk over the objects that have a component ----

// The walk's arguments: r3 the visitor (16: its function), r4 a ring of nodes (first at 8, 4 is the end), r5 the
// component's type. A node: 4 the next one, 8 a handle.
void PrefetchComponentWalk(PPCContext& ctx, uint8_t* base) {
  if (!On(16) || !Load32(base, ctx.r3.u32 + 16))
    return;
  const uint32_t objects = Table(base, 0x84235E20u), end = ctx.r4.u32 + 4;
  if (!objects)
    return;
  const uint32_t of_type = 4 * (ctx.r5.u32 + 1);
  Chase chase(base);
  uint32_t node = Load32(base, end + 4);
  for (uint32_t walked = 0; node != end && walked < 512;) {
    uint32_t slot[kGroup], n = 0;
    for (; n < kGroup && node != end && node >= kLowest; ++n, node = Load32(base, node + 4)) {
      const uint32_t id = Load32(base, node + 8) >> 8;
      slot[n] = id == kNoId ? 0 : objects + 4 * id;
      if (slot[n])
        Near(base, slot[n]);
    }
    if (!n)
      return;
    walked += n;
    // The object's first words (the visitor reads up to 12), then its component.
    for (uint32_t i = 0; i < n; ++i) {
      if (!slot[i])
        continue;
      if (const uint32_t object = Load32(base, slot[i]); object >= kLowest) {
        Near(base, object + 12);
        chase.Add(object, Step(of_type));
      }
    }
    chase.Run();
  }
}

// ---- the program of every draw item ----

namespace {

uint64_t Load64(uint8_t* base, uint32_t at) { return __builtin_bswap64(*At<const uint64_t>(base, at)); }

constexpr uint32_t kPrograms = 0x84238EC8u;  // the programs: 28 a sorted table (key, program) and its size << 14 at 32,
                                             // 36 their families, by the key's low 9 bits (from 1), each its mask at 568

uint64_t MaskedKey(uint8_t* base, uint32_t programs, uint64_t key) {
  const uint32_t family = Load32(base, ((uint32_t(key) << 2) & 0x7FC) + Load32(base, programs + 36) - 4);
  return Load64(base, family + 568) & key;
}

// The program for a masked key when it is there, made and valid; 0: the game's own lookup has to answer (and to count).
uint32_t FindReady(uint8_t* base, uint32_t programs, uint64_t key) {
  uint32_t at = Load32(base, programs + 28);
  const uint32_t bytes = (Load32(base, programs + 32) >> 10) & 0x3FFFF0, end = at + bytes;
  for (int32_t left = int32_t(bytes >> 4); left > 0;) {
    const int32_t half = left / 2;
    const uint32_t middle = at + 16 * half;
    if (left > 8) {
      Near(base, at + 16 * (half / 2));
      Near(base, middle + 16 * (half / 2));
    }
    if (Load64(base, middle) < key) {
      at = middle + 16;
      left -= half + 1;
    } else {
      left = half;
    }
  }
  if (at == end || Load64(base, at) != key)
    return 0;
  const uint32_t entry = Load32(base, at + 8);
  if (!entry)
    return 0;
  const uint32_t flags = Load8(base, entry + 4);  // 8, 16, 32, 64: one of them says made; 16 is counted at each use
  return (flags & 0x78) && !(flags & 0x10) ? Load32(base, entry) : 0;
}

// The programs found in this call.
struct Memo {
  static constexpr uint32_t kSlots = 32;
  uint64_t key[kSlots];
  uint32_t program[kSlots] = {};  // 0: free
  static uint32_t Slot(uint64_t k) { return uint32_t((k * 0x9E3779B97F4A7C15ull) >> 59); }
};

void FindPrograms(PPCContext& ctx, uint8_t* base) {
  const uint32_t list = ctx.r3.u32;
  const uint64_t bits = ctx.r4.u64, r1 = ctx.r1.u64;
  ctx.r1.u64 = ctx.r1.u32 - 0x80;
  if (const uint32_t room = ((Load32(base, list + 4) >> 14) + 15) & ~15u; room != Load32(base, list + 16) >> 14) {
    ctx.r3.u64 = list + 12;
    ctx.r4.u64 = room;
    ctx.r5.u64 = 0;
    __imp__sub_8316CF30(ctx, base);
  }
  const uint32_t count = (Load32(base, list + 4) >> 14) & 0x3FFFF, items = Load32(base, list), found = Load32(base, list + 12);
  if (count) {
    constexpr uint32_t kAhead = 8;
    Memo memo;
    for (uint32_t i = 0; i < std::min(kAhead, count); ++i)
      Near(base, Load32(base, items + 4 * i));
    uint32_t programs = Load32(base, kPrograms), program = 0;
    for (uint32_t i = 0; i < count; ++i) {
      if (i + kAhead < count)
        Near(base, Load32(base, items + 4 * (i + kAhead)));
      const uint32_t item = Load32(base, items + 4 * i);
      const uint64_t old = Load64(base, item), key = old | bits;
      if (key != old) {
        *At<uint64_t>(base, item) = __builtin_bswap64(key);
        rex::memory::MarkStoreCards(item, 8);
      }
      const uint64_t masked = MaskedKey(base, programs, key);
      const uint32_t slot = Memo::Slot(masked);
      if (memo.program[slot] && memo.key[slot] == masked) {
        program = memo.program[slot];
      } else if ((program = FindReady(base, programs, masked)) != 0) {
        memo.key[slot] = masked;
        memo.program[slot] = program;
      } else {
        ctx.r3.u64 = programs;
        ctx.r4.u64 = key;
        ctx.r5.u64 = 1;
        ctx.r6.u64 = 0;
        ctx.r7.u64 = 0;
        __imp__sub_827B7290(ctx, base);
        program = ctx.r3.u32;
        programs = Load32(base, kPrograms);
      }
      *At<uint32_t>(base, found + 4 * i) = __builtin_bswap32(program);
    }
    rex::memory::MarkStoreCards(found, 4 * count);
    ctx.r3.u64 = program;
  }
  ctx.r1.u64 = r1;
}

// The game's function ran; every program it found is looked up again (a lookup of its own counts what is not ready, so the
// two cannot simply both run).
void CheckPrograms(uint8_t* base, uint32_t list) {
  const uint32_t count = Load32(base, list + 4) >> 14, items = Load32(base, list), found = Load32(base, list + 12);
  const uint32_t programs = Load32(base, kPrograms);
  for (uint32_t i = 0; i < count; ++i) {
    const uint64_t key = Load64(base, Load32(base, items + 4 * i));
    if (const uint32_t program = FindReady(base, programs, MaskedKey(base, programs, key)))
      Checked(0x827DD5A0, program == Load32(base, found + 4 * i), "program");
  }
}

}  // namespace
}  // namespace fc4::scene

REX_HOOK_RAW(sub_827DD5A0) {
  using namespace fc4::native;
  static const Mode mode = ModeOf(0x827DD5A0);
  if (mode == Mode::kNative)
    return fc4::scene::FindPrograms(ctx, base);
  const uint32_t list = ctx.r3.u32;
  __imp__sub_827DD5A0(ctx, base);
  if (mode == Mode::kVerify)
    fc4::scene::CheckPrograms(base, list);
}
