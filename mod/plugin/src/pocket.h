// Seasonal suffixes and base names used by build 1.0.2.1. Values 1-11
// remain the original Pocket wire codes. Browser-only detail lives in the
// upper byte of State.weather and never changes the USB packet size.
struct SkyType {const char* stem; int code, detail;};
constexpr SkyType skies[]={
    {"sunny",1,0},{"clear",2,0},{"clear_cool",2,0},{"clear_cooln",2,0},
    {"highpressure",3,0},{"highpressure_cool",3,0},{"highpressure_cooln",3,0},
    {"scattered_clouds",4,1},{"scattered_cool_clouds",4,1},{"scattered_clouds_cool",4,1},
    {"clouds",4,0},{"mixed",4,0},{"mixed_heavy",4,2},{"mixed_cool",4,0},
    {"overcast",4,3},{"overcastdark",4,3},{"overcast_light",4,3},
    {"overcast_bright",4,3},{"overcast_bright_cool",4,3},
    {"haze",5,4},{"haze_cool",5,4},{"veryhaze",5,4},{"misty",5,5},{"patchymist",5,5},
    {"fog",5,0},{"veryfoggy",5,6},{"seafog",5,7},{"sandstorm",5,8},
    {"drizzle",7,9},{"rain",7,0},{"shower",7,10},{"shower_clear",7,10},
    {"shower_mixed",7,10},{"shower_mixedh",7,10},{"shower_thin",7,10},
    {"shower_thick",7,10},{"heavyshowera",7,11},{"heavyshowerb",7,11},{"heavyrain",7,11},
    {"convection",4,12},{"thunder",8,0},{"thunder_thick",8,0},{"thunderstorm",8,0},
    {"thunder_storm",8,0},{"thunder_lightning",9,0},{"tropical_storm",10,0},{"hurricane",11,0}
};
int decodeSky(uint32_t hash){
    if(!hash)return 0;
    struct Entry{uint32_t hash;int value;};
    static const auto table=[]{
        std::vector<Entry> lookup;
        lookup.reserve(std::size(skies)*6);
        for(auto& type:skies){
            const int code=type.code+(type.detail<<8);
            lookup.push_back({fx::hash(type.stem),code});
            for(auto season:{"","_w","_sp","_su","_au"}){
                char text[64];
                snprintf(text,sizeof text,"am_%s%s",type.stem,season);
                lookup.push_back({fx::hash(text),code});
            }
        }
        return lookup;
    }();
    for(auto& entry:table)if(hash==entry.hash)return entry.value;
    return 0;
}
int observedSky(){
    uint32_t a=0,b=0;
    float mix=0;
    if(nativeExists(0xCBD0EB0DF539864Dull)){
        alignas(16) uint64_t from[2]{},to[2]{};
        alignas(16) float blend[4]{};
        MISC::GET_CURR_WEATHER_STATE(reinterpret_cast<Any>(from),reinterpret_cast<Any>(to),reinterpret_cast<Any>(blend));
        a=uint32_t(from[0]);b=uint32_t(to[0]);
        if(std::isfinite(blend[0])&&blend[0]>=0.f&&blend[0]<=1.f)mix=blend[0];
    }
    if(!a&&nativeExists(0x4358CD16B414BD51ull))a=uint32_t(MISC::GET_PREV_WEATHER_TYPE_HASH_NAME());
    if(!b&&nativeExists(0x09D5557CAEFDE2C9ull))b=uint32_t(MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME());
    const float rain=nativeExists(0x3ECFDDB46CE4A0B3ull)?MISC::GET_RAIN_LEVEL():-1.f;
    const auto current=mix>=.5f?b:a;
    int w=decodeSky(current);
    if(!current)w=decodeSky(a?a:b);
    const int forced=fx::g_on[F_WEATHER];
    if(forced)w=forced;
    else if(std::isfinite(rain) && rain>.025f && (w&255)<7)w=7;
    else if(!w && std::isfinite(rain) && rain>=0.f)w=13<<8; // dry, exact sky unknown
    static int prior=-1;
    static uint32_t known=0;
    if(prior!=w||known!=current){
        prior=w;known=current;
        menu_trace::write("WEATHER from=%08X to=%08X mix=%.2f rain=%.2f preset=%d sky=%d detail=%d",a,b,double(mix),double(rain),forced,w&255,w>>8);
    }
    return w;
}
// Share one sample between Pocket and paired owner dashboards.
void pocketSample(uint64_t t) {
    const auto seen=g_link.raw()->pocketAlive.load();
    if(!g_link.phoneThere(t) && (!seen || (t>seen && t-seen>1800))){
        g_s.live=0;
        return;
    }
    static uint64_t next;
    const Ped p=me();
    if(!exists(p)) {g_s.live=0;return;}
    static uint64_t radioAt;
    g_s.sampledMs=t;
    const bool changed=int32_t(g_s.car)!=g_s.radioVehicle;
    if(t>=radioAt || changed || !g_s.inside){
        radioAt=t+200;
        int on=radioPower();
        if(on!=g_s.radioPower||int32_t(g_s.car)!=g_s.radioVehicle)
            menu_trace::write("RADIO car=%u power=%s station=%d",g_s.car,on==2?"on":on==1?"off":"unknown",g_s.radio);
        g_s.radioPower=on;g_s.radioVehicle=int32_t(g_s.car);
        if(g_s.inside&&!g_s.stationCount)readStations();
    }
    if(t>=next || !g_s.live || changed){
        next=t+500;
        g_s.live=1;
        g_s.hour=CLOCK::GET_CLOCK_HOURS();
        g_s.minute=CLOCK::GET_CLOCK_MINUTES();
        const float wind=MISC::GET_WIND_SPEED();
        g_s.wind=std::isfinite(wind)?int(std::clamp(wind*3.6f,0.f,255.f)):0;
        g_s.weather=observedSky();
        const Vector3 pos=fx::at(p);
        // Same landmarks as Places, grouped by the nearest backdrop.
        constexpr int region[]={1,1,0,0,0,0,0,3,0,5,4,4,0,2,5,4};
        static_assert(std::size(region)==std::size(PLACES));
        float best=1e30f;
        for(size_t i=0;i<std::size(region);++i){
            float x=pos.x-PLACES[i].x,y=pos.y-PLACES[i].y,d=x*x+y*y;
            if(d<best){best=d;g_s.zone=region[i];}
        }
        const int maxHp=ENTITY::GET_ENTITY_MAX_HEALTH(p,FALSE);
        g_s.hp=maxHp>0?int(std::clamp(100.0*ENTITY::GET_ENTITY_HEALTH(p)/maxHp,0.,100.)):255;
        g_s.submerged=nativeExists(0xC02617CEB5883C08ull) && ENTITY::GET_ENTITY_SUBMERGED_LEVEL(p)>.85f;
        g_s.broken=0;
        if(g_s.hasCar && g_s.kind==KIND_CAR && exists(g_car) && nativeExists(0xFD52CBFD168644A9ull)){
            for(int d=0;d<DOORS;d++){
                if((d==2||d==3) && (g_s.doors&NO_REAR_DOORS))continue;
                if(VEHICLE::_IS_VEHICLE_DOOR_BROKEN(g_car,GAME_DOOR[d]))g_s.broken|=1u<<d;
            }
        }
        if(!g_s.cheats || !g_link.phoneThere(t))stats::pocketRead();
    }
    if(g_s.inside && (g_s.kind==KIND_PLANE||g_s.kind==KIND_HELI)&&exists(g_car)){
        Vector3 a=ENTITY::GET_ENTITY_ROTATION(g_car,2);
        auto deg=[](float r){return std::isfinite(r)?int(std::clamp(r,-6.284f,6.284f)*57.29578f):0;};
        g_s.heading=(720-deg(ENTITY::GET_ENTITY_HEADING(g_car)))%360;
        g_s.bank=std::clamp(deg(a.y),-90,90);
        g_s.pitch=std::clamp(deg(a.x),-90,90);
    }
}
