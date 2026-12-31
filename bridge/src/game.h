// CarLink.exe's end of the shared memory: sends commands to the mod and reads the car's state.
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>
#include "../../shared/protocol.h"
#include "../../shared/kinds.h"
#include "cars.h"
#include "../../shared/diagnostics.h"
#include "names.inc"
#include "stations.inc"

class Game {
public:
    bool open(bool test, const std::wstring& folder) {
        menu_trace::init((folder+L"\\BrowserBridge.log").c_str());
        namesFile_ = folder + L"\\stations.txt";
        cars.open(folder + L"\\cars.txt");
        std::ifstream f(namesFile_);
        for (std::string l; std::getline(f, l);) {  // "id name"
            const size_t space = l.find(' ');
            const auto id = uint32_t(strtoul(l.c_str(), nullptr, 16));
            if (id && space != l.npos && goodName(l.substr(space + 1))) names_[id] = l.substr(space + 1);
        }
        const HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(carlink::Shared), (test ? carlink::testMapping() : std::wstring(carlink::MAPPING_NAME)).c_str());
        if (!map) return false;
        m_ = static_cast<carlink::Shared*>(MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(carlink::Shared)));
        if (!m_) return false;
        uint32_t none = 0;
        if (m_->magic.compare_exchange_strong(none, carlink::MAGIC)) m_->version.store(carlink::VERSION);
        const uint32_t version = m_->version.load();
        if (m_->magic.load() != carlink::MAGIC || (version && version != carlink::VERSION)) return false;
        next_ = GetTickCount();
        std::thread([this] { for (;; Sleep(4)) pump(); }).detach();
        return true;
    }

    bool running() const {
        const uint64_t seen = m_->modAlive.load(), t = GetTickCount64();
        return seen && (seen > t || t - seen < 2000);
    }
    // The pause menu, the map and loading stop every mod. The game's process tells that apart from a closed game.
    bool paused() const { return !running() && m_->modAlive.load() && gameThere_; }

    enum Answer { DONE, REFUSED, INVALID, SILENT, QUEUED, BUSY };  // QUEUED: the mod takes it when the game goes on
    Answer send(uint32_t op, uint32_t index, float value, bool flipper=false) {
        std::unique_lock<std::mutex> l(mutex_);
        next_ = next_ % 0x7ffffffeu + 1u; // zero and ~0u are sentinels
        const uint32_t id = next_ | (flipper ? menu_trace::FLIPPER : 0u);
        carlink::Command c{id, op, index, value};
        if (!carlink::valid(c)){menu_trace::command(c,"INVALID","outside allowed range");return INVALID;}
        const bool later = paused();
        // Boosts and explosions are for now, not for whenever the game goes on.
        if (!running() && !(later && (op < carlink::FIRST_CHEAT || (op >= carlink::OP_PARTS && op <= carlink::OP_LOOK) || (op >= carlink::OP_ROOF && op <= carlink::OP_SIREN)))) {menu_trace::command(c,"BLOCKED",later?"paused":"no game heartbeat");return later ? BUSY : SILENT;}
        const uint32_t head = m_->commandHead.load();
        if (head - m_->commandTail.load() >= carlink::QUEUE) {menu_trace::command(c,"BLOCKED","command queue full");return SILENT;}  // the game is not taking any
        if (op == carlink::OP_LOOK || op == carlink::OP_SPAWN) look_ = id;
        if (!later) waiting_[id] = -1;
        menu_trace::command(c,later?"QUEUED paused":"SENT");
        m_->commands[head % carlink::QUEUE] = c;
        m_->commandHead.store(head + 1, std::memory_order_release);
        if (later) return QUEUED;
        answered_.wait_for(l, std::chrono::milliseconds(op == carlink::OP_PARTS ? 5500 : op == carlink::OP_LOOK ? 9000 : op == carlink::OP_SPAWN ? 14000 : op == carlink::OP_DO || op == carlink::OP_GIVE ? 8500 : op >= carlink::OP_SAVE_COPY ? 17000 : op >= carlink::OP_STORY ? 6000 : 2300), [&] { return waiting_[id] >= 0; });
        const int status = waiting_[id];
        waiting_.erase(id);
        if(status<0)menu_trace::command(c,"TIMEOUT","no reply yet; check plugin log for late result");
        if (status < 0 && int32_t(m_->commandTail.load() - head) <= 0) return QUEUED;  // not taken yet: the game was paused just now
        return status == 0 ? DONE : status == 1 ? REFUSED : status == 2 ? INVALID : SILENT;
    }

    // A setting or an action from features.h, by its name.
    static int feature(const std::string& key) {
        for (uint32_t i = 0; i < carlink::FEATURES; i++) if (key == carlink::FEATURE[i].key) return int(i);
        return -1;
    }
    // The troll buttons, for someone who is not the owner. The owner's switches are asked every time.
    bool guestsMay(int f) const {
        carlink::State s;
        const int level = f < 0 ? 1 : carlink::FEATURE[f].troll;
        return level && running() && read(&s) && s.cheats && s.fx[carlink::F_GUESTS] && (level == 1 || s.fx[carlink::F_ROUGH]);
    }
    std::string guestJson() const {
        carlink::State s{};
        const bool on = running() && read(&s);
        return std::string("{\"guest\":true,\"link\":\"") + (on ? "ok" : paused() ? "paused" : "nogame") + "\",\"open\":" + yes(guestsMay(-1)) + ",\"rough\":" + yes(guestsMay(carlink::T_BOOM)) + ",\"driving\":" + yes(on && s.inside) + "}";
    }
    static constexpr const char* KIND_NAMES[] = {"car", "bike", "bicycle", "quad", "plane", "heli", "boat", "jetski", "train"};
    static_assert(std::size(KIND_NAMES) == carlink::KINDS);
    static std::string models() {  // [["Buffalo","car"],...]
        std::string out = "[";
        for (const auto& c : CAR_NAMES) {
            const auto* k = std::find_if(std::begin(carlink::MODEL_KINDS), std::end(carlink::MODEL_KINDS), [&](const auto& m) { return m.model == c.model; });
            out += std::string(out.size() > 1 ? ",[\"" : "[\"") + c.name + "\",\"" + KIND_NAMES[k == std::end(carlink::MODEL_KINDS) ? 0 : k->kind] + "\"]";
        }
        return out + "]";
    }

    // A saved car: its look on the car being controlled, or a new car in front of the player.
    Answer dress(uint32_t id, bool make, bool plain = false) {  // plain: id is a place in CAR_NAMES, a car as it comes
        Car c;
        if (plain) {
            if (id >= std::size(CAR_NAMES)) return INVALID;
            c.model = CAR_NAMES[id].model;
        } else if (!cars.get(id, &c)) return INVALID;
        {
            std::lock_guard<std::mutex> l(mutex_);
            if (look_) return BUSY;  // the mod still needs the last one
            look_ = ~0u;
            lookAt_ = GetTickCount64();
        }
        carlink::Look& l = m_->look;
        l.modelLow = uint32_t(c.model);
        l.modelHigh = uint32_t(c.model >> 32);
        l.count = uint32_t(std::min<size_t>(c.parts.size(), carlink::MAX_FITTED));
        std::copy_n(c.parts.begin(), l.count, l.parts);
        const Answer a = send(make ? carlink::OP_SPAWN : carlink::OP_LOOK, 0, 0);
        {
            std::lock_guard<std::mutex> g(mutex_);
            if (look_ == ~0u) look_ = 0;  // it was never sent
        }
        carlink::State s;
        if (make && !plain && a == DONE && read(&s) && s.hasCar) cars.made(id, s.car, m_->modPid);
        return a;
    }
    // The car being controlled, as it is now. Model 0: none.
    Car current() {
        using namespace carlink;
        Car c;
        c.when = std::time(nullptr);
        State s;
        const auto g = std::make_unique<Garage>();
        if ((!running() && !paused()) || !read(&s) || !s.hasCar || !copy(m_->garageSeq, m_->garage, g.get()) || g->car != s.car || g->fittedCount > MAX_FITTED) return c;
        c.model = uint64_t(s.modelHigh) << 32 | s.modelLow;
        c.paint = s.paint >= 0 && s.paint <= 0xFFFFFF ? s.paint : -1;
        c.who = s.lead < 3 ? s.lead : 0;
        c.number = s.car;
        c.pid = m_->modPid;
        c.parts.assign(g->fitted, g->fitted + g->fittedCount);
        std::erase(c.parts, 0u);
        std::sort(c.parts.begin(), c.parts.end());
        return c;
    }
    std::string carList() { return cars.json(m_->modPid, name); }
    std::string carCommand(const std::string& body, int* status) {
        const Car now = current();
        return cars.run(body, now, name(now.model), status, name);
    }
    Cars cars;

    // "S" slot|group|name and "P" part|name lines, from parts.txt inside the exe. `text` must stay.
    void names(std::string_view text) {
        while (!text.empty()) {
            std::string_view l = text.substr(0, text.find('\n'));
            text.remove_prefix(std::min(text.size(), l.size() + 1));
            if (l.ends_with('\r')) l.remove_suffix(1);  // built from a copy with Windows line endings
            uint32_t id = 0;
            if (l.size() < 10 || std::from_chars(l.data() + 1, l.data() + 9, id, 16).ec != std::errc{}) continue;
            if (l[0] == 'P') partNames_[id] = l.substr(9);
            else if (const size_t bar = l.find('|'); bar != l.npos) slotNames_.push_back({id, l.substr(9, bar - 9), l.substr(bar + 1)});
        }
    }

    // The parts of the car, as JSON, or "" when they aren't read. Slots without a name stay out: nobody knows what they do.
    std::string garage() {
        using namespace carlink;
        const auto g = std::make_unique<Garage>();
        State s;
        if ((!running() && !paused()) || !read(&s) || !copy(m_->garageSeq, m_->garage, g.get()) || !g->count || g->count > MAX_SLOTS || g->car != s.car) return "";
        const auto part = [&](uint32_t id) {
            const auto n = partNames_.find(id);
            return "[" + std::to_string(id) + ",\"" + (n == partNames_.end() ? "" : std::string(n->second)) + "\"]";
        };
        std::string out = "{\"car\":" + std::to_string(g->car) + ",\"stamp\":" + std::to_string(s.garage) + ",\"slots\":[";
        bool any = false;
        for (const auto& n : slotNames_) for (uint32_t i = 0; i < g->count; i++) {
            const PartSlot& p = g->slots[i];
            if (p.slot != n.id || p.first > MAX_PARTS || p.count > MAX_PARTS - p.first) continue;
            out += (any ? ",{\"id\":" : "{\"id\":") + std::to_string(p.slot) + ",\"group\":\"" + std::string(n.group) + "\",\"name\":\"" + std::string(n.name) + "\",\"now\":" + (p.now ? part(p.now) : "null") + ",\"parts\":[";
            for (uint32_t k = 0; k < p.count; k++) out += (k ? "," : "") + part(g->parts[p.first + k]);
            out += "]}";
            any = true;
        }
        return out + "]}";
    }

    std::atomic<uint32_t> phones = 0;

    // For stations that other mods add: the game gives only a number, so the player can name them. An empty name takes it away.
    bool nameStation(uint32_t index, const std::string& name) {
        carlink::State s;
        if ((!running() && !paused()) || !read(&s) || index >= s.stationCount || index >= carlink::MAX_STATIONS || (!name.empty() && !goodName(name))) return false;
        std::lock_guard<std::mutex> l(namesMutex_);
        if (name.empty()) names_.erase(s.stations[index]);
        else names_[s.stations[index]] = name;
        std::ofstream f(namesFile_, std::ios::trunc);
        for (const auto& [id, n] : names_) f << std::hex << id << ' ' << n << '\n';
        return true;
    }

    // What the app draws, as one line of JSON. Names were checked when they came in, so nothing needs escaping.
    std::string json(int awayPort, const std::string& address, const std::string& home, size_t guests) {
        using namespace carlink;
        State s;
        std::string out = "{\"away\":" + std::to_string(awayPort) + ",\"address\":\"" + address + "\",\"home\":\"" + home + "\",\"guests\":" + std::to_string(guests) + ",\"saved\":" + std::to_string(cars.stamp()) + ",\"link\":\"";
        const bool on = running();
        if ((!on && !paused()) || !read(&s)) return out + "nogame\",\"cheats\":false,\"fx\":{},\"car\":null,\"stations\":[]}";
        out += std::string(on ? "ok" : "paused") + "\",\"cheats\":" + yes(s.cheats) + ",\"lead\":" + std::to_string(s.lead) + ",\"around\":[";
        for (uint32_t i = 0; i < MAX_NEAR && s.around[i]; i++) out += (i ? "," : "") + std::to_string(s.around[i]);
        out += "],\"fx\":{";
        for (uint32_t i = 0; i < SETTINGS; i++) out += std::string(i ? ",\"" : "\"") + FEATURE[i].key + "\":" + std::to_string(s.fx[i]);
        out += "},\"stars\":" + std::to_string(s.wanted) + ",\"stations\":[";
        {
            std::lock_guard<std::mutex> l(namesMutex_);
            for (uint32_t i = 0; i < s.stationCount && i < MAX_STATIONS; i++) {
                out += (i ? ",\"" : "\"") + station(s.stations[i], i) + '"';
            }
        }
        out += "],\"stationIds\":[";
        for (uint32_t i=0;i<s.stationCount && i<MAX_STATIONS;i++)
            out += (i?",":"") + std::to_string(s.stations[i]);
        out += "]";
        if(s.live){
            out += ",\"environment\":{\"hour\":" + std::to_string(s.hour) + ",\"minute\":" + std::to_string(s.minute)
                + ",\"wind\":" + std::to_string(s.wind) + ",\"weather\":" + std::to_string(s.weather & 255) + ",\"skyDetail\":" + std::to_string((s.weather >> 8) & 255)
                + ",\"zone\":" + std::to_string(s.zone) + ",\"hp\":" + std::to_string(s.hp)
                + ",\"underwater\":" + yes(s.submerged) + "}";
        }
        out += ",\"people\":[";
        for (int w = 0; w < 2; w++) {
            out += w ? ",[" : "[";
            for (uint32_t i = 0; i < STATS; i++) out += (i ? "," : "") + std::to_string(s.people[w].stat[i]);
            out += "," + std::to_string(s.people[w].changed ? 1 : 0) + "]";
        }
        out += "],\"bond\":" + std::to_string(s.bond) + ",\"money\":[";
        for (int i = 0; i < 4; i++) out += (i ? "," : "") + std::to_string(s.money[i]);
        out += "],\"guns\":" + marks(s.guns, GUNS) + ",\"story\":{\"state\":" + std::to_string(s.story) + ",\"now\":" + marks(s.offered, MISSIONS) + ",\"done\":" + marks(s.finished, MISSIONS)
            + ",\"armed\":" + marks(s.armed, MISSIONS) + ",\"save\":" + std::to_string(s.saveState) + ",\"copied\":" + yes(s.copied) + ",\"copies\":[";
        for (uint32_t i = 0; i < s.copyCount && i < MAX_COPIES; i++) out += (i ? ",[" : "[") + std::to_string(s.copies[i].date) + "," + std::to_string(s.copies[i].time) + "]";
        out += "]},\"car\":";
        if (!s.hasCar) return out + "null}";
        const char* const signals[] = {"off", "left", "right", "hazard"};
        char paint[8] = "", paint2[8] = "";
        if (s.paint >= 0) snprintf(paint, sizeof paint, "#%06x", s.paint & 0xFFFFFF);
        if (s.paint2 >= 0) snprintf(paint2, sizeof paint2, "#%06x", s.paint2 & 0xFFFFFF);
        out += "{\"name\":\"" + name(uint64_t(s.modelHigh) << 32 | s.modelLow) + "\",\"paint\":\"" + paint + "\",\"paint2\":\"" + paint2 + "\",\"signal\":\"" + signals[s.signal & 3] + '"';
        out += ",\"doors\":" + bits(s.doors, 6) + ",\"windows\":" + bits(s.windows, 4);
        const auto number = [&](const char* k, long long v) { out += std::string(",\"") + k + "\":" + std::to_string(v); };
        number("speed", std::llround(on && std::isfinite(s.speed) ? s.speed : 0.f));
        number("sample", s.sampledMs);
        number("broken", s.live ? s.broken : 0);
        number("radioPower", s.live && s.inside && s.radioVehicle==int32_t(s.car) ? s.radioPower : 0);
        if(s.inside && s.live && (s.kind==KIND_PLANE||s.kind==KIND_HELI)){
            number("heading",s.heading);number("bank",s.bank);number("pitch",s.pitch);
        }
        number("health", std::llround(std::isfinite(s.health) ? s.health : 0.f));
        const char* const parts[] = {"", "up", "down", "moving"};
        out += std::string(",\"kind\":\"") + KIND_NAMES[s.kind < std::size(KIND_NAMES) ? s.kind : 0] + "\",\"roof\":\"" + parts[s.roof & 3] + "\",\"gear\":\"" + parts[s.gear & 3] + '"';
        number("doorCount", s.doorCount); number("siren", s.siren); number("fuel", s.fuel); number("height", std::llround(std::isfinite(s.height) ? s.height : 0.f)); number("wander", s.autodrive == 2);
        number("radio", s.radio); number("limit", s.limit); number("wanted", s.wanted); number("power", s.power); number("grip", s.grip); number("dirt", 0); number("id", s.car); number("garage", s.garage);
        const std::pair<const char*, uint32_t> flags[] = {{"inside", s.inside}, {"twoDoor", s.doors & NO_REAR_DOORS}, {"lock", s.lock}, {"engine", s.engine}, {"lights", s.lights}, {"highbeam", s.highbeam},
            {"interior", s.interior}, {"show", s.show}, {"autoLock", s.autoLock}, {"keepEngine", s.keepEngine}, {"autoLights", s.autoLights}, {"god", s.god},
            {"autoRepair", s.autoRepair}, {"invisible", s.invisible}, {"noPolice", s.noPolice}, {"autodrive", s.autodrive == 1}, {"hasSiren", s.hasSiren}, {"anchor", s.anchor}};
        for (const auto& [k, v] : flags) out += std::string(",\"") + k + "\":" + yes(v);
        return out + "}}";
    }

    std::string pocketStation(const carlink::State& s,uint32_t i){
        if(i>=std::min(s.stationCount,carlink::MAX_STATIONS))return {};
        std::lock_guard<std::mutex> guard(namesMutex_);
        return station(s.stations[i],i);
    }
    bool pocket(carlink::State& s,std::string& model,std::string& radio){
        m_->pocketAlive.store(GetTickCount64());
        if(!running()||!read(&s)||!s.live)return false;
        model=name((uint64_t(s.modelHigh)<<32)|s.modelLow);
        if(s.radio>=0 && uint32_t(s.radio)<std::min(s.stationCount,carlink::MAX_STATIONS)){
            std::lock_guard<std::mutex> l(namesMutex_);
            radio=station(s.stations[s.radio],uint32_t(s.radio));
        }
        return true;
    }
private:
    static bool goodName(const std::string& s) { return Cars::goodName(s); }
    // The player's own name for it, else the game's. Stations that mods add have neither. Under namesMutex_.
    std::string station(uint32_t id, uint32_t i) const {
        if (const auto n = names_.find(id); n != names_.end()) return n->second;
        for (const auto& k : STATIONS) if (k.id == id) return k.name;
        return "Station " + std::to_string(i + 1);
    }
    static std::string yes(uint32_t v) { return v ? "true" : "false"; }
    static std::string marks(const uint32_t* bits, uint32_t n) {  // the numbers of the set bits
        std::string s = "[";
        for (uint32_t i = 0; i < n; i++) if (bits[i / 32] >> i % 32 & 1) s += (s.size() > 1 ? "," : "") + std::to_string(i);
        return s + "]";
    }
    static std::string bits(uint32_t v, int n) {
        std::string s = "[";
        for (int i = 0; i < n; i++) s += (i ? "," : "") + yes(v >> i & 1);
        return s + "]";
    }
    static std::string name(uint64_t model) {
        for (const auto& c : CAR_NAMES) if (c.model == model) return c.name;
        return "Your car";
    }
    bool read(carlink::State* s) const { return copy(m_->stateSeq, m_->state, s); }
    template <class T>
    static bool copy(const std::atomic<uint32_t>& seq, const T& from, T* to) {  // a whole one, never half old and half new
        for (int i = 0; i < 1000; i++) {
            const uint32_t before = seq.load(std::memory_order_acquire);
            if (before & 1) { YieldProcessor(); continue; }
            *to = from;
            std::atomic_thread_fence(std::memory_order_acquire);
            if (seq.load(std::memory_order_relaxed) == before) return true;
        }
        return false;
    }
    // Every car the player gets into goes in the list. Who plays is known half a second later, so wait for that a little.
    void watch() {
        const uint64_t t = GetTickCount64();
        if (t < watchAt_) return;
        watchAt_ = t + 250;
        const DWORD pid = m_->modPid.load();
        if (pid != gamePid_) {
            if (game_) CloseHandle(game_);
            game_ = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr;
            gamePid_ = pid;
            carSeen_ = carDone_ = 0;
            std::lock_guard<std::mutex> l(mutex_);
            look_ = 0;
        }
        if (running()) {  // a reload of the mods loses the command, and with it the answer
            std::lock_guard<std::mutex> l(mutex_);
            if (look_ && look_ != ~0u && m_->commandTail.load() == m_->commandHead.load() && t - lookAt_ > 30'000) look_ = 0;
        }
        gameThere_ = game_ && WaitForSingleObject(game_, 0) == WAIT_TIMEOUT;
        carlink::State s;
        if (!running() || !read(&s) || !s.hasCar || s.car == carDone_) return;
        if (s.car != carSeen_) carSeen_ = s.car, carAt_ = t;
        if (!s.lead && t - carAt_ < 1500) return;
        const Car c = current();
        if (!c.model || c.parts.empty() || c.number != s.car) {
            if (t - carAt_ > 5000) carDone_ = s.car;  // this one can't be read
            return;
        }
        {
            std::lock_guard<std::mutex> l(mutex_);
            if (look_) return;  // it is being made from an entry that is in the list already
        }
        cars.seen(c, name(c.model));
        carDone_ = s.car;
    }
    void pump() {
        watch();
        m_->bridgeAlive.store(GetTickCount64());
        m_->phones.store(phones.load());
        bool any = false;
        {
            std::lock_guard<std::mutex> l(mutex_);
            uint32_t tail = m_->resultTail.load();
            const uint32_t head = m_->resultHead.load(std::memory_order_acquire);
            if (head - tail > carlink::QUEUE) tail = head - carlink::QUEUE;
            for (; tail != head; tail++) {
                const carlink::Result r = m_->results[tail % carlink::QUEUE];
                menu_trace::write("[%s] id=%u REPLY %s",menu_trace::origin(r.id),r.id,r.status==0?"ACCEPTED":r.status==1?"REFUSED":"INVALID");
                if (r.id == look_) look_ = 0;
                if (const auto w = waiting_.find(r.id); w != waiting_.end()) w->second = int(r.status), any = true;
            }
            m_->resultTail.store(tail, std::memory_order_release);
        }
        if (any) answered_.notify_all();
    }

    carlink::Shared* m_ = nullptr;
    std::mutex mutex_;
    std::condition_variable answered_;
    std::map<uint32_t, int> waiting_;  // command id -> its answer, -1 = none yet
    uint32_t next_ = 0, look_ = 0;     // look_: the command that still needs Shared::look, ~0 = being written
    uint64_t watchAt_ = 0, carAt_ = 0, lookAt_ = 0;
    uint32_t carSeen_ = 0, carDone_ = 0;
    DWORD gamePid_ = 0;
    HANDLE game_ = nullptr;
    std::atomic<bool> gameThere_ = false;
    struct SlotName { uint32_t id; std::string_view group, name; };
    std::vector<SlotName> slotNames_;  // in the order the app shows them
    std::unordered_map<uint32_t, std::string_view> partNames_;
    std::mutex namesMutex_;
    std::map<uint32_t, std::string> names_;
    std::wstring namesFile_;
};
