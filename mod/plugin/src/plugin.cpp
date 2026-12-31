// CarLink: runs the phone's commands on the player's car and reports its state.
//
// One script fiber does everything: no threads, no sockets, no keys. Commands come in and the state goes out through
// shared memory (shared/protocol.h); CarLink.exe is on the other side. Each door, light and engine call was tried in the game.
// Every lasting effect is undone when its switch goes off, when the car changes and on a reload.
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include "natives.h"
#if defined(CARLINK_TEST) || defined(CARLINK_FAKES)
#include "../test/fakes.h"
#endif
#include "link.h"
#include "paint.h"

using namespace carlink;
#include "../../../shared/kinds.h"
#include "garage.h"

namespace {

constexpr uint64_t ID_HAZARD = 0x88638E3B8C6873BAull;
// Names from ViceHook's newer list, worked out from the game's code: not yet seen working in the game.
constexpr uint64_t ID_ROOF_STATE = 0xB0FD0B996326BA85ull, ID_ROOF_DOWN = 0x2B04D92D74EB602Dull, ID_ROOF_UP = 0x7B979FB614C5499Eull, ID_GEAR = 0xEA900015AEBAFFA7ull;
constexpr int DOORS = 6, WINDOWS = 4, COMMANDS_A_FRAME = 8;
// Our door order to the game's, which counts the left side first: seen in game 2026-12-28, on a two-door car 1 did nothing and 2
// was the right door. The windows were tested one by one in our order.
constexpr int GAME_DOOR[DOORS] = {0, 2, 1, 3, 4, 5};

HMODULE g_module;
Link g_link;
State g_s;         // what the phone sees
char g_settings[MAX_PATH];

#ifdef CARLINK_TEST  // the simulator can't change its answers during a run, so the test build does
uint64_t g_ticks;
bool g_testOut, g_testGone, g_testOther;
uint64_t now() { return 1000 + g_ticks * 33; }
#else
uint64_t now() { return GetTickCount64(); }
#endif

void log(const char* what, const char* detail = "", uint32_t id = 0) {
    char s[256];
    snprintf(s, sizeof s, "[ViceLink] %s%s", what, detail);
    logLine(s);
    if(id)menu_trace::write("[%s] id=%u %s%s",menu_trace::origin(id),id,what,detail);
    else menu_trace::write("%s",s);
}
Vector3 vec(float x, float y, float z) { Vector3 v; v.x = x; v.y = y; v.z = z; return v; }
Ped me() { return PLAYER::PLAYER_PED_ID(); }
bool same(const Entity& a, const Entity& b) { return a.a == b.a && a.b == b.b; }
bool exists(const Entity& e) {
#ifdef CARLINK_TEST
    if (g_testGone) return false;
#endif
    return e.valid() && ENTITY::DOES_ENTITY_EXIST(e);
}
// The car the player is in, or none. The game still names the last one after they got out, so ask both.
Vehicle carAround(const Ped& p) {
    if (!p.valid() || !PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return {};
    Vehicle v = PED::GET_VEHICLE_PED_IS_USING(p, FALSE);
#ifdef CARLINK_TEST
    if (g_testOut) return {};
    if (g_testOther) v.a++;
#endif
    return exists(v) ? v : Vehicle{};
}

// ---- The car, and what CarLink holds on it ----
Vehicle g_car;
bool g_doorOpened[DOORS], g_doorSeen[DOORS];  // told to open; its angle has moved since
bool g_engineHeldOff;
bool g_weLocked;
float g_ownCap, g_ownGrip;                    // the car's own values while ours are on, 0 = ours are not on
bool g_guarded, g_powered;
float g_body;                                 // body health after the last repair, for auto repair
uint64_t g_flashUntil, g_leftAt, g_slowAt;
int g_settleFrame = -1;                       // a car being brought: frames since the move
bool g_tuned, g_policeOff;
bool g_convertible, g_anchored;
struct { bool on; uint32_t id; int32_t rgb; bool second; } g_painting;
struct Known { Vehicle v; uint32_t number; };
std::vector<Known> g_known;                   // cars the player used, the newest last
std::vector<Command> g_later;                 // customizing waits here while another part goes on
uint32_t g_lastNumber;
uint64_t g_readAt, g_fittedAt;                // when to read the part list by ourselves, and what is on after new paint
struct { uint32_t id; uint64_t model, until, dressAt; Look look; bool made; } g_spawn;  // id 0 = none

bool manualBeams=false;
uint64_t signalCheck=0, lightGrace=0;
void signals(uint32_t s) {
    const bool hazard=s==SIGNAL_HAZARD;
    // A hazard request must not be followed by two "indicator off" writes.
    if(!hazard && nativeExists(ID_HAZARD))vh::invoke<void>(ID_HAZARD,g_car,FALSE);
    VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(g_car, TRUE, hazard||s==SIGNAL_LEFT);
    VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(g_car, FALSE, hazard||s==SIGNAL_RIGHT);
    if(hazard && nativeExists(ID_HAZARD))vh::invoke<void>(ID_HAZARD,g_car,TRUE);
    signalCheck=now()+950;
}
void headlights(bool on, bool high) {
    // Set the low-beam override last so dropping full beam cannot undo it.
    if(!on || !high) VEHICLE::SET_VEHICLE_FULLBEAM(g_car,FALSE);
    VEHICLE::SET_VEHICLE_LIGHTS(g_car,on?2:(manualBeams?1:0));
    if(on && high) VEHICLE::SET_VEHICLE_FULLBEAM(g_car,TRUE);
}
void showLights() {  // back to what the switches say, after a flash or the light show
    headlights(g_s.lights, g_s.highbeam);
    signals(g_s.signal);
}
void engine(bool on) { VEHICLE::SET_VEHICLE_ENGINE_ON(g_car, on, TRUE, FALSE); }

// Only the one value goes back: vehicleHandlingReset would also wipe another mod's tuning.
bool setCap(uint32_t kmh) {
    if (!kmh) {
        if (g_ownCap > 0) vehicleHandlingSet(g_car, VH_HANDLING_SPEED_CAP, g_ownCap);
        g_ownCap = 0;
        return true;
    }
    if (g_ownCap <= 0 && (!vehicleHandlingGet(g_car, VH_HANDLING_SPEED_CAP, &g_ownCap) || g_ownCap <= 0)) return g_ownCap = 0, false;
    if (vehicleHandlingSet(g_car, VH_HANDLING_SPEED_CAP, kmh / 3.6f)) return true;
    return g_ownCap = 0, false;
}
bool setGrip(uint32_t percent) {
    if (percent == 100) {
        if (g_ownGrip > 0) vehicleHandlingSet(g_car, VH_HANDLING_GRIP, g_ownGrip);
        g_ownGrip = 0;
        return true;
    }
    if (g_ownGrip <= 0 && (!vehicleHandlingGet(g_car, VH_HANDLING_GRIP, &g_ownGrip) || g_ownGrip <= 0)) return g_ownGrip = 0, false;
    if (vehicleHandlingSet(g_car, VH_HANDLING_GRIP, g_ownGrip * percent / 100.f)) return true;
    return setGrip(100), false;
}
void setPower(uint32_t times) {  // the game adds the value to 1
    if (times > 1 || g_powered) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(g_car, float(times) - 1.f);
    g_powered = times > 1;
}
void guard(bool on) {  // as Kerosene's Indestructible
    if (!on && !g_guarded) return;
    g_guarded = on;
    ENTITY::SET_ENTITY_INVINCIBLE(g_car, on);
    VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(g_car, !on);
    VEHICLE::SET_VEHICLE_CAN_BREAK(g_car, !on);
    VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(g_car, !on);
}
void repair() {
    VEHICLE::SET_VEHICLE_FIXED(g_car);
    g_body = VEHICLE::GET_VEHICLE_BODY_HEALTH(g_car);
}
void policeIgnore(bool on) {
    if (on || g_policeOff) PLAYER::SET_POLICE_IGNORE_PLAYER(me(), on);
    g_policeOff = on;
}
void stopDriving() {
    if (g_s.autodrive && g_s.inside) TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE);
    g_s.autodrive = 0;
}
void wake() {  // a moved car's physics sleep, and it hangs in the air
    ENTITY::FREEZE_ENTITY_POSITION(g_car, FALSE);
    PHYSICS::ACTIVATE_PHYSICS(g_car);
    ENTITY::SET_ENTITY_VELOCITY(g_car, vec(0.f, 0.f, -1.f));
}

void playerOff();
void leaveCarFx();
void cheatsOff() {
    playerOff();
    stopDriving();
    policeIgnore(false);
    if (exists(g_car)) {
        guard(false);
        setPower(1);
        setGrip(100);
        if (g_s.invisible) ENTITY::SET_ENTITY_VISIBLE(g_car, TRUE);
    }
    g_s.god = g_s.autoRepair = g_s.invisible = g_s.noPolice = 0;
    g_s.power = 1;
    g_s.grip = 100;
}

// Everything that would stay on the car. Waits for nothing: also used by the unload handler.
void releaseCar() {
    leaveCarFx();
    if (exists(g_car)) {
        if (g_anchored) VEHICLE::SET_BOAT_ANCHOR(g_car, FALSE);
        if (g_s.siren == 1) VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(g_car, FALSE);
        if (g_engineHeldOff && g_s.inside) engine(true);
        if(g_s.signal || g_s.show || g_flashUntil)signals(SIGNAL_OFF);
        if(manualBeams || g_s.lights || g_s.highbeam || g_s.show || g_flashUntil){
            manualBeams=false;
            headlights(false,false); // release override, including forced off
        }
        if (g_s.interior) VEHICLE::SET_VEHICLE_INTERIORLIGHT(g_car, FALSE);
        if (g_s.keepEngine) VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(g_car, FALSE);
        if (g_s.invisible) ENTITY::SET_ENTITY_VISIBLE(g_car, TRUE);
        if (g_weLocked) VEHICLE::SET_VEHICLE_DOORS_LOCKED(g_car, 1);  // the phone can't reach this car any more
        setCap(0);
        guard(false);
        setPower(1);
        setGrip(100);
    }
    g_ownCap = g_ownGrip = 0;
    g_anchored = false;
    g_guarded = g_powered = g_engineHeldOff = g_weLocked = false;
    g_flashUntil = g_leftAt = signalCheck = 0;
    manualBeams=false;
    g_settleFrame = -1;
    g_s.signal = g_s.lights = g_s.highbeam = g_s.interior = g_s.show = g_s.invisible = 0;
}

// ---- What kind of vehicle it is, and the parts only some have ----
uint64_t g_partLogAt, g_roofAt;
bool g_roofDown;
VehicleKind kindOf(uint64_t model) {
    for (const ModelKind& k : MODEL_KINDS) if (k.model == model) return k.kind;
    // Asked in this order: a bicycle is also a bike to the game.
    constexpr struct { uint64_t id; VehicleKind kind; } ASK[] = {{0xD7CA5AE9D45F5198ull, KIND_BICYCLE}, {0xDEDA33888CCE42E0ull, KIND_BIKE}, {0xEAFCEB0E8164EABFull, KIND_QUAD}, {0x535078529427C5E3ull, KIND_PLANE},
        {0x6241EB3F464A92E9ull, KIND_HELI}, {0xB9874E62FB539C94ull, KIND_JETSKI}, {0xA48BC4EA86630383ull, KIND_BOAT}, {0x3E120E8B03F73707ull, KIND_TRAIN}};
    for (const auto& a : ASK) if (nativeExists(a.id) && (vh::invoke<uint64_t>(a.id, model) & 0xFF)) return a.kind;
    return KIND_CAR;
}
bool flies() { return g_s.kind == KIND_PLANE || g_s.kind == KIND_HELI; }
int roofState() { return nativeExists(ID_ROOF_STATE) ? int(vh::invoke<uint32_t>(ID_ROOF_STATE, g_car)) : 2; }  // 0 or 5 up, 1 going down, 2 down or no such roof, 3 going up
// Slowly, as the game does it. A parked car can be asleep and never start: it is woken, and roofCheck() finishes the job.
void roofTo(bool down) {
    PHYSICS::ACTIVATE_PHYSICS(g_car);
    vh::invoke<void>(down ? ID_ROOF_DOWN : ID_ROOF_UP, g_car, FALSE);
    g_roofDown = down, g_roofAt = now() + 1500, g_partLogAt = now() + 5000;
}
void logParts(const char* when) {
    char s[180];
    snprintf(s, sizeof s, "%s: kind %u, convertible %d, roof %d, gear %d, doors %u, inside %u, engine %u, speed %.0f", when, g_s.kind, g_convertible, roofState(), flies() ? VEHICLE::GET_LANDING_GEAR_STATE(g_car) : -1, g_s.doorCount, unsigned(g_s.inside), unsigned(g_s.engine), double(ENTITY::GET_ENTITY_SPEED(g_car)) * 3.6);
    log(s);
}
void roofCheck() {
    if (!g_roofAt || now() < g_roofAt) return;
    g_roofAt = 0;
    const int r = roofState();
    if (r == 1 || r == 3 || (r == 2) == g_roofDown) return;
    logParts("the roof didn't start, so at once");
    vh::invoke<void>(g_roofDown ? ID_ROOF_DOWN : ID_ROOF_UP, g_car, TRUE);
}
void seeKind(uint64_t model) {
    g_s.kind = kindOf(model);
    g_s.doorCount = uint32_t(std::clamp(VEHICLE::GET_NUMBER_OF_VEHICLE_DOORS(g_car), 0, 20));
    g_s.hasSiren = 0;
    for (const uint64_t m : SIREN_MODELS) if (m == model) g_s.hasSiren = 1;
    g_convertible = g_s.kind == KIND_CAR && VEHICLE::IS_VEHICLE_A_CONVERTIBLE(g_car, FALSE);
    g_s.siren = g_s.anchor = 0;
    g_roofAt = 0;
    logParts("this vehicle");
}
void readParts() {
    g_s.roof = g_s.gear = PART_NONE;
    g_s.height = 0;
    if (g_s.kind == KIND_CAR) {
        const int r = roofState();
        if (g_convertible && nativeExists(ID_ROOF_STATE) && nativeExists(ID_ROOF_DOWN) && nativeExists(ID_ROOF_UP)) g_s.roof = r == 2 ? PART_DOWN : r == 1 || r == 3 ? PART_MOVING : PART_UP;
    } else if (flies()) {
        const int w = VEHICLE::GET_LANDING_GEAR_STATE(g_car);  // 0 down, 4 up, between them on the way, 5 broken
        if (w >= 0 && w <= 4 && nativeExists(ID_GEAR)) g_s.gear = w == 0 ? PART_DOWN : w == 4 ? PART_UP : PART_MOVING;
        const float h = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(g_car, FALSE);
        g_s.height = std::isfinite(h) && h > 0.f ? h : 0.f;
    }
    if (g_s.siren && !VEHICLE::IS_VEHICLE_SIREN_ON(g_car)) g_s.siren = 0;
    else if (!g_s.siren && VEHICLE::IS_VEHICLE_SIREN_ON(g_car)) g_s.siren = 2;
}
void readFuel() {
    alignas(16) float full[4] = {}, has[4] = {};
    if (nativeExists(0x9D3825FF88C2ACF0ull)) vh::invoke<void>(0x9D3825FF88C2ACF0ull, g_car, full, has);
    g_s.fuel = full[0] > 0.f && has[0] >= 0.f && has[0] <= full[0] * 1.01f ? int(has[0] / full[0] * 100.f + 0.5f) : -1;
}

void showGarage() { g_link.publishGarage(garage::g_list); g_s.garage++; }
void readPaint() {
    g_s.paint = paint::current(g_car, paint::PRIMARY);
    g_s.paint2 = paint::current(g_car, paint::SECONDARY);
}

bool isLead(uint32_t who, const Ped& p) {
    const Entity pers = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(who);
    return pers.valid() && same(PERSCHAR::_GET_PERSCHAR_PED_INDEX(pers), p);
}
uint64_t modelOf(const Vehicle& v) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); }  // GET_ENTITY_MODEL, all 64 bits
uint32_t numberOf(const Vehicle& v) {  // the same car keeps its number
    for (size_t i = 0; i < g_known.size(); i++) if (same(g_known[i].v, v)) {
        const Known k = g_known[i];
        g_known.erase(g_known.begin() + int(i));
        g_known.push_back(k);
        return k.number;
    }
    if (g_known.size() >= MAX_NEAR) g_known.erase(g_known.begin());
    g_known.push_back({v, ++g_lastNumber});
    return g_lastNumber;
}
void readNear() {
    std::erase_if(g_known, [](const Known& k) { return !exists(k.v); });
    for (uint32_t i = 0; i < MAX_NEAR; i++) g_s.around[i] = i < g_known.size() ? g_known[i].number : 0;
}
void dropLater() {
    for (const Command& c : g_later) g_link.answer(c.id, REFUSED);
    g_later.clear();
}

void takeCar(const Vehicle& v) {
    releaseCar();
    dropLater();
    if (g_painting.on) {  // that was for the other car
        g_link.answer(g_painting.id, REFUSED);
        g_painting.on = false;
    }
    if (garage::g_job.command) g_link.answer(garage::g_job.command, REFUSED);
    garage::forget(g_s.car = v.valid() ? numberOf(v) : ++g_lastNumber);
    g_readAt = g_fittedAt = 0;
    if (v.valid() && garage::see(v)) {  // saved at once: this is what "Back to original" means
        garage::Ids on;
        if (garage::all(v, &on)) garage::showFitted(on);
        g_readAt = now() + 1500;
    }
    readNear();
    g_car = v;
    memset(g_doorOpened, 0, sizeof g_doorOpened);
    memset(g_doorSeen, 0, sizeof g_doorSeen);
    g_s.windows = 0;
    g_s.engine = 1;
    g_s.paint = g_s.paint2 = -1;
    g_s.modelLow = g_s.modelHigh = 0;
    g_s.kind = KIND_CAR;
    g_s.roof = g_s.gear = g_s.siren = g_s.hasSiren = g_s.anchor = g_s.doorCount = 0;
    g_s.fuel = -1;
    if (!v.valid()) return showGarage();
    const uint64_t model = modelOf(v);
    g_s.modelLow = uint32_t(model);
    g_s.modelHigh = uint32_t(model >> 32);
    seeKind(model);
    showGarage();
    readPaint();
    g_body = VEHICLE::GET_VEHICLE_BODY_HEALTH(v);
    // These switches are about "my car", so they follow the player into the next one.
    if (g_s.limit && !setCap(g_s.limit)) g_s.limit = 0;
    if (g_s.grip != 100 && !setGrip(g_s.grip)) g_s.grip = 100;
    if (g_s.god) guard(true);
    if (g_s.keepEngine) VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(v, TRUE);
}

// These take the 64-bit key
constexpr uint64_t ID_REQUEST_MODEL = 0x9DB903CF05D701C5ull, ID_MODEL_LOADED = 0x622A2E49ED7C4747ull, ID_MODEL_DONE = 0xD742B065B5269106ull;
#include "fx.h"
#include "stats.h"
#include "story.h"
void playerOff() { fx::undoAll(); }
void leaveCarFx() { fx::leaveCar(); }

// ---- Settings on the PC ----
void saveSetting(const char* key, uint32_t v) {
    if (*g_settings) WritePrivateProfileStringA("CarLink", key, v ? "1" : "0", g_settings);
}
void loadSettings() {
    if (const DWORD n = GetModuleFileNameA(g_module, g_settings, MAX_PATH - 40); n && n < MAX_PATH - 40) {
        bool legacy=false;
        if (const char* base = strrchr(g_settings,'\\')) legacy = !_stricmp(base+1,"CarLink.asi");
        if (char* slash = strrchr(g_settings, '\\')) *slash = 0;
        strcat_s(g_settings, legacy ? "\\CarLink" : "\\AgiisBrowserMenu");
        CreateDirectoryA(g_settings, nullptr);
        strcat_s(g_settings, "\\settings.ini");
    } else {
        *g_settings = 0;
    }
    const auto read = [](const char* key) { return *g_settings ? GetPrivateProfileIntA("CarLink", key, 0, g_settings) == 1 : false; };
    g_s.cheats = read("cheats");
    g_s.autoLock = read("autoLock");
    g_s.keepEngine = read("keepEngine");
    g_s.autoLights = read("autoLights");
}

// ---- Commands ----
void readStations() {
    if (g_s.stationCount) return;
    const int n = AUDIO::GET_NUM_UNLOCKED_RADIO_STATIONS();
    for (int i = 0; i < n && g_s.stationCount < MAX_STATIONS; i++)
        if (const auto id = static_cast<uint32_t>(AUDIO::GET_RADIO_STATION_NAME(i))) g_s.stations[g_s.stationCount++] = id;
}

// Names from build 1.0.2.1 audio profile. ViceHook station selection persists
// even while muted. Read power independently, and never toggle a playing radio.
int radioPower(){
    if(!g_s.inside || !exists(g_car) || !nativeExists(0x2D6C7D8A73506B74ull))return 0;
    return (_UNNAMED::_0x2D6C7D8A73506B74(g_car,FALSE)&1)?2:1;
}
bool enableRadio(uint32_t id){
    if(!g_s.inside || !exists(g_car)){
        menu_trace::why(id,"enter a vehicle first");return false;
    }
    int before=radioPower();
    if(before==2)return true;
    if(!nativeExists(0x31B01D2DA84EFE7Bull)){
        menu_trace::why(id,"vehicle radio on unavailable");return false;
    }
    int result=_UNNAMED::_0x31B01D2DA84EFE7B(g_car,FALSE)&1;
    menu_trace::write("id=%u RADIO ON requested car=%u prior=%d native=%d",id,g_s.car,before,result);
    // The car may take a few frames to respond. Pocket waits for the readback.
    return true;
}
bool run(const Command& c) {
    const bool on = c.value == 1.f;
    const auto number = static_cast<uint32_t>(c.value);
    if (c.op >= FIRST_CHEAT && c.op <= LAST_CHEAT && !g_s.cheats) return false;

    switch (c.op) {  // the ones that need no car
    case OP_CHEATS:
        if (!on) cheatsOff();
        saveSetting("cheats", g_s.cheats = on);
        return true;
    case OP_AUTO_LOCK: saveSetting("autoLock", g_s.autoLock = on); return true;
    case OP_AUTO_LIGHTS: saveSetting("autoLights", g_s.autoLights = on); return true;
    case OP_KEEP_ENGINE:
        if (exists(g_car)) VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(g_car, on);
        saveSetting("keepEngine", g_s.keepEngine = on);
        return true;
    case OP_CHEATS_RESET: cheatsOff(); return true;
    case OP_CLEAR_WANTED: PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me()); return true;
    case OP_NO_POLICE: policeIgnore(on); g_s.noPolice = on; return true;
    default: break;
    }
    if (!exists(g_car)) { menu_trace::why(c.id,"no available vehicle"); return false; }
    const Vehicle v = g_car;

    switch (c.op) {
    case OP_DOOR:
        if((g_s.doors&NO_REAR_DOORS) && (c.index==2||c.index==3))return false;
        if (on) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, GAME_DOOR[c.index], FALSE, FALSE);
        else VEHICLE::SET_VEHICLE_DOOR_SHUT(v, GAME_DOOR[c.index], FALSE);
        g_doorOpened[c.index] = on;
        g_doorSeen[c.index] = false;
        return true;
    case OP_WINDOW:
        if((g_s.doors&NO_REAR_DOORS) && (c.index==2||c.index==3))return false;
        if (on) VEHICLE::ROLL_DOWN_WINDOW(v, c.index);
        else VEHICLE::ROLL_UP_WINDOW(v, c.index);
        g_s.windows = on ? g_s.windows | 1u << c.index : g_s.windows & ~(1u << c.index);
        return true;
    case OP_LOCK:
        VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, on ? 2 : 1);
        g_weLocked = on;
        return true;
    case OP_ENGINE:
        engine(on);
        g_engineHeldOff = !on;
        g_s.engine = on;
        if (!on) stopDriving();
        return true;
    case OP_SIGNAL:
        g_s.signal = number;
        if (!g_s.show && !g_flashUntil) signals(number);
        menu_trace::write("id=%u SIGNAL requested=%u left=%d right=%d hazardNative=%d",c.id,unsigned(number),int(number==1||number==3),int(number>=2),int(nativeExists(ID_HAZARD)));
        return true;
    case OP_LIGHTS:
        manualBeams=true;lightGrace=now()+1600;
        g_s.lights = on;
        if (!on) g_s.highbeam = 0;
        if (!g_s.show && !g_flashUntil) headlights(on,g_s.highbeam);
        menu_trace::write("id=%u LIGHTS requested mode=%d full=%u engine=%u show=%u (no readback)",c.id,on?2:1,g_s.highbeam,g_s.engine,g_s.show);
        return true;
    case OP_HIGHBEAM:
        manualBeams=true;lightGrace=now()+1600;
        g_s.highbeam = on;
        if (on) g_s.lights = 1;
        if (!g_s.show && !g_flashUntil) headlights(g_s.lights, on);
        return true;
    case OP_INTERIOR: VEHICLE::SET_VEHICLE_INTERIORLIGHT(v, on); g_s.interior = on; return true;
    case OP_SHOW:
        g_s.show = on;
        if (!on) showLights();
        return true;
    case OP_FIND: g_flashUntil = now() + 3000; return true;
    case OP_RADIO:
        if(c.index==RADIO_ON)return enableRadio(c.id);
        if(c.index==RADIO_TUNE){
            if(number>=g_s.stationCount){menu_trace::why(c.id,"invalid station");return false;}
            if(!enableRadio(c.id))return false;
        }
        // From outside too, as long as the game keeps a radio going for the player: the engine has to run for that.
        if (!g_s.inside && !g_s.engine) engine(true), g_s.engine = 1, g_engineHeldOff = false;
        if (number >= g_s.stationCount || !radioStationTune(g_s.stations[number])) {menu_trace::why(c.id,"station unavailable or tune failed");return false;}
        return g_tuned = true;
    case OP_LIMIT:
        if (!setCap(number)) {menu_trace::why(c.id,"speed limit unavailable");return false;}
        g_s.limit = number;
        return true;
    case OP_REPAIR: repair(); return true;
    case OP_ROOF:
        if (!g_s.roof || !nativeExists(ID_ROOF_DOWN) || !nativeExists(ID_ROOF_UP)) {menu_trace::why(c.id,"roof controls unavailable");return false;}
        logParts(on ? "roof down" : "roof up");
        return roofTo(on), true;
    case OP_GEAR:
        if (!g_s.gear) {menu_trace::why(c.id,"no landing gear");return false;}
        logParts(on ? "wheels down" : "wheels up");
        vh::invoke<void>(ID_GEAR, v, on ? 0 : 1);
        g_partLogAt = now() + 5000;
        return true;
    case OP_ANCHOR:
        if (g_s.kind != KIND_BOAT && g_s.kind != KIND_JETSKI) {menu_trace::why(c.id,"requires watercraft");return false;}
        VEHICLE::SET_BOAT_ANCHOR(v, on);
        VEHICLE::SET_BOAT_REMAINS_ANCHORED_WHILE_PLAYER_IS_DRIVER(v, on, FALSE);
        g_s.anchor = g_anchored = on;
        return true;
    case OP_SIREN:
        VEHICLE::_0x1B9107B9A2DDFF65(v, number > 0);
        VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(v, number == 1);
        g_s.siren = number;
        return !number || VEHICLE::IS_VEHICLE_SIREN_ON(v);
    case OP_CLEAN: VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f); return true;

    case OP_GOD:
        if (on) repair();
        guard(on);
        g_s.god = on;
        return true;
    case OP_AUTO_REPAIR:
        if (on) repair();
        g_s.autoRepair = on;
        return true;
    case OP_INVISIBLE: ENTITY::SET_ENTITY_VISIBLE(v, !on); g_s.invisible = on; return true;
    case OP_POWER: g_s.power = number; setPower(number); return true;
    case OP_GRIP:
        if (!setGrip(number)) {menu_trace::why(c.id,"grip unavailable");return false;}
        g_s.grip = number;
        return true;
    case OP_AUTODRIVE:
        if (!on) return stopDriving(), true;
        if (!g_s.inside || g_engineHeldOff || !HUD::IS_WAYPOINT_ACTIVE()) {menu_trace::why(c.id,!g_s.inside?"outside vehicle":g_engineHeldOff?"engine held off":"no waypoint");return false;}
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), v, MAP::_GET_WAYPOINT_COORDS(), 25.f, 0, 0, 0, 10.f, -1.f);  // as ViceMenu
        g_s.autodrive = 1;
        return true;
    case OP_BOOST: VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, ENTITY::GET_ENTITY_SPEED(v) + 12.f, FALSE); return true;
    case OP_STOP: VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, 0.f, FALSE); return true;
    case OP_JUMP: {
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(v);
        const float s = ENTITY::GET_ENTITY_SPEED(v);
        ENTITY::SET_ENTITY_VELOCITY(v, vec(f.x * s, f.y * s, 5.f));
        return true;
    }
    case OP_FLIP:
        ENTITY::SET_ENTITY_ROTATION(v, vec(0.f, 0.f, ENTITY::GET_ENTITY_ROTATION(v, 2).z), 2, TRUE);
        PHYSICS::ACTIVATE_PHYSICS(v);
        return true;
    case OP_BRING:
        if (g_s.inside) {menu_trace::why(c.id,"requires exiting vehicle");return false;}
        ENTITY::SET_ENTITY_COORDS(v, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 5.f, 0.3f)), FALSE, FALSE, FALSE, FALSE, -1.f);
        wake();
        g_settleFrame = 0;
        return true;
    case OP_TAKE:
        if (g_s.inside) {menu_trace::why(c.id,"requires exiting vehicle");return false;}  // the car the player sits in is always the one
        for (const Known& k : std::vector<Known>(g_known)) if (k.number == c.index && exists(k.v)) {
            if (!same(k.v, g_car)) takeCar(k.v), g_s.engine = g_s.keepEngine;
            return true;
        }
        return false;
    case OP_EXPLODE:
        if (g_s.god) {menu_trace::why(c.id,"vehicle god mode active");return false;}
        VEHICLE::EXPLODE_VEHICLE(v, TRUE, FALSE, Entity{});
        return true;
    default: return false;
    }
}

// ---- A saved car, made new ----
bool startSpawn(uint32_t id) {
    const Look& l = g_link.raw()->look;
    if (!g_s.cheats || g_spawn.id || garage::g_job.work || g_s.inside || !me().valid() || l.count > MAX_FITTED) {
        menu_trace::why(id,!g_s.cheats?"Use cheats is off":g_spawn.id?"spawn pending":garage::g_job.work?"garage busy":g_s.inside?"leave vehicle first":!me().valid()?"no player":"too many fitted parts");return false;
    }
    g_spawn = {id, uint64_t(l.modelHigh) << 32 | l.modelLow, now() + 8000, 0, l, false};
    if (!g_spawn.model) {menu_trace::why(id,"empty vehicle model");return g_spawn.id = 0, false;}
    vh::invoke<void>(ID_REQUEST_MODEL, g_spawn.model, FALSE);
    return true;
}
void spawnStep(uint64_t t) {
    if (!g_spawn.id) return;
    const auto end = [](Status s) { g_link.answer(g_spawn.id, s); g_spawn.id = 0; };
    if (!g_spawn.made) {
        if (!(vh::invoke<uint64_t>(ID_MODEL_LOADED, g_spawn.model) & 0xFF)) {
            if (t < g_spawn.until && !g_s.inside) return vh::invoke<void>(ID_REQUEST_MODEL, g_spawn.model, FALSE);
            vh::invoke<void>(ID_MODEL_DONE, g_spawn.model);
            log("the saved car's model didn't load","",g_spawn.id);
            return end(REFUSED);
        }
        Vehicle v;
        const bool ok = spawnVehicle(g_spawn.model, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.5f)), ENTITY::GET_ENTITY_HEADING(me()), &v) && exists(v);
        vh::invoke<void>(ID_MODEL_DONE, g_spawn.model);
        if (!ok) {menu_trace::why(g_spawn.id,"vehicle spawn failed; see ViceHook.log");return end(REFUSED);}
        ENTITY::SET_ENTITY_VISIBLE(v, TRUE);
        takeCar(v);
        g_s.engine = 0;
        g_settleFrame = 0;
        wake();
        g_spawn.made = true;
        g_spawn.dressAt = now() + 700;  // its own parts have to be on first
        return;
    }
    if (!exists(g_car)) return end(REFUSED);
    if (t < g_spawn.dressAt || garage::g_job.work) return;
    const uint32_t id = g_spawn.id;
    g_spawn.id = 0;
    if (!garage::startLook(id, g_car, g_spawn.look, true)) g_link.answer(id, g_spawn.look.count ? REFUSED : DONE);
}

// Some vehicles briefly report the requested station before falling back.
// Only retry the original station reverting, never chase a new station.
struct TuneCheck {
    uint32_t id,car,slot;
    int previous;
    uint64_t start,stable;
    bool retried,active;
} g_check{};
void finishTune(const char* reason){
    if(reason) menu_trace::why(g_check.id,reason);
    menu_trace::write("id=%u RADIO target=%u actual=%d retried=%d %s",g_check.id,g_check.slot,g_s.radio,int(g_check.retried),reason?reason:"selection held");
    g_link.answer(g_check.id,reason?REFUSED:DONE);
    g_check={};
}
void checkTune(uint64_t t){
    auto& a=g_check;
    if(!a.active || t<a.start)return;
    if(!g_s.inside || !g_s.hasCar || g_s.car!=a.car || a.slot>=g_s.stationCount)
        return finishTune("vehicle changed");
    if(t-a.start>1150)return finishTune("station did not stay selected");
    if(g_s.radio==int(a.slot)){
        if(!a.stable)a.stable=t;
        if(t-a.stable>=300)return finishTune(nullptr);
        return;
    }
    a.stable=0;
    if(g_s.radio>=0&&g_s.radio!=a.previous)return finishTune("another station selected");
    if(!a.retried&&t-a.start>=400&&g_s.radio==a.previous&&a.previous>=0&&radioPower()==2){
        a.retried=true;
        menu_trace::write("id=%u RADIO reverted to %d; one retry",a.id,a.previous);
        if(!radioStationTune(g_s.stations[a.slot]))return finishTune("retry failed");
    }
}
void commands() {
    Command c;
    Status status;
    for (int i = 0; i < COMMANDS_A_FRAME && g_link.next(&c, &status); i++) {
        if(status==DONE){
            if(!g_s.cheats && ((c.op>=FIRST_CHEAT && c.op<=LAST_CHEAT)||c.op==OP_DO||c.op==OP_SPAWN||(c.op>=OP_STAT&&c.op<=OP_GIVE)))
                menu_trace::why(c.id,"Use cheats is off");
            else if(c.op==OP_MISSION&&!g_s.copied) menu_trace::why(c.id,"no save copy this session");
            else if(c.op==OP_DO && c.index==T_CLUMSY && g_s.fx[F_STAND]) menu_trace::why(c.id,"Never fall over active");

        }
        if(status==DONE && (c.op==OP_RADIO || (c.op==OP_DO&&c.index==T_RADIO))){
            if(g_check.active)finishTune("superseded by another command");
            if(c.op==OP_RADIO&&c.index==RADIO_TUNE){
                const int previous=g_s.radio;
                if(run(c))g_check={c.id,g_s.car,uint32_t(c.value),previous,now(),0,false,true};
                else g_link.answer(c.id,REFUSED);
                continue;
            }
        }
        if (status == DONE && c.op == OP_SPAWN) {
            if (!startSpawn(c.id)) g_link.answer(c.id, REFUSED);
            continue;
        }
        if (status == DONE && (c.op == OP_STORY || c.op == OP_MISSION || c.op == OP_ARM_CLEAR || c.op >= OP_SAVE_COPY)) {  // answered when it is through
            if (!story::start(c, now())) g_link.answer(c.id, REFUSED);
            continue;
        }
        if (status == DONE && (c.op == OP_PAINT || (c.op >= OP_PARTS && c.op <= OP_LOOK))) {  // one at a time, in order
            if (g_later.size() < QUEUE) g_later.push_back(c);
            else g_link.answer(c.id, REFUSED);
            continue;
        }
        if (status == DONE && c.op == OP_DO) {
            bool later = false;  // answered when it is made
            status = g_s.cheats ? fx::run(c, &later) : REFUSED;
            if (later) continue;
        } else if (status == DONE && c.op >= OP_STAT && c.op <= OP_GIVE) {
            if (!g_s.cheats) status = REFUSED;
            else if (c.op != OP_GIVE) {
                if(stats::startNative(c,now()))continue;
                status = stats::run(c, now()) ? DONE : REFUSED;
            }
            else if (!me().valid() || !giveWeapon(me(), GUN[c.index])) status = REFUSED;
            else g_s.guns[c.index / 32] |= 1u << c.index % 32;
            if (c.op == OP_GIVE) {
                char s[64];
                snprintf(s, sizeof s, "weapon %08X: %s", GUN[c.index], status == DONE ? "given" : "refused");
                log(s,"",c.id);
            }
        } else if (status == DONE && !run(c)) status = REFUSED;
        g_link.answer(c.id, status);
    }
    while (!g_later.empty() && !g_painting.on && !garage::g_job.work && !g_spawn.id) {
        c = g_later.front();
        g_later.erase(g_later.begin());
        if (c.op == OP_PAINT) {  // answered when the paint is on
            if (!exists(g_car)) {menu_trace::why(c.id,"no available vehicle");g_link.answer(c.id, REFUSED);}
            else g_painting = {true, c.id, int32_t(c.value), c.index == 1};
        } else {  // answered when the car shows it
            const uint64_t t = now();
            const Look& look = g_link.raw()->look;
            if (!exists(g_car) || !(c.op == OP_PARTS ? garage::startRead(c.id, g_car) : c.op == OP_PART ? garage::startFit(c.id, g_car, c.index, t)
                : c.op == OP_PART_STOCK ? garage::startSlotStock(c.id, g_car, c.index, t)
                : c.op == OP_LOOK ? garage::startLook(c.id, g_car, look, look.modelLow == g_s.modelLow && look.modelHigh == g_s.modelHigh) : garage::startStock(c.id, g_car, t))) {
                if (c.op == OP_PARTS && !garage::g_job.work) log("this car's parts can't be read","",c.id);
                g_link.answer(c.id, REFUSED);
            }
        }
    }
}

// ---- Every frame ----
void followPlayer(uint64_t t) {
    const Vehicle v = carAround(me());
    const bool in = v.valid();
    if (in && !same(v, g_car)) {
        g_s.inside = 0;  // releasing the old car: the player is not in that one
        takeCar(v);
    }
    if (g_car.valid() && !exists(g_car)) takeCar(Vehicle{});
    if (in && g_spawn.id) menu_trace::why(g_spawn.id,"player entered vehicle"),g_link.answer(g_spawn.id, REFUSED), g_spawn.id = 0;  // the player took a seat meanwhile
    if (in && !g_s.inside) {
        g_leftAt = 0;
        g_s.engine = !g_engineHeldOff;
        readStations();
        if (g_weLocked) VEHICLE::SET_VEHICLE_DOORS_LOCKED(g_car, 1), g_weLocked = false;
    } else if (!in && g_s.inside) {
        g_s.autodrive = 0;
        if (g_car.valid()) {
            g_leftAt = t;
            g_s.engine = g_s.keepEngine && !g_engineHeldOff;  // else the game turns it off itself
            if (g_s.autoLights) {
                manualBeams=true;lightGrace=t+1600;
                g_s.lights = g_s.highbeam = g_s.signal = g_s.interior = g_s.show = 0;
                showLights();
                VEHICLE::SET_VEHICLE_INTERIORLIGHT(g_car, FALSE);
            }
        }
    }
    g_s.inside = in;
    if (g_leftAt && t - g_leftAt > 2000) {  // the door has to close first
        g_leftAt = 0;
        if (g_s.autoLock && exists(g_car)) VEHICLE::SET_VEHICLE_DOORS_LOCKED(g_car, 2), g_weLocked = true;
    }
}

void hold(uint64_t t) {
    if (!exists(g_car)) return;
    // Held only while a phone is there to turn it on again.
    if (g_engineHeldOff && g_s.inside) {
        if (g_link.phoneThere(t)) engine(false);
        else engine(true), g_engineHeldOff = false, g_s.engine = 1;
    }
    if (g_s.power > 1) setPower(g_s.power);
    if (g_settleFrame >= 0) {
        g_settleFrame++;
        if ((g_settleFrame == 3 || g_settleFrame == 20) && ENTITY::IS_ENTITY_STATIC(g_car)) wake();
        if (g_settleFrame == 60) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, FALSE, 0, FALSE), g_settleFrame = -1;
    }
    // The game's driver updates lighting as the weather, clock and engine change.
    // Leave untouched cars alone and let temporary effects take priority.
    if(!g_flashUntil && !g_s.show){
        if(manualBeams){
            // Switched on, they stay on while the phone sleeps. Switched off, the game gets them back then, or it stays dark at night.
            if(g_link.phoneThere(t) || (g_s.lights && g_link.bridgeThere(t)))lightGrace=t+1600;
            if(t>=lightGrace){
                manualBeams=false;
                g_s.lights=g_s.highbeam=0;
                headlights(false,false);
            }else{
                VEHICLE::SET_VEHICLE_LIGHTS(g_car,g_s.lights?2:1);
                if(g_s.highbeam)VEHICLE::SET_VEHICLE_FULLBEAM(g_car,TRUE);
            }
        }
        if(g_s.signal==SIGNAL_HAZARD && t>=signalCheck)signals(SIGNAL_HAZARD);
    }
    // Find car: all lights together. Light show: headlights and sides take turns. A step every 250 ms.
    static uint64_t s_step;
    if (g_flashUntil || g_s.show) {
        const uint64_t step = t / 250;
        if (g_flashUntil && t >= g_flashUntil) {
            g_flashUntil = 0;
            if (!g_s.show) showLights();
        } else if (step != s_step) {
            s_step = step;
            if (g_flashUntil) headlights(step & 1, true), signals(step & 1 ? SIGNAL_HAZARD : SIGNAL_OFF);
            else headlights(step & 1, step & 2), signals(step & 1 ? SIGNAL_RIGHT : SIGNAL_LEFT);
        }
    }
}

void paintStep() {
    if (!g_painting.on) return;
    const auto p = paint::load();
    static bool s_said;
    if (p == paint::READY && !s_said) {
        char s[48];
        snprintf(s, sizeof s, "%d paints", paint::g_count);
        log("read the paint list: ", s);
        s_said = true;
    }
    const uint32_t slot = g_painting.second ? paint::SECONDARY : paint::PRIMARY;
    if (p == paint::WORKING) return;
    const bool ok = p == paint::READY && exists(g_car) && (garage::remember(g_car, slot), true) && paint::apply(g_car, g_painting.rgb, slot);
    if (ok) (g_painting.second ? g_s.paint2 : g_s.paint) = g_painting.rgb, g_fittedAt = now() + 300;
    else if (p == paint::UNAVAILABLE) log("the game's paint list can't be read: no painting");
    g_link.answer(g_painting.id, ok ? DONE : REFUSED);
    g_painting.on = false;
}

void garageStep(uint64_t t) {
    uint32_t command;
    bool ok;
    if (!garage::g_job.work) return;
    if (!exists(g_car)) return;  // followPlayer ends the job
    const bool stock = garage::g_job.work == garage::STOCK || garage::g_job.work == garage::LOOK, read = garage::g_job.work == garage::READ || garage::g_job.work == garage::RIMS;
    if (!garage::step(g_car, t, &command, &ok)) return;
    if (stock) readPaint();
    if (read) {
        char s[80];
        const PartSlot& last = garage::g_list.slots[garage::g_list.count ? garage::g_list.count - 1 : 0];
        snprintf(s, sizeof s, "%u slots, %u parts%s", garage::g_list.count, last.first + last.count, ok ? "" : ", and the game gave no more");
        log("this car's parts: ", s);
    }
    showGarage();
    if (command) g_link.answer(command, ok ? DONE : REFUSED);  // 0: our own reading
}

#include "pocket.h"

void slow() {  // twice a second: the game puts these back now and then
    if (g_s.noPolice) policeIgnore(true);
    readNear();
    g_s.lead = isLead(0x072B3FF4u, me()) ? 1 : isLead(0xD058819Fu, me()) ? 2 : 0;  // joaat of player_jason, player_lucia
    const uint64_t t = now();
    if (g_fittedAt && t >= g_fittedAt && exists(g_car) && !garage::g_job.work) g_fittedAt = 0, garage::readNow(g_car), showGarage();
    // Read early, so the list is there when the phone asks, or when the game is paused for the PC's browser.
    if (g_readAt && t >= g_readAt && g_link.phoneThere(t) && exists(g_car) && !garage::g_job.work && g_later.empty() && !g_spawn.id) {
        g_readAt = 0;
        if (!garage::g_list.count) garage::startRead(0, g_car);
    }
    if (!exists(g_car)) return;
    if (g_s.god) guard(true);
    if (g_s.autoRepair && !ENTITY::IS_ENTITY_DEAD(g_car) && (VEHICLE::GET_VEHICLE_ENGINE_HEALTH(g_car) < 0.999f || VEHICLE::GET_VEHICLE_BODY_HEALTH(g_car) < g_body - 0.001f)) repair();
    roofCheck();
    if (g_partLogAt && now() >= g_partLogAt) g_partLogAt = 0, logParts("5 s later");
    readFuel();
    if (g_s.autodrive == 1 && !HUD::IS_WAYPOINT_ACTIVE()) stopDriving();  // the game clears the waypoint on arrival
}

// Moving against the way it faces. Slower than about 1 km/h doesn't count: a parked car trembles a little.
bool reversing() {
    const auto v = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, g_car, FALSE);  // GET_ENTITY_SPEED_VECTOR, world space
    const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(g_car);
    return v.x * f.x + v.y * f.y + v.z * f.z < -0.3f;
}

void readCar() {
    const bool there = exists(g_car);
    g_s.hasCar = there;
    g_s.wanted = static_cast<uint32_t>(PLAYER::GET_PLAYER_WANTED_LEVEL(me()));
    if (g_s.wanted > 6) g_s.wanted = 0;
    if (!there) return;
    const float speed = ENTITY::GET_ENTITY_SPEED(g_car), health = VEHICLE::GET_VEHICLE_ENGINE_HEALTH(g_car);
    g_s.speed = std::isfinite(speed) ? speed * (reversing() ? -3.6f : 3.6f) : 0.f;
    g_s.health = health > 0.f ? (health < 1.f ? health * 100.f : 100.f) : 0.f;
    g_s.lock = VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(g_car) > 1;  // 1 = open; it reads 7 after setting 2
    uint32_t doors = 0;
    for (int d = 0; d < DOORS; d++) {
        const bool open = VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO(g_car, GAME_DOOR[d]) > 0.05f;
        if (open) g_doorSeen[d] = true;
        // On some cars the angle stays 0 for an open door, so until it has moved, what we told the door counts.
        if (open || (g_doorOpened[d] && !g_doorSeen[d])) doors |= 1u << d;
    }
    // Two doors, hood and trunk make 4; a sedan has 6. A rear door that was seen open settles it.
    const int count = VEHICLE::GET_NUMBER_OF_VEHICLE_DOORS(g_car);
    if (count > 0 && count <= 4 && !g_doorSeen[2] && !g_doorSeen[3]) doors |= NO_REAR_DOORS;
    g_s.doors = doors;
    g_s.doorCount = uint32_t(std::clamp(count, 0, 20));
    readParts();
    if (g_s.inside) {
        const uint32_t station = radioStationNow();
        g_s.radio = -1;
        for (uint32_t i = 0; i < g_s.stationCount; i++) if (g_s.stations[i] == station) g_s.radio = int32_t(i);
    }
}

#ifdef CARLINK_TEST
#include "../test/feed.inl"
#endif

void scriptMain() {
    g_s = State{};
    g_s.power = 1;
    g_s.grip = 100;
    g_s.radio = g_s.paint = g_s.paint2 = -1;
    g_s.engine = 1;
    g_s.fuel = g_s.bond = g_s.saveState = -1;
    for (int32_t& m : g_s.money) m = -1;
    for (Person& p : g_s.people) for (int32_t& v : p.stat) v = -1;
    fx::begin();
    loadSettings();
    wchar_t path[MAX_PATH]{};
    if(GetModuleFileNameW(g_module,path,MAX_PATH)<MAX_PATH){
        if(auto* slash=wcsrchr(path,L'\\')){
            *slash=0;
            menu_trace::init((std::wstring(path)+L"\\AgiisBrowserMenu.log").c_str());
        }
    }
    menu_trace::write("CONFIG cheats=%u keepEngine=%u autoLock=%u autoLights=%u",g_s.cheats,g_s.keepEngine,g_s.autoLock,g_s.autoLights);
    uint64_t published = 0, linkAt = 0;
    State last{};
    bool said = false;
    for (;; WAIT(0)) {
#ifdef CARLINK_TEST
        g_ticks++;
        testFrame();
#endif
        const uint64_t t = now();
        if (!g_link.raw()) {
            if (g_link.wrongVersion || t < linkAt) {
                if (g_link.wrongVersion && !said) said = true, log("ViceLink version mismatch: update both. The mod does nothing until then");
                continue;
            }
            linkAt = t + 2000;
#ifdef CARLINK_TEST
            wchar_t name[48];  // its own memory: never the running game's, or another test's
            swprintf_s(name, L"Local\\CarLinkTest.%lu", GetCurrentProcessId());
            if (!g_link.open(name)) continue;
#elif defined(CARLINK_SIM)  // the shipped mod, for bridge/check.py
            if (!g_link.open(testMapping().c_str())) continue;
#else
            if (!g_link.open()) continue;
#endif
            log("ready");
        }
        static bool phone=false;
        if(g_link.phoneThere(t)!=phone){phone=!phone;menu_trace::write("owner browser heartbeat=%s",phone?"present":"absent");}
        followPlayer(t);
        commands();
        spawnStep(t);
        hold(t);
        fx::update(t);
        stats::update(t);
        story::step(t);
        story::weapons(t);
        paintStep();
        garageStep(t);
        if (t - g_slowAt >= 500) g_slowAt = t, slow();
        // Ten times a second, and at once when a command changed something.
        if (t - published >= 100 || memcmp(&last, &g_s, sizeof last)) {
            readCar();
            pocketSample(t);
            checkTune(t);
            if(last.cheats!=g_s.cheats || last.god!=g_s.god || last.power!=g_s.power || last.autoRepair!=g_s.autoRepair || last.grip!=g_s.grip || last.invisible!=g_s.invisible || last.noPolice!=g_s.noPolice)
                menu_trace::write("MENU STATE cheats=%u vehicleGod=%u power=%u autoRepair=%u grip=%u invisible=%u noPolice=%u",g_s.cheats,g_s.god,g_s.power,g_s.autoRepair,g_s.grip,g_s.invisible,g_s.noPolice);
            if(g_s.hasCar && (last.car!=g_s.car || last.lock!=g_s.lock || last.doors!=g_s.doors || last.radio!=g_s.radio))
                menu_trace::write("VEHICLE STATE (doors may be estimated) vehicle=%u lock=%u doorsMask=%u radio=%d",g_s.car,g_s.lock,g_s.doors,g_s.radio);
            g_link.publish(g_s, t);
            last = g_s;
            published = t;
        }
    }
}

// On the script thread, before a reload. No waiting here.
void onUnload() {
    menu_trace::write("SESSION unloading");
    if(g_check.active)finishTune("plugin unloading");
    if(stats::waiting.id)stats::finishNative(false,"plugin unloading");
    if (g_tuned) radioStationTune(0);
    g_tuned = false;
    stopDriving();
    fx::end();
    policeIgnore(false);
    releaseCar();
    g_link.close();
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        scriptRegister(module, scriptMain);
        unloadHandlerRegister(module, onUnload);
#ifdef CARLINK_TEST
        keyboardHandlerRegister(testKey);
#endif
    } else if (reason == DLL_PROCESS_DETACH) {
#ifdef CARLINK_TEST
        keyboardHandlerUnregister(testKey);
#endif
        scriptUnregister(module);
    }
    return TRUE;
}
