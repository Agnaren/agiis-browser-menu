// The story: which missions are on offer, skipping one, going to another place in the story, and copies of the saves.
// ViceHook does the work (flowRun, saves*). Nothing here changes the story before a copy of the saves was made in this session.
#pragma once
#include "story_list.h"

namespace story {

// The six save calls are newer than the library this mod is linked with.
template <class F> F* hook(const char* name) {
#if defined(CARLINK_TEST) || defined(CARLINK_FAKES)
    return reinterpret_cast<F*>(fake::saves(name));
#else
    const HMODULE m = GetModuleHandleW(L"ViceHook.dll");
    return m ? reinterpret_cast<F*>(reinterpret_cast<void*>(GetProcAddress(m, name))) : nullptr;
#endif
}
inline int saveState() { static const auto f = hook<int()>("savesState"); return f ? f() : -1; }
inline std::string saveSaid() {  // what the last call did
    static const auto f = hook<int(char*, int)>("savesInfo");
    static char s[4096];
    if (!f) return "";
    s[0] = 0;
    f(s, sizeof s);
    std::string all = s;
    for (int i = 0; i < 2; i++) { const size_t n = all.find('\n'); if (n == all.npos) return ""; all.erase(0, n + 1); }
    return all.substr(0, all.find('\n'));
}
inline void readCopies(uint32_t date = 0, uint32_t time = 0, std::string* id = nullptr) {
    static const auto f = hook<int(char*, int)>("savesList");
    static char text[65536];
    g_s.copyCount = 0;
    if (!f) return;
    text[0] = 0;
    f(text, sizeof text);
    for (char* p = text; *p;) {
        char* end = strchr(p, '\n');
        if (!end) break;  // cut off: not a whole one
        *end = 0;
        const char *i = strstr(p, "\"id\": \""), *w = strstr(p, "\"time\": \"");
        unsigned d = 0, h = 0;
        if (i && w && sscanf_s(w + 9, "%8u-%6u", &d, &h) == 2 && d >= 20200101 && h <= 235959) {
            if (g_s.copyCount < MAX_COPIES) g_s.copies[g_s.copyCount++] = {d, h};
            const char* stop = strchr(i + 7, '"');
            if (id && id->empty() && d == date && h == time && stop) id->assign(i + 7, stop);
        }
        p = end + 1;
    }
}

inline void mark(uint32_t* bits, uint32_t node) { for (uint32_t i = 0; i < MISSIONS; i++) if (MISSION[i].node == node) bits[i / 32] |= 1u << i % 32; }
inline bool marked(const uint32_t* bits, uint32_t i) { return bits[i / 32] >> i % 32 & 1; }
inline char g_text[65536];
inline bool ask(const char* line) { g_text[0] = 0; return flowRun(line, g_text, sizeof g_text) == 1; }
// Marks every number in the answer that is a mission. The other lines hold addresses and counts, which match none.
inline void markAll(uint32_t* bits, const char* from) {
    for (const char* p = from; *p;) {
        char* end;
        while (*p == ' ' || *p == '\n') p++;
        const unsigned long long v = strtoull(p, &end, 16);
        if (end - p >= 8 && v <= 0xFFFFFFFF && (!*end || *end == ' ' || *end == '\n')) mark(bits, uint32_t(v));
        while (*p && *p != ' ' && *p != '\n') p++;
    }
}
// False when the story can't be read in this frame. Searches the game's memory, so not every frame.
inline bool read() {
    VhFlow f{};
    static uint32_t nodes[4096];
    if (!gameStoryKnown()) return g_s.story = STORY_UNKNOWN, true;
    if (!getFlowState(&f)) return false;
    const int n = getFlowActiveNodes(nodes, 4096);
    if (n < 0) return false;
    memset(g_s.offered, 0, sizeof g_s.offered);
    memset(g_s.armed, 0, sizeof g_s.armed);
    for (int i = 0; i < std::min(n, 4096); i++) mark(g_s.offered, nodes[i]);
    if (ask("finished 5000")) memset(g_s.finished, 0, sizeof g_s.finished), markAll(g_s.finished, g_text);
    if (ask("arm")) if (const char* a = strstr(g_text, "armed:")) markAll(g_s.armed, a + 6);
    g_s.story = f.busy ? STORY_JUMPING : !f.ticking ? STORY_MISSION : STORY_FREE;
    return true;
}

inline struct { uint32_t id, op, index; int value; uint64_t until, next; bool sent; } g_job;  // one at a time
inline uint64_t g_readAt;

inline bool start(const Command& c, uint64_t t) {
    if (g_job.id) return false;
    if ((c.op == OP_MISSION || c.op == OP_ARM_CLEAR) && !g_s.cheats) return false;
    if (c.op == OP_MISSION && (!MISSION[c.index].named || !g_s.copied)) return false;
    g_job = {c.id, c.op, c.index, int(c.value), t + (c.op >= OP_SAVE_COPY ? 15000 : 4000), t, false};
    return true;
}
inline void end(bool ok) {
    char s[200];
    snprintf(s, sizeof s, "story: op %u index %u value %d: %s", g_job.op, g_job.index, g_job.value, ok ? "done" : "refused");
    log(s);
    g_link.answer(g_job.id, ok ? DONE : REFUSED);
    g_job.id = 0;
}
inline void saveStep(uint64_t t) {
    const int state = saveState();
    if (state < 0) return end(false);
    if (!g_job.sent) {
        if (state == 1) { if (t > g_job.until) end(false); return; }  // ViceHook makes its own copy when the game starts
        int ok = 0;
        if (g_job.op == OP_SAVE_COPY) { if (const auto f = hook<int()>("savesBackup")) ok = f(); }
        else if (g_job.op == OP_SAVE_CANCEL) { if (const auto f = hook<int()>("savesCancel")) ok = f(); }
        else {
            std::string id;
            readCopies(g_job.index, uint32_t(g_job.value), &id);
            const auto f = hook<int(const char*)>("savesRestore");
            if (f && !id.empty()) ok = f(id.c_str());
        }
        if (!ok) return log("the save copy: ", saveSaid().c_str()), end(false);
        g_job.sent = true;
        g_job.next = t + 200;
        return;
    }
    if (state == 1) { if (t > g_job.until) end(false); return; }
    const std::string said = saveSaid();
    log("the save copy: ", said.c_str());
    readCopies();
    g_s.saveState = state;
    bool ok = state == 0;
    if (g_job.op == OP_SAVE_COPY) {
        ok = said == "a new copy is made" || said == "nothing is new since the last copy";
        if (ok) g_s.copied = 1;
    } else if (g_job.op == OP_SAVE_RESTORE) ok = state == 2;
    end(ok);
}
inline void step(uint64_t t) {
    if (!g_job.id) {
        if (g_readAt && t >= g_readAt) g_readAt = read() ? 0 : t + 500;
        return;
    }
    if (t < g_job.next) return;
    g_job.next = t + 200;
    if (g_job.op >= OP_SAVE_COPY) return saveStep(t);
    if (!read()) { if (t > g_job.until) log("the story can't be read right now"), end(false); return; }
    if (g_job.op == OP_STORY) {
        g_s.saveState = saveState();
        readCopies();
        return end(g_s.story != STORY_UNKNOWN);
    }
    if (g_s.story == STORY_UNKNOWN) return end(false);
    g_readAt = t + 1500;  // what follows shows a moment later
    char line[64];
    if (g_job.op == OP_ARM_CLEAR) return end(ask("arm clear"));
    const Mission& m = MISSION[g_job.index];
    const bool offered = marked(g_s.offered, g_job.index);
    if (g_s.story != STORY_FREE || (g_job.value == SKIP_NOW && !offered) || (g_job.value == SKIP_LATER && !m.selfStart)) return end(false);
    if (g_job.value == JUMP) snprintf(line, sizeof line, "jump 0x%08X flags=30 restart=1", m.node);
    else snprintf(line, sizeof line, "%s 0x%08X", g_job.value == SKIP_NOW ? "pass" : "arm", m.node);
    const bool ok = ask(line);
    g_text[150] = 0;
    log("the story: ", g_text);
    end(ok);
}

// Which weapons the player has: a few at a time.
inline void weapons(uint64_t t) {
    static uint32_t s_i;
    static uint64_t s_at;
    static uint32_t s_has[std::size(g_s.guns)];
    if (!g_s.cheats || !g_link.phoneThere(t) || t < s_at || !me().valid()) return;
    for (int k = 0; k < 8 && s_i < GUNS; k++, s_i++) if (WEAPON::HAS_PED_GOT_WEAPON(me(), GUN[s_i], 0, FALSE)) s_has[s_i / 32] |= 1u << s_i % 32;
    if (s_i < GUNS) return;
    memcpy(g_s.guns, s_has, sizeof s_has);
    memset(s_has, 0, sizeof s_has);
    s_i = 0;
    s_at = t + 2500;
}

}  // namespace story
