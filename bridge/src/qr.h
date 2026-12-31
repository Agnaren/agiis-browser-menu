// A QR code for text of up to 78 bytes: always version 4 (33 x 33), error correction L, mask 0. That fits every address
// CarLink shows, and one fixed size needs no tables. qr_check.mjs compares it with a known encoder.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct Qr {
    static constexpr int N = 33;
    std::array<std::array<bool, N>, N> dark{};

    explicit Qr(const std::string& text) {
        constexpr int DATA = 80, CHECK = 20;
        // Bits: byte mode, length, text, end, then the standard filler.
        std::vector<uint8_t> d;
        uint32_t held = 0;
        int bits = 0;
        const auto put = [&](uint32_t v, int n) {
            for (int i = n - 1; i >= 0; i--) if (held = held << 1 | (v >> i & 1), ++bits == 8) d.push_back(uint8_t(held)), held = 0, bits = 0;
        };
        put(4, 4);
        put(uint32_t(text.size()), 8);
        for (const char c : text) put(uint8_t(c), 8);
        put(0, 4);
        for (uint8_t f = 0xEC; d.size() < DATA; f ^= 0xEC ^ 0x11) d.push_back(f);
        // Reed-Solomon check bytes.
        const auto times = [](uint8_t a, uint8_t b) {
            uint8_t r = 0;
            for (; b; b >>= 1, a = uint8_t(a << 1 ^ (a & 128 ? 0x1D : 0))) if (b & 1) r ^= a;
            return r;
        };
        std::array<uint8_t, CHECK> g{}, r{};  // the generator, without its leading 1
        g[CHECK - 1] = 1;
        for (uint8_t i = 0, root = 1; i < CHECK; i++, root = times(root, 2))
            for (int j = 0; j < CHECK; j++) g[j] = uint8_t(times(g[j], root) ^ (j + 1 < CHECK ? g[j + 1] : 0));
        for (const uint8_t b : d) {
            const uint8_t f = b ^ r[0];
            for (int j = 0; j < CHECK; j++) r[j] = uint8_t((j + 1 < CHECK ? r[j + 1] : 0) ^ times(g[j], f));
        }
        d.insert(d.end(), r.begin(), r.end());

        // The fixed patterns.
        std::array<std::array<bool, N>, N> fixed{};
        const auto set = [&](int x, int y, bool on) { if (x >= 0 && y >= 0 && x < N && y < N) dark[y][x] = on, fixed[y][x] = true; };
        const auto rings = [&](int cx, int cy, int size, int white) {
            for (int y = -size; y <= size; y++) for (int x = -size; x <= size; x++) {
                const int ring = std::max(std::abs(x), std::abs(y));
                set(cx + x, cy + y, ring != white && ring != 4);
            }
        };
        for (int i = 0; i < N; i++) set(6, i, i % 2 == 0), set(i, 6, i % 2 == 0);
        rings(3, 3, 4, 2), rings(N - 4, 3, 4, 2), rings(3, N - 4, 4, 2), rings(26, 26, 2, 1);
        constexpr int FORMAT = 0b111011111000100;  // L, mask 0
        for (int i = 0; i < 15; i++) {
            const bool on = FORMAT >> i & 1;
            set(8, i < 6 ? i : i < 8 ? i + 1 : N - 15 + i, on);
            set(i < 8 ? N - 1 - i : i == 8 ? 7 : 14 - i, 8, on);
        }
        set(8, N - 8, true);
        // The data, in a zigzag from the lower right.
        size_t at = 0;
        for (int right = N - 1; right > 0; right -= 2) {
            if (right == 6) right--;
            for (int i = 0; i < N; i++) for (int x = right; x > right - 2; x--) {
                const int y = (right + 1) & 2 ? i : N - 1 - i;
                if (fixed[y][x]) continue;
                const bool bit = at < d.size() * 8 && d[at / 8] >> (7 - at % 8) & 1;
                at++;
                dark[y][x] = bit != ((x + y) % 2 == 0);
            }
        }
    }
};
