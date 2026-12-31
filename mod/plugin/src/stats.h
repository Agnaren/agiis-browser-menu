// Jason's and Lucia's stats, their relationship and their money. All of it stays in the player's save.
//
// Training levels live in the story program's memory. How to find and change them, and the attribute, criminal profile
// and relationship calls: Kerosene (MIT, THIRD-PARTY.txt), checked there on game build 1.0.2.1. Every write goes only to a
// record whose whole chain checks out, compares the old bytes first, and is refused on any other build.
#pragma once

namespace stats {

constexpr uint32_t CHARACTER[] = {0x072B3FF4u, 0xD058819Fu}, SCOPE[] = {0x25350E5Cu, 0xB3634B85u}, CRIME_KEY[] = {0x257E5BACu, 0x2FE5AF54u};
constexpr uint64_t ID_CHAR = 0x0CDE8ACB5D22736Dull, ID_ATTR_GET = 0x5BEA2E0B99571F5Aull, ID_ATTR_SET = 0xC9441974E6FA0BD7ull;
constexpr uint64_t ID_SCORE_GET = 0xDBC5FD94E329B1B7ull, ID_SCORE_SET = 0x4FA3A918D3A62600ull, ID_COND_GET = 0x8E7E5529D775CC9Full, ID_COND_SET = 0xB99BA0E3611EFFBBull;
constexpr uint64_t ID_BOND_GET = 0x90E741FD01D39097ull, ID_BOND_SET = 0xE511D254B392363Dull, ID_BOND_GRADE = 0x3F29BC097139E9E0ull;
constexpr int A_WEIGHT = 14, A_MUSCLE = 29, A_HEALTH = 30, A_STAMINA = 31;
constexpr float CRIME_SCORE[] = {0.f, -26.f, -56.f, -85.f};  // Professional, Hardened, Violent, Psycho
constexpr int IRREDEEMABLE = 3;

#if defined(CARLINK_TEST) || defined(CARLINK_FAKES)
inline uintptr_t image() { return fake::image(); }
inline bool known() { return true; }
#else
inline uintptr_t image() { return reinterpret_cast<uintptr_t>(getGameBase()); }
inline bool known() { return gameStoryKnown() && getGameBase(); }
#endif

// ---- The training record ----
struct Value { int level, points, sessions; };
struct Record { uint32_t character; int body, weight, weightPoints; float weightChange; Value strength, cardio; int focusLevel, focusPoints, updateStamp; };
struct MapHeader { uintptr_t type; uint32_t count, capacity; uintptr_t stride, flags, descriptor; };
struct Entry { uint64_t bucket, key; uintptr_t owner; };
struct Owner { uint8_t prefix[12]; uint32_t character, index, scope; uint8_t other[56]; uintptr_t physique; };
static_assert(sizeof(MapHeader) == 40 && sizeof(Entry) == 24 && offsetof(Owner, physique) == 0x50 && offsetof(Record, strength) == 20 && offsetof(Record, focusLevel) == 44);
struct Arena {
    uintptr_t base = 0, size = 0, type = 0;
    bool has(uintptr_t p, size_t n) const { return p >= base && n <= size && p - base <= size - n; }
    bool operator==(const Arena&) const = default;
};
struct Binding { uintptr_t map = 0; uint32_t slot = 0; };

inline Arena g_arena;
inline Binding g_bound[2], g_found[2];
inline bool g_double[2], g_ambiguous[2];
inline uintptr_t g_scan;
inline int g_misses;
inline uint64_t g_retryAt;

inline bool copy(uintptr_t from, void* to, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(from), to, n, &got) && got == n;
}
inline bool replace(uintptr_t at, const void* before, const void* after, size_t n) {
    unsigned char is[16];
    SIZE_T got = 0;
    return n <= sizeof is && copy(at, is, n) && !memcmp(is, before, n) && WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(at), after, n, &got) && got == n;
}
template <class T> bool load(uintptr_t at, T* out) { return g_arena.has(at, sizeof *out) && copy(at, out, sizeof *out); }

inline Arena arenaNow() {
    Arena a;
    const uintptr_t base = image();
    if (!base || !copy(base + 0xABCE178, &a.base, 8) || !copy(base + 0xABCE1B0, &a.size, 8) || !a.base || a.size < 4096 || a.size > 64u << 20 || a.base > UINTPTR_MAX - a.size) return {};
    for (uintptr_t p = a.base; p < a.base + a.size;) {
        MEMORY_BASIC_INFORMATION r{};
        if (!VirtualQuery(reinterpret_cast<const void*>(p), &r, sizeof r) || r.State != MEM_COMMIT || (r.Type != MEM_PRIVATE && r.Type != MEM_MAPPED)
            || (r.Protect != PAGE_READWRITE && r.Protect != PAGE_WRITECOPY)) return {};
        const uintptr_t next = reinterpret_cast<uintptr_t>(r.BaseAddress) + r.RegionSize;
        if (next <= p) return {};
        p = next;
    }
    a.type = base + 0xABC4750;
    return a;
}
inline void forget() {
    g_arena = {};
    for (int w = 0; w < 2; w++) g_bound[w] = g_found[w] = {}, g_double[w] = g_ambiguous[w] = false;
    g_scan = 0;
    g_misses = 0;
    g_retryAt = 0;
}
constexpr int highest(int who) { return who ? 4 : 3; }  // strength: Lucia has one special body above the four levels
inline bool sane(const Value& v, int top) { return v.level >= 0 && v.level <= top && v.points >= 0 && v.sessions >= 0 && v.sessions <= 3; }
inline bool header(uintptr_t p, MapHeader* h) {
    return load(p, h) && h->type == g_arena.type && h->stride == sizeof(Entry) && h->count && h->count <= h->capacity && h->capacity <= 256 && g_arena.has(p, sizeof *h + h->capacity * sizeof(Entry));
}
inline bool resolve(const Binding& b, int who, Record* r, uintptr_t* at) {
    MapHeader h;
    Entry e;
    Owner o;
    if (!b.map || !header(b.map, &h) || b.slot >= h.capacity || !load(b.map + sizeof h + b.slot * sizeof e, &e) || e.key != CHARACTER[who] || !load(e.owner, &o)
        || o.character != CHARACTER[who] || o.index != uint32_t(who) || o.scope != SCOPE[who]) return false;
    if(!g_arena.has(o.physique,8+sizeof(Record)))return false;
    *at = o.physique + 8;
    return load(*at, r) && r->character == CHARACTER[who] && sane(r->strength, highest(who)) && sane(r->cardio, 3) && r->weight >= 0 && r->weight <= 3
        && r->body >= 0 && r->body <= 4 * highest(who) + 3 && r->focusLevel >= 0 && r->focusLevel <= 3 && r->focusPoints >= 0;
}
inline void inspect(uintptr_t p) {
    MapHeader h;
    static Entry entries[256];
    if (!header(p, &h) || !copy(p + sizeof h, entries, h.capacity * sizeof(Entry))) return;
    for (uint32_t i = 0; i < h.capacity; i++) for (int who = 0; who < 2; who++) {
        Record r;
        uintptr_t at, before;
        if (entries[i].key != CHARACTER[who] || !resolve({p, i}, who, &r, &at)) continue;
        if (g_found[who].map && (!resolve(g_found[who], who, &r, &before) || before != at)) g_double[who] = true;  // two of them: neither is trusted
        g_found[who] = {p, i};
    }
}
// Every frame while a phone is there. Searches a little at a time, and rests longer each time it finds nothing.
inline void search(uint64_t t) {
    if (!known() || !me().valid() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT()) return forget();
    static uint64_t s_checkAt;
    if (!g_scan && t < s_checkAt) return;
    s_checkAt = t + 250;
    const Arena a = arenaNow();
    if (!(a == g_arena)) forget(), g_arena = a;
    if (!a.base) return;
    Record r;
    uintptr_t at;
    bool all = true;
    for (int w = 0; w < 2; w++) if (!resolve(g_bound[w], w, &r, &at)) g_bound[w] = {}, all = false;
    if (!g_scan && (all || t < g_retryAt)) return;
    static uintptr_t chunk[0x10000 / 8];
    for (int i = 0; i < 16 && g_scan < a.size; i++) {
        const size_t n = std::min<size_t>(sizeof chunk, a.size - g_scan);
        if (!copy(a.base + g_scan, chunk, n)) return forget();
        for (size_t k = 0; k < n / 8; k++) if (chunk[k] == a.type) inspect(a.base + g_scan + k * 8);
        g_scan += n;
    }
    if (g_scan < a.size) return;
    all = true;
    for (int w = 0; w < 2; w++) {
        g_ambiguous[w] = g_double[w];
        g_bound[w] = g_double[w] ? Binding{} : g_found[w];
        all = resolve(g_bound[w], w, &r, &at) && all;
        g_found[w] = {};
        g_double[w] = false;
    }
    g_scan = 0;
    g_misses = all ? 0 : std::min(g_misses + 1, 5);
    g_retryAt = t + std::min<uint64_t>(5000, 1000ull << std::max(0, g_misses - 1));
    static bool s_said;
    if (all && !s_said) s_said = true, log("found the training levels of Jason and Lucia");
}

// ---- Attributes ----
inline int person(int who) {
    static const bool ok = nativeExists(ID_CHAR) && nativeExists(ID_ATTR_GET) && nativeExists(ID_ATTR_SET);
    return ok && known() ? vh::invoke<int>(ID_CHAR, CHARACTER[who]) : -1;
}
inline int attribute(int id, int which) {
    const int v = id < 0 ? -1 : vh::invoke<int>(ID_ATTR_GET, id, which);
    return v < 0 || v > 1000 ? -1 : v;
}
inline bool setAttribute(int who, int which, int rank) {
    const int id = person(who);
    if (attribute(id, which) < 0) return false;
    vh::invoke<void>(ID_ATTR_SET, id, which, rank);
    if (g_s.lead == uint32_t(who + 1)) {  // a body reads these only when it is made, so tell it as well
        const Ped p = me();
        if (p.valid() && ATTRIBUTE::GET_ATTRIBUTE_RANK(p, which) != rank) ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(p, which, rank);
    }
    return true;
}

inline bool writable(int who, Record* r, uintptr_t* at) { return g_arena.base && arenaNow() == g_arena && resolve(g_bound[who], who, r, at); }
inline void gameStat(int who, uint32_t name, int level) {  // the game's own copy of the level
    uint32_t id[4] = {0x29BF0DEEu, name, SCOPE[who], ~0u};
    const Any key = reinterpret_cast<Any>(id);
    alignas(16) int64_t old = -1;
    if (STATS::STAT_ID_IS_VALID(key) && STATS::STAT_ID_GET_INT(key, reinterpret_cast<Any>(&old)) && int(old) != level) STATS::STAT_ID_SET_INT(key, level);
}
// +10 health for a strength level and +10 stamina for a cardio level, as the game gives them.
inline void reward(int who, int which, int from, int to) {
    const int steps = std::min(to, 3) - std::min(from, 3), old = steps ? attribute(person(who), which) : -1;
    if (old > 0) setAttribute(who, which, std::clamp(old + steps * 10, 1, 1000));
}
inline bool setTraining(int who, uint32_t stat, Value v) {
    Record r;
    uintptr_t at;
    if (!writable(who, &r, &at)) return false;
    if (stat == STAT_FOCUS) {
        const int before[] = {r.focusLevel, r.focusPoints}, after[] = {v.level, v.points};
        if (!replace(at + offsetof(Record, focusLevel), before, after, sizeof after)) return false;
        if (v.level != r.focusLevel) gameStat(who, 0xE391E9E5u, v.level);
        return true;
    }
    if (stat == STAT_CARDIO) {
        if (!replace(at + offsetof(Record, cardio), &r.cardio, &v, sizeof v)) return false;
        if (v.level != r.cardio.level) gameStat(who, 0x151FA137u, v.level), reward(who, A_STAMINA, r.cardio.level, v.level);
        return true;
    }
    if (!sane(v, highest(who)) || !replace(at + offsetof(Record, strength), &r.strength, &v, sizeof v)) return false;
    const int body = std::min(16, 4 * v.level + r.weight);
    if (body != r.body && !replace(at + offsetof(Record, body), &r.body, &body, sizeof body)) {
        replace(at + offsetof(Record, strength), &v, &r.strength, sizeof v);
        return false;
    }
    if (v.level != r.strength.level) {
        constexpr int LOOK[2][5] = {{40, 60, 80, 100, 100}, {40, 60, 80, 90, 100}};
        gameStat(who, 0xBA36579Au, v.level);
        setAttribute(who, A_MUSCLE, LOOK[who][v.level]);
        reward(who, A_HEALTH, r.strength.level, v.level);
    }
    return true;
}
inline bool setWeight(int who, int tier) {
    Record r;
    uintptr_t at;
    if (!writable(who, &r, &at) || attribute(person(who), A_WEIGHT) < 0) return false;
    const int before[] = {r.body, r.weight}, after[] = {std::min(16, 4 * r.strength.level + tier), tier};
    return replace(at + offsetof(Record, body), before, after, sizeof after) && setAttribute(who, A_WEIGHT, 40 + 20 * tier);
}

// ---- The criminal profile ----
inline bool crimeKnown() {
    static const bool ok = nativeExists(ID_SCORE_GET) && nativeExists(ID_SCORE_SET) && nativeExists(ID_COND_GET) && nativeExists(ID_COND_SET);
    return ok && known();
}
inline int crimeOf(float score) { return score > -11.f ? 0 : score > -41.f ? 1 : score > -71.f ? 2 : 3; }

// ---- Relationship: only inside what the story allows, so that range is made wider for the moment of the call ----
__declspec(noinline) inline void bondCall(int points) { vh::invoke<void>(ID_BOND_SET, points, 0); }
__declspec(noinline) inline void gradeCall(int grade) { vh::invoke<void>(ID_BOND_GRADE, grade); }
inline uintptr_t bondObject() {
    uintptr_t o = 0;
    int high = 0, low = 0;
    uint8_t blocked = 0;
    if (!known() || !copy(image() + 0x0A94B7A8, &o, 8) || o < 0x10000 || !copy(o + 0x188, &high, 4) || !copy(o + 0x18C, &low, 4) || !copy(o + 0x191, &blocked, 1)
        || low < 0 || high > 100 || low > high || blocked > 1) return 0;
    return o;
}
inline bool bondWrite(uintptr_t o, int points, bool grade) {
    int *high = reinterpret_cast<int*>(o + 0x188), *low = reinterpret_cast<int*>(o + 0x18C);
    uint8_t* blocked = reinterpret_cast<uint8_t*>(o + 0x191);
    bool ok = false;
    __try {
        const int h = *high, l = *low;
        const uint8_t b = *blocked;
        __try {
            if (!grade) *high = std::max(points, h), *low = std::min(points, l);
            *blocked = 0;
            grade ? gradeCall(points) : bondCall(points);
            ok = true;
        } __finally {
            *high = h; *low = l; *blocked = b;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { ok = false; }
    return ok;
}
inline struct { uint64_t at; int points; uintptr_t object; } g_grade;
inline bool bondKnown() {
    static const bool ok = nativeExists(ID_BOND_GET) && nativeExists(ID_BOND_SET) && nativeExists(ID_BOND_GRADE);
    return ok && known();
}
inline bool setBond(int points, uint64_t t) {
    const uintptr_t o = bondKnown() ? bondObject() : 0;
    if (!o || !bondWrite(o, points, false)) return false;
    g_grade = {t + 250, points, o};
    return true;
}

// Same game-owned stat IDs as gameStat(). Use only when the full training
// record is unavailable. No guessed ranks or writes to an unverified record.
constexpr uint32_t skills[]={0xBA36579Au,0x151FA137u,0xE391E9E5u};
inline bool skillReady(int w){
    return known() && me().valid() && g_link.phoneThere(now()) && !g_ambiguous[w] &&
        !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && !CAM::IS_SCREEN_FADED_OUT();
}
inline int skillRank(int w,uint32_t k){
    if(k>=3 || !skillReady(w))return -1;
#ifdef CARLINK_TEST
    if(fake::word("lazyGym"))return fake::gym[w][k].get();
#endif
    static const bool available=nativeExists(0xE368BC003B701E68ull)&&nativeExists(0x37FD10C1898043D5ull)&&nativeExists(0x6A19A1115B220A20ull);
    if(!available)return -1;
    alignas(16) uint32_t id[4]={0x29BF0DEEu,skills[k],SCOPE[w],~0u};
    const Any key=reinterpret_cast<Any>(id);
    alignas(16) int64_t rank=-1;
    if(!STATS::STAT_ID_IS_VALID(key)||!STATS::STAT_ID_GET_INT(key,reinterpret_cast<Any>(&rank)))return -1;
    return int(rank)>=0 && int(rank)<=(k==0?highest(w):3)?int(rank):-1;
}
// The game persists some ranks one frame (or more) after the setter returns.
// Keep one edit in flight and verify it on the script thread without blocking.
struct NativeUndo {
    int original[6]={-1,-1,-1,-1,-1,-1}, applied[6]={-1,-1,-1,-1,-1,-1};
    bool have()const{for(int v:original)if(v>=0)return true;return false;}
};
inline NativeUndo nativeUndo[2];
constexpr uint32_t nativeStats[]={STAT_STRENGTH,STAT_CARDIO,STAT_FOCUS,STAT_HEALTH,STAT_STAMINA,STAT_MUSCLE};
constexpr int bodyKeys[]={A_HEALTH,A_STAMINA,A_MUSCLE};
inline int currentRank(int w,int k){
    if(k<3)return skillRank(w,k);
    const int val=attribute(person(w),bodyKeys[k-3]);
    return k==5?(val<=100?val:-1):(val>=50?val:-1);
}
inline bool submit(int w,int k,int target){
#ifdef CARLINK_TEST
    if(fake::word("lazyGym") && k<3)return fake::gym[w][k].set(target);
#endif
    if(k>=3)return setAttribute(w,bodyKeys[k-3],target);
    alignas(16) uint32_t id[4]={0x29BF0DEEu,skills[k],SCOPE[w],~0u};
    return !!STATS::STAT_ID_SET_INT(reinterpret_cast<Any>(id),target);
}
struct Verification{
    uint32_t id; int who; bool undo;
    uint64_t deadline,next;
    unsigned mask;
};
inline Verification waiting{};
// ---- What the phone sees and changes ----
inline struct { bool have; Record r; int health, stamina, muscle, weight, condition; float score; } g_before[2];  // as it was before CarLink's first change

inline void pocketRead() {
    const float bond = bondKnown() && bondObject() ? vh::invoke<float>(ID_BOND_GET) : -1.f;
    g_s.bond = std::isfinite(bond) && bond >= 0.f && bond <= 100.f ? int(std::lround(bond)) : -1;
    for (int i = 0; i < 4; i++) g_s.money[i] = int32_t(std::clamp<int64_t>(moneyGet(i), -1, 2'000'000'000));
}
inline void read() {
    for (int w = 0; w < 2; w++) {
        Person& p = g_s.people[w];
        Record r{};
        uintptr_t at;
        const bool ok = g_arena.base && resolve(g_bound[w], w, &r, &at);
        p.stat[STAT_STRENGTH] = ok ? r.strength.level : -1;
        p.stat[STAT_CARDIO] = ok ? r.cardio.level : -1;
        p.stat[STAT_FOCUS] = ok ? r.focusLevel : -1;
        p.stat[STAT_WEIGHT] = ok ? r.weight : -1;
        if(!ok)for(uint32_t k=0;k<3;k++)p.stat[k]=skillRank(w,k);
        static int prior[2]={-1,-1};
        const int mode=ok?1:g_ambiguous[w]?2:(p.stat[0]>=0||p.stat[1]>=0||p.stat[2]>=0)?3:!known()?4:!g_arena.base?5:6;
        if(prior[w]!=mode){
            static const char* names[]={"","full training record","ambiguous record","game stat API","unknown build","story data not ready","waiting for verified levels"};
            menu_trace::write("GYM %s source=%s levels=%d/%d/%d",w?"Lucia":"Jason",names[mode],p.stat[0],p.stat[1],p.stat[2]);
            prior[w]=mode;
        }
        const int id = person(w);
        p.stat[STAT_HEALTH] = attribute(id, A_HEALTH);
        p.stat[STAT_STAMINA] = attribute(id, A_STAMINA);
        p.stat[STAT_MUSCLE] = attribute(id, A_MUSCLE);
        p.stat[STAT_CRIME] = p.stat[STAT_LOST] = -1;
        if (crimeKnown()) {
            const float score = vh::invoke<float>(ID_SCORE_GET, CRIME_KEY[w]);
            if (std::isfinite(score)) p.stat[STAT_CRIME] = crimeOf(score);
            p.stat[STAT_LOST] = vh::invoke<int>(ID_COND_GET, CRIME_KEY[w]) == IRREDEEMABLE;
        }
        p.changed = g_before[w].have || nativeUndo[w].have();
    }
    pocketRead();
}
inline void keepBefore(int w) {
    auto& b = g_before[w];
    uintptr_t at;
    if (b.have || !g_arena.base || !resolve(g_bound[w], w, &b.r, &at)) return;
    const int id = person(w);
    b.health = attribute(id, A_HEALTH); b.stamina = attribute(id, A_STAMINA); b.muscle = attribute(id, A_MUSCLE); b.weight = attribute(id, A_WEIGHT);
    b.score = crimeKnown() ? vh::invoke<float>(ID_SCORE_GET, CRIME_KEY[w]) : NAN;
    b.condition = crimeKnown() ? vh::invoke<int>(ID_COND_GET, CRIME_KEY[w]) : -1;
    b.have = true;
}
inline bool set(int w, uint32_t stat, int v) {
    if(!skillReady(w))return false;
    keepBefore(w);
    if (!g_before[w].have) return false;  // the way back has to be known first
    switch (stat) {
    case STAT_STRENGTH: case STAT_CARDIO: case STAT_FOCUS:
        return v == g_s.people[w].stat[stat] || setTraining(w, stat, {v, 0, 0});
    case STAT_WEIGHT: return setWeight(w, v);
    case STAT_HEALTH: return setAttribute(w, A_HEALTH, v);
    case STAT_STAMINA: return setAttribute(w, A_STAMINA, v);
    case STAT_MUSCLE: return setAttribute(w, A_MUSCLE, v);
    case STAT_CRIME: if (!crimeKnown()) return false; vh::invoke<void>(ID_SCORE_SET, CRIME_KEY[w], CRIME_SCORE[v]); return true;
    case STAT_LOST: if (!crimeKnown()) return false; vh::invoke<void>(ID_COND_SET, CRIME_KEY[w], v ? IRREDEEMABLE : 0); return true;
    default: return false;
    }
}
inline bool back(int w) {
    if(!skillReady(w))return false;
    auto& b = g_before[w];
    if (!b.have) return false;
    bool ok = setTraining(w, STAT_STRENGTH, b.r.strength);
    ok = setTraining(w, STAT_CARDIO, b.r.cardio) && ok;
    ok = setTraining(w, STAT_FOCUS, {b.r.focusLevel, b.r.focusPoints, 0}) && ok;
    ok = setWeight(w, b.r.weight) && ok;
    // Last, because the levels move these too.
    const int own[][2] = {{A_HEALTH, b.health}, {A_STAMINA, b.stamina}, {A_MUSCLE, b.muscle}, {A_WEIGHT, b.weight}};
    for (const auto& [which, v] : own) if (v >= 0) ok = setAttribute(w, which, v) && ok;
    if (std::isfinite(b.score)) vh::invoke<void>(ID_SCORE_SET, CRIME_KEY[w], b.score);
    if (b.condition >= 0) vh::invoke<void>(ID_COND_SET, CRIME_KEY[w], b.condition);
    if (!ok) return false;
    b.have = false;
    return true;
}
inline void finishNative(bool ok,const char* reason){
    auto id=waiting.id;
    waiting={};
    read();
    if(!ok)menu_trace::why(id,reason);
    menu_trace::write("id=%u GYM %s %s",id,ok?"verified":"WARNING",reason);
    g_link.answer(id,ok?DONE:REFUSED);
}
inline void checkNative(uint64_t t){
    if(!waiting.id || t<waiting.next)return;
    int w=waiting.who;
    if(!g_s.cheats || !skillReady(w)){
        finishNative(false,"character or story unavailable before readback");return;
    }
    auto& b=nativeUndo[w];
    for(int k=0;k<6;k++)if(waiting.mask&(1u<<k)){
        const int want=waiting.undo?b.original[k]:b.applied[k];
        const int value=currentRank(w,k);
        if(value==want){
            menu_trace::write("id=%u GYM %s stat=%u verified readback=%d",waiting.id,w?"Lucia":"Jason",nativeStats[k],value);
            if(waiting.undo || value==b.original[k])b.original[k]=b.applied[k]=-1;
            waiting.mask&=~(1u<<k);
        }
    }
    if(!waiting.mask)finishNative(true,"game stat readback");
    else if(t>=waiting.deadline)finishNative(false,"game did not confirm rank in time, check current levels");
    else waiting.next=t+75;
}
// Return true only when this helper owns the command reply.
inline bool startNative(const Command& c,uint64_t t){
    if(c.op!=OP_STAT && c.op!=OP_STAT_BACK)return false;
    const bool undo=c.op==OP_STAT_BACK;
    const int w=int(undo?c.index:c.index>>4);
    auto& b=nativeUndo[w];
    const auto fail=[&](const char* why){menu_trace::why(c.id,why);g_link.answer(c.id,REFUSED);return true;};
    if(waiting.id)return fail("another stat is awaiting readback");
    int slot=-1;
    for(int k=0;k<6;k++)if(nativeStats[k]==(c.index&15))slot=k;
    if(undo?!b.have():(slot<0 || g_bound[w].map || g_before[w].have))return false;
    if(!skillReady(w))return fail("unverified character, ambiguous record or no active browser");
    if(undo && g_before[w].have && !back(w))return fail("full record restore was not confirmed");
    unsigned mask=0;
    for(int k=0;k<6;k++)if(undo?b.original[k]>=0:k==slot){
        const int was=currentRank(w,k), target=undo?b.original[k]:int(c.value);
        if(was<0)return fail("current stat cannot be read");
        if(b.original[k]>=0 && was!=b.applied[k] && was!=b.original[k])
            return fail("stat changed outside the menu, leaving it alone");
        if(was!=target)mask|=1u<<k;
        else if(undo)b.original[k]=b.applied[k]=-1;
        if(!undo && was!=target && b.original[k]<0)b.original[k]=was;
    }
    for(int k=0;k<6;k++)if(mask&(1u<<k)){
        const int target=undo?b.original[k]:int(c.value);
        const bool sent=submit(w,k,target);
        if(!undo)b.applied[k]=target;
        menu_trace::write("id=%u GYM %s stat=%u target=%d setter=%d PENDING readback",c.id,w?"Lucia":"Jason",nativeStats[k],target,int(sent));
    }
    waiting={c.id,w,undo,t+1750,t+30,mask};
    if(!mask)finishNative(true,"already set");
    return true;
}

inline bool run(const Command& c, uint64_t t) {
    char s[96];
    const int v = int(c.value);
    bool ok = false;
    switch (c.op) {
    case OP_STAT: ok = set(int(c.index >> 4), c.index & 15, v); break;
    case OP_STAT_BACK: ok = back(int(c.index)); break;
    case OP_BOND: ok = setBond(v, t); break;
    case OP_MONEY: ok = moneyAdd(int(c.index), v); break;
    default: return false;
    }
    read();
    if(ok && c.op==OP_STAT && (c.index&15)<=STAT_FOCUS)
        ok=g_s.people[c.index>>4].stat[c.index&15]==v;
    if(!ok&&c.op==OP_STAT)menu_trace::why(c.id,"training or stat update unavailable or unconfirmed");
    snprintf(s, sizeof s, "stats: op %u index %u value %d: %s", c.op, c.index, v, ok ? "done" : "refused");
    log(s,"",c.id);
    return ok;
}
inline void update(uint64_t t) {
    checkNative(t);
    if (g_grade.at && t >= g_grade.at) {
        const int p = g_grade.points;
        g_grade.at = 0;
        if (bondObject() == g_grade.object) bondWrite(g_grade.object, p < 21 ? 0 : p < 61 ? 1 : p < 86 ? 2 : 3, true);
    }
    if (!g_s.cheats || !g_link.phoneThere(t)) return;
    const bool lookingForRecord=!g_bound[0].map || !g_bound[1].map;
    search(t);
    static uint64_t s_at;
    if(lookingForRecord && g_bound[0].map && g_bound[1].map)s_at=0;
    if (t >= s_at) s_at = t + 1000, read();
}

}  // namespace stats
