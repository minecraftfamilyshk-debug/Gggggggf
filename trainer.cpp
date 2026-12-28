// Trainer ala Menyoo buat LuvHub. Cara panggil native ngikutin LSPatrol.
#include <string.h>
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

static void text(const char* s, float x, float y) {
    native("SET_TEXT_FONT", A(0));
    native("SET_TEXT_SCALE", F(0.0f), F(0.4f));
    native("SET_TEXT_COLOUR", A(255), A(255), A(255), A(255));
    native("SET_TEXT_OUTLINE");
    native("BEGIN_TEXT_COMMAND_DISPLAY_TEXT", S("STRING"));
    native("ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME", S(s));
    native("END_TEXT_COMMAND_DISPLAY_TEXT", F(x), F(y), A(0));
}


// Kontrol: kamera (0) 3x = buka. Pas kebuka: kamera = naik, ganti karakter (19) = turun, HP (27) = OK.
enum Hal { UTAMA, PLAYER, MOBIL, KATEGORI, PED };
static Hal hal = UTAMA;
static bool g_open = false, g_god = false;
static int sel = 0, taps = 0, tapMs = 0, last = 0, mauPed = 0, mauMobil = 0, tungguMs = 0;
static const char* kat = "";
static const char* MODEL_MOBIL[] = { "adder", "sultan", "banshee", "futo", "police", "bati" };

static std::vector<std::string> isi() {
    if (hal == UTAMA) return {"Player", "Kendaraan", "Tutup"};
    if (hal == PLAYER) return {"< Kembali", g_god ? "God Mode: ON" : "God Mode: OFF", "Isi Darah", "Ganti Model"};
    std::vector<std::string> v = {"< Kembali"};
    if (hal == MOBIL) { v.push_back("Benerin Mobil"); for (const char* m : MODEL_MOBIL) v.push_back(m); }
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

static void ok() {
    std::vector<std::string> v = isi();
    int me = native("PLAYER_PED_ID");
    if (hal == UTAMA) { if (sel == 0) pindah(PLAYER); else if (sel == 1) pindah(MOBIL); else g_open = false; return; }
    if (sel == 0) { pindah(hal == PED ? KATEGORI : hal == KATEGORI ? PLAYER : UTAMA); return; }
    if (hal == PLAYER) {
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

    std::vector<std::string> v = isi();
    int awal = sel / 8 * 8;
    text("=== TRAINER AGUS ===", 0.04f, 0.30f);
    for (int i = awal; i < (int)v.size() && i < awal + 8; i++) {
        std::string baris = (i == sel ? "> " : "   ") + v[i];
        text(baris.c_str(), 0.04f, 0.34f + 0.035f * (i - awal));
    }
}

EXPORT void luvhub_plugin_unload() {
    if (g_god) native("SET_ENTITY_INVINCIBLE", A(native("PLAYER_PED_ID")), A(0));
    g_call = nullptr;
}
