// Who may control the car: phones paired with a PIN, each with its own random key.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

using Lock = std::lock_guard<std::mutex>;
constexpr uint64_t MINUTE = 60'000;

inline std::string hex(const uint8_t* p, size_t n) {
    std::string s;
    for (size_t i = 0; i < n; i++) s += "0123456789abcdef"[p[i] >> 4], s += "0123456789abcdef"[p[i] & 15];
    return s;
}
inline void randomBytes(void* p, ULONG n) {
    if (BCryptGenRandom(nullptr, static_cast<PUCHAR>(p), n, BCRYPT_USE_SYSTEM_PREFERRED_RNG)) std::abort();  // never go on with a guessable key
}
inline std::string randomKey() {
    uint8_t b[32];
    randomBytes(b, sizeof b);
    return hex(b, sizeof b);
}
inline std::string sha256(const std::string& s) {
    uint8_t h[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, PUCHAR(s.data()), ULONG(s.size()), h, sizeof h)) std::abort();
    return hex(h, sizeof h);
}
inline bool sameSecret(const std::string& a, const std::string& b) {  // takes as long wherever they differ
    if (a.size() != b.size()) return false;
    uint8_t d = 0;
    for (size_t i = 0; i < a.size(); i++) d |= uint8_t(a[i] ^ b[i]);
    return !d;
}

class Auth {
public:
    explicit Auth(std::wstring file) : file_(std::move(file)) {
        std::ifstream f(file_);
        for (std::string s; std::getline(f, s);) if (s.size() == 64) phones_.push_back(s);
    }

    // Pairing is closed unless someone at the PC opened it, for ten minutes and one phone.
    void openPairing() { Lock l(m_); newPin(); link_ = randomKey().substr(0, 32); wrong_ = 0; lockedUntil_ = 0; openUntil_ = GetTickCount64() + 10 * MINUTE; }
    std::string pin() { Lock l(m_); return GetTickCount64() < openUntil_ ? pin_ : ""; }

    // The same for the internet port: the secret in the window's QR code. Pairing one phone, either way, closes both.
    std::string link() { Lock l(m_); return GetTickCount64() < openUntil_ ? link_ : ""; }

    enum Answer { PAIRED, WRONG, CLOSED, WAIT_A_MINUTE };
    Answer pair(const std::string& pin, std::string* key) {
        Lock l(m_);
        const uint64_t t = GetTickCount64();
        if (t >= openUntil_) return CLOSED;
        if (t < lockedUntil_) return WAIT_A_MINUTE;
        if (!sameSecret(pin, pin_)) {
            if (++wrong_ % 5 == 0) lockedUntil_ = t + MINUTE, newPin();
            return WRONG;
        }
        openUntil_ = 0;
        *key = add();
        return PAIRED;
    }

    // The way onto the internet port: made for a paired phone at home, works once, within ten minutes.
    std::string newTicket() {
        Lock l(m_);
        const std::string t = randomKey().substr(0, 32);  // 128 bits, short enough for the QR code
        ticket_ = sha256(t);
        ticketUntil_ = GetTickCount64() + 10 * MINUTE;
        return t;
    }
    bool useTicket(const std::string& t, std::string* key) {
        Lock l(m_);
        const uint64_t now = GetTickCount64();
        if (now < openUntil_ && sameSecret(t, link_)) openUntil_ = 0;
        else if (now < ticketUntil_ && sameSecret(sha256(t), ticket_)) ticketUntil_ = 0;
        else return false;
        *key = add();
        return true;
    }

    bool known(const std::string& key) {
        const std::string h = sha256(key);
        Lock l(m_);
        bool found = false;
        for (const auto& p : phones_) found |= sameSecret(p, h);
        return found;
    }
    void remove(const std::string& key) {
        const std::string h = sha256(key);
        Lock l(m_);
        std::erase(phones_, h);
        save();
    }
    void removeAll() { Lock l(m_); phones_.clear(); guests_.clear(); ticketUntil_ = guestUntil_ = 0; save(); }

    // Guests: friends who may press the troll buttons and nothing else. One code for all of them, for an hour. Kept in
    // memory only: closing CarLink ends every guest.
    static constexpr size_t MAX_GUESTS = 10;
    std::string newGuestCode() {
        Lock l(m_);
        const std::string t = randomKey().substr(0, 32);
        guestCode_ = sha256(t);
        guestUntil_ = GetTickCount64() + 60 * MINUTE;
        return t;
    }
    bool useGuestCode(const std::string& t, std::string* key) {
        Lock l(m_);
        if (GetTickCount64() >= guestUntil_ || guests_.size() >= MAX_GUESTS || !sameSecret(sha256(t), guestCode_)) return false;
        *key = randomKey();
        guests_.push_back({sha256(*key), 0});
        return true;
    }
    bool guest(const std::string& key) {
        const std::string h = sha256(key);
        Lock l(m_);
        for (const auto& g : guests_) if (sameSecret(g.hash, h)) return true;
        return false;
    }
    // One press every three seconds each, and one a second for all together.
    bool guestMayPress(const std::string& key) {
        const std::string h = sha256(key);
        Lock l(m_);
        const uint64_t t = GetTickCount64();
        for (auto& g : guests_) if (sameSecret(g.hash, h)) {
            if (t < g.next || t < anyGuest_) return false;
            g.next = t + 3000, anyGuest_ = t + 1000;
            return true;
        }
        return false;
    }
    void leave(const std::string& key) { const std::string h = sha256(key); Lock l(m_); std::erase_if(guests_, [&](const Guest& g) { return g.hash == h; }); }
    void removeGuests() { Lock l(m_); guests_.clear(); guestUntil_ = 0; }
    size_t guests() { Lock l(m_); return guests_.size(); }
    size_t count() { Lock l(m_); return phones_.size(); }

private:
    void newPin() {
        uint32_t n;
        do randomBytes(&n, sizeof n); while (n >= 4'294'000'000u);  // so every PIN is as likely
        char s[8];
        snprintf(s, sizeof s, "%06u", n % 1'000'000);
        pin_ = s;
    }
    std::string add() {
        const std::string key = randomKey();
        phones_.push_back(sha256(key));  // the key itself is never stored
        if (phones_.size() > 20) phones_.erase(phones_.begin());
        save();
        return key;
    }
    void save() {
        std::ofstream f(file_, std::ios::trunc);
        for (const auto& p : phones_) f << p << '\n';
    }
    std::mutex m_;
    std::wstring file_;
    std::vector<std::string> phones_;
    std::string pin_, link_, ticket_;
    uint64_t openUntil_ = 0, lockedUntil_ = 0, ticketUntil_ = 0;
    int wrong_ = 0;
    struct Guest { std::string hash; uint64_t next; };
    std::vector<Guest> guests_;
    std::string guestCode_;
    uint64_t guestUntil_ = 0, anyGuest_ = 0;

};
