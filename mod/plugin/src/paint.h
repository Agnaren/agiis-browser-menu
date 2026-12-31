// Paint. GTA VI has no "set colour": a paint is a part from the game's list, fitted into the car's paint slot.
// Adapted from Kerosene (vehmods.cpp and vehcustom.cpp: ACDevkit, Marek-Codex; offsets from letilav0/VISE). Both MIT,
// see THIRD-PARTY.txt. The list is found at fixed places in game build 1.0.2.1 only. The build and the code that uses
// the list are compared first, and a wrong read is caught, so another build means no paint, not a crash.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include "natives.h"

namespace paint {

constexpr uint64_t ID_SLOT_ITEM = 0x5F92584040AFFA8Bull;  // (vehicle, slot) -> item
constexpr uint64_t ID_FIT = 0xF8D9720AB9633C40ull;        // (vehicle, item, 0)
constexpr uint64_t ID_REMOVE = 0xBAF45734DD937C4Eull;     // (vehicle, item)
constexpr uint64_t ID_ITEM_SLOT = 0xAC7E989CA0303B7Aull;  // (item) -> slot
constexpr uint64_t ID_ITEM_RGB = 0xCC9674C536710C5Cull;   // (item, int*, int*, int*) -> bool
constexpr uint32_t PRIMARY = 0xFDB508CBu, SECONDARY = 0x96853611u;
constexpr uint32_t BUILD = 1794606036;
constexpr uint32_t DATABASE_RVA = 0x0AB83EC0, CATALOG_RVA = 0x0AB83EB8, CHECK_RVA = 0x0381673A;
constexpr uint8_t CHECK[] = {0x4C, 0x8B, 0x25, 0x77, 0xD7, 0x36, 0x07, 0x4C, 0x8B, 0x2D, 0x78, 0xD7, 0x36, 0x07};
constexpr int CAP = 65536, PER_FRAME = 150;

struct Item { uint32_t hash; uint8_t r, g, b; bool second; };
inline uint32_t g_hashes[CAP];
inline Item g_items[CAP];
inline int g_found = -1, g_read = 0, g_count = 0;  // -1: the list is not read yet

inline bool natives() {
    for (uint64_t id : {ID_SLOT_ITEM, ID_FIT, ID_REMOVE, ID_ITEM_SLOT, ID_ITEM_RGB}) if (!nativeExists(id)) return false;
    return true;
}

// Where the game is. Not GetModuleHandle(nullptr): under VODKA that is vodka.exe, and the game is a module it loads.
inline uint64_t gameBase() { return reinterpret_cast<uint64_t>(getGameBase()); }

inline bool pointerLike(uint64_t p) { return p > 0x10000 && p < 0x7FFFFFFFFFFFull; }

// The items whose slot is the main or the second paint, or -1. No C++ objects here: __try can't unwind them.
inline int readHashes(uint32_t* out, int cap) {
    __try {
        const uint64_t base = gameBase();
        if (!base) return -1;
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->FileHeader.TimeDateStamp != BUILD || nt->OptionalHeader.SizeOfImage < DATABASE_RVA + 8) return -1;
        if (memcmp(reinterpret_cast<const void*>(base + CHECK_RVA), CHECK, sizeof CHECK)) return -1;
        const uint64_t catalog = *reinterpret_cast<const uint64_t*>(base + CATALOG_RVA), db = *reinterpret_cast<const uint64_t*>(base + DATABASE_RVA);
        if (!pointerLike(catalog) || !pointerLike(db)) return -1;
        const uint32_t count = *reinterpret_cast<const uint32_t*>(catalog + 0x14);
        const uint64_t offsets = *reinterpret_cast<const uint64_t*>(catalog + 0x18);
        if (!count || count > 262144 || !pointerLike(offsets)) return -1;
        int n = 0;
        for (uint32_t i = 0; i < count && n < cap; i++) {
            const uint32_t off = reinterpret_cast<const uint32_t*>(offsets)[i];
            if (!off) continue;
            const auto* e = reinterpret_cast<const uint8_t*>(db + off);
            if (e[0x19] != 1) continue;  // not a vehicle part
            const uint32_t hash = *reinterpret_cast<const uint32_t*>(e + 0x20);
            const uint64_t meta = *reinterpret_cast<const uint64_t*>(e + 0x10);
            if (hash && pointerLike(meta) && (*reinterpret_cast<const uint32_t*>(meta + 0x0C) == PRIMARY || *reinterpret_cast<const uint32_t*>(meta + 0x0C) == SECONDARY)) out[n++] = hash;
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

inline bool colour(uint32_t item, Item* out) {
    alignas(16) int32_t r[4] = {}, g[4] = {}, b[4] = {};
    if (!(vh::invoke<uint64_t>(ID_ITEM_RGB, uint64_t(item), static_cast<void*>(r), static_cast<void*>(g), static_cast<void*>(b)) & 0xFF)) return false;
    const auto byte = [](int32_t v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); };
    *out = {item, byte(r[0]), byte(g[0]), byte(b[0]), false};
    return true;
}

// Call once a frame until it says ready: the list has thousands of paints, and reading them at once would stutter.
enum Progress { WORKING, READY, UNAVAILABLE };
inline Progress load() {
    if (g_found < 0) {
        if (g_read || !natives()) return UNAVAILABLE;
        g_found = readHashes(g_hashes, CAP);
        if (g_found < 0) { g_read = 1; return UNAVAILABLE; }  // tried once, not again
    }
    for (int i = 0; i < PER_FRAME && g_read < g_found; i++, g_read++) {
        const uint32_t h = g_hashes[g_read];
        Item item;
        const uint32_t slot = vh::invoke<uint32_t>(ID_ITEM_SLOT, uint64_t(h));
        if ((slot == PRIMARY || slot == SECONDARY) && colour(h, &item)) item.second = slot == SECONDARY, g_items[g_count++] = item;
    }
    if (g_read < g_found) return WORKING;
    return g_count ? READY : UNAVAILABLE;
}

// The part in a paint slot. 0: none, or the game can't say (it then hands the slot back).
inline uint32_t fitted(Vehicle v, uint32_t slot) {
    const uint32_t item = vh::invoke<uint32_t>(ID_SLOT_ITEM, v, uint64_t(slot));
    return item == slot ? 0 : item;
}

inline int32_t current(Vehicle v, uint32_t slot) {
    Item c;
    const uint32_t item = natives() ? fitted(v, slot) : 0;
    return item && colour(item, &c) ? c.r << 16 | c.g << 8 | c.b : -1;
}

// The closest paint the game has, fitted as its mod shop does it: the old one off, the new one on.
inline bool apply(Vehicle v, int32_t rgb, uint32_t slot) {
    const Item* best = nullptr;
    int bestDistance = 0;
    for (int i = 0; i < g_count; i++) {
        if (g_items[i].second != (slot == SECONDARY)) continue;
        const int r = g_items[i].r - (rgb >> 16 & 255), g = g_items[i].g - (rgb >> 8 & 255), b = g_items[i].b - (rgb & 255);
        const int d = r * r + g * g + b * b;
        if (!best || d < bestDistance) best = &g_items[i], bestDistance = d;
    }
    if (!best) return false;
    const uint32_t old = fitted(v, slot);
    if (old == best->hash) return true;
    if (old) vh::invoke<void>(ID_REMOVE, v, uint64_t(old));
    vh::invoke<void>(ID_FIT, v, uint64_t(best->hash), uint64_t(0));
    return true;
}

}  // namespace paint
