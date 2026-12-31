// Test build only: plays CarLink.exe. CARLINK_SCRIPT holds "op index value;..." and N sends the next one, through the real
// queue. O, G and C: out of the car, car gone, another car. P: a phone is there. S: writes the state. X: unload.
char g_script[4096];
char* g_nextLine;
volatile LONG g_testKeyDown;
uint32_t g_sent;
bool g_phone;

void onUnload();
void testKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL up) { if (!up) InterlockedExchange(&g_testKeyDown, long(key)); }

void testFrame() {
    if (!g_nextLine) GetEnvironmentVariableA("CARLINK_SCRIPT", g_script, sizeof g_script), g_nextLine = g_script;
    Shared* m = g_link.raw();
    if (!m) return;
    char s[500];
    if (g_phone) m->phones = 1, m->bridgeAlive = now();
    while (m->resultTail.load() != m->resultHead.load()) {
        const Result r = m->results[m->resultTail.load() % QUEUE];
        m->resultTail.fetch_add(1);
        snprintf(s, sizeof s, "result %u %s", r.id, r.status == DONE ? "done" : r.status == REFUSED ? "refused" : "invalid");
        logLine(s);
    }
    switch (InterlockedExchange(&g_testKeyDown, 0)) {
    case 'N': {
        Command c{};
        int used = 0;
        if (sscanf_s(g_nextLine, "%u %u %f;%n", &c.op, &c.index, &c.value, &used) != 3 || !used) break;
        g_nextLine += used;
        c.id = ++g_sent;
        const uint32_t head = m->commandHead.load();
        m->commands[head % QUEUE] = c;
        m->commandHead.store(head + 1);
        snprintf(s, sizeof s, "send %u: op %u", c.id, c.op);
        logLine(s);
        break;
    }
    case 'O': g_testOut = !g_testOut; break;
    case 'G': g_testGone = true; break;
    case 'C': g_testOther = true; break;
    case 'P': g_phone = !g_phone; if (!g_phone) m->phones = 0; break;
    case 'L': m->commandHead.fetch_add(QUEUE + 5); break;  // a writer that lost count
    case 'K': {  // the saved car in CARLINK_LOOK: "modelLow modelHigh part part ..."
        char* p = s;
        GetEnvironmentVariableA("CARLINK_LOOK", s, sizeof s);
        m->look = {};
        m->look.modelLow = strtoul(p, &p, 0);
        m->look.modelHigh = strtoul(p, &p, 0);
        while (*p && m->look.count < MAX_FITTED) m->look.parts[m->look.count++] = strtoul(p, &p, 0);
        break;
    }
    case 'X': logLine("unload"); onUnload(); break;
    case 'S': {
        const State& a = m->state;
        snprintf(s,sizeof s,"weather %d detail %d",a.weather&255,(a.weather>>8)&255);
        logLine(s);
        snprintf(s, sizeof s, "state seq%s car%u in%u cheats%u doors%u windows%u signal%u lights%u high%u engine%u lock%u limit%u god%u inv%u power%u "
                 "grip%u auto%u radio%d stations%u show%u interior%u police%u paint%d speed%d garage%u number%u near%u lead%u fitted%u kind%u roof%u gear%u siren%u anchor%u", m->stateSeq.load() & 1 ? "ODD" : "even", a.hasCar, a.inside,
                 a.cheats, a.doors, a.windows, a.signal, a.lights, a.highbeam, a.engine, a.lock, a.limit, a.god, a.invisible, a.power, a.grip,
                 a.autodrive, a.radio, a.stationCount, a.show, a.interior, a.noPolice, a.paint, int(g_s.speed), a.garage, a.car,
                 unsigned(std::count_if(a.around, a.around + MAX_NEAR, [](uint32_t n) { return n != 0; })), a.lead, m->garage.fittedCount, a.kind, a.roof, a.gear, a.siren, a.anchor);
        logLine(s);
        for (int w = 0; w < 2; w++) {
            const int32_t *v = a.people[w].stat, *r = fake::record(w);
            if (fake::g_arena) snprintf(s, sizeof s, "person%d %d %d %d %d %d %d %d %d %d changed%u raw %d %d %d %d %d", w, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], a.people[w].changed, r[1], r[2], r[5], r[6], r[8]), logLine(s);
        }
        snprintf(s, sizeof s, "life bond%d money %d %d %d %d guns%08X story%u offered%08X finished%08X armed%08X save%d copied%u copies%u %u-%u", a.bond, a.money[0], a.money[1], a.money[2], a.money[3], a.guns[0],
                 a.story, a.offered[0], a.finished[0], a.armed[0], a.saveState, a.copied, a.copyCount, a.copies[0].date, a.copies[0].time);
        logLine(s);
        for (uint32_t i = 0; i < m->garage.count; i++) {
            const PartSlot& p = m->garage.slots[i];
            snprintf(s, sizeof s, "slot %08X now %08X count %u", p.slot, p.now, p.count);
            logLine(s);
        }
        break;
    }
    default: break;
    }
}
