// CarLink: the shared memory between CarLink.asi (in the game) and CarLink.exe (serves the phone).
// Both sides include this file. Change a field: raise VERSION.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include "features.h"

namespace carlink {

constexpr uint32_t MAGIC = 0x4B4E4C43;  // "CLNK"
constexpr uint32_t VERSION = 9;
constexpr wchar_t MAPPING_NAME[] = L"Local\\CarLink.v1", TEST_MAPPING_NAME[] = L"Local\\CarLink.v1.test";  // tests can run beside the game
// Two test runs side by side each set their own CARLINK_PART.
inline std::wstring testMapping() {
    wchar_t part[16]{};
    const DWORD n = GetEnvironmentVariableW(L"CARLINK_PART", part, 16);
    return TEST_MAPPING_NAME + std::wstring(part, n < 16 ? n : 0);
}
constexpr uint32_t QUEUE = 64;        // a power of two
constexpr uint32_t MAX_STATIONS = 40;
constexpr uint32_t RADIO_ON=MAX_STATIONS+1, RADIO_TUNE=MAX_STATIONS+2;
constexpr uint32_t MAX_SLOTS = 200, MAX_PARTS = 40000;  // of one car
constexpr uint32_t MAX_FITTED = 256, MAX_NEAR = 12;
constexpr uint64_t ALIVE_MS = 5000;   // a side whose heartbeat is older than this is gone

// Values are part of the format: add at the end, never renumber.
enum Op : uint32_t {
    OP_NONE,
    // index = part, value = 0 or 1
    OP_DOOR,      // 0 front left, 1 front right, 2 rear left, 3 rear right, 4 hood, 5 trunk; 1 opens
    OP_WINDOW,    // 0 to 3, same order; 1 = down
    // value = 0 or 1
    OP_LOCK, OP_ENGINE, OP_LIGHTS, OP_HIGHBEAM, OP_INTERIOR, OP_SHOW, OP_AUTO_LOCK, OP_KEEP_ENGINE, OP_AUTO_LIGHTS, OP_CHEATS,
    // value = a number
    OP_SIGNAL,    // Signal
    OP_RADIO,     // value = station. Pocket uses RADIO_ON or RADIO_TUNE as index.
    OP_PAINT,     // 0xRRGGBB; index 0 = main colour, 1 = second colour
    OP_LIMIT,     // km/h, 0 = off, to 200
    // no value
    OP_REPAIR, OP_CLEAN, OP_FIND,
    // Cheats: the mod refuses these while cheats are off
    OP_GOD, OP_AUTO_REPAIR, OP_INVISIBLE, OP_NO_POLICE, OP_AUTODRIVE,  // 0 or 1
    OP_POWER,     // 1 to 10
    OP_GRIP,      // 50 to 200, percent
    OP_BOOST, OP_JUMP, OP_FLIP, OP_STOP, OP_BRING, OP_EXPLODE, OP_CLEAR_WANTED, OP_CHEATS_RESET,
    // Customizing, not a cheat. index = a part's or a slot's number; the mod only takes the ones it listed for this car.
    OP_PARTS,       // read the list
    OP_PART,        // put a part on
    OP_PART_STOCK,  // a slot back to what it had
    OP_PARTS_STOCK, // everything back to what it had
    OP_LOOK,        // puts Shared::look on the car
    OP_SPAWN,       // a new car from Shared::look, in front of the player. A cheat
    OP_TAKE,        // index = a car number from State::around: control that one, from outside
    OP_DO,          // index = a Feature, value = its value. All cheats
    // The vehicle, not cheats. value = 0 or 1
    OP_ROOF,        // 1 = down (open)
    OP_GEAR,        // 1 = down
    OP_ANCHOR,
    OP_SIREN,       // 0 off, 1 lights only, 2 lights and sound
    // Stats, money, weapons and the story. They stay in the player's save. Cheats, except the save copies and reading
    OP_STAT,        // index = person * 16 + Stat (0 Jason, 1 Lucia), value = its value
    OP_STAT_BACK,   // index = person: as it was before the first change
    OP_BOND,        // 0 to 100
    OP_MONEY,       // index = 0 wallet, 1 stash, 2 checking; value = dollars to add, below 0 to take from the wallet
    OP_GIVE,        // index = a weapon's place in story_list.h
    OP_STORY,       // read the story and the save copies
    OP_MISSION,     // index = a mission's place in story_list.h, value = MissionDo
    OP_ARM_CLEAR,   // forget the missions that would be skipped later
    OP_SAVE_COPY,
    OP_SAVE_RESTORE,  // index = its date, value = its time, as in State::copies. Put back when the game starts next
    OP_SAVE_CANCEL,
    OP_COUNT
};
enum Stat : uint32_t { STAT_STRENGTH, STAT_CARDIO, STAT_FOCUS, STAT_WEIGHT, STAT_HEALTH, STAT_STAMINA, STAT_MUSCLE, STAT_CRIME, STAT_LOST, STATS };
enum MissionDo : uint32_t { SKIP_NOW, SKIP_LATER, JUMP };  // later: as soon as it is on offer
enum StoryState : uint32_t { STORY_NONE, STORY_FREE, STORY_MISSION, STORY_JUMPING, STORY_UNKNOWN };  // not read yet; can be changed; not during a mission or a jump; another game version
constexpr uint32_t MISSIONS = 266, GUNS = 116, MAX_COPIES = 8;
constexpr uint32_t NO_REAR_DOORS = 1u << 8;
constexpr uint32_t FIRST_CHEAT = OP_GOD, LAST_CHEAT = OP_CHEATS_RESET;

enum VehicleKind : uint32_t { KIND_CAR, KIND_BIKE, KIND_BICYCLE, KIND_QUAD, KIND_PLANE, KIND_HELI, KIND_BOAT, KIND_JETSKI, KIND_TRAIN, KINDS };
enum Part : uint32_t { PART_NONE, PART_UP, PART_DOWN, PART_MOVING };  // a folding roof, a landing gear
enum Signal : uint32_t { SIGNAL_OFF, SIGNAL_LEFT, SIGNAL_RIGHT, SIGNAL_HAZARD };
enum Status : uint32_t { DONE, REFUSED, INVALID };  // refused: not now. invalid: never

struct Command { uint32_t id, op, index; float value; };
struct Result { uint32_t id, status; };

struct Person { int32_t stat[STATS]; uint32_t changed; };  // -1 = not known; levels count from 0
struct SaveCopy { uint32_t date, time; };  // 20261228, 235959

struct State {
    int32_t radioPower,radioVehicle; // 0 unknown, 1 off, 2 on. Last sampled car.
    int32_t live,hour,minute,wind,weather,zone,hp,heading,bank,pitch;
    uint32_t submerged,broken;
    uint64_t sampledMs; // game-side sample time for trip measurements
    uint32_t hasCar, inside, cheats;
    float speed;            // km/h, below 0 = reversing
    float health;           // engine, 0 to 100
    uint32_t doors, windows;  // bit n = part n open / down; doors also NO_REAR_DOORS
    uint32_t lock, engine, signal, lights, highbeam, interior, show;
    uint32_t autoLock, keepEngine, autoLights;
    int32_t radio;          // index into stations, -1 = none of them
    uint32_t stationCount, stations[MAX_STATIONS];
    int32_t paint;          // 0xRRGGBB, -1 = not known
    uint32_t limit;         // km/h, 0 = off
    uint32_t wanted;        // stars
    uint32_t god, autoRepair, invisible, noPolice, autodrive, power, grip;
    uint32_t modelLow, modelHigh;
    int32_t paint2;         // the second colour, as paint
    uint32_t car;           // another number for every car the player gets into
    uint32_t garage;        // raised when the part list below changed
    uint32_t lead;          // who is played: 1 Jason, 2 Lucia, 0 = can't tell
    uint32_t around[MAX_NEAR];  // cars the player used that are still in the world, by State::car number; 0 = none
    uint32_t kind;          // VehicleKind
    uint32_t doorCount;     // as the game counts: hood and trunk too
    uint32_t roof, gear;    // Part
    uint32_t siren, hasSiren, anchor;
    float height;           // of something that flies, metres above the ground
    int32_t fuel;           // percent, -1 = not known
    int32_t fx[64];         // the settings in features.h
    Person people[2];
    int32_t bond, money[4]; // money: wallet, stash, checking, savings. -1 = not known
    uint32_t guns[(GUNS + 31) / 32];  // bit n = the player has weapon n
    uint32_t story;         // StoryState
    uint32_t offered[(MISSIONS + 31) / 32], finished[(MISSIONS + 31) / 32], armed[(MISSIONS + 31) / 32];
    int32_t saveState;      // as ViceHook's savesState: -1 can't, 0 nothing, 1 busy, 2 a copy is put back at the next start
    uint32_t copied;        // a copy of the saves was made in this session
    uint32_t copyCount;
    SaveCopy copies[MAX_COPIES];  // the newest first
};

// The parts of the car the player is in, read when the phone asks (OP_PARTS).
struct PartSlot { uint32_t slot, now, first, count; };  // now: the part that is on, 0 = none; first and count: in Garage::parts
struct Garage {
    uint32_t car, count;    // State::car; the slots
    PartSlot slots[MAX_SLOTS];
    uint32_t parts[MAX_PARTS];
    uint32_t fittedCount, fitted[MAX_FITTED];  // all that is on the car. There as soon as the player gets in, before the list is read
};
// A saved car, written by the bridge before OP_LOOK or OP_SPAWN. It can come from a stranger: the mod checks every part.
struct Look { uint32_t modelLow, modelHigh, count, parts[MAX_FITTED]; };

// Each queue has one writer and one reader. The writer fills the slot, then raises head. The reader copies, then raises tail.
struct Shared {
    std::atomic<uint32_t> magic, version;
    std::atomic<uint64_t> modAlive, bridgeAlive;    // GetTickCount64 of the last sign of life, 0 = stopped
    std::atomic<uint32_t> phones;                   // connected phones, written by the bridge
    std::atomic<uint32_t> stateSeq;                 // odd while the mod writes the state
    std::atomic<uint32_t> commandHead, commandTail; // bridge writes head, mod writes tail
    std::atomic<uint32_t> resultHead, resultTail;   // mod writes head, bridge writes tail
    Command commands[QUEUE];
    Result results[QUEUE];
    State state;
    std::atomic<uint32_t> garageSeq;                // odd while the mod writes the part list
    Garage garage;
    std::atomic<uint32_t> modPid;                   // the game: still there but silent = paused or loading
    Look look;
    std::atomic<uint64_t> pocketAlive;
};
static_assert(std::atomic<uint32_t>::is_always_lock_free && std::atomic<uint64_t>::is_always_lock_free);
static_assert(sizeof(Command) == 16 && sizeof(Result) == 8 && sizeof(State) == 1008 && sizeof(Garage) == 164236 && sizeof(Look) == 1036 && sizeof(Shared) == 167880);

// The only check of a command's values: both sides call it.
inline bool valid(const Command& c) {
    const float v = c.value;
    if (!std::isfinite(v) || v != std::floor(v)) return false;
    const auto in = [v](float lo, float hi) { return v >= lo && v <= hi; };
    switch (c.op) {
    case OP_DOOR: return c.index < 6 && in(0, 1);
    case OP_WINDOW: return c.index < 4 && in(0, 1);
    case OP_LOCK: case OP_ENGINE: case OP_LIGHTS: case OP_HIGHBEAM: case OP_INTERIOR: case OP_SHOW: case OP_AUTO_LOCK:
    case OP_KEEP_ENGINE: case OP_AUTO_LIGHTS: case OP_CHEATS: case OP_GOD: case OP_AUTO_REPAIR: case OP_INVISIBLE:
    case OP_NO_POLICE: case OP_AUTODRIVE: case OP_ROOF: case OP_GEAR: case OP_ANCHOR: return in(0, 1);
    case OP_SIREN: return in(0, 2);
    case OP_SIGNAL: return in(SIGNAL_OFF, SIGNAL_HAZARD);
    case OP_RADIO: return c.index==RADIO_ON ? v==0 : in(0, MAX_STATIONS - 1);
    case OP_PAINT: return c.index < 2 && in(0, 0xFFFFFF);
    case OP_LIMIT: return in(0, 200);
    case OP_POWER: return in(1, 10);
    case OP_GRIP: return in(50, 200);
    case OP_REPAIR: case OP_CLEAN: case OP_FIND: case OP_BOOST: case OP_JUMP: case OP_FLIP: case OP_STOP: case OP_BRING:
    case OP_EXPLODE: case OP_CLEAR_WANTED: case OP_CHEATS_RESET:
    case OP_PARTS: case OP_PART: case OP_PART_STOCK: case OP_PARTS_STOCK: case OP_LOOK: case OP_SPAWN: case OP_TAKE: return true;
    case OP_STAT: {
        constexpr float LO[STATS] = {0, 0, 0, 0, 50, 50, 0, 0, 0}, HI[STATS] = {3, 3, 3, 3, 1000, 1000, 100, 3, 1};
        const uint32_t who = c.index >> 4, stat = c.index & 15;
        return who < 2 && stat < STATS && in(LO[stat], who && stat == STAT_STRENGTH ? 4.f : HI[stat]);
    }
    case OP_STAT_BACK: return c.index < 2;
    case OP_BOND: return in(0, 100);
    case OP_MONEY: return c.index < 3 && v != 0 && in(c.index ? 1.f : -10'000'000.f, 10'000'000);
    case OP_GIVE: return c.index < GUNS;
    case OP_MISSION: return c.index < MISSIONS && in(SKIP_NOW, JUMP);
    case OP_SAVE_RESTORE: return in(0, 235959);
    case OP_STORY: case OP_ARM_CLEAR: case OP_SAVE_COPY: case OP_SAVE_CANCEL: return true;
    case OP_DO: return c.index < FEATURES && in(float(FEATURE[c.index].lo), float(FEATURE[c.index].hi));
    default: return false;
    }
}

}  // namespace carlink
