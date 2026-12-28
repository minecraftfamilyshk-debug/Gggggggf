// Trainer ala Menyoo buat LuvHub. Cara panggil native ngikutin LSPatrol.
#include <string.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "daftar_ped.h"
#include <dlfcn.h>
#include <stdint.h>

#define EXPORT extern "C" __attribute__((visibility("default")))

typedef bool (*CallNative)(const char*, const uint64_t*, int, uint64_t*);
static CallNative g_call = nullptr;

static uint64_t A(int v)   { return (uint64_t)(int64_t)v; }
static uint64_t F(float v) { uint32_t b; __builtin_memcpy(&b, &v, 4); return b; }
static uint64_t S(const char* s) { return (uint64_t)(uintptr_t)s; }

template <typename... T>
static int native(const char* name, T... args) {
    const uint64_t in[] = { args..., 0 };
    uint64_t out[8] = {0};
    if (!g_call || !g_call(name, in, (int)sizeof...(args), out)) return 0;
    return (int)out[0];
}



// Kontrol: kamera (0) 3x = buka. Pas kebuka: kamera = naik, ganti karakter (19) = turun, HP (27) = OK.
enum Hal { UTAMA, PLAYER, MOBIL, KATEGORI, PED, TELEPORT, SENJATA, CUACA, WAKTU, MODKEN, MISC };
struct Tempat { const char* nama; float x, y, z; };
static const Tempat TEMPAT[] = { {"Rumah Michael",-802,175,72}, {"Bandara LS",-1037,-2737,20}, {"Sandy Shores",1747,3273,41}, {"Gunung Chiliad",450,5566,796} };
static const char* SENJATA_[] = { "WEAPON_PISTOL", "WEAPON_SMG", "WEAPON_ASSAULTRIFLE", "WEAPON_PUMPSHOTGUN", "WEAPON_RPG", "WEAPON_KNIFE" };
static const char* CUACA_[] = { "EXTRASUNNY", "CLEAR", "CLOUDS", "RAIN", "THUNDER", "FOGGY", "XMAS" };
static const int JAM[] = { 0, 6, 12, 18 };
static std::vector<std::string> g_mod;
static bool g_ammo = false, g_jump = false, g_noWanted = false, g_hilang = false;
static Hal hal = UTAMA;
static bool g_open = false, g_god = false;
static int sel = 0, taps = 0, tapMs = 0, last = 0, mauPed = 0, mauMobil = 0, tungguMs = 0;
static const char* kat = "";
static const char* MODEL_MOBIL[] = { "adder", "sultan", "banshee", "futo", "police", "bati" };

static std::vector<std::string> isi() {
    if (hal == UTAMA) return {"Player Options", "Vehicle Options", "Teleport Options", "Weapon Options", "Weather Options", "Time Options", "Mod Vehicles", "Misc Options", "Close"};
    if (hal == PLAYER) return {"< Kembali", g_god ? "God Mode: ON" : "God Mode: OFF", "Isi Darah", "Ganti Model"};
    std::vector<std::string> v = {"< Kembali"};
    if (hal == TELEPORT) { for (const Tempat& t : TEMPAT) v.push_back(t.nama); }
    else if (hal == SENJATA) { for (const char* w : SENJATA_) v.push_back(w + 7); }
    else if (hal == CUACA) { for (const char* c : CUACA_) v.push_back(c); }
    else if (hal == WAKTU) { for (int j : JAM) v.push_back("Jam " + std::to_string(j)); }
    else if (hal == MODKEN) { for (auto& m : g_mod) v.push_back(m); }
    else if (hal == MISC) {
        v.push_back(g_ammo ? "Peluru Tak Habis: ON" : "Peluru Tak Habis: OFF");
        v.push_back(g_jump ? "Super Jump: ON" : "Super Jump: OFF");
        v.push_back(g_noWanted ? "Anti Buronan: ON" : "Anti Buronan: OFF");
        v.push_back(g_hilang ? "Tak Terlihat: ON" : "Tak Terlihat: OFF");
        v.push_back("Balikin Mobil");
        v.push_back("Ngebut!");
    }
    else if (hal == MOBIL) { v.push_back("Benerin Mobil"); for (const char* m : MODEL_MOBIL) v.push_back(m); }
    else for (const Ped& p : DAFTAR_PED) {
        if (hal == KATEGORI) { if (v.size() == 1 || v.back() != p.kategori) v.push_back(p.kategori); }
        else if (!strcmp(p.kategori, kat)) v.push_back(p.nama);
    }
    return v;
}

static void pindah(Hal h) { hal = h; sel = 0; }

static void minta(int& slot, const char* model) {
    slot = native("GET_HASH_KEY", S(model));
    tungguMs = 5000;
}

// Game gak bisa nyebutin mod sendiri: nama spawn dibaca dari mod_kendaraan.txt, lalu dicek ada atau kagak
static void scanMod() {
    g_mod.clear();
    Dl_info info;
    std::string dir;
    if (dladdr((void*)&scanMod, &info) && info.dli_fname) {
        dir = info.dli_fname;
        dir = dir.substr(0, dir.find_last_of('/') + 1);
    }
    FILE* f = fopen((dir + "mod_kendaraan.txt").c_str(), "r");
    if (!f) return;
    char baris[64];
    while (fgets(baris, sizeof(baris), f)) {
        baris[strcspn(baris, "\r\n ")] = 0;
        int h = baris[0] ? native("GET_HASH_KEY", S(baris)) : 0;
        if (h && (native("IS_MODEL_IN_CDIMAGE", A(h)) & 0xff) && (native("IS_MODEL_A_VEHICLE", A(h)) & 0xff))
            g_mod.push_back(baris);
    }
    fclose(f);
}

static void ok() {
    std::vector<std::string> v = isi();
    int me = native("PLAYER_PED_ID");
    if (hal == UTAMA) {
        const Hal tujuan[] = { PLAYER, MOBIL, TELEPORT, SENJATA, CUACA, WAKTU, MODKEN, MISC };
        if (sel == 6) scanMod();
        if (sel < 8) pindah(tujuan[sel]); else g_open = false;
        return;
    }
    if (sel == 0) { pindah(hal == PED ? KATEGORI : hal == KATEGORI ? PLAYER : UTAMA); return; }
    if (hal == MODKEN) minta(mauMobil, g_mod[sel - 1].c_str());
    else if (hal == MISC) {
        int car = (native("IS_PED_IN_ANY_VEHICLE", A(me), A(0)) & 0xff) ? native("GET_VEHICLE_PED_IS_IN", A(me), A(0)) : 0;
        if (sel == 1) { g_ammo = !g_ammo; native("SET_PED_INFINITE_AMMO_CLIP", A(me), A(g_ammo)); }
        else if (sel == 2) g_jump = !g_jump;
        else if (sel == 3) g_noWanted = !g_noWanted;
        else if (sel == 4) { g_hilang = !g_hilang; native("SET_ENTITY_VISIBLE", A(me), A(!g_hilang), A(0)); }
        else if (sel == 5 && car) native("SET_VEHICLE_ON_GROUND_PROPERLY", A(car));
        else if (sel == 6 && car) native("SET_VEHICLE_FORWARD_SPEED", A(car), F(60.0f));
    } else if (hal == TELEPORT) {
        const Tempat& t = TEMPAT[sel - 1];
        native("SET_PED_COORDS_KEEP_VEHICLE", A(me), F(t.x), F(t.y), F(t.z));
    } else if (hal == SENJATA) {
        native("GIVE_WEAPON_TO_PED", A(me), A(native("GET_HASH_KEY", S(SENJATA_[sel - 1]))), A(250), A(0), A(1));
    } else if (hal == CUACA) native("SET_WEATHER_TYPE_NOW_PERSIST", S(CUACA_[sel - 1]));
    else if (hal == WAKTU) native("SET_CLOCK_TIME", A(JAM[sel - 1]), A(0), A(0));
    else if (hal == PLAYER) {
        if (sel == 1) { g_god = !g_god; native("SET_ENTITY_INVINCIBLE", A(me), A(g_god)); }
        else if (sel == 2) native("SET_ENTITY_HEALTH", A(me), A(native("GET_ENTITY_MAX_HEALTH", A(me))), A(0));
        else pindah(KATEGORI);
    } else if (hal == MOBIL) {
        if (sel > 1) minta(mauMobil, MODEL_MOBIL[sel - 2]);
        else if (native("IS_PED_IN_ANY_VEHICLE", A(me), A(0)) & 0xff)
            native("SET_VEHICLE_FIXED", A(native("GET_VEHICLE_PED_IS_IN", A(me), A(0))));
    } else if (hal == KATEGORI) {
        for (const Ped& p : DAFTAR_PED) if (v[sel] == p.kategori) { kat = p.kategori; break; }
        pindah(PED);
    } else {
        int k = 1;
        for (const Ped& p : DAFTAR_PED)
            if (!strcmp(p.kategori, kat) && k++ == sel) { minta(mauPed, p.model); break; }
    }
}

// Model butuh beberapa frame buat ke-load
static void muat(int dt) {
    int* slot = mauPed ? &mauPed : mauMobil ? &mauMobil : nullptr;
    if (!slot) return;
    int model = *slot;
    tungguMs -= dt;
    native("REQUEST_MODEL", A(model));
    if (!(native("HAS_MODEL_LOADED", A(model)) & 0xff)) { if (tungguMs <= 0) *slot = 0; return; }
    if (slot == &mauPed) {
        native("SET_PLAYER_MODEL", A(native("PLAYER_ID")), A(model));
        native("SET_PED_DEFAULT_COMPONENT_VARIATION", A(native("PLAYER_PED_ID")));
    } else {
        int me = native("PLAYER_PED_ID");
        const uint64_t in[] = { A(me), F(0.0f), F(5.0f), F(0.0f) };
        uint64_t out[8] = {0};
        if (g_call("GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", in, 4, out)) {
            float at[3], h;
            for (int i = 0; i < 3; i++) memcpy(&at[i], &out[i], 4);
            int raw = native("GET_ENTITY_HEADING", A(me));
            memcpy(&h, &raw, 4);
            int veh = native("CREATE_VEHICLE", A(model), F(at[0]), F(at[1]), F(at[2]), F(h), A(0), A(0));
            if (veh) native("SET_VEHICLE_ON_GROUND_PROPERLY", A(veh));
        }
    }
    native("SET_MODEL_AS_NO_LONGER_NEEDED", A(model));
    *slot = 0;
}

static void kotak(float y, float h, int r, int g, int b, int a) {  // y = tepi atas
    native("DRAW_RECT", F(0.135f), F(y + h / 2), F(0.23f), F(h), A(r), A(g), A(b), A(a));
}

static void tulis(const char* s, float x, float y, float skala, int font) {
    native("SET_TEXT_FONT", A(font));
    native("SET_TEXT_SCALE", F(0.0f), F(skala));
    native("SET_TEXT_COLOUR", A(255), A(255), A(255), A(255));
    native("BEGIN_TEXT_COMMAND_DISPLAY_TEXT", S("STRING"));
    native("ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME", S(s));
    native("END_TEXT_COMMAND_DISPLAY_TEXT", F(x), F(y), A(0));
}

// Gaya Menyoo: header biru, baris terpilih oranye, footer biru
static void gambar() {
    std::vector<std::string> v = isi();
    int n = (int)v.size(), awal = sel / 10 * 10;
    float y = 0.10f;
    kotak(y, 0.09f, 70, 190, 215, 255);
    tulis("menyoo", 0.095f, y + 0.015f, 0.9f, 4);
    y += 0.09f;
    static const char* JUDUL[] = { "MAIN MENU", "PLAYER OPTIONS", "VEHICLE OPTIONS", "PED CATEGORY", "MODEL CHANGER", "TELEPORT OPTIONS", "WEAPON OPTIONS", "WEATHER OPTIONS", "TIME OPTIONS", "MOD VEHICLES", "MISC OPTIONS" };
    std::string nomor = std::to_string(sel + 1) + " / " + std::to_string(n);
    kotak(y, 0.035f, 0, 0, 0, 255);
    tulis(JUDUL[hal], 0.028f, y + 0.003f, 0.35f, 0);
    tulis(nomor.c_str(), 0.20f, y + 0.003f, 0.35f, 0);
    y += 0.035f;
    for (int i = awal; i < n && i < awal + 10; i++, y += 0.042f) {
        if (i == sel) kotak(y, 0.042f, 230, 70, 20, 255);
        else kotak(y, 0.042f, 0, 0, 0, 170);
        std::string baris = v[i];
        if (hal == UTAMA || hal == KATEGORI) baris += " >";
        tulis(baris.c_str(), 0.028f, y + 0.004f, 0.45f, 4);
    }
    kotak(y, 0.02f, 70, 190, 215, 255);
}

static bool tekan(int c) { return native("IS_DISABLED_CONTROL_JUST_PRESSED", A(0), A(c)) & 0xff; }

EXPORT bool luvhub_plugin_init() {
    void* lib = dlopen("libshv_ext.so", RTLD_NOW);
    if (!lib) return false;
    g_call = (CallNative)dlsym(lib, "luvhub_call_native_name");
    pindah(UTAMA);
    g_open = g_god = false;
    taps = tapMs = last = mauPed = mauMobil = 0;
    return g_call != nullptr;
}

EXPORT void luvhub_plugin_tick() {
    if (!g_call) return;
    int now = native("GET_GAME_TIMER");
    int dt = last ? now - last : 0;
    last = now;
    if (dt < 0 || dt > 250) dt = 0;
    if (g_god) native("SET_ENTITY_INVINCIBLE", A(native("PLAYER_PED_ID")), A(1));
    muat(dt);
    if (g_jump) native("SET_SUPER_JUMP_THIS_FRAME", A(native("PLAYER_ID")));
    if (g_noWanted) native("CLEAR_PLAYER_WANTED_LEVEL", A(native("PLAYER_ID")));

    if (!g_open) {
        if (tapMs > 0) tapMs -= dt; else taps = 0;
        if (native("IS_CONTROL_JUST_PRESSED", A(0), A(0)) & 0xff) {
            if (taps == 0) tapMs = 2000;
            if (++taps >= 3) { g_open = true; taps = 0; pindah(UTAMA); }
        }
        return;
    }

    for (int c : {0, 19, 27}) native("DISABLE_CONTROL_ACTION", A(0), A(c), A(1));
    int n = (int)isi().size();
    if (tekan(0)) sel = (sel + n - 1) % n;
    else if (tekan(19)) sel = (sel + 1) % n;
    else if (tekan(27)) ok();
    if (!g_open) return;

    gambar();
}

EXPORT void luvhub_plugin_unload() {
    if (g_god) native("SET_ENTITY_INVINCIBLE", A(native("PLAYER_PED_ID")), A(0));
    g_call = nullptr;
}
