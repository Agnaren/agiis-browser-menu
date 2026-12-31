// The player's cars: every car they get into (automatic), the looks they save, and the ones they import.
// One text file, one line a car, the name last. Share codes are lines like it and come from strangers: everything is checked here,
// and the mod checks every part again before it touches a car.
#pragma once
#include <windows.h>
#include <algorithm>
#include <charconv>
#include <ctime>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>
#include "../../shared/protocol.h"

struct Car {
    uint32_t id = 0;
    char kind = 'a';           // a automatic, s saved, i imported
    uint32_t who = 0;          // 1 Jason, 2 Lucia, 0 not known
    int64_t when = 0;
    uint64_t model = 0;
    int32_t paint = -1;
    std::vector<uint32_t> parts;
    std::string name;
    uint32_t number = 0, pid = 0;  // the real one in this run of the game: State::car
};

class Cars {
public:
    static constexpr size_t MAX_AUTO = 60, MAX_KEPT = 200;
    static bool goodName(const std::string& s) {
        for (const char c : s) if ((c >= 0 && c < 32) || c == 127 || c == '"' || c == '\\') return false;
        return !s.empty() && s.size() <= 40;
    }

    void open(std::wstring file) {
        file_ = std::move(file);
        std::ifstream f(file_);
        for (std::string l; std::getline(f, l);) {
            std::string_view s = l;
            Car c;
            if (s.starts_with("main ")) {
                s.remove_prefix(5);
                if (!number(&s, &main_[0], 10) || !number(&s, &main_[1], 10)) main_[0] = main_[1] = 0;
                continue;
            }
            if (s.size() < 3 || (s[0] != 'a' && s[0] != 's' && s[0] != 'i')) continue;
            c.kind = s[0];
            s.remove_prefix(2);
            if (number(&s, &c.id, 10) && number(&s, &c.who, 10) && number(&s, &c.when, 10) && look(&s, &c) && c.id && c.who < 3) {
                c.name = s;
                if (goodName(c.name)) next_ = std::max(next_, c.id + 1), cars_.push_back(std::move(c));
            }
        }
        for (uint32_t& m : main_) if (!find(m)) m = 0;
    }

    // The player got into this car. The same car, or one that looks the same, is not added twice.
    void seen(const Car& now, const std::string& name) {
        std::lock_guard<std::mutex> l(m_);
        for (const Car& c : cars_) if (c.number == now.number && c.pid == now.pid) return;
        for (Car& c : cars_) if (c.model == now.model && c.parts == now.parts) {
            c.number = now.number, c.pid = now.pid;
            if (c.kind == 'a') c.when = now.when, c.who = now.who ? now.who : c.who;
            return changed();
        }
        add(now, 'a', name);
        changed();
    }

    // One command from the app. *status is for the browser; returns the answer's text. `now` is the car being controlled, model 0 = none.
    std::string run(std::string_view body, const Car& now, const std::string& carName, int* status, std::string (*nameOf)(uint64_t)) {
        std::lock_guard<std::mutex> l(m_);
        *status = 400;
        const std::string_view verb = word(&body);
        if (verb == "save") {
            const std::string name(body.empty() ? carName : body);
            if (!goodName(name)) return "Choose a shorter name.";
            if (!now.model || now.parts.empty()) return *status = 409, "Get in a car first.";
            if (kept() >= MAX_KEPT) return *status = 409, "The list is full. Delete some cars first.";
            Car c = now;
            for (Car& o : cars_) if (o.number == now.number && o.pid == now.pid) o.number = 0;  // the saved one stands for it from here
            *status = 200;
            const uint32_t id = add(c, 's', name);
            changed();
            return std::to_string(id);
        }
        if (verb == "import") {
            Car c;
            std::string code;
            for (const char x : body) if (x != '\r' && x != '\n') code += x;
            std::string_view s = code;
            uint32_t sum = 0;
            while (!s.empty() && s[0] == ' ') s.remove_prefix(1);
            if (word(&s) != "CARLINK1" || !number(&s, &sum, 16) || sum != check(s) || !look(&s, &c)) return "That code isn't complete. Copy all of it, or use the file.";
            std::string name(s);
            while (!name.empty() && name.back() == ' ') name.pop_back();
            if (!goodName(name)) name = nameOf(c.model);
            if (kept() >= MAX_KEPT) return *status = 409, "The list is full. Delete some cars first.";
            c.when = now.when;
            *status = 200;
            const uint32_t id = add(c, 'i', name);
            changed();
            return std::to_string(id);
        }
        if (verb == "main") {
            uint32_t who = 0, id = 0;
            if (!number(&body, &who, 10) || !number(&body, &id, 10) || who < 1 || who > 2 || (id && !find(id))) return "";
            if (Car* c = find(id); c && c->kind == 'a') c->kind = 's';  // a main car stays
            main_[who - 1] = id;
            changed();
            return *status = 200, "";
        }
        uint32_t id = 0;
        if (!number(&body, &id, 10)) return "";
        Car* c = find(id);
        if (!c) return *status = 404, "That car isn't in the list any more.";
        if (verb == "export") {
            const std::string s = line(*c);
            char sum[16];
            snprintf(sum, sizeof sum, "%x ", check(s));
            return *status = 200, "CARLINK1 " + (sum + s);
        }
        if (verb == "rename") {
            if (!goodName(std::string(body))) return "Choose a shorter name.";
            c->name = body;
            if (c->kind == 'a') c->kind = 's';
        } else if (verb == "update") {
            if (now.model != c->model || now.parts.empty()) return *status = 409, "Get in the same kind of car first.";
            c->parts = now.parts, c->paint = now.paint, c->when = now.when;
            if (c->kind == 'a') c->kind = 's';
        } else if (verb == "delete") {
            for (uint32_t& m : main_) if (m == id) m = 0;
            std::erase_if(cars_, [&](const Car& x) { return x.id == id; });
        } else return "";
        changed();
        return *status = 200, "";
    }

    bool get(uint32_t id, Car* out) {
        std::lock_guard<std::mutex> l(m_);
        const Car* c = find(id);
        if (c) *out = *c;
        return c;
    }
    // A car made from an entry: from now on that entry is the one driving around.
    void made(uint32_t id, uint32_t number, uint32_t pid) {
        std::lock_guard<std::mutex> l(m_);
        std::erase_if(cars_, [&](const Car& c) { return c.kind == 'a' && c.id != id && c.number == number && c.pid == pid; });
        if (Car* c = find(id)) c->number = number, c->pid = pid;
        changed();
    }
    uint32_t stamp() const { return stamp_; }

    std::string json(uint32_t pid, std::string (*nameOf)(uint64_t)) {
        std::lock_guard<std::mutex> l(m_);
        std::vector<const Car*> list;
        for (const Car& c : cars_) list.push_back(&c);
        std::stable_sort(list.begin(), list.end(), [](const Car* a, const Car* b) { return a->when > b->when; });
        std::string out = "{\"main\":[" + std::to_string(main_[0]) + "," + std::to_string(main_[1]) + "],\"cars\":[";
        for (const Car* c : list) {
            char paint[8] = "", model[20];
            if (c->paint >= 0) snprintf(paint, sizeof paint, "#%06x", c->paint & 0xFFFFFF);
            snprintf(model, sizeof model, "%llx", static_cast<unsigned long long>(c->model));
            out += (c == list.front() ? "{\"id\":" : ",{\"id\":") + std::to_string(c->id) + ",\"kind\":\"" + c->kind + "\",\"who\":" + std::to_string(c->who) + ",\"when\":" + std::to_string(c->when)
                + ",\"model\":\"" + model + "\",\"car\":\"" + nameOf(c->model) + "\",\"name\":\"" + c->name + "\",\"paint\":\"" + paint + "\",\"parts\":" + std::to_string(c->parts.size())
                + ",\"number\":" + std::to_string(c->pid == pid ? c->number : 0) + "}";
        }
        return out + "]}";
    }

private:
    static std::string_view word(std::string_view* s) {
        const size_t n = std::min(s->find(' '), s->size());
        const std::string_view w = s->substr(0, n);
        s->remove_prefix(std::min(s->size(), n + 1));
        return w;
    }
    template <class T>
    static bool number(std::string_view* s, T* out, int base) {
        const std::string_view w = word(s);
        const auto [p, e] = std::from_chars(w.data(), w.data() + w.size(), *out, base);
        return e == std::errc{} && p == w.data() + w.size() && !w.empty();
    }
    // "model paint part.part.part name", as in the file and in a share code
    static bool look(std::string_view* s, Car* c) {
        if (!number(s, &c->model, 16) || !number(s, &c->paint, 10) || !c->model || c->paint < -1 || c->paint > 0xFFFFFF) return false;
        std::string_view list = word(s);
        while (!list.empty()) {
            const size_t n = std::min(list.find('.'), list.size());
            uint32_t id = 0;
            const auto [p, e] = std::from_chars(list.data(), list.data() + n, id, 16);
            if (e != std::errc{} || p != list.data() + n || !id || c->parts.size() >= carlink::MAX_FITTED) return false;
            c->parts.push_back(id);
            list.remove_prefix(std::min(list.size(), n + 1));
        }
        std::sort(c->parts.begin(), c->parts.end());
        return !c->parts.empty();
    }
    static std::string line(const Car& c) {
        char s[40];
        snprintf(s, sizeof s, "%llx %d ", static_cast<unsigned long long>(c.model), c.paint);
        std::string out = s;
        for (size_t i = 0; i < c.parts.size(); i++) snprintf(s, sizeof s, i ? ".%x" : "%x", c.parts[i]), out += s;
        return out + " " + c.name;
    }
    static uint32_t check(std::string_view s) {  // against half a copy, not against bad intentions
        while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
        uint32_t h = 2166136261u;
        for (const char c : s) h = (h ^ uint8_t(c)) * 16777619u;
        return h;
    }
    size_t kept() const { return size_t(std::count_if(cars_.begin(), cars_.end(), [](const Car& c) { return c.kind != 'a'; })); }
    Car* find(uint32_t id) {
        for (Car& c : cars_) if (id && c.id == id) return &c;
        return nullptr;
    }
    uint32_t add(Car c, char kind, const std::string& name) {
        c.id = next_++;
        c.kind = kind;
        c.name = name;
        cars_.push_back(std::move(c));
        while (cars_.size() - kept() > MAX_AUTO) {
            const auto old = std::min_element(cars_.begin(), cars_.end(), [](const Car& a, const Car& b) { return std::pair(a.kind != 'a', a.when) < std::pair(b.kind != 'a', b.when); });
            cars_.erase(old);
        }
        return next_ - 1;
    }
    void changed() {
        ++stamp_;
        const std::wstring part = file_ + L".new";  // a crash while writing must not cost the old list
        {
            std::ofstream f(part, std::ios::trunc);
            f << "main " << main_[0] << ' ' << main_[1] << '\n';
            for (const Car& c : cars_) f << c.kind << ' ' << c.id << ' ' << c.who << ' ' << c.when << ' ' << line(c) << '\n';
            if (!f.flush()) return;
        }
        MoveFileExW(part.c_str(), file_.c_str(), MOVEFILE_REPLACE_EXISTING);
    }

    std::mutex m_;
    std::wstring file_;
    std::vector<Car> cars_;
    uint32_t main_[2] = {}, next_ = 1;
    std::atomic<uint32_t> stamp_ = 1;
};
