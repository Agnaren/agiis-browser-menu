// The player, the world and the troll actions. How each works comes from ViceMenu and Kerosene (MIT, THIRD-PARTY.txt).
//
// A setting is applied when its value changes and undone the same way, so "everything back to normal" is one loop. A troll
// action that lasts is a setting for a few seconds: the player's own value comes back by itself.
// Included by plugin.cpp, inside its namespace, after the car's part.
#include "lists.h"

constexpr float PI = 3.14159265f;
constexpr int RAGDOLL_BLOCK = 0x3FFFF & ~(1 << 12);  // every cause but "dead", as Kerosene's No Ragdoll
constexpr uint32_t GUARD_GUN = 0x29EB8AE0u;
constexpr uint64_t GUARD_MODEL = 0x338C29CB996D7D58ull;
constexpr size_t MAX_MADE = 30, MAX_GUARDS = 7;

namespace fx {

int g_on[SETTINGS];                 // what the game has now
int g_tempValue[SETTINGS];
uint64_t g_tempUntil[SETTINGS];     // 0 = no temporary value
Ped g_ped;                          // who has the player's own settings
int g_ownMaxWanted = -1;
uint32_t g_clumsyCommand;
uint64_t g_fieldAt, g_quakeAt, g_jolt, g_clumsyAt, g_slowAt, g_fireUntil;
bool g_ready;
Entity g_burning;

uint32_t hash(const char* s) {  // the game's joaat, lower case
    uint32_t h = 0;
    for (; *s; s++) h += uint8_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
float random(float lo, float hi) { return lo + (hi - lo) * float(rand()) / float(RAND_MAX); }
Vector3 at(const Entity& e) { return ENTITY::GET_ENTITY_COORDS(e, FALSE); }
Entity mover() {  // what carries the player
    const Vehicle v = carAround(me());
    return v.valid() ? Entity(v) : Entity(me());
}
bool alive() { return exists(me()) && !ENTITY::IS_ENTITY_DEAD(me()); }
int now_(int id, uint64_t t) { return g_tempUntil[id] && t < g_tempUntil[id] ? g_tempValue[id] : g_s.fx[id]; }
void forAWhile(int id, int value, uint64_t ms) { g_tempValue[id] = value, g_tempUntil[id] = now() + ms; }
bool ofPlayer(int id) { return id <= F_FREEZE; }

void push(const Entity& e, float x, float y, float z) {
    ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, vec(x, y, z), vec(0, 0, 0), 0, FALSE, TRUE, TRUE, FALSE, TRUE);
}

// ---- Going somewhere far: held in the air until the ground there is loaded, else back to where it began ----
struct Trip { int step; Vector3 to, from, last; bool hasLast, back, down; uint64_t until, loadedAt; int faults; Entity who; } g_go{};
bool ground(Vector3 p, float* z) {
    alignas(16) float normal[4] = {};  // the game writes these with aligned stores
    alignas(16) float found[4] = {NAN};
    p.z = 1000.f;
    if (g_go.faults >= 2) return false;
#ifdef CARLINK_TEST  // the simulator can't write through a pointer
    if (GetEnvironmentVariableA("CARLINK_GROUND", nullptr, 0)) return *z = 12.f, true;
#endif
    const bool ok = MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(p, reinterpret_cast<Any>(found), reinterpret_cast<Any>(normal)) != FALSE;
    if (!ok && std::isnan(found[0])) g_go.faults++;
    *z = found[0];
    return ok && std::isfinite(*z);
}
bool dry(const Vector3& p, float z) {
    alignas(16) float h[4] = {};
    return !WATER::GET_WATER_HEIGHT_NO_WAVES(vec(p.x, p.y, 500.f), reinterpret_cast<Any>(h)) || h[0] < z + 0.5f;
}
void put(const Entity& e, const Vector3& p) { ENTITY::SET_ENTITY_COORDS(e, p, FALSE, FALSE, FALSE, FALSE, -1.f); }
float high(const Vector3& p) { return std::fmax(150.f, p.z + 50.f); }
bool go(Vector3 to) {
    if (!alive() || g_go.step) return false;
    const Entity e = mover();
    const Vector3 from = at(e);
    g_go.last = from, g_go.hasLast = true;
    g_go.step = 1, g_go.to = to, g_go.from = from, g_go.who = e;
    g_go.back = g_go.down = false, g_go.faults = 0, g_go.loadedAt = 0, g_go.until = now() + 12'000;
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    put(e, vec(to.x, to.y, high(to)));
    return true;
}
void goHome() {  // no safe ground: where it began, which was
    g_go.back = g_go.down = true, g_go.loadedAt = 0, g_go.until = now() + 15'000;
    put(g_go.who, g_go.from);
    log("teleport: no ground there, back to the start");
}
void land() {
    if (exists(g_go.who)) {
        ENTITY::FREEZE_ENTITY_POSITION(g_go.who, FALSE);
        PHYSICS::ACTIVATE_PHYSICS(g_go.who);
    }
    g_go.step = 0;
}
void goStep(uint64_t t) {
    if (!g_go.step) return;
    const Entity e = g_go.who;
    if (!exists(e)) { g_go.step = 0; return; }
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    const Vector3 hold = g_go.back ? g_go.from : g_go.down ? g_go.to : vec(g_go.to.x, g_go.to.y, high(g_go.to));
    STREAMING::REQUEST_COLLISION_AT_COORD(hold);
    if (!ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(e)) g_go.loadedAt = 0;
    else if (!g_go.loadedAt) g_go.loadedAt = t;
    const bool ready = g_go.loadedAt && t - g_go.loadedAt >= (g_go.down ? 1000u : 500u);
    if (g_go.down) {  // on the ground, still held: it can load a moment later than it says
        if (ready || t > g_go.until) land();
        return;
    }
    float z = 0;
    if (ready && ground(g_go.to, &z)) {
        Vector3 p = g_go.to;
        bool found = dry(p, z);
        for (const float r : {10.f, 30.f, 75.f, 150.f}) for (int a = 0; a < 8 && !found; a++) {
            const Vector3 q = vec(g_go.to.x + r * std::cos(a * PI / 4), g_go.to.y + r * std::sin(a * PI / 4), 0);
            if (ground(q, &z) && dry(q, z)) p = q, found = true;
        }
        if (!found) return goHome();
        g_go.to = vec(p.x, p.y, z + 1.f);
        put(e, g_go.to);
        g_go.down = true, g_go.loadedAt = 0, g_go.until = t + 15'000;
    } else if (t > g_go.until || g_go.faults >= 2) goHome();
    else put(e, hold);
}

// ---- Making people, animals and things ----
enum What { PERSON, THING, DROP, GUARD, ENEMY };
struct Make { What what; uint64_t model; uint32_t id; uint64_t until; };
std::vector<Make> g_make;           // waiting for its model; the first one is being loaded
std::vector<Entity> g_made, g_guards;
bool make(What what, uint64_t model, uint32_t id) {
    menu_trace::write("id=%u spawn type=%d model=%016llX waiting=%zu",id,int(what),model,g_make.size());
    std::erase_if(g_guards, [](const Entity& e) { return !exists(e) || ENTITY::IS_ENTITY_DEAD(e); });
    if (!alive() || g_make.size() >= 4 || (what == GUARD && g_guards.size() >= MAX_GUARDS)) {
        menu_trace::why(id,!alive()?"player unavailable":g_make.size()>=4?"spawn queue full":"guard limit reached"); return false;
    }
    g_make.push_back({what, model, id, now() + 7000});
    return true;
}
void remove(std::vector<Entity>& list) {
    for (Entity& e : list) if (exists(e)) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&e));  // takes the handle's address
    list.clear();
}
void joinPlayer(const Ped& g) {
    Entity group = PED::GET_PED_GROUP_INDEX(me());
    if (!group.valid()) {
        group = PED::CREATE_GROUP(0);
        PED::SET_PED_AS_GROUP_LEADER(me(), group, TRUE);
        PED::SET_GROUP_SEPARATION_RANGE(group, 999.f);
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g, TRUE, TRUE);
    PED::SET_PED_AS_GROUP_MEMBER(g, group);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(g, PED::GET_PED_RELATIONSHIP_GROUP_HASH(me()));
    PED::SET_PED_COMBAT_ABILITY(g, 2);
    PED::SET_PED_KEEP_TASK(g, TRUE);
    giveWeapon(g, GUARD_GUN);
}
struct PropProbe{Entity e; uint32_t id; uint64_t start; float z; int sample; bool drop;};
PropProbe probe[12]{};
void checkProps(uint64_t t){
    for(auto& r:probe){
        if(!r.start || t<r.start || t-r.start < (r.sample==0?350u:1600u))continue;
        if(!exists(r.e)){menu_trace::write("id=%u PROP no longer exists after %llu ms",r.id,t-r.start);r.start=0;continue;}
        float dz=at(r.e).z-r.z;
        menu_trace::write("id=%u PROP exists after %llu ms, height change=%.2f m %s",r.id,t-r.start,double(dz),r.drop?(dz<-.15f?"descent observed":"descent NOT observed"):"");
        if(++r.sample>=2)r.start=0;
    }
}
bool create(const Make& m) {
    const float heading = ENTITY::GET_ENTITY_HEADING(me());  // radians
    const auto near_ = [](float x, float y, float z) { return ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(x, y, z)); };
    Entity e{};
    if (m.what == THING || m.what == DROP) {
        if (!spawnObject(m.model, m.what == DROP ? near_(0, 0.3f, 6.f) : near_(0, 4.f, 0), &e)) return false;
        menu_trace::write("id=%u PROP spawn returned success; drop=%d",m.id,int(m.what==DROP));
        if(exists(e)){
            bool tracked=false;
            for(auto& r:probe)if(!r.start){r={e,m.id,now(),at(e).z,0,m.what==DROP};tracked=true;break;}
            if(!tracked)menu_trace::write("id=%u PROP observation slots full",m.id);
        }else menu_trace::write("id=%u PROP no live entity after creation",m.id);
        PHYSICS::ACTIVATE_PHYSICS(e);
        if (m.what == DROP) ENTITY::SET_ENTITY_VELOCITY(e, vec(0, 0, -4.f));
    } else {
        const Vector3 p = m.what == GUARD ? near_(1.5f, -2.f, 0) : m.what == ENEMY ? near_(0, 9.f, 0) : near_(0, 4.f, 0);
        if (!spawnPed(m.model, p, m.what == GUARD ? heading : heading + PI, &e)) return false;
        if (m.what == GUARD) return joinPlayer(e), g_guards.push_back(e), true;
        if (m.what == ENEMY) {
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
            if (m.model == PEDS[3]) giveWeapon(e, GUARD_GUN);
            TASK::TASK_COMBAT_PED(e, me(), 0, 0, 0, 0);
            PED::SET_PED_KEEP_TASK(e, TRUE);
        }
    }
    if (g_made.size() >= MAX_MADE) {
        std::vector<Entity> oldest{g_made.front()};
        g_made.erase(g_made.begin());
        remove(oldest);
    }
    g_made.push_back(e);
    return true;
}
void makeStep(uint64_t t) {
    if (g_make.empty()) return;
    const Make m = g_make.front();
    if (!(vh::invoke<uint64_t>(ID_MODEL_LOADED, m.model) & 0xFF) && t < m.until) return vh::invoke<void>(ID_REQUEST_MODEL, m.model, FALSE);
    const bool loaded = vh::invoke<uint64_t>(ID_MODEL_LOADED, m.model) & 0xFF, ok = loaded && alive() && create(m);
    vh::invoke<void>(ID_MODEL_DONE, m.model);
    if (!ok) log("could not make that: ", loaded ? "the game refused it" : "its model didn't load",m.id);
    if(!ok)menu_trace::why(m.id,!loaded?"model load timeout":!alive()?"player unavailable at spawn":"game rejected creation");
    g_link.answer(m.id, ok ? DONE : REFUSED);
    g_make.erase(g_make.begin());
    if (!g_make.empty()) g_make.front().until = t + 7000;
}

// ---- What is around the player. Never the player's cars, guards or passengers ----
template <class F> void around(float radius, F f) {
    const Vector3 c = at(me());
    const Vehicle in = carAround(me());
    for (const int kind : {VH_WORLD_PEDS, VH_WORLD_VEHICLES}) {
        static Entity found[400];
        const int n = worldGetAll(kind, found, 400);
        for (int i = 0, did = 0; i < n && i < 400 && did < 40; i++) {
            const Entity e = found[i];
            if (!exists(e) || same(e, me()) || same(e, g_car) || same(e, in)) continue;
            const Vector3 there = at(e);
            const float x = there.x - c.x, y = there.y - c.y, z = there.z - c.z;
            if (!(x * x + y * y + z * z <= radius * radius)) continue;
            bool mine = false;
            for (const Entity& g : g_guards) mine |= same(e, g);
            if (kind == VH_WORLD_PEDS && in.valid()) for (int s = -1; s < 4 && !mine; s++) mine = same(e, VEHICLE::GET_PED_IN_VEHICLE_SEAT(in, s));
            if (!mine) f(e, there, kind == VH_WORLD_PEDS), did++;
        }
    }
}
void pushAway(float radius, float strength, float up) {
    const Vector3 c = at(me());
    around(radius, [&](const Entity& e, const Vector3& p, bool person) {
        float x = p.x - c.x, y = p.y - c.y;
        const float d = std::sqrt(x * x + y * y);
        if (d < 0.05f) x = 0, y = 1; else x /= d, y /= d;
        const float k = strength * (1.f - 0.5f * std::fmin(1.f, d / radius));
        if (person) PED::SET_PED_CAN_RAGDOLL(e, TRUE);
        push(e, x * k, y * k, k * up);
    });
}

// ---- The player's own body: falling, being thrown, jumping, running. How comes from Kerosene's measurements (MIT) ----
void apply(int id, int v, const Ped& p);
Vector3 speedOf(const Entity& e) { return vh::invoke<Vector3>(0x95BE623A0D24F67Eull, e, FALSE); }  // GET_ENTITY_SPEED_VECTOR, in the world

// Can't be hurt for a moment (and, for a landing, can't fall); then the player's own settings come back.
struct { uint64_t until; bool stand; Ped who; } g_safe{};
void safe(uint64_t until, bool stand) {
    const Ped p = me();
    ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE), ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, FALSE);
    if (stand) PED::SET_PED_CAN_RAGDOLL(p, FALSE), PED::SET_RAGDOLL_BLOCKING_FLAGS(p, RAGDOLL_BLOCK);
    g_safe.until = std::max(g_safe.until, until), g_safe.stand |= stand, g_safe.who = p;
}
void unsafe() {
    if (g_safe.until && exists(g_safe.who)) {
        apply(F_GOD, g_on[F_GOD], g_safe.who);
        if (g_safe.stand) apply(F_STAND, g_on[F_STAND], g_safe.who);
    }
    g_safe = {};
}

#ifdef CARLINK_TEST  // CARLINK_BODY="lying ms health ms health": how long a knockout keeps the player down, and what the game makes of their health when
struct { int health, lying; uint64_t from; const char* next; char text[80]; } g_body_{};
int healthOf(const Ped& p) {
    int ms = 0, value = 0, used = 0;
    if (g_body_.from && sscanf_s(g_body_.next, "%d %d%n", &ms, &value, &used) == 2 && now() >= g_body_.from + ms) g_body_.next += used, g_body_.health = value;
    return g_body_.health ? g_body_.health : ENTITY::GET_ENTITY_HEALTH(p);
}
void knocked() {
    if (!g_body_.from && GetEnvironmentVariableA("CARLINK_BODY", g_body_.text, sizeof g_body_.text)) g_body_.from = now(), g_body_.lying = strtol(g_body_.text, const_cast<char**>(&g_body_.next), 10);
}
bool down(const Ped& p) { return PED::IS_PED_RAGDOLL(p) || TASK::IS_PED_GETTING_UP(p) || (g_body_.from && now() < g_body_.from + g_body_.lying); }
#else
int healthOf(const Ped& p) { return ENTITY::GET_ENTITY_HEALTH(p); }
void knocked() {}
bool down(const Ped& p) { return PED::IS_PED_RAGDOLL(p) || TASK::IS_PED_GETTING_UP(p); }
#endif
void setHealth(const Ped& p, int health) {
    ENTITY::SET_ENTITY_HEALTH(p, health, Entity{}, FALSE, FALSE);
#ifdef CARLINK_TEST
    if (g_body_.health) g_body_.health = health;
    char s[60]; snprintf(s, sizeof s, "body health set to %d", health); logLine(s);
#endif
}

// Falling: pushes never tip someone who stands. TASK_KNOCKED_OUT does, at once, but takes their health. Usually it goes
// down to 10, but a player's log also shows 36 a second later. So until a second after the fall they can't be hurt, and
// whatever is missing is given back. Clearing the task lets them get up.
struct { uint64_t until, end; bool fell; Ped who; bool clumsy, released; float priorDrink; uint32_t id; } g_fall{};
struct RecoveryProbe {Ped p; uint64_t start; uint32_t id; int sample;};
RecoveryProbe recovery{};
struct { Ped who; uint64_t until; int health; uint32_t id; } g_keep{};  // the health to give back
void giveBack() {
    const int h = healthOf(g_keep.who);
    if (h >= g_keep.health) { g_keep.health = h; return; }  // healed meanwhile
    menu_trace::write("id=%u FALL health %d given back to %d", g_keep.id, h, g_keep.health);
    setHealth(g_keep.who, g_keep.health);
}
void keepHealth(uint64_t t, bool falling) {
    if (!g_keep.until) return;
    if (t >= g_keep.until || !exists(g_keep.who) || ENTITY::IS_ENTITY_DEAD(g_keep.who) || !same(g_keep.who, me())) { g_keep = {}; return; }
    if (falling && g_keep.until < t + 1000) g_keep.until = t + 1500, safe(t + 1600, false);
    giveBack();
}
void checkRecovery(uint64_t t){
    auto& r=recovery;
    constexpr unsigned times[]={350,1100,2200,5000,9000};
    if(!r.start || t<r.start || t-r.start<times[r.sample])return;
    if(!exists(r.p)||!same(r.p,me())||ENTITY::IS_ENTITY_DEAD(r.p)){
        menu_trace::write("id=%u recovery check ended: player unavailable or changed",r.id);r.start=0;return;
    }
    const bool rag=!!PED::IS_PED_RAGDOLL(r.p),up=!!TASK::IS_PED_GETTING_UP(r.p),falling=!!PED::IS_PED_FALLING(r.p);
    menu_trace::write("id=%u FALL elapsed=%llu ms ragdoll=%d gettingUp=%d falling=%d health=%d speed=%.2f freeze=%d stand=%d %s",r.id,t-r.start,int(rag),int(up),int(falling),ENTITY::GET_ENTITY_HEALTH(r.p),double(ENTITY::GET_ENTITY_SPEED(r.p)),int(g_on[F_FREEZE]),int(g_on[F_STAND]),
        (rag||up||falling)?(r.sample>=3?"WARNING recovery still pending":"in progress"):"fall flags clear (control unverified)");
    if(++r.sample>=5)r.start=0;
}
float drinkLevel(Ped p){
    if(!nativeExists(0xB965429790489BBDull))return -1.f;
    const float level=PED::_GET_PED_DRUNKNESS(p);
    return std::isfinite(level)?level:-1.f;
}
// Only undo the temporary impairment of a fall we started while sober.
void steady(Ped p){
    if(g_fall.priorDrink==0.f && drinkLevel(p)>0.f && nativeExists(0xA4FB052CBF9330AAull)){
        PED::_SET_PED_DRUNKNESS(p,FALSE,0.f);
        menu_trace::write("id=%u FALL restored sober movement",g_fall.id);
    }
}
bool canRecover(Ped p){
    return same(p,me()) && !carAround(p).valid() && !g_go.step && !PED::IS_PED_SWIMMING(p)
        && !PED::IS_PED_FALLING(p) && !ENTITY::IS_ENTITY_IN_AIR(p);
}
void releaseFall(Ped p){
    if(nativeExists(0x1E908484004ADF5Cull))TASK::_TASK_KNOCKED_OUT_SET_DURATION(p,0);
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(p,FALSE,FALSE);
    g_fall.until=0; g_fall.released=true;
    steady(p);
    menu_trace::write("id=%u FALL immediate recovery requested in place",g_fall.id);
}
bool trip(uint64_t t,uint32_t id,bool clumsy=false) {
    const Ped p = me();
    const char* reason=!alive()?"player unavailable":carAround(p).valid()?"in vehicle":g_go.step?"teleport active":g_on[F_STAND]?"Never fall over active":g_fall.end?"fall already active":PED::IS_PED_SWIMMING(p)?"swimming":nullptr;
    if(reason){menu_trace::why(id,reason);menu_trace::write("id=%u trip blocked: %s",id,reason);return false;}
    if(clumsy && (!canRecover(p)||PED::IS_PED_RAGDOLL(p)||TASK::IS_PED_GETTING_UP(p)||g_on[F_FREEZE]))return false;
    const int health = healthOf(p);
    if (health <= 10) {menu_trace::why(id,"health <= 10"); return false;}
    if(recovery.start)menu_trace::write("id=%u recovery observation superseded by another trip",recovery.id);
    recovery={p,t,id,0};
    g_keep = {p, t + 2100, g_keep.until && same(g_keep.who, p) ? std::max(g_keep.health, health) : health, id};
    menu_trace::write("id=%u trip requested; health=%d",id,health);
    safe(t + 2200, false);
    PED::SET_PED_CAN_RAGDOLL(p, TRUE);
    const float prior=drinkLevel(p);
    TASK::TASK_KNOCKED_OUT(p, 0, FALSE);
    knocked();
    if(nativeExists(0x1E908484004ADF5Cull))TASK::_TASK_KNOCKED_OUT_SET_DURATION(p,clumsy?450:700);
    g_fall = {t + (clumsy?500:750), t + 2100, false, p, clumsy, false, prior, id};
    return true;
}
void fallStep(uint64_t t) {
    keepHealth(t, g_fall.end != 0);
    if (!g_fall.end) return;
    const Ped p = g_fall.who;
    if (!exists(p) || ENTITY::IS_ENTITY_DEAD(p)) { g_fall.end = 0; return; }
    if (PED::IS_PED_RAGDOLL(p)) g_fall.fell = true;
    if(g_fall.clumsy && !g_on[F_CLUMSY] && canRecover(p)){
        if(!g_fall.released || PED::IS_PED_RAGDOLL(p) || TASK::IS_PED_GETTING_UP(p))releaseFall(p);
        steady(p);
        g_fall={};
        return;
    }
    if (g_fall.until && t >= g_fall.until && canRecover(p)) {
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        menu_trace::write("id=%u FALL clear tasks requested; ragdoll observed=%d",recovery.id,int(g_fall.fell));
        g_fall.until = 0;
        log(g_fall.fell ? "the player fell over" : "the player stayed on their feet","",g_fall.id);
    }
    if(!g_fall.released && t+850>=g_fall.end && PED::IS_PED_RAGDOLL(p) && !TASK::IS_PED_GETTING_UP(p) && canRecover(p))releaseFall(p);
    if (t >= g_fall.end) {
        // Keep ownership only while this trip is still visibly in progress.
        // Give a delayed landing one more chance, without extending protection.
        if(g_fall.clumsy && t<g_fall.end+3000 && same(p,me()) && !carAround(p).valid() &&
           !PED::IS_PED_SWIMMING(p) && !g_go.step && down(p)){
            if(canRecover(p) && !g_fall.released)releaseFall(p);
            return;
        }
        if(canRecover(p))steady(p);
        g_fall={};
    }
}
void endFall() {
    if (!g_fall.end) return;
    if (exists(g_fall.who) && !ENTITY::IS_ENTITY_DEAD(g_fall.who)) {
        if (canRecover(g_fall.who)) {
            if(!g_fall.released && (g_fall.until||PED::IS_PED_RAGDOLL(g_fall.who)))releaseFall(g_fall.who);
            steady(g_fall.who);
        }
        if (g_keep.until && same(g_keep.who, g_fall.who)) giveBack();
    }
    g_fall = {}; g_keep = {};
}

// A throw is held for a moment: one frame of speed is lost to the walking animation, or on a car that is asleep.
struct { uint64_t until; Entity who; Vector3 speed; } g_throw{};
void throwStep(uint64_t t) {
    if (!g_throw.until) return;
    if (t >= g_throw.until || !exists(g_throw.who)) { g_throw.until = 0; return; }
    ENTITY::SET_ENTITY_VELOCITY(g_throw.who, g_throw.speed);
}

// Super jump: the upward speed is held for the first 0.15 s in the air. Safe until a second after landing.
struct { bool on, lifted; uint64_t from, landed; } g_leap{};
void jumpStep(uint64_t t, const Ped& p) {
    if (!g_leap.on) {
        if (!g_on[F_JUMP] || g_go.step || g_fall.end || !PED::IS_PED_JUMPING(p) || !PED::IS_PED_ON_FOOT(p)) return;
        g_leap = {true, false, 0, 0};
    }
    if (!PED::IS_PED_ON_FOOT(p) || g_go.step) { g_leap = {}; return; }
    safe(t + 1000, true);
    const bool air = ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_FALLING(p);
    if (!g_leap.lifted) {
        if (!air) { if (!PED::IS_PED_JUMPING(p)) g_leap = {}; return; }
        if (!g_leap.from) g_leap.from = t;
        if (const Vector3 v = speedOf(p); v.z < 14.f) ENTITY::SET_ENTITY_VELOCITY(p, vec(v.x, v.y, 14.f));
        if (t - g_leap.from >= 150) g_leap.lifted = true;
    } else if (air) g_leap.landed = 0;
    else if (!g_leap.landed) g_leap.landed = t;
    else if (t - g_leap.landed >= 250) g_leap = {};  // safe() still holds for the rest of the second
}

// Running: the game takes a rate of at most 1.15 and ignores more. The rest is a push along the ground, steered to the
// wanted speed; never in the air, where it would fling the player.
struct { uint64_t last; float extra, ramp; } g_run{};
void runStep(uint64_t t, const Ped& p) {
    const float times = float(g_on[F_RUN]) / 100.f, dt = g_run.last ? std::fmin(0.1f, float(t - g_run.last) / 1000.f) : 0.f;
    g_run.last = t;
    PED::SET_PED_MOVE_RATE_OVERRIDE(p, std::fmin(times, 1.15f));
    const float base = TASK::IS_PED_SPRINTING(p) ? 7.f : TASK::IS_PED_RUNNING(p) ? 4.5f : TASK::IS_PED_WALKING(p) ? 1.6f : 0.f;
    const Vector3 v = speedOf(p);
    const float speed = std::sqrt(v.x * v.x + v.y * v.y);
    if (times <= 1.f || base == 0.f || !(speed >= 0.5f * base) || !PED::IS_PED_ON_FOOT(p) || ENTITY::IS_ENTITY_IN_AIR(p) || PED::IS_PED_JUMPING(p) ||
        PED::IS_PED_FALLING(p) || PED::IS_PED_RAGDOLL(p) || PED::IS_PED_SWIMMING(p) || PED::IS_PED_CLIMBING(p) || PED::IS_PED_VAULTING(p) || TASK::IS_PED_GETTING_UP(p)) {
        g_run.extra = g_run.ramp = 0;
        return;
    }
    const float target = base * times, first = (target - base) / 0.8f;  // 0.8 m/s for each unit of force, as measured
    g_run.extra = std::fmax(-first, std::fmin(50.f, g_run.extra + 2.5f * (target - speed) * dt / 0.8f));
    g_run.ramp = std::fmin(1.f, g_run.ramp + dt / 0.3f);
    const float force = std::fmax(0.f, std::fmin(50.f, (first + g_run.extra) * g_run.ramp));
    if (force > 0.f) push(p, v.x / speed * force, v.y / speed * force, 0);
}

#include "more.h"

// A weather preset alone need not issue a bolt. Put one in front of the camera,
 // with a short local wash of light. No explosion, damage or camera shake.
uint64_t nextBolt, litUntil;
bool lightning(uint64_t t){
    if(!alive())return false;
    const auto pos=at(me());
    Vector3 way;
    if(!cameraWay(&way))way=ENTITY::GET_ENTITY_FORWARD_VECTOR(me());
    const float range=160.f+float(rand()%180);
    const auto target=vec(pos.x+range*way.x,pos.y+range*way.y,pos.z);
    const bool aimed=nativeExists(0x2E86A683986BCAC8ull),flash=nativeExists(0xAEF05F7FC9624A4Dull);
    if(aimed)MISC::_FORCE_LIGHTNING_FLASH_AT_COORDS(target);
    if(flash)MISC::FORCE_LIGHTNING_FLASH();
    if(nativeExists(0xF206D80B2D261FB3ull))litUntil=t+230;
    menu_trace::write("WEATHER bolt requested preset=%d directed=%d flash=%d localLight=%d",g_on[F_WEATHER],int(aimed),int(flash),int(litUntil>t));
    return aimed||flash||litUntil>t;
}
void skyStep(uint64_t t,const Ped& p){
    if(nextBolt && t>=nextBolt){
        lightning(t);
        nextBolt=t+(g_on[F_WEATHER]==9?3400:6200)+uint64_t(rand()%4100);
    }
    if(t<litUntil){
        auto pos=at(p);pos.z+=7.f;
        GRAPHICS::DRAW_LIGHT_WITH_RANGE(pos,170,197,255,55.f,4.f*float(litUntil-t)/230.f);
    }
}
// ---- Settings ----
void police(bool off) {
    if (off && g_ownMaxWanted < 0) g_ownMaxWanted = PLAYER::GET_MAX_WANTED_LEVEL();
    PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(me(), off);
    PLAYER::SET_MAX_WANTED_LEVEL(off ? 0 : g_ownMaxWanted > 0 ? g_ownMaxWanted : 5);
    if (!off) g_ownMaxWanted = -1;
}
void apply(int id, int v, const Ped& p) {
    static const char* const WEATHER[] = {"", "sunny", "am_clear", "highpressure", "am_mixed", "fog", "am_fog", "am_heavyrain", "am_thunder_storm", "am_thunder_lightning_au", "am_tropical_storm", "hurricane"};
    const BOOL on = v != 0;
    switch (id) {
    case F_GOD: ENTITY::SET_ENTITY_INVINCIBLE(p, on); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, !on); break;
    case F_STAND:
        PED::SET_PED_CAN_RAGDOLL(p, !on);
        PED::SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT(p, !on);
        if (on) PED::SET_RAGDOLL_BLOCKING_FLAGS(p, RAGDOLL_BLOCK);
        else PED::CLEAR_RAGDOLL_BLOCKING_FLAGS(p, Hash(RAGDOLL_BLOCK));
        break;
    case F_UNSEEN: ENTITY::SET_ENTITY_VISIBLE(p, !on); break;
    case F_NEVER_WANTED: police(on); break;
    case F_IGNORED: PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, on); break;
    case F_AMMO: WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, on); break;
    case F_REGEN: PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER(PLAYER::GET_PLAYER_INDEX(), float(v)); break;
    case F_FREEZE: ENTITY::FREEZE_ENTITY_POSITION(p, on); break;
    case F_WEATHER:
        nextBolt=v>=8?now()+300:0;litUntil=0;
        if (on) MISC::SET_WEATHER_TYPE(hash(WEATHER[v]), TRUE, TRUE, TRUE, 0.f, TRUE, FALSE);
        else MISC::CLEAR_WEATHER_TYPE_PERSIST();
        break;
    case F_CLOCK: CLOCK::PAUSE_CLOCK(on, on); break;
    case F_SPEED: MISC::SET_TIME_SCALE(float(v) / 100.f); break;
    case F_GRAVITY: MISC::SET_GRAVITY_LEVEL(v); break;
    case F_NO_COPS: PED::SET_CREATE_RANDOM_COPS(!on); break;
    case F_NIGHT:
        if (on) GRAPHICS::SET_TRANSITION_TIMECYCLE_MODIFIER(int(hash("EquipmentNightVision")), 0.f);
        else GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
        break;
    case F_WAVES: MISC::WATER_OVERRIDE_SET_STRENGTH(float(v) / 100.f); break;
    case F_PULL: if (!on && exists(g_car)) VEHICLE::SET_VEHICLE_STEER_BIAS(g_car, 0.f); break;
    case F_RUN: if (v == 100) PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f), g_run = {}; break;
    case F_CLUMSY: g_clumsyAt = 0; break;
    case F_FLY: if (!on) stopFlying(); break;
    case F_WATER: if (!on) dropWater(); break;
    case F_BELT: PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, on ? 1 : 0); break;
    case F_KEEP_STARS: g_keptStars = on ? (g_on[id] ? g_keptStars : g_s.wanted) : 0; break;
    case F_THERMAL: vh::invoke<void>(ID_THERMAL, on); break;
    case F_WIND: {
        constexpr float WIND[] = {-1.f, 0.f, 3.f, 6.f, 9.f, 12.f};  // m/s; below 0 = the weather decides
        MISC::SET_WIND_SPEED(WIND[v]);
        break;
    }
    case F_NO_TRAINS: VEHICLE::SET_RANDOM_TRAINS(!on); break;
    case F_NO_BOATS: VEHICLE::SET_RANDOM_BOATS(!on); break;
    case F_STILL: if (!on) letGo(); break;
    case F_GUN: if (v != FREEZE_GUN && g_on[id] == FREEZE_GUN) letGo(); break;
    case F_RIOT: if (!on) endRiot(); break;
    case F_TORNADO: if (!on) g_storm = {}; break;
    default: break;  // done every frame, below
    }
}
void reset() {  // every setting back to normal; update() or undoAll() does the rest
    for (uint32_t i = 0; i < SETTINGS; i++) {
        if(g_ready && (g_s.fx[i]!=FEATURE[i].normal || g_tempUntil[i]))menu_trace::write("RESET %s -> %d",FEATURE[i].key,int(FEATURE[i].normal));
        g_s.fx[i] = FEATURE[i].normal; g_tempUntil[i] = 0;
    }
}
void leavePed() {
    endFall();
    unsafe();
    g_throw = {}, g_leap = {};
    for (int i = 0; i <= F_FREEZE; i++) if (g_on[i] != FEATURE[i].normal) {
        if (exists(g_ped) || i == F_NEVER_WANTED || i == F_REGEN) apply(i, FEATURE[i].normal, g_ped);
        g_on[i] = FEATURE[i].normal;
    }
}
void stopFire() {
    if (g_fireUntil && exists(g_burning)) FIRE::STOP_ENTITY_FIRE(g_burning, TRUE, TRUE);
    g_fireUntil = 0;
}
void undoAll() {
    nextBolt=litUntil=0;
    reset();
    leavePed();
    for (uint32_t i = 0; i < SETTINGS; i++) if (g_on[i] != FEATURE[i].normal) apply(int(i), g_on[i] = FEATURE[i].normal, me());
    stopFire();
}
void begin() {
    reset();
    for (uint32_t i = 0; i < SETTINGS; i++) g_on[i] = FEATURE[i].normal;
    srand(unsigned(GetTickCount64()));
    g_ready = true;
}
void end() {  // before a reload: no waiting
    if (!g_ready) return;
    undoAll();
    if (g_go.step) {
        if (exists(g_go.who) && !g_go.down) put(g_go.who, g_go.from);
        land();
    }
    for (const Make& m : g_make) vh::invoke<void>(ID_MODEL_DONE, m.model);
    g_make.clear();
    remove(g_made);
    remove(g_guards);
    dropWater();
}

void update(uint64_t t) {
    checkRecovery(t); checkProps(t);
    const Ped p = me();
    if (!p.valid()) return;
    if (!same(p, g_ped)) leavePed(), g_ped = p;  // the other character, or a new body after dying
    const bool again = t - g_slowAt >= 500;  // the game puts these back now and then
    if (again) g_slowAt = t;
    for (int i = 0; i < int(SETTINGS); i++) {
        if (g_tempUntil[i] && t >= g_tempUntil[i]) g_tempUntil[i] = 0;
        const int v = now_(i, t);
        if (i == F_FREEZE && g_go.step) continue;  // the trip holds the player already
        if(v!=g_on[i])menu_trace::write("EFFECT %s %d -> %d (plugin setting, not game confirmation)",FEATURE[i].key,g_on[i],v);
        if (v != g_on[i] || (again && v != FEATURE[i].normal && i != F_WEATHER && i != F_CLOCK && i != F_NIGHT && i != F_THERMAL && i != F_CLUMSY)) apply(i, v, p), g_on[i] = v;
    }
    if (g_on[F_RUN] != 100) runStep(t, p);
    if (g_on[F_STAND]) PED::SET_PED_CAN_RAGDOLL(p, FALSE), PED::SET_RAGDOLL_BLOCKING_FLAGS(p, RAGDOLL_BLOCK);
    moreStep(t, p, again);
    if (g_on[F_NEVER_WANTED] && g_s.wanted) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    if (g_on[F_STAMINA] && again) PED::_RESTORE_PED_STAMINA(p, 100.f);
    if (g_on[F_SPEED] != 100) MISC::SET_TIME_SCALE(float(g_on[F_SPEED]) / 100.f);
    if (g_on[F_PANIC]) PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(p);
    if (g_on[F_PULL] && g_s.inside && exists(g_car)) VEHICLE::SET_VEHICLE_STEER_BIAS(g_car, g_on[F_PULL] == 1 ? 0.5f : -0.5f);
    if (const float k = float(g_on[F_TRAFFIC]) / 100.f; k != 1.f) {
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(k);
        VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(k);
        VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(k);
    }
    if (const float k = float(g_on[F_PEOPLE]) / 100.f; k != 1.f) {
        PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(k);
        PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(k);
        PED::_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME(k);
    }
    jumpStep(t, p);
    if (g_on[F_FIELD] && t >= g_fieldAt) g_fieldAt = t + 100, pushAway(float(g_on[F_FIELD]), 12.f, 0.15f);
    if ((g_on[F_QUAKE] || g_on[F_SHAKE]) && t >= g_jolt) {
        g_jolt = t + 350 + uint64_t(rand() % 250);
        CAM::SHAKE_GAMEPLAY_CAM(int(hash("JOLT_SHAKE")), g_on[F_QUAKE] ? 0.15f * float(g_on[F_QUAKE]) : 0.7f);
    }
    if (g_on[F_QUAKE] && t >= g_quakeAt) {
        g_quakeAt = t + 180;
        const float s = float(g_on[F_QUAKE]);
        around(50.f, [&](const Entity& e, const Vector3&, bool person) {
            if (rand() % (person ? 30 : 3)) return;
            if (person) PED::SET_PED_CAN_RAGDOLL(e, TRUE);
            push(e, random(-s, s) * 0.4f, random(-s, s) * 0.4f, s * random(0.2f, person ? 0.9f : 0.6f));
        });
    }
    if (g_on[F_CLUMSY]) {
        if (!g_clumsyAt) g_clumsyAt = t + 1500;
        else if (t >= g_clumsyAt) trip(t,g_clumsyCommand,true), g_clumsyAt = t + 10000 + uint64_t(rand() % 9000);
    }
    if (g_fireUntil && t >= g_fireUntil) stopFire();
    fallStep(t);
    skyStep(t,p);

    throwStep(t);
    if (g_safe.until && t >= g_safe.until) unsafe();
    goStep(t);
    makeStep(t);
}

// ---- Once ----
Status act(const Command& c, bool* later) {
    const auto id = Feature(c.index);
    const int v = int(c.value);
    const uint64_t t = now();
    if (c.index < SETTINGS) {
        if (g_tempUntil[id]) g_tempUntil[id] = 0;  // the owner's word ends a prank
        g_s.fx[id] = v;
        if(id==F_CLUMSY)g_clumsyCommand=c.id;
        if (id == F_GUESTS && !v) for (uint64_t& u : g_tempUntil) u = 0;  // and this ends all of them
        return DONE;
    }
    if (!alive()) {menu_trace::why(c.id,"player unavailable");return REFUSED;}
    const Ped p = me();
    const Vehicle car = carAround(p);
    const Entity body = mover();
    const auto wait = [&](bool ok) { return *later = ok, ok ? DONE : REFUSED; };
    const auto stars = [&](int n) { PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(p, n); };
    if (g_go.step && id != A_HEAL) {menu_trace::why(c.id,"teleport in progress");return REFUSED;}  // on the way somewhere

    switch (id) {
    case A_HEAL:
        ENTITY::SET_ENTITY_HEALTH(p, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE), Entity{}, FALSE, FALSE);
        for (int i = 0; i < 6; i++) if (const float m = PED::VI_GET_PED_VITAL_MAX(p, i); m > 0.f) PED::VI_SET_PED_VITAL(p, m, i);
        return DONE;
    case A_STARS:
        if (g_s.fx[F_NEVER_WANTED] && v) {menu_trace::why(c.id,"Never wanted active");return REFUSED;}
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
        if (v) stars(v);
        return DONE;
    case A_CASH: return addStoryCash() ? DONE : REFUSED;
    case A_FOCUS: PLAYER::VI_CHARGE_SPECIAL_ABILITY(p, 0, 100.f, TRUE, FALSE); return DONE;
    case A_WEAPONS: {
        int gave = 0;
        for (int i = v == 12 ? 0 : WEAPON_GROUP[v]; i < WEAPON_GROUP[v == 12 ? 12 : v + 1]; i++) gave += giveWeapon(p, WEAPONS[i]) != FALSE;
        return gave ? DONE : REFUSED;
    }
    case A_WASH: PED::CLEAR_PED_BLOOD_DAMAGE(p); PED::CLEAR_PED_WETNESS(p); return DONE;
    case A_HOUR: CLOCK::SET_CLOCK_TIME(v, 0, 0, FALSE); return DONE;
    case A_CLEAR: MISC::CLEAR_AREA(at(p), 50.f, 0); return DONE;
    case A_WAYPOINT: {
        if (!HUD::IS_WAYPOINT_ACTIVE()) {menu_trace::why(c.id,"no waypoint");return REFUSED;}
        return go(MAP::_GET_WAYPOINT_COORDS()) ? DONE : REFUSED;
    }
    case A_PLACE: return go(vec(PLACES[v].x, PLACES[v].y, 0)) ? DONE : REFUSED;
    case A_BACK: return g_go.hasLast && go(g_go.last) ? DONE : REFUSED;
    case A_PARTNER: {
        const Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
        if (!exists(o) || same(o, p)) return log("other character: not in the world","",c.id), REFUSED;
        const Vector3 w = at(o);
        char s[90];
        snprintf(s, sizeof s, "other character at %.0f %.0f %.0f", double(w.x), double(w.y), double(w.z));
        log(s,"",c.id);
        return w.z > -100.f && w.z < 3000.f && (w.x != 0.f || w.y != 0.f) && go(w) ? DONE : REFUSED;  // the game parks them off the map
    }
    case A_PED: return wait(make(PERSON, PEDS[v], c.id));
    case A_PROP: return wait(make(THING, PROPS[v], c.id));
    case A_GUARD: return wait(make(GUARD, GUARD_MODEL, c.id));
    case A_REMOVE: remove(g_made); remove(g_guards); return DONE;

    case A_ARMOUR:
        PED::_0x3A50383585BB93AA(p, int(hash("standard_player_armour")));
        if (const float m = PED::VI_GET_PED_VITAL_MAX(p, 1); m > 0.f) return PED::VI_SET_PED_VITAL(p, m, 1), DONE;
        return REFUSED;
    case A_NO_AMMO: WEAPON::_REMOVE_ALL_PED_AMMO(p); return DONE;
    case A_UP: put(body, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(body, vec(0, 0, 8.f))); PHYSICS::ACTIVATE_PHYSICS(body); if (!car.valid()) safe(t + 4000, false); return DONE;
    case A_AHEAD: put(body, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(body, vec(0, car.valid() ? 8.f : 4.f, 0))); PHYSICS::ACTIVATE_PHYSICS(body); return DONE;
    case A_KEEP_SPOT: g_spot = at(body), g_hasSpot = true; return DONE;
    case A_SPOT: return g_hasSpot && go(g_spot) ? DONE : REFUSED;
    case A_SWITCH: {
        const Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
        if (car.valid() || !exists(o) || same(o, p) || ENTITY::IS_ENTITY_DEAD(o)) return REFUSED;
        const Vector3 w = at(o);
        if (w.z < -100.f || w.z > 3000.f) put(o, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0, 2.5f, 0)));  // parked off the map
        leavePed();
        _UNNAMED::_0x0AB768C90340657C(PLAYER::GET_PLAYER_INDEX(), o, FALSE, TRUE, FALSE);  // CHANGE_PLAYER_PED
        return DONE;
    }
    case A_FETCH: {
        const Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
        if (!exists(o) || same(o, p)) return REFUSED;
        put(o, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0, 2.5f, 0)));
        return DONE;
    }
    case A_NEAREST: {
        if (car.valid()) {menu_trace::why(c.id,"requires player on foot");return REFUSED;}
        const Vehicle v2 = nearestVehicle();
        if (!v2.valid()) {menu_trace::why(c.id,"no target vehicle");return REFUSED;}
        PED::SET_PED_INTO_VEHICLE(p, v2, -1);
        return DONE;
    }
    case A_DELETE: {
        if (car.valid() || !exists(g_car)) return REFUSED;
        Entity gone = g_car;
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(gone, TRUE, TRUE);
        ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&gone));
        return DONE;
    }
    case A_TYRES: if (!exists(g_car)) {menu_trace::why(c.id,"no current vehicle");return REFUSED;} for (int n = 0; n < 8; n++) VEHICLE::SET_VEHICLE_TYRE_FIXED(g_car, n); return DONE;
    case A_REFUEL: if (!exists(g_car)) {menu_trace::why(c.id,"no current vehicle");return REFUSED;} vh::invoke<void>(ID_FUEL_LEVEL, g_car, 1.f); return DONE;
    case A_UNLOCK: {  // the nearest vehicle: open, and no key needed
        const Vehicle v2 = car.valid() ? car : nearestVehicle();
        if (!v2.valid()) {menu_trace::why(c.id,"no target vehicle");return REFUSED;}
        VEHICLE::SET_VEHICLE_DOORS_LOCKED(v2, 1);
        vh::invoke<void>(0xE0EF4FFB6A7C23C7ull, v2, FALSE);
        vh::invoke<void>(0xEF7185CF3B34C7C6ull, v2, FALSE);
        return DONE;
    }

    case T_TURN: if (car.valid()) {menu_trace::why(c.id,"requires player on foot");return REFUSED;} ENTITY::SET_ENTITY_HEADING(p, ENTITY::GET_ENTITY_HEADING(p) + PI); return DONE;
    case T_TORNADO: forAWhile(F_TORNADO, 1, 15'000); return DONE;
    case T_METEORS: forAWhile(F_METEORS, 1, 12'000); return DONE;
    case T_THROW: {
        if (g_s.fx[F_FREEZE]) {menu_trace::why(c.id,"player frozen");return REFUSED;}
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(body);
        const float way[5][3] = {{f.x, f.y, 6.f}, {-f.x, -f.y, 6.f}, {0, 0, 16.f}, {-f.y, f.x, 6.f}, {f.y, -f.x, 6.f}};  // forward, back, up, left, right
        if (!car.valid()) trip(t,c.id), safe(t + 3000, false);  // off their feet first; the landing doesn't hurt
        PHYSICS::ACTIVATE_PHYSICS(body);
        g_throw = {t + 250, body, vec(way[v][0] * 14.f, way[v][1] * 14.f, way[v][2])};
        throwStep(t);
        return DONE;
    }
    case T_FALL: return trip(t,c.id) ? DONE : REFUSED;
    case T_CLUMSY: return g_s.fx[F_STAND] ? REFUSED : (g_clumsyCommand=c.id, forAWhile(F_CLUMSY, 1, 30'000), DONE);
    case T_FIELD: forAWhile(F_FIELD, 8, 12'000); return DONE;
    case T_WAVE: pushAway(18.f, 40.f, 0.35f); return DONE;
    case T_FREEZE: if (car.valid()) {menu_trace::why(c.id,"requires player on foot");return REFUSED;} forAWhile(F_FREEZE, 1, 4000); return DONE;
    case T_HANDS: if (car.valid()) {menu_trace::why(c.id,"requires player on foot");return REFUSED;} TASK::TASK_HANDS_UP(p, 4000, Entity{}, -1, 0); return DONE;
    case T_SHAKE: forAWhile(F_SHAKE, 1, 10'000); return DONE;
    case T_QUAKE: forAWhile(F_QUAKE, 5, 10'000); return DONE;
    case T_LIGHTNING: return lightning(t)?DONE:REFUSED;
    case T_STORM: forAWhile(F_WEATHER, 8, 45'000); return DONE;
    case T_MIDNIGHT: CLOCK::SET_CLOCK_TIME(0, 0, 0, FALSE); return DONE;
    case T_SLOW: forAWhile(F_SPEED, 35, 6000); return DONE;
    case T_MOON: forAWhile(F_GRAVITY, 2, 12'000); return DONE;
    case T_PANIC: forAWhile(F_PANIC, 1, 10'000); return DONE;
    case T_DROP: if(car.valid()){menu_trace::why(c.id,"drop requires player on foot");return REFUSED;} return wait(make(DROP, PROPS[2 + rand() % 2], c.id));
    case T_STARS: if (g_s.fx[F_NEVER_WANTED]) {menu_trace::why(c.id,"Never wanted active");return REFUSED;} stars(3); return DONE;
    case T_FIRE:
        stopFire();
        FIRE::START_ENTITY_FIRE(p, 1.f, 0, 0);
        g_burning = p, g_fireUntil = t + 2500;
        return DONE;
    case T_BOOM: FIRE::ADD_EXPLOSION(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0, 14.f, 0)), 2, 1.f, TRUE, FALSE, 1.f); return DONE;
    case T_ATTACK: return wait(make(ENEMY, v == 0 ? PEDS[3] : v == 1 ? PEDS[4] : PEDS[6], c.id));
    default: break;
    }
    if (!car.valid()) {menu_trace::why(c.id,"requires seated player");return REFUSED;}  // the rest needs the player in a car
    switch (id) {
    case A_WANDER:
        if (!v) return stopDriving(), DONE;
        if (!g_s.inside || g_engineHeldOff || g_s.kind == KIND_PLANE || g_s.kind == KIND_HELI || g_s.kind == KIND_TRAIN) return REFUSED;
        TASK::TASK_VEHICLE_DRIVE_WANDER(p, car, 20.f, 786603, FALSE);
        TASK::SET_DRIVE_TASK_CRUISE_SPEED(p, 20.f);
        g_s.autodrive = 2;
        return DONE;
    case A_SEAT: {  // out through the roof; the landing doesn't hurt
        const Vector3 seat = at(p);
        ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(p, car, TRUE);
        TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(p, seat, FALSE, FALSE, FALSE, -1.f);
        safe(t + 9000, false);
        g_throw = {t + 400, p, vec(0, 0, 30.f)};
        return DONE;
    }
    case A_ROTORS: if (g_s.kind != KIND_HELI) {menu_trace::why(c.id,"requires helicopter");return REFUSED;} engine(true); vh::invoke<void>(ID_ROTORS, car); return DONE;
    case T_ROOF: return g_s.roof ? (roofTo(g_s.roof == PART_UP), DONE) : REFUSED;
    case T_SPIN: ENTITY::SET_ENTITY_ANGULAR_VELOCITY(car, vec(0, 0, 9.f)); return DONE;
    case T_BRAKE: VEHICLE::SET_VEHICLE_FORWARD_SPEED(car, 0.f, FALSE); return DONE;
    case T_BOOST: VEHICLE::SET_VEHICLE_FORWARD_SPEED(car, ENTITY::GET_ENTITY_SPEED(car) + 18.f, FALSE); return DONE;
    case T_PULL: forAWhile(F_PULL, 1 + rand() % 2, 5000); return DONE;
    case T_DOORS: for (int d = 0; d < DOORS; d++) VEHICLE::SET_VEHICLE_DOOR_OPEN(car, d, FALSE, FALSE); return DONE;
    case T_RADIO: return g_s.stationCount && radioStationTune(g_s.stations[uint32_t(rand()) % g_s.stationCount]) ? (g_tuned = true, DONE) : REFUSED;
    case T_TYRE: VEHICLE::SET_VEHICLE_TYRE_BURST(car, rand() % 2, TRUE, 1000.f); return DONE;
    case T_EJECT: TASK::TASK_LEAVE_ANY_VEHICLE(p, 0, 0); return DONE;
    default: return REFUSED;
    }
}

Status run(const Command& c, bool* later) {
    const Status s = act(c, later);
    char l[96];
    snprintf(l, sizeof l, "%s %d: %s%s", FEATURE[c.index].key, int(c.value), *later ? "started" : s == DONE ? "done" : "refused", carAround(me()).valid() ? " (in a car)" : "");
    log(l,"",c.id);
    return s;
}

}  // namespace fx
