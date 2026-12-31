// The web server: the app's files, pairing, commands and the live state. Two doors:
//   home  plain http, answers only addresses on the home network, and the only place to pair
//   away  https for a forwarded port, off by default. No pairing at all: only a phone's key or a one-time link works
#pragma once
#include "tls.h"
#include <ws2tcpip.h>
#include <atomic>
#include <charconv>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include "auth.h"
#include "game.h"
#include "internet.h"
#include "resource.h"

struct Request { std::string method, path, body, key, host; bool close = false; };

class Server {
public:
    Server(Game& g, Auth& a) : game_(g), auth_(a) {}

    // One door on `port`. The thread ends when stop() closes it.
    bool start(bool away, uint16_t port, CredHandle* cred) {
        const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) return false;
        BOOL only = TRUE;  // or another program could share the port and read what phones send
        setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<char*>(&only), sizeof only);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(port);
        if (thisPcOnly) a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(s, 32)) return closesocket(s), false;
        Door& d = door_[away];
        d.listener = s;
        d.port = port;
        d.open = true;
        const uint32_t run = ++d.run;
        std::thread([=, this] { accept(away, s, run, cred); }).detach();
        return true;
    }
    void stop(bool away) {
        Door& d = door_[away];
        if (!d.open.exchange(false)) return;
        ++d.run;
        closesocket(d.listener);
    }
    Internet internet;
    // What the window chose, for the links the app makes. Set by main before every draw.
    void places(const std::string& home, const std::string& away) { Lock l(mutex_); homePlace_ = home; awayPlace_ = away; }
    std::string homePlace() { Lock l(mutex_); return homePlace_; }
    std::string awayPlace() { Lock l(mutex_); return awayPlace_; }
    bool thisPcOnly = false;  // for tests: nothing else on the network can connect
    int port(bool away) const { return door_[away].open ? int(door_[away].port) : 0; }

private:
    struct Door {
        SOCKET listener = INVALID_SOCKET;
        std::atomic<uint16_t> port = 0;
        std::atomic<bool> open = false;
        std::atomic<uint32_t> run = 0;       // changes when the door closes: its connections end
        std::map<uint32_t, int> perAddress;  // under mutex_
        int total = 0;
    };
    // Separate limits, so a flood from the internet can't lock out the home network.
    static constexpr int MAX_TOTAL = 40, MAX_PER_ADDRESS = 10;

    static bool homeAddress(uint32_t ip) {
        return ip >> 24 == 10 || ip >> 24 == 127 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8 || ip >> 16 == 0xA9FE;
    }

    void accept(bool away, SOCKET listener, uint32_t run, CredHandle* cred) {
        Door& d = door_[away];
        for (;;) {
            sockaddr_in from{};
            int n = sizeof from;
            const SOCKET s = ::accept(listener, reinterpret_cast<sockaddr*>(&from), &n);
            if (d.run != run) { if (s != INVALID_SOCKET) closesocket(s); return; }
            if (s == INVALID_SOCKET) { Sleep(20); continue; }
            const uint32_t ip = ntohl(from.sin_addr.s_addr);
            {
                Lock l(mutex_);
                if ((!away && !homeAddress(ip)) || d.total >= MAX_TOTAL || d.perAddress[ip] >= MAX_PER_ADDRESS) {
                    if (!d.perAddress[ip]) d.perAddress.erase(ip);
                    closesocket(s);
                    continue;
                }
                d.total++;
                d.perAddress[ip]++;
            }
            std::thread([=, this, &d] {
                DWORD wait = 10'000;
                setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&wait), sizeof wait);
                setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<char*>(&wait), sizeof wait);
                BOOL now = TRUE;
                setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&now), sizeof now);
                {
                    std::optional<Tls> tls;
                    if (away) tls.emplace(s, cred);
                    if (!away || tls->handshake(GetTickCount64() + 10'000)) Connection{*this, s, tls ? &*tls : nullptr, away, run}.serve();
                }
                closesocket(s);
                Lock l(mutex_);
                d.total--;
                if (!--d.perAddress[ip]) d.perAddress.erase(ip);
            }).detach();
        }
    }

    struct Connection {
        Server& server;
        SOCKET s;
        Tls* tls;
        bool away;
        uint32_t run;
        std::string in{};

        bool open() const { return server.door_[away].run == run; }
        bool write(const std::string& b) { return tls ? tls->write(b.data(), b.size()) : sendAll(s, b.data(), b.size()); }
        bool more() {
            if (tls) return tls->read(&in);
            char b[4096];
            const int k = recv(s, b, sizeof b, 0);
            if (k > 0) in.append(b, size_t(k));
            return k > 0;
        }

        void serve() {
            for (int i = 0; i < 1000 && open(); i++) {
                Request r;
                const int status = read(&r);
                if (!status) return;
                if (status != 200) { answer(status, "", true); return; }
                if (!handle(r) || r.close) return;
            }
        }

        // 200, an error status, or 0 when there is nobody to answer.
        int read(Request* r) {
            const uint64_t deadline = GetTickCount64() + 20'000;  // a trickle of bytes must not hold a place for ever
            size_t end;
            while ((end = in.find("\r\n\r\n")) == std::string::npos) {
                if (in.size() > 8192) return 431;
                if (GetTickCount64() > deadline || !more()) return 0;
            }
            if (end > 8192) return 431;
            const std::string head = in.substr(0, end);
            in.erase(0, end + 4);
            const size_t line = head.find("\r\n");
            const std::string first = head.substr(0, line);
            const size_t a = first.find(' '), b = first.rfind(' ');
            if (a == std::string::npos || a == b || (first.substr(b + 1) != "HTTP/1.1" && first.substr(b + 1) != "HTTP/1.0")) return 400;
            r->method = first.substr(0, a);
            r->path = first.substr(a + 1, b - a - 1);
            r->path = r->path.substr(0, r->path.find('?'));
            r->close = first.back() == '0';
            size_t length = 0;
            bool hasLength = false;
            for (size_t at = line; at != std::string::npos && at < head.size();) {
                at += 2;
                const size_t next = head.find("\r\n", at);
                const std::string h = head.substr(at, next == std::string::npos ? next : next - at);
                at = next;
                const size_t colon = h.find(':');
                if (colon == std::string::npos || !colon || h[colon - 1] == ' ' || h[0] == ' ') return 400;
                std::string k = h.substr(0, colon), v = h.substr(colon + 1);
                for (char& c : k) if (c >= 'A' && c <= 'Z') c += 32;
                while (!v.empty() && (v[0] == ' ' || v[0] == '\t')) v.erase(0, 1);
                while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
                if (k == "transfer-encoding") return 400;
                if (k == "content-length") {
                    if (hasLength) return 400;
                    hasLength = true;
                    const auto [p, e] = std::from_chars(v.data(), v.data() + v.size(), length);
                    if (e != std::errc{} || p != v.data() + v.size()) return 400;
                    if (length > 4096) return 413;  // a share code is the longest
                } else if (k == "authorization" && v.starts_with("Bearer ")) r->key = v.substr(7);
                else if (k == "host") r->host = v;
                else if (k == "connection" && (v == "close" || v == "Close")) r->close = true;
            }
            while (in.size() < length) if (GetTickCount64() > deadline || !more()) return 0;
            r->body = in.substr(0, length);
            in.erase(0, length);
            return 200;
        }

        bool answer(int status, const std::string& body, bool close = false, const char* type = "text/plain; charset=utf-8") {
            const char* text = status == 200 ? "OK" : status == 202 ? "Accepted" : status == 400 ? "Bad Request" : status == 401 ? "Unauthorized" : status == 403 ? "Forbidden"
                : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed" : status == 409 ? "Conflict" : status == 413 ? "Too Large"
                : status == 429 ? "Too Many Requests" : status == 431 ? "Headers Too Large" : "Unavailable";
            // Never record the URL, pairing data, user input or request body.
            if(status>=400 && status!=404){
                static std::atomic<uint64_t> nextLog{};
                const auto t=GetTickCount64();
                if(t>=nextLog.load()){
                    nextLog.store(t+500);
                    menu_trace::write("[Browser] %s HTTP %d %s",status>=500?"ERROR":"WARNING",status,text);
                }
            }
            return write("HTTP/1.1 " + std::to_string(status) + " " + text + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size())
                + (close ? "\r\nConnection: close" : "") + HEADERS + "\r\n\r\n" + body) && !close;
        }
        static constexpr const char* HEADERS = "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer"
            "\r\nContent-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; manifest-src 'self'; connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'";

        bool handle(const Request& r) {
            // A web site can point its own name at this PC to get at it through a browser at home. It can't fake the address bar's number.
            if (!away && r.host.substr(0, r.host.find(':')).find_first_not_of("0123456789.") != std::string::npos && !r.host.starts_with("localhost")) return answer(403, "", true);
            if (r.method == "GET") {
                if (r.path == "/api/state") return state(r);
                if (r.path == "/api/garage") {
                    if (!server.auth_.known(r.key)) return answer(401, "");
                    const std::string g = server.game_.garage();
                    return answer(g.empty() ? 404 : 200, g, false, "application/json");
                }
                if (r.path == "/api/models") return server.auth_.known(r.key) ? answer(200, Game::models(), false, "application/json") : answer(401, "");
                if (r.path == "/api/cars") return server.auth_.known(r.key) ? answer(200, server.game_.carList(), false, "application/json") : answer(401, "");
                for (const auto& f : FILES) if (r.path == f.path) return answer(200, resource(f.id), false, f.type);
                return answer(404, "");
            }
            if (r.method != "POST") return answer(405, "", true);
            Auth& auth = server.auth_;
            std::string key;
            if (r.path == "/api/pair") {
                if (away) return answer(403, "Pair at home first.");
                switch (auth.pair(r.body, &key)) {
                case Auth::PAIRED: return answer(200, key);
                case Auth::WRONG: return answer(403, "Wrong PIN. Check the window on your PC.");
                case Auth::CLOSED: return answer(409, "Press P in the window on your PC for a new PIN.");
                default: return answer(429, "Too many wrong PINs. Wait a minute, then use the new PIN.");
                }
            }
            if (r.path == "/api/ticket") {
                if (away && auth.useTicket(r.body, &key)) return answer(200, key);
                return answer(403, "This link was used or is too old. Make a new one at home.");
            }
            if (r.path == "/api/guest") {  // a friend opens the link
                if (auth.useGuestCode(r.body, &key)) return answer(200, key);
                return answer(403, "This friend link is too old or full. Ask for a new one.");
            }
            const bool owner = auth.known(r.key), guest = !owner && auth.guest(r.key);
            if (r.path == "/api/do" && (owner || guest)) {  // "name value"
                const size_t space = r.body.find(' ');
                int value = 0;
                const char* end = r.body.data() + r.body.size();
                const int f = space == std::string::npos ? -1 : Game::feature(r.body.substr(0, space));
                if (f < 0) return answer(400, "");
                const auto [p, e] = std::from_chars(r.body.data() + space + 1, end, value);
                if (e != std::errc{} || p != end) return answer(400, "");
                if (guest && !server.game_.guestsMay(f)) return answer(403, "");
                if (guest && !auth.guestMayPress(r.key)) return answer(429, "");
                switch (server.game_.send(carlink::OP_DO, uint32_t(f), float(value))) {
                case Game::DONE: return answer(200, "done");
                case Game::REFUSED: return answer(200, "refused");
                case Game::INVALID: return answer(400, "");
                case Game::QUEUED: return answer(202, "later");
                case Game::BUSY: return answer(409, "");
                default: return answer(503, "");
                }
            }
            if (guest && r.path == "/api/unpair") return auth.leave(r.key), answer(200, "");
            if (!owner) return answer(401, "");
            if (r.path == "/api/guests") {
                if (r.body == "new") return answer(200, auth.newGuestCode());
                if (r.body == "remove") return auth.removeGuests(), answer(200, "");
                return answer(400, "");
            }
            if (r.path == "/api/link") {
                if (away || !server.port(true)) return answer(409, "");
                return answer(200, auth.newTicket());
            }
            if (r.path == "/api/unpair") return auth.remove(r.key), answer(200, "");
            if (r.path == "/api/station") {  // "index name"
                uint32_t index = 0;
                const char* end = r.body.data() + r.body.size();
                const auto [p, e] = std::from_chars(r.body.data(), end, index);
                return answer(e == std::errc{} && p != end && *p == ' ' && server.game_.nameStation(index, std::string(p + 1, end)) ? 200 : 400, "");
            }
            if (r.path == "/api/command") {
                uint32_t op = 0, index = 0;
                int value = 0;
                const char *p = r.body.data(), *end = p + r.body.size();
                const auto read = [&](auto* out) {
                    const auto [q, e] = std::from_chars(p, end, *out);
                    const bool ok = e == std::errc{} && (q == end || *q == ' ');
                    p = q == end ? q : q + 1;
                    return ok;
                };
                if (!read(&op) || !read(&index) || !read(&value) || p != end) return answer(400, "");
                switch (server.game_.send(op, index, float(value))) {
                case Game::DONE: return answer(200, "done");
                case Game::REFUSED: return answer(200, "refused");
                case Game::INVALID: return answer(400, "");
                case Game::QUEUED: return answer(202, "later");
                case Game::BUSY: return answer(409, "");
                default: return answer(503, "");
                }
            }
            if (r.path == "/api/cars") {
                const bool plain = r.body.starts_with("new "), make = plain || r.body.starts_with("spawn ");
                if (make || r.body.starts_with("look ")) {
                    uint32_t id = 0;
                    const char *p = r.body.data() + (plain ? 4 : make ? 6 : 5), *end = r.body.data() + r.body.size();
                    const auto [q, e] = std::from_chars(p, end, id);
                    if (e != std::errc{} || q != end) return answer(400, "");
                    const Game::Answer a = server.game_.dress(id, make, plain);
                    return a == Game::DONE ? answer(200, "done") : a == Game::REFUSED ? answer(200, "refused") : a == Game::QUEUED ? answer(202, "later")
                        : answer(a == Game::INVALID ? 404 : a == Game::BUSY ? 409 : 503, "");
                }
                int status = 400;
                const std::string text = server.game_.carCommand(r.body, &status);
                return answer(status, text);
            }
            return answer(404, "");
        }

        // One line of JSON per change, and an empty line every two seconds so both ends notice a lost connection.
        bool state(const Request& r) {
            const bool owner = server.auth_.known(r.key);
            if (!owner && !server.auth_.guest(r.key)) return answer(401, "");
            if (!write(std::string("HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\nTransfer-Encoding: chunked") + HEADERS + "\r\n\r\n")) return false;
            struct Phone {
                std::atomic<uint32_t>& n;
                explicit Phone(std::atomic<uint32_t>& x) : n(x) { n++; }
                ~Phone() { n--; }
            };
            std::optional<Phone> phone;
            if (owner) phone.emplace(server.game_.phones);  // a guest does not count as someone who can turn the engine on again
            std::string last;
            uint64_t sent = 0;
            for (int i = 0; open(); i++, Sleep(30)) {
                if (i % 30 == 0 && !(owner ? server.auth_.known(r.key) : server.auth_.guest(r.key))) return false;  // unpaired meanwhile
                std::string now = owner ? server.game_.json(server.port(true), server.port(true) ? server.awayPlace() : "", server.homePlace(), server.auth_.guests()) : server.game_.guestJson();
                if (now == last && GetTickCount64() - sent < 2000) continue;
                const std::string line = now == last ? "\n" : now + "\n";
                last = std::move(now);
                sent = GetTickCount64();
                char size[16];
                snprintf(size, sizeof size, "%zx\r\n", line.size());
                if (!write(size + line + "\r\n")) return false;
            }
            return false;
        }
    };

public:
    static std::string resource(int id) {
        const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        return r ? std::string(static_cast<const char*>(LockResource(LoadResource(nullptr, r))), SizeofResource(nullptr, r)) : "";
    }
private:
    struct File { const char* path; int id; const char* type; };
    static constexpr File FILES[] = {
        {"/", FILE_INDEX, "text/html; charset=utf-8"}, {"/style.css", FILE_STYLE, "text/css; charset=utf-8"}, {"/pages.js", FILE_PAGES, "text/javascript; charset=utf-8"},
        {"/net.js", FILE_NET, "text/javascript; charset=utf-8"}, {"/app.js", FILE_APP, "text/javascript; charset=utf-8"}, {"/story.js", FILE_STORY, "text/javascript; charset=utf-8"}, {"/stats.js", FILE_STATS, "text/javascript; charset=utf-8"}, {"/cars.js", FILE_CARS, "text/javascript; charset=utf-8"}, {"/lists.js", FILE_LISTS, "text/javascript; charset=utf-8"}, {"/player.js", FILE_PLAYER, "text/javascript; charset=utf-8"}, {"/icon.svg", FILE_ICON, "image/svg+xml"}, {"/neon.svg", FILE_NEON, "image/svg+xml"},
        {"/vice.js", FILE_VICE, "text/javascript; charset=utf-8"}, {"/vice.css", FILE_VICE_CSS, "text/css; charset=utf-8"},
        {"/manifest.webmanifest", FILE_MANIFEST, "application/manifest+json"}};

    Game& game_;
    Auth& auth_;
    std::mutex mutex_;
    std::string homePlace_, awayPlace_;
    Door door_[2];
};
