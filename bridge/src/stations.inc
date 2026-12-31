// The game's radio stations. Names from its radio wheel; each number is joaat of the name after it.
struct StationName { uint32_t id; const char* name; };
constexpr StationName STATIONS[] = {
    {0xF3992334u, "AfroBank FM"},  // radio_afrobank_fm
    {0xF2082835u, "Back Country Radio"},  // radio_back_country
    {0x5869FB39u, "The Chamber 106.6"},  // radio_the_chamber
    {0xE3D4F136u, "CircoLoco Records Radio"},  // radio_circoloco
    {0xA9A65866u, "Cocoteo FM"},  // radio_cocoteo_fm
    {0xCBC02B72u, "Dirty South Classics"},  // radio_dirty_south_classics
    {0x6C585BECu, "Emotion 98.3"},  // radio_emotion
    {0x89290E4Eu, "Flash FM"},  // radio_flash_fm
    {0xBD3EE99Fu, "Gloriana Blues Radio"},  // radio_gloriana_blues
    {0xBD4F1E73u, "Honey FM"},  // radio_honey_fm
    {0xEF31C3E4u, "Kaleidoscope FM"},  // radio_kaleidoscope_fm
    {0x0D1D1DEFu, "Leonida Jazz Radio"},  // radio_leonida_jazz_radio
    {0x1E46DD6Fu, "Radio La Ola"},  // radio_la_ola
    {0x2D31AB60u, "Radio On-U"},  // radio_on_u
    {0xCBECB4F9u, "Stockyard FM"},  // radio_stockyard_fm
    {0x52D5C2C4u, "Symphony FM"},  // radio_symphony_fm
    {0xCBCA9AA8u, "The Wipe"},  // radio_the_wipe
    {0xA7E557A1u, "VCRR"},  // radio_vcrr
    {0xF7AA5DA0u, "Vice City FM"},  // radio_vice_city_fm
    {0xC93A6878u, "V-Rock"},  // radio_v_rock
    {0x8AA15692u, "WKTT"},  // radio_wktt
    {0xACBC6409u, "Worldwide FM"},  // radio_wwfm
};
