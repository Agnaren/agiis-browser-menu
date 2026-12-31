// Customizing: reads the car's parts for the phone, fits one, and puts back what was there. Part of plugin.cpp.
// How to fit and restore follows Kerosene's Mod Shop (src/vehshop.cpp, vehshop_stock.h; MIT, see THIRD-PARTY.txt).
// One job at a time, a little every frame; a command is answered when the car shows the result.
#pragma once
#include <algorithm>
#include <memory>
#include <vector>
#include "parts.h"

namespace garage {

using Ids = std::vector<uint32_t>;
inline bool has(const Ids& l, uint32_t id) { return std::find(l.begin(), l.end(), id) != l.end(); }

enum Work { IDLE, READ, RIMS, FIT, STOCK, LOOK };
struct Job {
    Work work = IDLE;
    uint32_t command = 0, slot = 0, item = 0, gone = 0;
    size_t at = 0, part = 0;
    uint64_t checkAt = 0, giveUpAt = 0;
};
struct Before { Vehicle v; Ids parts, touched; };  // a car as it was before CarLink's first change

inline Job g_job;
inline Garage g_list;  // what the phone sees
inline Ids g_slots, g_offered;
inline bool g_wheels;
inline std::vector<Before> g_before;
inline Ids g_off, g_on;  // a look being put on: parts still to take off, parts still to add

inline bool sameCar(const Vehicle& a, const Vehicle& b) { return a.a == b.a && a.b == b.b; }
inline bool all(Vehicle v, Ids* out) {
    out->resize(1024);
    const int n = getVehicleParts(v, out->data(), int(out->size()));
    if (n < 0 || n > int(out->size())) return out->clear(), false;
    out->resize(size_t(n));
    return true;
}
inline uint32_t inSlot(const Ids& on, Vehicle v, uint32_t slot) {
    if (const uint32_t item = parts::inSlot(v, slot)) return item;
    for (const uint32_t id : on) if (parts::slotOf(id) == slot) return id;  // a part the slot's own answer leaves out
    return 0;
}
inline Before* before(Vehicle v) {
    for (auto& b : g_before) if (sameCar(b.v, v)) return &b;
    return nullptr;
}
// The car as the player found it. FALSE: its parts can't be read, so they couldn't be put back either.
inline bool see(Vehicle v) {
    if (!before(v)) {
        Before n{v, {}, {}};
        if (!all(v, &n.parts)) return false;
        if (g_before.size() >= 30) g_before.erase(g_before.begin());
        g_before.push_back(std::move(n));
    }
    return true;
}
// Call before changing `slot`.
inline bool remember(Vehicle v, uint32_t slot) {
    if (!see(v)) return false;
    Before* b = before(v);
    if (!has(b->touched, slot)) b->touched.push_back(slot);
    return true;
}

inline void add(uint32_t slot, const Ids& items) {
    if (items.empty() || g_list.count >= MAX_SLOTS) return;
    PartSlot& s = g_list.slots[g_list.count];
    s = {slot, 0, g_list.count ? g_list.slots[g_list.count - 1].first + g_list.slots[g_list.count - 1].count : 0, 0};
    for (const uint32_t id : items) if (s.first + s.count < MAX_PARTS) g_list.parts[s.first + s.count++] = id;
    if (s.count) g_list.count++;
}
inline void showFitted(const Ids& on) {
    g_list.fittedCount = uint32_t(std::min<size_t>(on.size(), MAX_FITTED));
    std::copy_n(on.begin(), g_list.fittedCount, g_list.fitted);
}
inline void readNow(Vehicle v) {
    Ids on;
    all(v, &on);
    showFitted(on);
    for (uint32_t i = 0; i < g_list.count; i++) g_list.slots[i].now = 0;
    for (const uint32_t id : on) {
        const uint32_t slot = parts::slotOf(id);
        for (uint32_t i = 0; i < g_list.count; i++) if (g_list.slots[i].slot == slot && !g_list.slots[i].now) g_list.slots[i].now = id;
    }
    for (uint32_t i = 0; i < g_list.count; i++) if (const uint32_t id = parts::inSlot(v, g_list.slots[i].slot)) g_list.slots[i].now = id;
}

inline void forget(uint32_t car) {  // another car: its list is not read yet
    g_job = {};
    g_list.car = car;
    g_list.count = g_list.fittedCount = 0;
}

// These start a job. FALSE: refused, nothing was started.
inline bool startRead(uint32_t command, Vehicle v) {
    if (g_job.work) return false;
    g_slots.resize(512);
    const int n = parts::list(v, 0, g_slots.data(), int(g_slots.size()));
    if (n <= 0) return false;
    g_slots.resize(size_t(n));
    g_wheels = has(g_slots, parts::RIMS) || has(g_slots, parts::WHEELS) || has(g_slots, parts::TYRES);
    g_offered.clear();
    g_list.count = 0;
    g_job = {};
    g_job.work = READ;
    g_job.command = command;
    return true;
}
inline bool put(uint32_t command, Vehicle v, uint32_t slot, uint32_t item, uint64_t t) {
    Ids on;
    if (g_job.work || !all(v, &on) || !remember(v, slot)) return false;
    const uint32_t now = inSlot(on, v, slot);
    if (item) {
        if (now != item && !addVehiclePart(v, item)) vh::invoke<void>(paint::ID_FIT, v, uint64_t(item), uint64_t(0));
    } else if (now && !removeVehiclePart(v, now)) {
        vh::invoke<void>(paint::ID_REMOVE, v, uint64_t(now));
    }
    g_job = {};
    g_job.work = FIT;
    g_job.command = command;
    g_job.slot = slot;
    g_job.item = item;
    g_job.gone = item ? 0 : now;
    g_job.checkAt = t + 100;
    g_job.giveUpAt = t + 1200;
    return true;
}
inline bool startFit(uint32_t command, Vehicle v, uint32_t item, uint64_t t) {  // only parts that were offered for this car
    for (uint32_t i = 0; i < g_list.count; i++) {
        const PartSlot& s = g_list.slots[i];
        for (uint32_t k = 0; k < s.count; k++) if (g_list.parts[s.first + k] == item) return put(command, v, s.slot, item, t);
    }
    return false;
}
inline bool startSlotStock(uint32_t command, Vehicle v, uint32_t slot, uint64_t t) {
    const Before* b = before(v);
    if (g_job.work || !parts::listed(slot) || !b || !has(b->touched, slot)) return false;
    uint32_t was = 0;
    for (const uint32_t id : b->parts) if (!was && parts::slotOf(id) == slot) was = id;
    return put(command, v, slot, was, t);
}
// The whole car as it was, in the slots CarLink changed. A part the game took off by itself meanwhile goes back on too.
inline bool startStock(uint32_t command, Vehicle v, uint64_t t) {
    const Before* b = before(v);
    Ids on;
    if (g_job.work || !b || !all(v, &on)) return false;
    Ids filled;
    for (const uint32_t id : on) filled.push_back(parts::slotOf(id));
    const auto ours = [&](uint32_t id) { const uint32_t s = parts::slotOf(id); return !s || has(b->touched, s); };
    for (const uint32_t id : on) if (id && !has(b->parts, id) && ours(id)) removeVehiclePart(v, id);
    for (const uint32_t id : b->parts) if (id && !has(on, id) && (ours(id) || !has(filled, parts::slotOf(id)))) addVehiclePart(v, id);
    g_job = {};
    g_job.work = STOCK;
    g_job.command = command;
    g_job.checkAt = t + 500;
    return true;
}

// A saved look. On the same model the car ends up as saved; on another one only the parts made for it go on.
// The wheels' position stays out, and so do parts without a slot: nobody could take those off again.
inline bool startLook(uint32_t command, Vehicle v, const Look& l, bool sameModel) {
    Ids on;
    if (g_job.work || !l.count || l.count > MAX_FITTED || !all(v, &on) || !see(v)) return false;
    const auto usable = [](uint32_t slot) { return slot && slot != parts::WHEELS; };
    Ids slots;
    g_off.clear();
    g_on.clear();
    for (uint32_t i = 0; i < l.count; i++) {
        const uint32_t id = l.parts[i], slot = id ? parts::slotOf(id) : 0;
        if (!usable(slot) || has(slots, slot)) continue;
        if (!vehicleModFits(v, id)) continue;  // made for other cars. Without ViceHook's catalogue it can't tell, so ask the game too
        if (!sameModel && slot != paint::PRIMARY && slot != paint::SECONDARY && slot != parts::RIMS) {
            static uint32_t s_offer[4096];
            const int n = parts::list(v, slot, s_offer, int(std::size(s_offer)));
            if (n <= 0 || std::find(s_offer, s_offer + n, id) == s_offer + n) continue;
        }
        slots.push_back(slot);
        if (!has(on, id)) g_on.push_back(id);
    }
    if (slots.empty()) return false;
    for (const uint32_t id : on) {
        const uint32_t slot = parts::slotOf(id);
        if (usable(slot) && !has(g_on, id) && (has(slots, slot) ? std::find_if(g_on.begin(), g_on.end(), [&](uint32_t n) { return parts::slotOf(n) == slot; }) != g_on.end() : sameModel)) g_off.push_back(id);
    }
    for (const uint32_t s : slots) remember(v, s);
    for (const uint32_t id : g_off) remember(v, parts::slotOf(id));
    g_job = {};
    g_job.work = LOOK;
    g_job.command = command;
    return true;
}

// Once a frame. TRUE: the job is over, *ok says how; the list may have changed.
inline bool step(Vehicle v, uint64_t t, uint32_t* command, bool* ok) {
    Job& j = g_job;
    if (!j.work) return false;
    const auto over = [&](bool good) {
        if (good) readNow(v);
        *command = j.command;
        *ok = good;
        j = {};
        return true;
    };
    if (j.work == READ || j.work == RIMS) {  // hundreds of questions to the game: a few milliseconds of them a frame
        LARGE_INTEGER hz, from, now{};
        QueryPerformanceFrequency(&hz);
        QueryPerformanceCounter(&from);
        now = from;
        static uint32_t s_offer[4096];
        static int s_n;
        do {
            if (j.work == READ && !j.part) {  // the next slot
                if (j.at >= g_slots.size()) {
                    if (!g_wheels) return over(g_list.count > 0);
                    add(parts::ARMOUR, Ids(std::begin(parts::ARMOUR_PARTS), std::end(parts::ARMOUR_PARTS)));
                    j.work = RIMS;
                    j.part = 0;
                    continue;
                }
                const uint32_t slot = g_slots[j.at];
                const bool skip = !parts::listed(slot) || slot == parts::RIMS || slot == parts::ARMOUR;
                s_n = skip ? 0 : parts::list(v, slot, s_offer, int(std::size(s_offer)));
                if (s_n < 0) return over(false);
                g_offered.clear();
            }
            const int n = j.work == RIMS ? int(std::size(parts::RIM_STYLES)) : s_n;
            if (j.part < size_t(n)) {
                const uint32_t id = j.work == RIMS ? parts::RIM_STYLES[j.part] : s_offer[j.part];
                if (id && vehicleModFits(v, id) != 0) g_offered.push_back(id);  // 0: made for other cars
                j.part++;
            }
            if (j.part >= size_t(n)) {
                add(j.work == RIMS ? parts::RIMS : g_slots[j.at], g_offered);
                g_offered.clear();
                if (j.work == RIMS) return over(true);
                j.at++;
                j.part = 0;
            }
            QueryPerformanceCounter(&now);
        } while ((now.QuadPart - from.QuadPart) * 1000 < hz.QuadPart * 3);
        return false;
    }
    if (j.work == LOOK && !j.checkAt) {  // a few parts a frame: all at once would stutter
        for (int i = 0; i < 3; i++) {
            if (!g_off.empty()) removeVehiclePart(v, g_off.back()), g_off.pop_back();
            else if (j.at < g_on.size()) {
                if (!addVehiclePart(v, g_on[j.at])) vh::invoke<void>(paint::ID_FIT, v, uint64_t(g_on[j.at]), uint64_t(0));
                j.at++;
            } else {
                j.checkAt = t + 500;
                break;
            }
        }
        return false;
    }
    if (t < j.checkAt) return false;
    if (j.work == LOOK) {  // good when at least most of it is on
        Ids on;
        all(v, &on);
        size_t there = 0;
        for (const uint32_t id : g_on) there += has(on, id);
        const bool good = there * 2 >= g_on.size();
        if (!good) readNow(v);
        return over(good);
    }
    if (j.work == STOCK) return over(true);
    Ids on;
    all(v, &on);
    if (j.item ? has(on, j.item) || parts::inSlot(v, j.slot) == j.item : !j.gone || !has(on, j.gone)) return over(true);
    return t >= j.giveUpAt && over(false);
}

}  // namespace garage
