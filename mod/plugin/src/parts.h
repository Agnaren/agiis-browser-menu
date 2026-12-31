// The game's vehicle parts: which slots a car has, which parts go in each, and what is on it now.
// The two list functions belong to game build 1.0.2.1 only. Their addresses and first bytes come from Kerosene
// (src/vehmods.cpp, MIT; it names menyoo-dx12 as the source, see THIRD-PARTY.txt). The build and the bytes are compared before the first
// call and a fault is caught, so on another build there is no Garage page, not a crash.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "natives.h"
#include "paint.h"

namespace parts {

constexpr uint32_t RIMS = 0x5FBD8E4Du, WHEELS = 0x975AC445u, TYRES = 0x90C4FF07u, ARMOUR = 0x76694229u;
// WHEELS holds the wheels' position: another part there takes the wheels off (seen by Kerosene). Colours have their own buttons.
inline bool listed(uint32_t slot) { return slot && slot != WHEELS && slot != paint::PRIMARY && slot != paint::SECONDARY; }
constexpr uint32_t RIM_STYLES[] = {
#include "rims.inc"
};
constexpr uint32_t ARMOUR_PARTS[] = {0xCDFB47AB, 0xDB37E224, 0xF9951EE2, 0x06F8B9A9};  // weakest to strongest

inline uint32_t slotOf(uint32_t item) {
    const uint32_t s = vh::invoke<uint32_t>(paint::ID_ITEM_SLOT, uint64_t(item));
    return s == item ? 0 : s;
}
inline uint32_t inSlot(Vehicle v, uint32_t slot) {  // 0: empty, or the game can't say
    const uint32_t item = vh::invoke<uint32_t>(paint::ID_SLOT_ITEM, v, uint64_t(slot));
    return item == slot ? 0 : item;
}

#if defined(CARLINK_TEST) || defined(CARLINK_SIM)
}  // namespace parts
#include "../test/fake_parts.h"
namespace parts {
#else

struct Code { uint32_t rva; uint8_t n; uint8_t bytes[24]; bool call; };
constexpr uint32_t RESOLVE = 0x00D35050, SLOTS = 0x03816DB0, PARTS = 0x03817190, FREE = 0x04D9C130;
constexpr Code CODE[] = {
    {RESOLVE, 13, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x76, 0x22, 0x70, 0xFF, 0x48, 0x85, 0xC0}, true},
    {RESOLVE + 0x15, 11, {0xBA, 0xA9, 0xAA, 0x20, 0xF8, 0x48, 0x89, 0xF1, 0xFF, 0x50, 0x08}, false},
    {SLOTS, 24, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0xD6, 0xE8, 0x88, 0x13, 0x65, 0x01}, true},
    {PARTS, 22, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x48, 0x4C, 0x89, 0xC6, 0x89, 0xD7, 0xE8}, true},
    {FREE, 8, {0xE9, 0x1B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC}, true},
};
struct GameList { uint32_t capacity, count; uint64_t data, spare[2]; };

// Another mod may have hooked a function: a jump over its first bytes. The game goes through that too.
inline bool hooked(const uint8_t* b) {
    uint64_t to = 0;
    int32_t rel;
    if (b[0] == 0xE9) memcpy(&rel, b + 1, 4), to = reinterpret_cast<uint64_t>(b) + 5 + rel;
    else if (b[0] == 0xFF && b[1] == 0x25) memcpy(&rel, b + 2, 4), memcpy(&to, b + 6 + rel, 8);
    MEMORY_BASIC_INFORMATION m;
    return to && VirtualQuery(reinterpret_cast<void*>(to), &m, sizeof m) && m.State == MEM_COMMIT && (m.Protect & 0xF0);
}
inline bool sameCode() {
    __try {
        const auto base = reinterpret_cast<const uint8_t*>(paint::gameBase());
        if (!base) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        if (nt->FileHeader.TimeDateStamp != paint::BUILD || nt->OptionalHeader.SizeOfImage < FREE + 64) return false;
        for (const Code& c : CODE)
            if (memcmp(base + c.rva, c.bytes, c.n) && !(c.call && c.bytes[0] != 0xE9 && hooked(base + c.rva))) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline int g_usable = 0;  // 0 not checked, 1 yes, -1 no, or a call faulted: not again until a reload

// The car's slots (slot = 0) or the parts for one, at most `cap`. -1: can't tell.
inline int list(Vehicle v, uint32_t slot, uint32_t* out, int cap) {
    if (!g_usable) g_usable = paint::natives() && sameCode() ? 1 : -1;
    if (g_usable < 0) return -1;
    __try {
        const uint64_t base = paint::gameBase();
        alignas(16) uint64_t guid[2] = {v.a, v.b};
        const uint64_t car = reinterpret_cast<uint64_t(__fastcall*)(const void*)>(base + RESOLVE)(guid);
        if (!paint::pointerLike(car)) return -1;
        const uint32_t id = *reinterpret_cast<const uint32_t*>(car + 0x9C);
        if (!id || id == UINT32_MAX) return -1;
        GameList l{};
        if (slot) reinterpret_cast<void(__fastcall*)(uint32_t, uint32_t, GameList*)>(base + PARTS)(id, slot, &l);
        else reinterpret_cast<void(__fastcall*)(uint32_t, GameList*)>(base + SLOTS)(id, &l);
        int n = 0;
        if (paint::pointerLike(l.data)) {
            for (; n < cap && uint32_t(n) < l.count; n++) out[n] = reinterpret_cast<const uint32_t*>(l.data)[n];
            reinterpret_cast<void(__fastcall*)(uint64_t)>(base + FREE)(l.data);
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_usable = -1;
        return -1;
    }
}
#endif

}  // namespace parts
