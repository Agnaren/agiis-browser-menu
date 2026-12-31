// What kind of vehicle a model is, from ViceHook's and Kerosene's lists (MIT, THIRD-PARTY.txt). Cars, and models that are not
// here (other mods' ones), are asked of the game: see kindOf in the mod.
#pragma once
#include "protocol.h"
namespace carlink {
struct ModelKind { uint64_t model; VehicleKind kind; };
constexpr ModelKind MODEL_KINDS[] = {
    {0x70D54E4D43616BCBull, KIND_BICYCLE},  // bmx
    {0xC90B5928E300DA7Full, KIND_BICYCLE},  // cruiser
    {0xB8A9409BD69C586Cull, KIND_BICYCLE},  // scorcher
    {0xC6886898E7AAE4AFull, KIND_BICYCLE},  // tribike
    {0x303FCE14BF767611ull, KIND_BIKE},  // alvinov1
    {0x94A0AD092C470C9Dull, KIND_BIKE},  // avarus
    {0x736D06980A834213ull, KIND_BIKE},  // carbonrs
    {0x0664E3ECEF2012C2ull, KIND_BIKE},  // cliffhanger
    {0xBBE573F0B7DA49A8ull, KIND_BIKE},  // double
    {0xC63881012176A9D4ull, KIND_BIKE},  // enduro
    {0x87B6C9B709DD0B2Full, KIND_BIKE},  // esskey
    {0xC7F646CD87F9A2F4ull, KIND_BIKE},  // fcr
    {0x3E6C5CF47EB6609Dull, KIND_BIKE},  // lectro
    {0x502184DCCEADEC47ull, KIND_BIKE},  // manchez
    {0xA31EFFE428B7274Cull, KIND_BIKE},  // nightblade2
    {0x036FE6FD0A3959A0ull, KIND_BIKE},  // pulsebike
    {0x5CC62112F58B4E42ull, KIND_BIKE},  // ragno
    {0x10D323D555AC74DBull, KIND_BIKE},  // sanchez
    {0x074C429DDE950BC5ull, KIND_BIKE},  // sfb1000
    {0x9E726DFFC8D22DECull, KIND_BIKE},  // sovereign107
    {0xABC6A0AF403D7B74ull, KIND_BIKE},  // zombieb
    {0x10880FEC5B245C35ull, KIND_BOAT},  // airgator
    {0x56A1339AB42CC155ull, KIND_BOAT},  // azure
    {0x0AF5430C4343839Eull, KIND_BOAT},  // blade500
    {0xC82C4ABAAC7897A2ull, KIND_BOAT},  // bombora
    {0x7929BE798B1D0469ull, KIND_BOAT},  // calder
    {0xE8C66FF6F335D9C2ull, KIND_BOAT},  // clarion
    {0x12AD0BECCB5DE87Cull, KIND_BOAT},  // coastguard
    {0xEB823EA1DAEE0460ull, KIND_BOAT},  // cretacean
    {0x253F459366E7DC59ull, KIND_BOAT},  // dibnah
    {0xCA0D7CD291657C2Aull, KIND_BOAT},  // dinghy
    {0xC5BD523449A93C6Full, KIND_BOAT},  // flatdeck
    {0x14B868D41CBF2B96ull, KIND_BOAT},  // fortune
    {0x743D62FABE07D567ull, KIND_BOAT},  // hemming
    {0x3B2B126772B99471ull, KIND_BOAT},  // inflatableflamingo
    {0xB65A13C589DAA389ull, KIND_BOAT},  // inflatabletowring
    {0x590417B30B283C70ull, KIND_BOAT},  // kayak
    {0x4788466D317AC90Cull, KIND_BOAT},  // lurepredator
    {0xBACEFD457E065833ull, KIND_BOAT},  // marquis
    {0x32C29D59D28ACF7Aull, KIND_BOAT},  // nepa
    {0x786497C08FD081F8ull, KIND_BOAT},  // pontoon
    {0x9B5FFA9D722EF2D7ull, KIND_BOAT},  // rhode
    {0x00408EADCA42BEF4ull, KIND_BOAT},  // seacab
    {0x1D607A69053F1E1Dull, KIND_BOAT},  // seaenchantress
    {0x5C11A6E01395A464ull, KIND_BOAT},  // sedna
    {0x59428F74A4FF74E6ull, KIND_BOAT},  // shasa
    {0xAF87F68524660D3Cull, KIND_BOAT},  // skivvy
    {0xEED924E131E0F119ull, KIND_BOAT},  // speeder700gt
    {0x1894B0C683E7E218ull, KIND_BOAT},  // squalo
    {0xFA7E8F53297907DCull, KIND_BOAT},  // tao
    {0x132AA45AE110FEDBull, KIND_BOAT},  // torlan
    {0x13BE53D008CE965Full, KIND_BOAT},  // yakuruna
    {0x964E35F77D2E6F77ull, KIND_HELI},  // buzzard
    {0x27169B29EB40B641ull, KIND_HELI},  // cargobob
    {0x7261F9EAA39B720Eull, KIND_HELI},  // maverick
    {0x58FC7079F9A30ABAull, KIND_HELI},  // polmav
    {0xA71A14DE62ABC578ull, KIND_HELI},  // seasparrow
    {0x1B71D2901009EB57ull, KIND_HELI},  // supervolito
    {0x82DB2B6C2C21A79Aull, KIND_HELI},  // swift
    {0x8BE72B3190F3264Eull, KIND_HELI},  // valkyrie
    {0xD1AC77F0E14DBC67ull, KIND_HELI},  // volatus
    {0x22E9AE3CD4DC5EFFull, KIND_JETSKI},  // seashark
    {0xA10BB1F7EDA7D841ull, KIND_PLANE},  // 216cstreamer
    {0xAFBE251620DAF34Dull, KIND_PLANE},  // dodo
    {0xA44599A225B944EEull, KIND_PLANE},  // duster
    {0x01707A893E970344ull, KIND_PLANE},  // duster2
    {0xBDA59CADE99A8DD5ull, KIND_PLANE},  // dzy
    {0xA63BAA8E11CBBCFFull, KIND_PLANE},  // dzy200
    {0x82626DC593D0A997ull, KIND_PLANE},  // dzy80
    {0x719E595BD68E4625ull, KIND_PLANE},  // jet
    {0xC4B9356855245200ull, KIND_PLANE},  // jet2
    {0x6C0088BE0B1440A1ull, KIND_PLANE},  // lazer
    {0xF9C61F0E90752BEDull, KIND_PLANE},  // mallard
    {0x67A1CBFE0ADDFD54ull, KIND_PLANE},  // mammatus
    {0xE083106878133705ull, KIND_PLANE},  // nimbus
    {0xA12D0ADFB58E0BC1ull, KIND_PLANE},  // shamal
    {0xFDA9BEA1D416F987ull, KIND_QUAD},  // blast
    {0xF72D33977C9E3BBBull, KIND_QUAD},  // blazer4
    {0x4B82320CC5293143ull, KIND_QUAD},  // verus
    {0x36D5B35F2DB4DECFull, KIND_TRAIN},  // airmule
    {0x9C1EF98E53D915CFull, KIND_TRAIN},  // freight
    {0x9D6CE81487AAFE39ull, KIND_TRAIN},  // freightcar
    {0x64784D26585B4C19ull, KIND_TRAIN},  // freightgrain
    {0xFC6D3606FCE5C4B4ull, KIND_TRAIN},  // metromule
    {0x0D9CA116D9C1B64Aull, KIND_TRAIN},  // metrotrain2
    {0xDDED95FD84DEC483ull, KIND_TRAIN},  // tankercar
    {0xB93E52D4DD9036FFull, KIND_TRAIN},  // train
    {0x2B33B0680B745963ull, KIND_TRAIN},  // traincar2
};
constexpr uint64_t SIREN_MODELS[] = {0x3B0670BEA7102573ull, 0x4987C27AFC041E6Dull, 0x12AD0BECCB5DE87Cull, 0x9F174535F0776A5Bull, 0x813B4B530E463889ull, 0x785D0AEFE4DFABBBull, 0x58FC7079F9A30ABAull, 0x0BB9FDEFC4BDE3DBull};
}  // namespace carlink
