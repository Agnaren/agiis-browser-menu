// The USB link to the Flipper and the live log, without a Flipper or the game. bridge/check.py runs it.
#include <winsock2.h>
#include <windows.h>
#include <conio.h>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "../shared/protocol.h"
#include "../shared/kinds.h"
#include "../shared/diagnostics.h"

struct Game {  // takes as long as it is told to
    enum Answer { DONE, REFUSED, INVALID, SILENT, QUEUED, BUSY };
    std::atomic<int> sent{0}, active{0}, most{0}, slow{0};
    std::atomic<bool> cheats{true};
    bool running() { return true; }
    bool pocket(carlink::State& s, std::string& model, std::string& radio) {
        s.live = s.inside = s.hasCar = 1; s.cheats = cheats; s.bond = 50; s.stationCount = 3; s.radio = 1; s.fuel = 60;
        model = "Dominator"; radio = "Flash FM";
        return true;
    }
    std::string pocketStation(const carlink::State&, uint32_t) { return "Flash FM"; }
    Answer send(uint32_t, uint32_t, float, bool) {
        sent++; most = std::max(most.load(), ++active);
        Sleep(DWORD(slow.load()));
        active--;
        return DONE;
    }
};
#include "src/pocket.h"
#include "src/live_log.h"
extern "C" {
void flipStart(); void flipReceive(const PocketFrame*); void flipTick(PocketRequest*); void flipPress(int, int);
const char* flipMessage(); int flipPaired(); int flipWaiting();
}
static int passed, total;
static void check(const char* name, bool ok) { total++; passed += ok; std::cout << (ok ? "PASS " : "FAIL ") << name << std::endl; }

struct Cable {  // a pipe in place of the USB port
    HANDLE pc, flipper; std::thread link;
    explicit Cable(Game& g) {
        const std::wstring name = L"\\\\.\\pipe\\abm_pocket_test_" + std::to_wstring(GetCurrentProcessId());
        pc = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, nullptr);
        flipper = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        link = std::thread([this, &g] { pocket::talk(g, pc, 99); });
    }
    void unplug() { CloseHandle(flipper); link.join(); CloseHandle(pc); }
    void send(PocketRequest r) { r.check = pocket_sum(&r, sizeof r); DWORD n; WriteFile(flipper, &r, sizeof r, &n, nullptr); }
    bool answer(PocketFrame* f) {
        DWORD n = 0;
        if (!PeekNamedPipe(flipper, nullptr, 0, nullptr, &n, nullptr) || n < sizeof *f) return false;
        return ReadFile(flipper, f, sizeof *f, &n, nullptr) && n == sizeof *f && pocket_valid(f, sizeof *f);
    }
    // One turn of the app's loop, ten a second. Like the real one it asks again only after its last question got out.
    void turn() {
        PocketRequest r; flipTick(&r); send(r);
        Sleep(100);
        for (PocketFrame f; answer(&f);) flipReceive(&f);
    }
    PocketFrame ask(uint8_t seq, uint8_t action, uint8_t value) {
        for (PocketFrame f; answer(&f);) {}
        send({{'A', 'G', 2}, seq, action, value, 0});
        PocketFrame f{};
        for (int i = 0; i < 100 && !answer(&f); i++) Sleep(10);
        return f;
    }
};

int main() {
    static Game game;
    flipStart();
    {
        Cable c(game);
        for (int i = 0; i < 5; i++) c.turn();
        check("the Flipper connects", flipPaired() && pocket::connected == 99);
        flipPress(1, 1);
        int turns = 0;
        for (; turns < 15 && flipWaiting(); turns++) c.turn();
        check("a quick action is accepted at once", std::string(flipMessage()) == "Accepted" && turns <= 5 && game.sent == 1);

        game.slow = 4000; flipPress(31, 1);  // Spawn guard
        bool lost = false, gaveUp = false, said = false;
        for (turns = 0; turns < 60 && flipWaiting(); turns++) {
            c.turn();
            lost |= !flipPaired(); gaveUp |= std::string(flipMessage()) == "No confirmation"; said |= std::string(flipMessage()) == "Working...";
        }
        check("it stays connected while the game is busy for 4 seconds", !lost && turns > 30);
        check("it says so, and then that it worked", said && !gaveUp && std::string(flipMessage()) == "Accepted" && game.sent == 2);
        c.unplug();
    }
    {
        Cable c(game);
        c.ask(0, 0, PK_EXT);
        game.slow = 1200; game.most = 0; const int before = game.sent;
        const bool first = c.ask(7, 31, 1).result == 0;
        const bool second = c.ask(8, 1, 1).result == PK_WAIT;
        Sleep(1500);
        const PocketFrame f = c.ask(0, 0, PK_EXT);
        check("one action at a time, and a late answer isn't taken for another one's", first && second && f.seq == 8 && f.result == PK_WAIT && game.sent == before + 1 && game.most == 1);
        game.slow = 0; game.cheats = false;
        c.ask(9, 1, 1); Sleep(100);
        check("cheats off blocks its cheats", c.ask(0, 0, PK_EXT).result == PK_OFF && game.sent == before + 1);
        game.cheats = true; game.slow = 1000;
        c.ask(10, 31, 1);
        const auto t = GetTickCount64();
        c.unplug();
        check("unplugging during an action ends the link at once", GetTickCount64() - t < 500);
        Sleep(1200);
    }

    using live_log::level;
    check("the live log's statuses", level("owner browser heartbeat=present") == "STATE" && level("owner browser heartbeat=absent") == "STATE"
        && level("id=41 LIGHTS index=0 value=1 SENT") == "SEND" && level("id=41 LIGHTS index=0 value=1 REQUEST") == "SEND" && level("id=41 REPLY ACCEPTED") == "RESULT"
        && level("id=7 GYM Jason stat=0 verified readback=3") == "RESULT" && level("fall flags clear (control unverified)") == "STATE"
        && level("id=43 BOOST index=0 value=1 BLOCKED paused") == "WARN" && level("[Flipper] ERROR USB read COM3 code=1167") == "ERROR" && level("id=4 X TIMEOUT no reply yet") == "ERROR");
    check("and where a line comes from", live_log::origin({"", "GAME", "id=2147483690 RADIO"}) == "Flipper" && live_log::origin({"", "GAME", "id=41 LIGHTS"}) == "Browser"
        && live_log::origin({"", "GAME", "RADIO car=1"}) == "In-game" && live_log::origin({"", "LINK", "SESSION"}) == "ViceLink");
    wchar_t dir[MAX_PATH]; GetTempPathW(MAX_PATH, dir);
    const std::wstring file = std::wstring(dir) + L"abm_log_" + std::to_wstring(GetCurrentProcessId()) + L".log";
    const auto add = [&](const char* text, bool fresh = false) { std::ofstream(file, std::ios::binary | (fresh ? std::ios::trunc : std::ios::app)) << text; };
    std::vector<live_log::Line> lines; live_log::Tail tail(file, "GAME");
    add("2026-12-31 18:42:02.016 one\r\n2026-12-31 18:42:02.017 tw", true); tail.poll(lines);
    const bool half = lines.size() == 1;
    add("o\r\n"); tail.poll(lines);
    const bool whole = lines.size() == 2 && lines[1].text.starts_with("two");
    add("2026-12-31 18:42:03.000 new\r\n", true); tail.poll(lines);
    check("it follows a file line by line, also after it starts over", half && whole && lines.size() == 3 && lines[2].text.starts_with("new"));
    DeleteFileW(file.c_str());
    std::cout << passed << " of " << total << " passed" << std::endl;
    return passed == total ? 0 : 1;
}
