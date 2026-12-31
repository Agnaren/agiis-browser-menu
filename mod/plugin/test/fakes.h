// Test build only: the simulator's handling and radio calls do nothing and return 0, so these stand in and log.
#pragma once
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "main.h"
namespace fake {
inline float cap = 150.f, grip = 1.f;
inline uint32_t station = 0;
inline BOOL set(Vehicle v, uint32_t field, float value) {
    char s[96];
    (field == VH_HANDLING_GRIP ? grip : cap) = value;
    snprintf(s, sizeof s, "fake %s(%llu, %.2f)", field == VH_HANDLING_GRIP ? "grip" : "cap", static_cast<unsigned long long>(v.a), value);
    logLine(s);
    return TRUE;
}
inline BOOL get(Vehicle, uint32_t field, float* out) { *out = field == VH_HANDLING_GRIP ? grip : cap; return TRUE; }
inline BOOL tune(uint32_t s) {
    char l[64];
    snprintf(l, sizeof l, "fake tune(%u)", station = s);
    logLine(l);
    return TRUE;
}
inline BOOL exists(uint64_t) { return TRUE; }
inline BOOL spawn(uint64_t model, Vector3, float, Vehicle* out) {
    char l[64];
    snprintf(l, sizeof l, "fake spawn(%016llX)", model);
    logLine(l);
    *out = {};
    out->a = 77;
    return TRUE;
}
inline BOOL thing(const char* what, uint64_t model, Entity* out, uint64_t id) {
    char l[96];
    snprintf(l, sizeof l, "fake %s(%016llX)", what, model);
    logLine(l);
    *out = {};
    out->a = id;
    return TRUE;
}
inline BOOL person(uint64_t model, Vector3, float, Ped* out) { return thing("ped", model, out, 88); }
inline BOOL object(uint64_t model, Vector3, Object* out) { return thing("object", model, out, 99); }
inline BOOL weapon(Ped p, uint32_t key) {
    char l[64];
    snprintf(l, sizeof l, "fake weapon(%llu, %08X)", static_cast<unsigned long long>(p.a), key);
    logLine(l);
    return TRUE;
}
inline BOOL cash() { logLine("fake cash"); return TRUE; }
inline int world(int kind, Entity* out, int) {  // the player, their car, and one stranger
    out[0] = {}, out[1] = {}, out[2] = {};
    out[0].a = 7, out[1].a = 42, out[2].a = kind == VH_WORLD_PEDS ? 500 : 501;
    return 3;
}

// A pretend game image with the training records in it, laid out as the real one. CARLINK_FAKE holds words that change things.
inline bool word(const char* w) { static char s[200]; static const DWORD n = GetEnvironmentVariableA("CARLINK_FAKE", s, sizeof s); return n && strstr(s, w); }
struct LazyRank {
    int value=1,next=1,reads=0;
    int get(){if(reads && !--reads)value=next;return value;}
    bool set(int target){next=target;reads=word("stuck")?0:3;return true;}
};
inline LazyRank gym[2][6];
inline uint8_t* g_arena;
inline int32_t* record(int who) { return reinterpret_cast<int32_t*>(g_arena + 0x32008 + who * 0x1000); }
inline uintptr_t image() {
    static uint8_t* base;
    if (base) return reinterpret_cast<uintptr_t>(base);
    base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0xB000000, MEM_RESERVE, PAGE_READWRITE));
    for (size_t at : {0xABC4000, 0xABCE000, 0xA94B000}) VirtualAlloc(base + at, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    constexpr size_t SIZE = 0x240000;  // needs three frames of searching
    g_arena = static_cast<uint8_t*>(VirtualAlloc(nullptr, SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    const auto put = [](uint8_t* at, auto v) { memcpy(at, &v, sizeof v); };
    const auto addr = [](uint8_t* p) { return reinterpret_cast<uint64_t>(p); };
    put(base + 0xABCE178, addr(g_arena)); put(base + 0xABCE1B0, uint64_t(SIZE));
    const uint32_t key[] = {0x072B3FF4u, 0xD058819Fu}, scope[] = {0x25350E5Cu, 0xB3634B85u};
    const int maps = word("lazyGym") ? 0 : word("twice") ? 2 : 1;
    for (int m = 0; m < maps; m++) {
        uint8_t* map = g_arena + 0x200100 + m * 0x1000;
        put(map, addr(base + 0xABC4750)); put(map + 8, 2u); put(map + 12, 4u); put(map + 16, uint64_t(24));
        for (int w = 0; w < 2; w++) {
            uint8_t *owner = g_arena + 0x20000 + m * 0x8000 + w * 0x1000, *body = g_arena + 0x32000 + m * 0x8000 + w * 0x1000;
            put(map + 40 + w * 24 + 8, uint64_t(key[w])); put(map + 40 + w * 24 + 16, addr(owner));
            put(owner + 12, key[w]); put(owner + 16, uint32_t(w)); put(owner + 20, scope[w]); put(owner + 0x50, addr(body));
            const int32_t r[] = {int32_t(key[w]), 5, 1, 0, 0, 1, 40, 2, 2, 10, 1, 0, 7, 0};  // body 5 = strength 1, weight 1; cardio 2; focus 0
            memcpy(body + 8, r, sizeof r);
        }
    }
    uint8_t* bond = g_arena + 0x100000;
    put(bond + 0x188, 60); put(bond + 0x18C, 20); bond[0x191] = 1;
    put(base + 0x0A94B7A8, addr(bond));
    return reinterpret_cast<uintptr_t>(base);
}
inline int64_t purse[4] = {100, 0, -1, 7};
inline int64_t money(int which) { return purse[which]; }
inline BOOL pay(int which, int64_t n) {
    if (purse[which] < 0 || purse[which] + n < 0) return FALSE;
    purse[which] += n;
    return TRUE;
}
inline BOOL flow(VhFlow* f) {
    static int asked;
    *f = {TRUE, !word("mission"), FALSE, 3};
    return ++asked % 3 != 0 && !word("noflow");  // now and then the wrong script's frame
}
inline int nodes(uint32_t* out, int) { out[0] = 0xC52336CA; out[1] = 0x12345678; out[2] = 0x5C26B547; return 3; }
inline int story(const char* line, char* out, int room) {
    if (!strncmp(line, "finished", 8)) return snprintf(out, room, "runner 0x1234567890  state 0x1234567899  finished nodes 2\n92396B93 8584206E \n"), 1;
    if (!strcmp(line, "arm")) return snprintf(out, room, "armed: 0x0B8F732B"), 1;
    char s[120];
    snprintf(s, sizeof s, "fake flow(%s)", line);
    logLine(s);
    snprintf(out, room, "done");
    return 1;
}
inline int g_saves;
inline const char* g_said = "";
inline int saveState() { return g_saves == 1 ? (g_saves = 0, 1) : g_saves; }
inline int saveInfo(char* o, int room) { return snprintf(o, room, "C:\\saves\n\n%s\n", g_said); }
inline int saveList(char* o, int room) { return snprintf(o, room, "{\"id\": \"b7\", \"before\": false, \"time\": \"20261228-235959\", \"runner\": \"x\", \"bytes\": 5, \"saves\": [\"a\"]}\n{\"id\": \"b6\", \"before\": false, \"time\": \"20261227-080910\", \"runner\": \"x\", \"bytes\": 5, \"saves\": []}\n"); }
inline int saveBackup() { logLine("fake backup"); g_saves = 1; g_said = word("nosave") ? "no copy made, ViceHook.log says why" : "a new copy is made"; return 1; }
inline int saveRestore(const char* id) { char s[40]; snprintf(s, sizeof s, "fake restore(%s)", id); logLine(s); g_saves = 2; return 1; }
inline int saveCancel() { logLine("fake cancel"); g_saves = 0; return 1; }
inline void* saves(const char* n) {
    const struct { const char* name; void* f; } all[] = {{"savesState", reinterpret_cast<void*>(saveState)}, {"savesInfo", reinterpret_cast<void*>(saveInfo)}, {"savesList", reinterpret_cast<void*>(saveList)},
        {"savesBackup", reinterpret_cast<void*>(saveBackup)}, {"savesRestore", reinterpret_cast<void*>(saveRestore)}, {"savesCancel", reinterpret_cast<void*>(saveCancel)}};
    for (const auto& a : all) if (!strcmp(a.name, n)) return a.f;
    return nullptr;
}
}  // namespace fake
#define spawnPed fake::person
#define spawnObject fake::object
#define giveWeapon fake::weapon
#define addStoryCash fake::cash
#define worldGetAll fake::world
#define spawnVehicle fake::spawn
#define vehicleHandlingSet fake::set
#define vehicleHandlingGet fake::get
#define radioStationTune fake::tune
#define radioStationNow() fake::station
#define nativeExists fake::exists
#define moneyGet fake::money
#define moneyAdd fake::pay
#define getFlowState fake::flow
#define getFlowActiveNodes fake::nodes
#define flowRun fake::story
#define gameStoryKnown() true
