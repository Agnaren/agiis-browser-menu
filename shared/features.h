// Everything about the player, the world and trolling, in one list. The mod, CarLink.exe and the app all use the names here.
// Add at the end of a group only together with the mod: the number of an entry is part of the format (protocol.h, VERSION).
#pragma once
#include <cstdint>

namespace carlink {

enum Kind : uint8_t { SET, ACT };  // SET: stays until it is changed or cheats go off. ACT: happens once
// name, key, kind, lowest, highest, normal, troll (0: only the owner, 1: guests too, 2: guests when the owner allows the rough ones)
#define CARLINK_FEATURES(X) \
    /* the player */ \
    X(F_GOD, "pGod", SET, 0, 1, 0, 0) X(F_STAND, "pStand", SET, 0, 1, 0, 0) X(F_JUMP, "pJump", SET, 0, 1, 0, 0) \
    X(F_RUN, "pRun", SET, 100, 300, 100, 0) X(F_UNSEEN, "pUnseen", SET, 0, 1, 0, 0) X(F_NEVER_WANTED, "pNeverWanted", SET, 0, 1, 0, 0) \
    X(F_IGNORED, "pIgnored", SET, 0, 1, 0, 0) X(F_STAMINA, "pStamina", SET, 0, 1, 0, 0) X(F_AMMO, "pAmmo", SET, 0, 1, 0, 0) \
    X(F_REGEN, "pRegen", SET, 0, 10, 1, 0) \
    X(F_FLY, "pFly", SET, 0, 3, 0, 0) X(F_WATER, "pWater", SET, 0, 1, 0, 0) X(F_GUN, "pGun", SET, 0, 6, 0, 0) \
    X(F_BELT, "pBelt", SET, 0, 1, 0, 0) X(F_FOCUS, "pFocus", SET, 0, 1, 0, 0) X(F_KEEP_STARS, "pKeepStars", SET, 0, 1, 0, 0) \
    X(F_FREEZE, "pFreeze", SET, 0, 1, 0, 0) \
    /* the world */ \
    X(F_WEATHER, "wWeather", SET, 0, 11, 0, 0) X(F_CLOCK, "wClock", SET, 0, 1, 0, 0) X(F_SPEED, "wSpeed", SET, 10, 100, 100, 0) \
    X(F_GRAVITY, "wGravity", SET, 0, 3, 0, 0) X(F_TRAFFIC, "wTraffic", SET, 0, 200, 100, 0) X(F_PEOPLE, "wPeople", SET, 0, 200, 100, 0) \
    X(F_NO_COPS, "wNoCops", SET, 0, 1, 0, 0) X(F_PANIC, "wPanic", SET, 0, 1, 0, 0) X(F_NIGHT, "wNight", SET, 0, 1, 0, 0) \
    X(F_WAVES, "wWaves", SET, 0, 300, 100, 0) X(F_THERMAL, "wThermal", SET, 0, 1, 0, 0) X(F_WIND, "wWind", SET, 0, 5, 0, 0) \
    X(F_NO_TRAINS, "wNoTrains", SET, 0, 1, 0, 0) X(F_NO_BOATS, "wNoBoats", SET, 0, 1, 0, 0) X(F_STILL, "wStill", SET, 0, 1, 0, 0) \
    X(F_RIOT, "wRiot", SET, 0, 1, 0, 0) X(F_METEORS, "wMeteors", SET, 0, 1, 0, 0) X(F_TORNADO, "wTornado", SET, 0, 1, 0, 0) \
    /* the vehicle: goes on with the player into the next one */ \
    X(F_FUEL, "cFuel", SET, 0, 1, 0, 0) X(F_TOP, "cTop", SET, 0, 100, 0, 0) X(F_CAR_FLY, "cFly", SET, 0, 1, 0, 0) \
    /* fun, and what the troll buttons switch on for a while */ \
    X(F_FIELD, "fField", SET, 0, 20, 0, 0) X(F_CLUMSY, "fClumsy", SET, 0, 1, 0, 0) X(F_QUAKE, "fQuake", SET, 0, 10, 0, 0) \
    X(F_SHAKE, "fShake", SET, 0, 1, 0, 0) X(F_PULL, "fPull", SET, 0, 2, 0, 0) \
    /* who may troll: CarLink.exe asks these before it takes anything from a guest */ \
    X(F_GUESTS, "guests", SET, 0, 1, 0, 0) X(F_ROUGH, "guestsRough", SET, 0, 1, 0, 0) \
    /* once */ \
    X(A_HEAL, "aHeal", ACT, 0, 0, 0, 0) X(A_STARS, "aStars", ACT, 0, 6, 0, 0) X(A_CASH, "aCash", ACT, 0, 0, 0, 0) \
    X(A_FOCUS, "aFocus", ACT, 0, 0, 0, 0) X(A_WEAPONS, "aWeapons", ACT, 0, 12, 0, 0) X(A_WASH, "aWash", ACT, 0, 0, 0, 0) \
    X(A_HOUR, "aHour", ACT, 0, 23, 0, 0) X(A_CLEAR, "aClear", ACT, 0, 0, 0, 0) \
    X(A_WAYPOINT, "aWaypoint", ACT, 0, 0, 0, 0) X(A_PLACE, "aPlace", ACT, 0, 15, 0, 0) X(A_BACK, "aBack", ACT, 0, 0, 0, 0) \
    X(A_PARTNER, "aPartner", ACT, 0, 0, 0, 0) \
    X(A_PED, "aPed", ACT, 0, 23, 0, 0) X(A_PROP, "aProp", ACT, 0, 11, 0, 0) X(A_GUARD, "aGuard", ACT, 0, 0, 0, 0) X(A_REMOVE, "aRemove", ACT, 0, 0, 0, 0) \
    X(A_ARMOUR, "aArmour", ACT, 0, 0, 0, 0) X(A_NO_AMMO, "aNoAmmo", ACT, 0, 0, 0, 0) X(A_UP, "aUp", ACT, 0, 0, 0, 0) X(A_AHEAD, "aAhead", ACT, 0, 0, 0, 0) \
    X(A_KEEP_SPOT, "aKeepSpot", ACT, 0, 0, 0, 0) X(A_SPOT, "aSpot", ACT, 0, 0, 0, 0) X(A_SWITCH, "aSwitch", ACT, 0, 0, 0, 0) X(A_FETCH, "aFetch", ACT, 0, 0, 0, 0) \
    X(A_NEAREST, "aNearest", ACT, 0, 0, 0, 0) X(A_DELETE, "aDelete", ACT, 0, 0, 0, 0) X(A_TYRES, "aTyres", ACT, 0, 0, 0, 0) X(A_REFUEL, "aRefuel", ACT, 0, 0, 0, 0) \
    X(A_UNLOCK, "aUnlock", ACT, 0, 0, 0, 0) X(A_WANDER, "aWander", ACT, 0, 1, 0, 0) X(A_SEAT, "aSeat", ACT, 0, 0, 0, 0) X(A_ROTORS, "aRotors", ACT, 0, 0, 0, 0) \
    /* troll */ \
    X(T_THROW, "tThrow", ACT, 0, 4, 0, 1) X(T_FALL, "tFall", ACT, 0, 0, 0, 1) X(T_CLUMSY, "tClumsy", ACT, 0, 0, 0, 1) \
    X(T_FIELD, "tField", ACT, 0, 0, 0, 1) X(T_WAVE, "tWave", ACT, 0, 0, 0, 1) X(T_FREEZE, "tFreeze", ACT, 0, 0, 0, 1) \
    X(T_HANDS, "tHands", ACT, 0, 0, 0, 1) X(T_SHAKE, "tShake", ACT, 0, 0, 0, 1) X(T_QUAKE, "tQuake", ACT, 0, 0, 0, 1) \
    X(T_LIGHTNING, "tLightning", ACT, 0, 0, 0, 1) X(T_STORM, "tStorm", ACT, 0, 0, 0, 1) X(T_MIDNIGHT, "tMidnight", ACT, 0, 0, 0, 1) \
    X(T_SLOW, "tSlow", ACT, 0, 0, 0, 1) X(T_MOON, "tMoon", ACT, 0, 0, 0, 1) X(T_PANIC, "tPanic", ACT, 0, 0, 0, 1) \
    X(T_DROP, "tDrop", ACT, 0, 0, 0, 1) X(T_SPIN, "tSpin", ACT, 0, 0, 0, 1) X(T_BRAKE, "tBrake", ACT, 0, 0, 0, 1) \
    X(T_BOOST, "tBoost", ACT, 0, 0, 0, 1) X(T_PULL, "tPull", ACT, 0, 0, 0, 1) X(T_DOORS, "tDoors", ACT, 0, 0, 0, 1) X(T_RADIO, "tRadio", ACT, 0, 0, 0, 1) \
    X(T_TURN, "tTurn", ACT, 0, 0, 0, 1) X(T_ROOF, "tRoof", ACT, 0, 0, 0, 1) \
    X(T_TORNADO, "tTornado", ACT, 0, 0, 0, 2) X(T_METEORS, "tMeteors", ACT, 0, 0, 0, 2) \
    X(T_STARS, "tStars", ACT, 0, 0, 0, 2) X(T_FIRE, "tFire", ACT, 0, 0, 0, 2) X(T_BOOM, "tBoom", ACT, 0, 0, 0, 2) \
    X(T_TYRE, "tTyre", ACT, 0, 0, 0, 2) X(T_EJECT, "tEject", ACT, 0, 0, 0, 2) X(T_ATTACK, "tAttack", ACT, 0, 2, 0, 2)

enum Feature : uint32_t {
#define X(name, ...) name,
    CARLINK_FEATURES(X)
#undef X
    FEATURES
};
struct FeatureInfo { const char* key; Kind kind; int lo, hi, normal, troll; };
constexpr FeatureInfo FEATURE[] = {
#define X(name, key, ...) {key, __VA_ARGS__},
    CARLINK_FEATURES(X)
#undef X
};
constexpr uint32_t SETTINGS = A_HEAL;  // the SET ones come first, and only they have a place in State::fx
static_assert(FEATURE[SETTINGS - 1].kind == SET && FEATURE[SETTINGS].kind == ACT && SETTINGS <= 64);

}  // namespace carlink
