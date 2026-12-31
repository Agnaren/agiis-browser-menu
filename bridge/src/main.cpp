// CarLink.exe: connects the phone to CarLink.asi. This file is the window: address, PIN, and a few keys.
#include "server.h"
#include "qr.h"
#include "pocket.h"
#include <iphlpapi.h>
#include <conio.h>
#include <io.h>
#include <iostream>

#include "version.h"
#include "live_log.h"
#include "mark.h"

namespace {

// The addresses other devices can use: adapters with a router behind them, so not VMware's and the like.
std::vector<std::string> homeAddresses() {
    ULONG size = 32768;
    std::vector<BYTE> b(size);
    auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(b.data());
    ULONG r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, a, &size);
    if (r == ERROR_BUFFER_OVERFLOW) b.resize(size), a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(b.data()), r = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, a, &size);
    std::vector<std::string> out;
    for (; !r && a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || !a->FirstGatewayAddress) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            char s[INET_ADDRSTRLEN];
            if (inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr, s, sizeof s)) out.push_back(s);
        }
    }
    return out;
}

// This PC's address in Tailscale, a private network of the player's own devices: 100.64.0.0/10 on its own adapter. "" = not there.
std::string tailscaleAddress() {
    ULONG size = 32768;
    std::vector<BYTE> b(size);
    auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(b.data());
    if (GetAdaptersAddresses(AF_INET, 0, nullptr, a, &size)) return "";
    for (; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || (!wcsstr(a->FriendlyName, L"Tailscale") && !wcsstr(a->Description, L"Tailscale"))) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            const in_addr ip = reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr;
            char s[INET_ADDRSTRLEN];
            if (Internet::isShared(ntohl(ip.s_addr)) && inet_ntop(AF_INET, &ip, s, sizeof s)) return s;
        }
    }
    return "";
}

struct Away { bool tailscale = false; std::string tail; };  // which way the QR code and the links use

bool g_window;  // a real console, not a pipe

void draw(Game& game, Auth& auth, Server& server, const Away& way, const std::string& note) {
    const auto say = [](const char* colour, const std::string& s) { std::cout << (g_window ? colour : "") << s << (g_window ? "\x1b[0m" : ""); };
    constexpr auto PINK = "\x1b[1;95m", CYAN = "\x1b[1;96m", DIM = "\x1b[90m", YELLOW = "\x1b[93m", PLAIN = "";
    if (g_window) std::cout << "\x1b[2J\x1b[3J\x1b[H";
    CONSOLE_SCREEN_BUFFER_INFO metrics{};
    const bool banner=g_window && GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE),&metrics) && metrics.srWindow.Right-metrics.srWindow.Left>=75
        && metrics.srWindow.Bottom-metrics.srWindow.Top+1 >= (server.port(true) ? 32 : 28);
    if(banner){
        const char* const letters[]={
            "█   █ █ ████ ███   █   █ █  █ █  █",
            "█   █ █ █    █     █   █ ██ █ █ █ ",
            " █ █  █ █    ███   █   █ █ ██ ██  ",
            " █ █  █ █    █     █   █ █  █ █ █ ",
            "  █   █ ████ ███   ███ █ █  █ █  █"};
        for(int i=0;i<9;i++){
            std::cout<<"  "<<viceMark[i]<<"   ";
            if(i>=1&&i<=5){
                const std::string row=letters[i-1];
                // 19 character cells on the left. UTF-8 blocks take three bytes.
                size_t j=0;
                for(int cell=0;cell<19 && j<row.size();cell++)j+=row[j]==' '?1:3;
                say(PINK,row.substr(0,j));say(CYAN,row.substr(j));
            }
            if(i==7)say(PLAIN,"Agii's Browser Menu   /   " VERSION_TEXT);
            std::cout<<"\n";
        }
    }else say(PINK,"\n  ViceLink   /   Agii's Browser Menu"), say(DIM, "  " VERSION_TEXT "\n\n");
    const bool away=server.port(true)>0;
    const auto net=server.internet.get();
    const auto addresses=homeAddresses();
    const std::string host=away?(way.tailscale?way.tail:net.address):(addresses.empty()?"":addresses.front());
    const std::string url=host.empty()?"":std::string(away?"https://":"http://")+host+":"+std::to_string(server.port(away));
    const std::string pin=auth.pin();
    say(PLAIN,away?way.tailscale?"  TAILSCALE   /   Private network\n":"  INTERNET   /   Public address\n":"  LOCAL   /   Join this PC's Wi-Fi\n");
    if(!url.empty())say(CYAN,"\n  "+url+"\n");
    else say(YELLOW,away?(net.busy?"  Looking up your public address...\n":"  Public address unavailable. Press I for local Wi-Fi.\n"):"  No local address. Connect this PC to a router.\n");
    if(!away){
        say(PLAIN,"\n  PIN:  ");
        if(pin.empty())say(DIM,"press P to pair a phone\n");
        else say(CYAN,pin),say(DIM,"   (one phone, 10 minutes)\n");
    }else if(!url.empty()){
        say(DIM,pin.empty()?"  Press P for a new pairing QR code.\n":"  Scan to pair one phone. The code expires in 10 minutes.\n");
        if(!g_window && !pin.empty())say(DIM,"  PIN:  "+pin+"\n");
    }
    say(PLAIN, "\n  Game       "), say(game.running() ? CYAN : DIM, game.running() ? "connected\n" : game.paused() ? "paused or loading\n" : "waiting for GTA VI with the mod\n");
    say(PLAIN, "  Phones     " + std::to_string(auth.count()) + " paired, " + std::to_string(game.phones.load()) + " connected now\n");
    if (const int port=pocket::connected.load()) say(CYAN,"  Flipper    ViceLink Pocket connected on COM"+std::to_string(port)+"\n");
    if (auth.guests()) say(PLAIN, "  Friends    " + std::to_string(auth.guests()) + " with a friend link, for the troll buttons only\n");
    say(PLAIN, "  Internet   ");
    if(away){
        const auto port=std::to_string(server.port(true));
        say(YELLOW,"on, port "+port+(way.tailscale?". The QR code uses Tailscale\n":". The QR code uses port forwarding\n"));
        if(!way.tailscale){
            say(DIM,"  Only forward TCP "+port+". Keep the local HTTP port private.\n");
            if(net.shared)say(YELLOW,"  Shared public IP detected. Port forwarding may be unavailable.\n");
            if(!net.secondRouter.empty())say(YELLOW,"  A second router may also need forwarding.\n");
        }
        if(!way.tail.empty())say(DIM,"  Tailscale         "+way.tail+":"+port+"\n");
    }else say(DIM,"off, home Wi-Fi only\n");
    if (!note.empty()) say(YELLOW, "\n  " + note + "\n");
    // Beside the text while a phone can pair: scan it instead of typing. Two rows of squares a character, dark on white.
    // With internet access on it holds the public address and a one-time secret, never the PIN.
    CONSOLE_SCREEN_BUFFER_INFO size;
    constexpr int LEFT = 79;
    std::string code=url;
    if(!pin.empty()&&!url.empty()){
        const auto pairing=away?auth.link():pin;
        if(!pairing.empty())code+=(away?"/#link=":"/#pin=")+pairing;
    }
    if(code.size()>78){code.clear();say(YELLOW,"  Address too long for a QR code.\n");}
    say(CYAN,"\n  L  live logs    P  pair phone    I  internet on or off\n");
    say(DIM,std::string("  U  unpair all   Q  quit")+(away&&!way.tail.empty()?"    T  Tailscale / public":"")+"\n\n");
    if(g_window && !code.empty() && GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE),&size)){
        const int width=size.srWindow.Right-size.srWindow.Left+1;
        const bool beside=width>=LEFT+Qr::N+8 && size.srWindow.Bottom-size.srWindow.Top>=22;
        if(width<Qr::N+9){say(YELLOW,"  Widen this window for the QR code.\n");std::cout<<std::flush;return;}
        const Qr q(code);
        const auto dark = [&](int x, int y) { return x >= 0 && y >= 0 && x < Qr::N && y < Qr::N && q.dark[y][x]; };
        if(beside)std::cout << "\x1b[s";
        for (int row = 0, y = -4; y < Qr::N + 4; y += 2, row++) {
            if(beside)std::cout << "\x1b[" << row + 2 << ";" << LEFT << "H";
            else std::cout<<"  ";
            std::cout<<"\x1b[30;107m";
            for (int x = -4; x < Qr::N + 4; x++) std::cout << (dark(x, y) ? dark(x, y + 1) ? "\xE2\x96\x88" : "\xE2\x96\x80" : dark(x, y + 1) ? "\xE2\x96\x84" : " ");
            if(!beside)std::cout<<"\x1b[0m\n";
        }
        if(beside)std::cout << "\x1b[0m\x1b[u";
    }
    std::cout << std::flush;
}

}  // namespace

int main(int argc,char** argv) {
    SetConsoleTitleW(L"ViceLink | Agii's Browser Menu");
    SetConsoleOutputCP(CP_UTF8);
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    g_window = GetConsoleMode(out, &mode) && _isatty(0);
    if (g_window) SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    const auto fail = [](const char* why) {
        std::cout << "\n  " << why << "\n" << std::flush;
        if (g_window) std::cout << "\n  Press a key to close.\n" << std::flush, (void)_getch();
        return 1;
    };

    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n == MAX_PATH) return fail("Move this program to a folder with a shorter name.");
    std::wstring folder(path, n);
    folder.resize(folder.find_last_of(L'\\'));
    const auto appDir=folder;
    const wchar_t* filename=wcsrchr(path,L'\\');
    folder += (filename && (!_wcsicmp(filename+1,L"CarLink.exe") || !_wcsicmp(filename+1,L"ViceLink.exe")) && GetFileAttributesW((folder+L"\\CarLink-data").c_str())!=INVALID_FILE_ATTRIBUTES) ? L"\\CarLink-data" : L"\\data";
    if(argc==3 && std::string_view(argv[1])=="--live-log")
        return live_log::run(appDir,folder,DWORD(strtoul(argv[2],nullptr,10)));
    CreateDirectoryW(folder.c_str(), nullptr);
    const std::wstring ini = folder + L"\\settings.ini";
    const auto number = [&](const wchar_t* key, int normal) { return GetPrivateProfileIntW(L"CarLink", key, normal, ini.c_str()); };
    const auto portOf = [&](const wchar_t* key, int normal) { const UINT p = number(key, normal); return uint16_t(p > 1023 && p < 65536 ? p : normal); };

    const bool test = number(L"thisPcOnly", 0) == 1;  // bridge/check.py: apart from the game and the network
    CreateMutexW(nullptr, FALSE, (test ? L"Local\\CarLink.exe" + carlink::testMapping().substr(6) : std::wstring(L"Local\\CarLink.exe")).c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) return fail("ViceLink is already open in another window.");

    static const std::string partNames = Server::resource(PART_NAMES);
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w)) return fail("Windows networking didn't start.");
    // The threads use these until the process ends.
    auto& game = *new Game;
    auto& auth = *new Auth(folder + L"\\phones.txt");
    auto& server = *new Server(game, auth);
    auto& certificate = *new Certificate;
    game.names(partNames);
    if (!game.open(test, folder)) return fail("The mod in the game is another version. Update both files.");

    const uint16_t home = portOf(L"homePort", 8765), away = portOf(L"internetPort", 8775);
    server.thisPcOnly = test;
    bool started = false;
    for (uint16_t p = home; p < home + 5 && !started; p++) started = p != away && server.start(false, p, nullptr);
    if (!started) return fail("The network ports are in use. Close other copies of this program.");

    std::string own;
    {
        wchar_t w2[64];
        GetPrivateProfileStringW(L"CarLink", L"publicAddress", L"", w2, 64, ini.c_str());
        for (const wchar_t* c = w2; *c; c++) own += *c < 128 ? char(*c) : ' ';
    }

    // An address from Tailscale written there by hand or by an older version means: use Tailscale.
    Away way;
    {
        in_addr ip{};
        const bool old = inet_pton(AF_INET, own.c_str(), &ip) == 1 && Internet::isShared(ntohl(ip.s_addr));
        if (old) {
            own.clear();
            WritePrivateProfileStringW(L"CarLink", L"publicAddress", nullptr, ini.c_str());
            WritePrivateProfileStringW(L"CarLink", L"tailscale", L"1", ini.c_str());
        }
    }
    bool wantTailscale = number(L"tailscale", 0) == 1;
    const std::string testTail = test && number(L"testTailscale", 0) == 1 ? "100.64.1.2" : "";
    uint64_t lookedAt = 0;

    std::string note;
    bool certified = false;
    const auto internet = [&](bool on) {
        note.clear();
        if (on) {
            if (!certified) certified = certificate.load(folder + L"\\certificate.der", L"CarLink-" + std::to_wstring(std::hash<std::wstring>{}(folder)));
            if (!certified) note = "Internet access stayed off: Windows couldn't make the encryption key.";
            else if (!server.start(true, away, &certificate.cred)) note = "Internet access stayed off: port " + std::to_string(away) + " is in use.";
        } else server.stop(true);
        if (server.port(true)) server.internet.look(own, !test);
        WritePrivateProfileStringW(L"CarLink", L"internet", server.port(true) ? L"1" : L"0", ini.c_str());
    };
    if (number(L"internet", 0) == 1) internet(true);
    if (!auth.count()) auth.openPairing();

    if(!test && number(L"pocket",1))std::thread(pocket::worker,&game,number(L"pocketPort",0)).detach();
    std::string shown;
    for (;;) {
        if (const uint64_t t = GetTickCount64(); !lookedAt || t - lookedAt > 3000) lookedAt = t, way.tail = test ? testTail : tailscaleAddress();
        way.tailscale = wantTailscale && !way.tail.empty();
        {
            const auto h = homeAddresses();
            server.places(h.empty() ? "" : h[0] + ":" + std::to_string(server.port(false)), way.tailscale ? way.tail : server.internet.get().address);
        }
        const std::string now = std::to_string(auth.guests()) + way.tail + std::to_string(way.tailscale) + "/" + auth.pin() + "/" + std::to_string(game.running()) + std::to_string(game.paused()) + "/" + std::to_string(game.phones) + "/" + std::to_string(auth.count()) + "/" + std::to_string(server.port(true)) + note;
        const auto net = server.internet.get();
        CONSOLE_SCREEN_BUFFER_INFO console{};
        if(g_window)GetConsoleScreenBufferInfo(out,&console);
        const std::string all = std::to_string(console.srWindow.Right-console.srWindow.Left)+"/"+std::to_string(console.srWindow.Bottom-console.srWindow.Top)+"/"+server.homePlace()+"/"+std::to_string(pocket::connected.load()) + "/" + now + "/" + net.address + net.secondRouter + std::to_string(net.shared) + std::to_string(net.busy);
        if (all != shown) shown = all, draw(game, auth, server, way, note);
        int key = 0;
        if (g_window) key = _kbhit() ? _getch() : 0;
        else {
            DWORD ready = 0;
            if (!PeekNamedPipe(GetStdHandle(STD_INPUT_HANDLE), nullptr, 0, nullptr, &ready, nullptr)) return 0;  // whoever started it is gone
            if (ready) key = std::cin.get();
        }
        switch (key | 32) {
        case 'p': auth.openPairing(); break;
        case 'l':
            if(g_window && !live_log::launch(path))note="Could not open the live log window.";
            break;
        case 'i':
            if(!server.port(true)){
                wantTailscale=false;
                WritePrivateProfileStringW(L"CarLink",L"tailscale",L"0",ini.c_str());
            }
            internet(!server.port(true));
            auth.openPairing();  // rotate the one-use code on either mode change
            break;
        case 't':
            if (!server.port(true) || way.tail.empty()) break;
            wantTailscale = !wantTailscale;
            WritePrivateProfileStringW(L"CarLink", L"tailscale", wantTailscale ? L"1" : L"0", ini.c_str());
            auth.openPairing();  // shows the QR code
            break;
        case 'u': auth.removeAll(); auth.openPairing(); break;
        case 'q': return 0;
        default: Sleep(100);
        }
    }
}
