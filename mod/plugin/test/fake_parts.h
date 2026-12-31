// Test builds only: a car with a handful of real parts, since the simulator has no game to ask. One part never goes on.
#pragma once
#include <vector>
#include <string>
namespace parts {
constexpr uint32_t STUBBORN = 0x4B401EC4u;  // in the Spoiler slot
struct FakeSlot { uint32_t slot; std::vector<uint32_t> items; };
inline const std::vector<FakeSlot>& fakeSlots() {
    static const std::vector<FakeSlot> s = {
#include "fake_parts.inc"
        {0x8CB81681, {0x0174842D, 0x146A4E31, STUBBORN}}, {0x40404040, {0x50505050}},  // a slot nobody knows
        {0x975AC445, {0x60606060}}, {0xFDB508CB, {0x70707070}}, {0x90C4FF07, {}}};
    return s;
}
inline std::vector<uint32_t> g_on = {0x70707070, 0x0174842D, 0x11111111};  // paint, a spoiler, a part without a slot
inline uint32_t fakeSlotOf(uint32_t item) {
    for (const auto& s : fakeSlots()) for (const uint32_t i : s.items) if (i == item) return s.slot;
    for (const uint32_t i : ARMOUR_PARTS) if (i == item) return ARMOUR;
    for (const uint32_t i : RIM_STYLES) if (i == item) return RIMS;
    return 0;
}
inline int list(Vehicle, uint32_t slot, uint32_t* out, int cap) {
    int n = 0;
    if (!slot) { for (const auto& s : fakeSlots()) if (n < cap) out[n++] = s.slot; return n; }
    for (const auto& s : fakeSlots()) if (s.slot == slot) for (const uint32_t i : s.items) if (n < cap) out[n++] = i;
    return n;
}
inline void say(const char* what, uint32_t item) { char s[64]; snprintf(s, sizeof s, "fake %s(%08X)", what, item); logLine(s); }
inline int fakeAll(Vehicle, uint32_t* out, int cap) { int n = 0; for (const uint32_t i : g_on) if (n < cap) out[n++] = i; return n; }
inline BOOL fakeRemove(Vehicle, uint32_t item) { say("remove", item); return std::erase(g_on, item) > 0; }
inline BOOL fakeAdd(Vehicle, uint32_t item) {
    say("add", item);
    if (item == STUBBORN) return TRUE;
    if (const uint32_t s = fakeSlotOf(item)) std::erase_if(g_on, [&](uint32_t i) { return fakeSlotOf(i) == s; });
    g_on.push_back(item);
    return TRUE;
}
inline int fakeFits(Vehicle, uint32_t item) { return item % 16 != 5; }
}  // namespace parts
#define slotOf fakeSlotOf
#define getVehicleParts parts::fakeAll
#define addVehiclePart parts::fakeAdd
#define removeVehiclePart parts::fakeRemove
#define vehicleModFits parts::fakeFits
