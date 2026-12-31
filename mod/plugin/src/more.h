// Part of fx.h: flying, walking on water, what a gun does, and the bigger things in the world. How each works comes from
// ViceMenu and Kerosene (MIT, THIRD-PARTY.txt).
constexpr uint64_t ID_THERMAL = 0xC9A1158E603136A2ull, ID_FUEL_LEVEL = 0x27AF2B2CB362AC7Bull, ID_FUEL_LOWEST = 0x6B5AE56CDDA2D72Aull, ID_ROTORS = 0xEF04CB3267A60B06ull;
uint32_t g_keptStars;
Vector3 g_spot;
bool g_hasSpot;

bool key(int vk) {  // not in the import library, so asked by name. False while the game isn't in front, or its console is open
    static const auto down = reinterpret_cast<BOOL (*)(int)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "keyIsDown")));
    return down && down(vk);
}
bool cameraWay(Vector3* d) {  // from the camera to the player: right whatever unit the game gives its angles in
    const Vector3 c = CAM::GET_GAMEPLAY_CAM_COORD(), p = at(mover());
    const float x = p.x - c.x, y = p.y - c.y, z = p.z + 0.4f - c.z, l = std::sqrt(x * x + y * y + z * z);
    if (!(l > 0.2f)) return false;
    *d = vec(x / l, y / l, z / l);
    return true;
}
// Where the player steers, by keys or by the left stick: x to the right, y ahead, z up, each -1 to 1.
Vector3 steering() {
    float x = float(key('D')) - float(key('A')), y = float(key('W')) - float(key('S')), z = float(key(VK_SPACE)) - float(key(VK_CONTROL));
    VhPad pad{};
    if (getPadState(&pad)) {
        if (std::abs(int(pad.thumbLX)) > 8000) x = pad.thumbLX / 32768.f;
        if (std::abs(int(pad.thumbLY)) > 8000) y = pad.thumbLY / 32768.f;
        if (pad.rightTrigger > 40 || pad.leftTrigger > 40) z = (pad.rightTrigger - pad.leftTrigger) / 255.f;
    }
    return vec(x, y, z);
}

// ---- Flying: held still, not solid, moved a little every frame ----
Ped g_flier;
uint64_t g_flyAt;
void stopFlying() {
    if (exists(g_flier)) {
        ENTITY::SET_ENTITY_COLLISION(g_flier, TRUE, TRUE, FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(g_flier, FALSE);
        PHYSICS::ACTIVATE_PHYSICS(g_flier);
        if (same(g_flier, me())) safe(now() + 7000, false);  // the way down
    }
    g_flier = {};
}
void flyStep(uint64_t t, const Ped& p) {
    if (g_go.step) return;
    if (carAround(p).valid() || ENTITY::IS_ENTITY_DEAD(p)) return stopFlying();
    const float dt = g_flier.valid() ? std::fmin(0.1f, float(t - g_flyAt) / 1000.f) : 0.f, speed = g_on[F_FLY] == 1 ? 5.f : g_on[F_FLY] == 2 ? 15.f : 45.f;
    g_flier = p, g_flyAt = t;
    ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    ENTITY::SET_ENTITY_COLLISION(p, FALSE, FALSE, FALSE);
    const Vector3 s = steering();
    Vector3 d;
    if ((s.x == 0.f && s.y == 0.f && s.z == 0.f) || !cameraWay(&d)) return;
    const float flat = std::fmax(0.05f, std::sqrt(d.x * d.x + d.y * d.y)), k = speed * dt * (key(VK_SHIFT) ? 3.f : 1.f);
    const Vector3 a = at(p);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(p, vec(a.x + (d.x * s.y + d.y / flat * s.x) * k, a.y + (d.y * s.y - d.x / flat * s.x) * k, a.z + (d.z * s.y + s.z) * k), FALSE, FALSE, FALSE, 0.f);
}

// ---- Walking on water: nine unseen blocks around the player. The one underfoot must never move, or it throws the player ----
constexpr uint64_t WATER_BLOCK = 0x14FA14D4021F0FF4ull;
constexpr float CELL = 4.5f;
struct Block { Entity e; int x, y; bool placed; };
Block g_blocks[9];
float g_waterLevel;
uint64_t g_blockAt;
bool g_onWater;
void dropWater() {
    for (Block& b : g_blocks) {
        if (exists(b.e)) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&b.e));
        b = {};
    }
    g_onWater = false;
}
void putBlock(Block& b, float x, float y, float z) { ENTITY::SET_ENTITY_COORDS_NO_OFFSET(b.e, vec(x, y, z), FALSE, FALSE, FALSE, 0.f); }
void waterStep(uint64_t t, const Ped& p) {
    const Vector3 a = at(p);
    alignas(16) float h[4] = {};
    const bool over = !carAround(p).valid() && WATER::GET_WATER_HEIGHT_NO_WAVES(a, reinterpret_cast<Any>(h)) && a.z > h[0] - 2.f && a.z < h[0] + 3.f;
    if (!over) {
        if (g_onWater) for (Block& b : g_blocks) if (exists(b.e)) b.placed = false, putBlock(b, a.x, a.y, a.z - 50.f);  // out of the way of boats
        g_onWater = false;
        return;
    }
    const float top = h[0] - 0.5f;
    if (!g_onWater || std::fabs(top - g_waterLevel) > 0.5f) {
        g_waterLevel = top;
        for (Block& b : g_blocks) if (b.placed && exists(b.e)) putBlock(b, b.x * CELL, b.y * CELL, top);
    }
    g_onWater = true;
    for (Block& b : g_blocks) if (!exists(b.e) && t >= g_blockAt) {  // one a frame
        b = {};
        if (!(vh::invoke<uint64_t>(ID_MODEL_LOADED, WATER_BLOCK) & 0xFF)) { vh::invoke<void>(ID_REQUEST_MODEL, WATER_BLOCK, FALSE); break; }
        if (!spawnObject(WATER_BLOCK, vec(a.x, a.y, a.z - 50.f), &b.e)) { b = {}; g_blockAt = t + 30'000; log("walk on water: the game refused a block"); break; }
        ENTITY::FREEZE_ENTITY_POSITION(b.e, TRUE);
        ENTITY::SET_ENTITY_VISIBLE(b.e, FALSE);
        break;
    }
    const int cx = int(std::floor(a.x / CELL + 0.5f)), cy = int(std::floor(a.y / CELL + 0.5f));
    for (int n = 0; n < 9; n++) {
        const int x = cx + n % 3 - 1, y = cy + n / 3 - 1;
        bool there = false;
        for (const Block& b : g_blocks) there |= b.placed && b.x == x && b.y == y;
        if (!there) for (Block& b : g_blocks) if (exists(b.e) && !(b.placed && std::abs(b.x - cx) <= 1 && std::abs(b.y - cy) <= 1)) {
            b.x = x, b.y = y, b.placed = true;
            putBlock(b, x * CELL, y * CELL, g_waterLevel);
            break;
        }
    }
    if (PED::IS_PED_SWIMMING(p) || (ENTITY::IS_ENTITY_IN_WATER(p) && a.z - 1.f < h[0] - 0.8f))
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(p, vec(a.x, a.y, h[0] + 1.05f), FALSE, FALSE, FALSE, 0.f);
}

// ---- What the player's shots do ----
std::vector<Entity> g_still;  // held still by the freeze gun or by "everyone stands still"
bool in(const std::vector<Entity>& list, const Entity& e) { return std::any_of(list.begin(), list.end(), [&](const Entity& f) { return same(e, f); }); }
enum Gun { NORMAL_GUN, ONE_SHOT, EXPLOSIVE, PUSH_GUN, DELETE_GUN, FREEZE_GUN, FIRE_GUN };
bool ownThing(const Entity& e) {
    if (same(e, me()) || same(e, g_car)) return true;
    for (const Entity& g : g_guards) if (same(e, g)) return true;
    const Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
    return o.valid() && same(e, o);
}
void gunStep(const Ped& p) {
    if (!PED::IS_PED_SHOOTING(p)) return;
    alignas(16) Entity target{};
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) || !exists(target) || ownThing(target)) return;
    const bool person = ENTITY::IS_ENTITY_A_PED(target) != FALSE;
    switch (g_on[F_GUN]) {
    case ONE_SHOT: if (person) ENTITY::SET_ENTITY_HEALTH(target, 0, p, FALSE, FALSE); break;
    case EXPLOSIVE: FIRE::ADD_EXPLOSION(at(target), 2, 1.f, TRUE, FALSE, 0.5f); break;
    case PUSH_GUN:
        if (Vector3 d; cameraWay(&d)) {
            if (person) PED::SET_PED_CAN_RAGDOLL(target, TRUE);
            const float k = person ? 40.f : 25.f;
            push(target, d.x * k, d.y * k, k / 4 + d.z * k);
        }
        break;
    case DELETE_GUN:
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(target, TRUE, TRUE);
        ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&target));
        break;
    case FREEZE_GUN:
        ENTITY::FREEZE_ENTITY_POSITION(target, TRUE);
        if (!in(g_still, target)) g_still.push_back(target);
        break;
    case FIRE_GUN: FIRE::START_ENTITY_FIRE(target, 1.f, 0, 0); break;
    default: break;
    }
}

// ---- Everyone stands still; everyone fights ----
std::vector<Entity> g_rioters;
void letGo() {
    for (const Entity& e : g_still) if (exists(e)) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE), PHYSICS::ACTIVATE_PHYSICS(e);
    g_still.clear();
}
void stillStep() {
    std::erase_if(g_still, [](const Entity& e) { return !exists(e); });
    around(80.f, [](const Entity& e, const Vector3&, bool person) {
        if (in(g_still, e) || ownThing(e) || (person && PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE))) return;
        ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
        g_still.push_back(e);
    });
}
void endRiot() {
    for (const Entity& e : g_rioters) if (exists(e)) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, FALSE), TASK::CLEAR_PED_TASKS(e, FALSE, FALSE);
    g_rioters.clear();
}
void riotStep() {
    std::erase_if(g_rioters, [](const Entity& e) { return !exists(e); });
    std::vector<Entity> crowd;
    around(60.f, [&](const Entity& e, const Vector3&, bool person) {
        if (person && crowd.size() < 24 && !ownThing(e) && !ENTITY::IS_ENTITY_DEAD(e)) crowd.push_back(e);
    });
    if (crowd.size() < 2) return;
    for (size_t i = 0; i < crowd.size(); i++) {
        const Entity& e = crowd[i];
        if (!in(g_rioters, e)) {
            if (i % 3 == 0) giveWeapon(e, GUARD_GUN);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, TRUE);
            g_rioters.push_back(e);
        }
        const Entity& other = crowd[(i + 1 + size_t(rand()) % (crowd.size() - 1)) % crowd.size()];
        if (!PED::IS_PED_IN_COMBAT(e, other)) TASK::TASK_COMBAT_PED(e, other, 0, 0, 0, 0);
    }
}

// ---- A tornado: wanders near the player; what it reaches goes round, up, and out at the top ----
struct { bool on; Vector3 c, to; uint64_t last, turn, scan; std::vector<Entity> caught; } g_storm{};
void tornadoStep(uint64_t t, const Ped& p) {
    const Vector3 a = at(p);
    if (!g_storm.on) {
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(p);
        g_storm.on = true, g_storm.c = vec(a.x + f.x * 35.f, a.y + f.y * 35.f, a.z), g_storm.last = t;
    }
    const float dt = std::fmin(0.1f, float(t - g_storm.last) / 1000.f);
    g_storm.last = t;
    if (t >= g_storm.turn) {
        const float w = random(0, 2 * PI), r = random(12.f, 45.f);
        g_storm.to = vec(a.x + std::cos(w) * r, a.y + std::sin(w) * r, a.z), g_storm.turn = t + 6000;
    }
    const float dx = g_storm.to.x - g_storm.c.x, dy = g_storm.to.y - g_storm.c.y, l = std::sqrt(dx * dx + dy * dy);
    if (l > 1.f) g_storm.c.x += dx / l * 7.f * dt, g_storm.c.y += dy / l * 7.f * dt;
    g_storm.c.z = a.z;
    if (t >= g_storm.scan) {
        g_storm.scan = t + 250;
        g_storm.caught.clear();
        around(80.f, [&](const Entity& e, const Vector3& q, bool person) {
            const float x = q.x - g_storm.c.x, y = q.y - g_storm.c.y;
            if (x * x + y * y > 15.f * 15.f || q.z - g_storm.c.z > 28.f || ownThing(e)) return;
            if (person) PED::SET_PED_CAN_RAGDOLL(e, TRUE); else PHYSICS::ACTIVATE_PHYSICS(e);
            g_storm.caught.push_back(e);
        });
    }
    for (const Entity& e : g_storm.caught) if (exists(e)) {
        const Vector3 q = at(e);
        float x = q.x - g_storm.c.x, y = q.y - g_storm.c.y;
        const float r = std::fmax(0.3f, std::sqrt(x * x + y * y)), h = q.z - g_storm.c.z;
        x /= r, y /= r;
        if (h > 25.f) ENTITY::SET_ENTITY_VELOCITY(e, vec(x * 16.f, y * 16.f, 4.f));
        else { const float pull = (r - (3.f + h * 0.3f)) * 2.f; ENTITY::SET_ENTITY_VELOCITY(e, vec(-y * 18.f - x * pull, x * 18.f - y * pull, 7.f)); }
    }
}

Vehicle nearestVehicle() {
    Vehicle best{};
    float d = 1e9f;
    const Vector3 c = at(me());
    around(40.f, [&](const Entity& e, const Vector3& p, bool person) {
        const float x = p.x - c.x, y = p.y - c.y, z = p.z - c.z, now2 = x * x + y * y + z * z;
        if (!person && now2 < d && !ENTITY::IS_ENTITY_DEAD(e)) d = now2, best = e;
    });
    if (exists(g_car)) {  // around() leaves the player's own out
        const Vector3 p = at(g_car);
        const float x = p.x - c.x, y = p.y - c.y, z = p.z - c.z;
        if (x * x + y * y + z * z < std::fmin(d, 1600.f)) best = g_car;
    }
    return best;
}

// ---- On the vehicle: fuel, top speed, flying ----
struct { bool fuel, fly; int top; } g_carHas{};
void leaveCar() {  // before another one, and when all goes off
    if (exists(g_car)) {
        if (g_carHas.fuel) vh::invoke<void>(ID_FUEL_LOWEST, g_car, 0.f);
        if (g_carHas.top) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(g_car, 0.f);
        if (g_carHas.fly) VEHICLE::SET_VEHICLE_GRAVITY(g_car, TRUE);
    }
    g_carHas = {};
}
void carStep(bool again) {
    if (!exists(g_car)) return;
    const bool fuel = g_on[F_FUEL] != 0, fly = g_on[F_CAR_FLY] && g_s.inside;
    const int top = g_s.kind == KIND_PLANE || g_s.kind == KIND_HELI ? 0 : g_on[F_TOP];
    if (fuel != g_carHas.fuel || (fuel && again)) vh::invoke<void>(ID_FUEL_LOWEST, g_car, fuel ? 1.f : 0.f), g_carHas.fuel = fuel;
    if (top != g_carHas.top) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(g_car, float(top)), g_carHas.top = top;
    if (fly != g_carHas.fly) VEHICLE::SET_VEHICLE_GRAVITY(g_car, !fly), g_carHas.fly = fly;
    Vector3 d;
    if (!fly || g_go.step || g_throw.until || !cameraWay(&d)) return;
    const Vector3 s = steering();
    const float k = s.y > 0.f ? s.y * 40.f : s.y * 15.f;
    ENTITY::SET_ENTITY_VELOCITY(g_car, vec(d.x * k, d.y * k, d.z * k + s.z * 12.f));
}

uint64_t g_meteorAt, g_riotAt;
void moreStep(uint64_t t, const Ped& p, bool again) {
    if (g_on[F_FLY]) flyStep(t, p);
    if (g_on[F_WATER] && !g_on[F_FLY] && !g_go.step) waterStep(t, p);
    if (g_on[F_GUN]) gunStep(p);
    if (g_on[F_FOCUS] && again && PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, 0) < 100.f) PLAYER::VI_CHARGE_SPECIAL_ABILITY(p, 0, 100.f, TRUE, FALSE);
    if (g_on[F_KEEP_STARS] && again && !g_on[F_NEVER_WANTED] && g_s.wanted != g_keptStars) {
        if (g_s.wanted > g_keptStars) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
        if (g_keptStars) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(p, int(g_keptStars));
    }
    if (g_on[F_STILL] && again) stillStep();
    if (g_on[F_RIOT] && t >= g_riotAt) g_riotAt = t + 2000, riotStep();
    if (g_on[F_METEORS] && t >= g_meteorAt) {
        g_meteorAt = t + 650;
        const Vector3 a = at(p);
        const float w = random(0, 2 * PI), r = random(14.f, 60.f);
        FIRE::ADD_EXPLOSION(vec(a.x + std::cos(w) * r, a.y + std::sin(w) * r, a.z), 0, 1.f, TRUE, FALSE, 0.4f);
    }
    if (g_on[F_TORNADO]) tornadoStep(t, p);
    carStep(again);
}
