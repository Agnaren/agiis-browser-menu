// Finds what the internet sees: this home's public address, and whether port forwarding can work at all.
// Runs only while internet access is on. It asks a public STUN server "which address do I come from?", which is how
// calls and games find it, and sends nothing else. Then it looks at the first steps of the route out.
#pragma once
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include "auth.h"

class Internet {
public:
    struct Result { std::string address, secondRouter; bool shared = false, busy = false; };

    // `own`: an address or name from settings.ini, used as it is. `ask`: false in tests, nothing leaves this PC.
    void look(const std::string& own, bool ask) {
        {
            std::lock_guard<std::mutex> l(m_);
            if (now_.busy) return;
            if (good(own)) now_.address = own;
            if (!ask) return;
            now_.busy = true;
        }
        std::thread([=, this] {
            Result r;
            in_addr server{};
            for (const auto& [host, port] : {std::pair{"stun.cloudflare.com", "3478"}, {"stun.l.google.com", "19302"}})
                if (r.address = stun(host, port, &server); !r.address.empty()) break;
            if (server.s_addr) route(server, &r);
            if (good(own)) r.address = own;
            std::lock_guard<std::mutex> l(m_);
            now_ = r;
        }).detach();
    }
    Result get() { std::lock_guard<std::mutex> l(m_); return now_; }

    static bool good(const std::string& s) {
        return !s.empty() && s.size() <= 60 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") == s.npos;
    }
    static bool isPrivate(uint32_t ip) { return ip >> 24 == 10 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8; }
    static bool isShared(uint32_t ip) { return ip >> 22 == 0x64400000u >> 22; }  // 100.64.0.0/10, set aside for providers

    // The address in a STUN answer, 0 if it isn't one to our question.
    static uint32_t parse(const uint8_t* b, int n, const uint8_t* asked) {
        if (n < 20 || b[0] != 1 || b[1] != 1 || memcmp(b + 4, asked + 4, 16)) return 0;
        const int end = 20 + (b[2] << 8 | b[3]);
        if (end > n) return 0;
        for (int at = 20; at + 4 <= end;) {
            const int type = b[at] << 8 | b[at + 1], size = b[at + 2] << 8 | b[at + 3];
            if (at + 4 + size > end) return 0;
            if (type == 0x0020 && size == 8 && b[at + 5] == 1)
                return (uint32_t(b[at + 8]) << 24 | b[at + 9] << 16 | b[at + 10] << 8 | b[at + 11]) ^ 0x2112A442u;
            at += 4 + (size + 3) / 4 * 4;
        }
        return 0;
    }

private:
    static std::string stun(const char* host, const char* port, in_addr* server) {
        addrinfo want{}, *found = nullptr;
        want.ai_family = AF_INET;
        want.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(host, port, &want, &found) || !found) return "";
        const SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        std::string out;
        if (s != INVALID_SOCKET && !connect(s, found->ai_addr, int(found->ai_addrlen))) {
            *server = reinterpret_cast<sockaddr_in*>(found->ai_addr)->sin_addr;
            DWORD wait = 1200;
            setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&wait), sizeof wait);
            uint8_t ask[20] = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42}, b[512];
            randomBytes(ask + 8, 12);
            for (int i = 0; i < 2 && out.empty(); i++) {
                send(s, reinterpret_cast<char*>(ask), sizeof ask, 0);
                const uint32_t ip = parse(b, recv(s, reinterpret_cast<char*>(b), sizeof b, 0), ask);
                if (ip && !isPrivate(ip) && !isShared(ip)) out = text(ip);
            }
        }
        if (s != INVALID_SOCKET) closesocket(s);
        freeaddrinfo(found);
        return out;
    }
    // One ping with a short life for each of the first steps: every router on the way answers with its own address.
    static void route(in_addr to, Result* r) {
        const HANDLE h = IcmpCreateFile();
        if (h == INVALID_HANDLE_VALUE) return;
        for (UCHAR step = 1; step <= 4; step++) {
            IP_OPTION_INFORMATION o{};
            o.Ttl = step;
            char hello[8] = {};
            alignas(8) uint8_t b[sizeof(ICMP_ECHO_REPLY) + 128] = {};
            IcmpSendEcho(h, to.s_addr, hello, sizeof hello, &o, b, sizeof b, 800);
            const auto* a = reinterpret_cast<ICMP_ECHO_REPLY*>(b);
            const uint32_t ip = ntohl(a->Address);
            if (a->Status != IP_TTL_EXPIRED_TRANSIT || !ip) continue;
            if (isShared(ip)) r->shared = true;
            if (step == 2 && isPrivate(ip)) r->secondRouter = text(ip);
        }
        IcmpCloseHandle(h);
    }
    static std::string text(uint32_t ip) {
        return std::to_string(ip >> 24) + "." + std::to_string(ip >> 16 & 255) + "." + std::to_string(ip >> 8 & 255) + "." + std::to_string(ip & 255);
    }
    std::mutex m_;
    Result now_;
};
