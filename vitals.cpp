// Survival Mod: lapar, haus, energi, tas, minimarket (LuvHub)
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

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

static void rect(float x, float y, float w, float h, int r, int g, int b, int a) {  // x,y = pojok kiri atas
    native("DRAW_RECT", F(x + w / 2), F(y + h / 2), F(w), F(h), A(r), A(g), A(b), A(a));
}
static void tulis(const char* s, float x, float y, float skala) {
    native("SET_TEXT_FONT", A(4));
    native("SET_TEXT_SCALE", F(0.0f), F(skala));
    native("SET_TEXT_COLOUR", A(255), A(255), A(255), A(255));
    native("SET_TEXT_OUTLINE");
    native("BEGIN_TEXT_COMMAND_DISPLAY_TEXT", S("STRING"));
    native("ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME", S(s));
    native("END_TEXT_COMMAND_DISPLAY_TEXT", F(x), F(y), A(0));
}

// ===== ATUR DI SINI =====
struct Item { const char* nama; int harga; float lapar, haus, energi; };
static const Item ITEM[] = { {"Burger",15,35,0,5}, {"Sandwich",10,25,0,0}, {"Air Mineral",5,0,35,0}, {"Soda",8,0,25,10}, {"Kopi",12,0,10,30}, {"Minuman Energi",20,0,15,50} };
static const int N = 6;
static const float TOKO[][3] = { {25.7f,-1347.3f,29.5f}, {-48.5f,-1757.5f,29.4f}, {-707.5f,-914.3f,19.2f}, {373.9f,325.6f,103.6f}, {1961.5f,3740.7f,32.3f}, {1729.2f,6414.1f,35.0f} };
// penurunan per menit
static const float TURUN_LAPAR = 12.0f, TURUN_HAUS = 18.0f, TURUN_ENERGI = 9.0f;  // 6x
static int blip[6] = {0};

static float lapar = 100, haus = 100, energi = 100, dmgAcc = 0, saveAcc = 0;
static int tas[N], last = 0, sel = 0, msgMs = 0;
static bool buka = false, belanja = false;
static const char* pesan = "";
static char path[256];

static void info(const char* p) { pesan = p; msgMs = 3000; }
static float batas(float v) { return v < 0 ? 0 : v > 100 ? 100 : v; }

static void simpan() {
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%f %f %f", lapar, haus, energi);
    for (int n : tas) fprintf(f, " %d", n);
    fclose(f);
}
static void muatData() {
    char pkg[128] = {0};
    FILE* f = fopen("/proc/self/cmdline", "r");
    if (f) { fread(pkg, 1, sizeof(pkg) - 1, f); fclose(f); }
    snprintf(path, sizeof(path), "/data/data/%s/files/vitals_agus.txt", pkg);
    if (!(f = fopen(path, "r"))) return;
    if (fscanf(f, "%f %f %f", &lapar, &haus, &energi) == 3)
        for (int& n : tas) if (fscanf(f, "%d", &n) != 1) n = 0;
    fclose(f);
}

// Toko terdekat (indeks) + jaraknya
static int terdekat(float& jarak) {
    const uint64_t in[] = { A(native("PLAYER_PED_ID")), F(0.0f), F(0.0f), F(0.0f) };
    uint64_t out[8] = {0};
    jarak = 1e9f;
    int hasil = 0;
    if (!g_call("GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", in, 4, out)) return 0;
    float p[3];
    for (int i = 0; i < 3; i++) memcpy(&p[i], &out[i], 4);
    for (int i = 0; i < 6; i++) {
        float x = TOKO[i][0] - p[0], y = TOKO[i][1] - p[1], z = TOKO[i][2] - p[2];
        float d = sqrtf(x * x + y * y + z * z);
        if (d < jarak) { jarak = d; hasil = i; }
    }
    return hasil;
}

static void beli(int i) {
    int me = native("PLAYER_PED_ID");
    int model = native("GET_ENTITY_MODEL", A(me));
    const char* nama[] = { "player_zero", "player_one", "player_two" };
    const char* stat[] = { "SP0_TOTAL_CASH", "SP1_TOTAL_CASH", "SP2_TOTAL_CASH" };
    for (int k = 0; k < 3; k++) {
        if (model != native("GET_HASH_KEY", S(nama[k]))) continue;
        int h = native("GET_HASH_KEY", S(stat[k]));
        static int uang;
        uang = 0;
        native("STAT_GET_INT", A(h), (uint64_t)(uintptr_t)&uang, A(-1));
        if (uang < ITEM[i].harga) { info("Uang tidak cukup"); return; }
        native("STAT_SET_INT", A(h), A(uang - ITEM[i].harga), A(1));
        tas[i]++; info("Dibeli, masuk tas"); simpan();
        return;
    }
    info("Pakai Michael, Franklin, atau Trevor buat belanja");
}

static void pakai(int i) {
    if (!tas[i]) { info("Barangnya habis"); return; }
    tas[i]--;
    lapar = batas(lapar + ITEM[i].lapar); haus = batas(haus + ITEM[i].haus); energi = batas(energi + ITEM[i].energi);
    info("Dipakai"); simpan();
}

static void pasangBlip() {
    for (int i = 0; i < 6; i++) {
        if (blip[i] && (native("DOES_BLIP_EXIST", A(blip[i])) & 0xff)) continue;
        blip[i] = native("ADD_BLIP_FOR_COORD", F(TOKO[i][0]), F(TOKO[i][1]), F(TOKO[i][2]));
        native("SET_BLIP_SPRITE", A(blip[i]), A(52));
        native("SET_BLIP_COLOUR", A(blip[i]), A(2));
        native("SET_BLIP_SCALE", A(blip[i]), F(0.9f));
    }
}

// true = laut; sungai, muara, sama danau = false (dikira-kira dari ketinggian + nama zona)
static bool diLaut() {
    const uint64_t in[] = { A(native("PLAYER_PED_ID")), F(0.0f), F(0.0f), F(0.0f) };
    uint64_t out[8] = {0}, nama[8] = {0};
    if (!g_call("GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", in, 4, out)) return false;
    float p[3];
    for (int i = 0; i < 3; i++) memcpy(&p[i], &out[i], 4);
    const uint64_t c[] = { F(p[0]), F(p[1]), F(p[2]) };
    if (p[2] > 3.0f || !g_call("GET_NAME_OF_ZONE", c, 3, nama) || !nama[0]) return false;
    const char* z = (const char*)(uintptr_t)nama[0];
    static const char* const LAUT[] = { "OCEANA", "BEACH", "DELBE", "PBLUFF" };
    for (const char* laut : LAUT)
        if (!strcmp(z, laut)) return true;
    return false;
}

static void bar(const char* label, float v, float y, int r, int g, int b) {
    rect(0.805f, y, 0.175f, 0.034f, 0, 0, 0, 170);
    tulis(label, 0.810f, y + 0.001f, 0.34f);
    rect(0.865f, y + 0.011f, 0.108f, 0.012f, 255, 255, 255, 50);
    bool gawat = v < 20;
    rect(0.865f, y + 0.011f, 0.108f * v / 100, 0.012f, gawat ? 230 : r, gawat ? 40 : g, gawat ? 40 : b, 255);
}

// ===== SENTUH =====
static float tx = 0, ty = 0;
static bool tap = false, tunda = false;
static int tesMs = 0;
static float axis(int c) {
    int r = native("GET_DISABLED_CONTROL_NORMAL", A(0), A(c));
    float f; memcpy(&f, &r, 4); return f;
}
static bool pencet(int c) {
    return (native("IS_CONTROL_JUST_PRESSED", A(0), A(c)) & 0xff) || (native("IS_DISABLED_CONTROL_JUST_PRESSED", A(0), A(c)) & 0xff);
}
// Ngikutin mod lama: kursor 239/240 dimatiin dulu, baru dibaca
static void bacaSentuh() {
    native("DISABLE_CONTROL_ACTION", A(0), A(237), A(1));
    native("DISABLE_CONTROL_ACTION", A(0), A(239), A(1));
    native("DISABLE_CONTROL_ACTION", A(0), A(240), A(1));
    tap = tunda;                       // dipakai 1 frame kemudian biar posisinya udah update
    tunda = pencet(237) || pencet(24);
    tx = axis(239); ty = axis(240);
    if (tap) tesMs = 2000;
}
static bool kena(float x, float y, float w, float h) { return tap && tx >= x && tx <= x + w && ty >= y && ty <= y + h; }

// Ikon digambar dari kotak: {item, x, y, w, h, r, g, b} dalam persen ukuran slot
struct K { int id, x, y, w, h, r, g, b; };
static const K IKON[] = {
 // burger
 {0,28,14,44,6,232,160,65},{0,20,20,60,8,232,160,65},{0,14,28,72,14,232,160,65},{0,32,19,6,4,255,235,180},{0,52,23,6,4,255,235,180},
 {0,10,42,80,8,95,195,70},{0,14,50,72,7,250,200,40},{0,12,57,76,14,120,62,35},{0,14,71,72,12,232,160,65},{0,22,83,56,5,190,125,50},
 // sandwich
 {1,30,18,40,10,240,215,150},{1,20,28,60,10,240,215,150},{1,12,38,76,10,240,215,150},{1,10,48,80,9,95,195,70},{1,14,57,72,9,235,85,90},
 {1,12,66,76,8,250,200,40},{1,12,74,76,10,225,190,120},
 // air mineral
 {2,42,6,16,9,35,90,200},{2,40,15,20,9,190,230,250},{2,34,24,32,66,120,200,245},{2,34,45,32,20,255,255,255},{2,38,51,24,7,40,120,220},{2,38,27,6,16,210,240,255},
 // soda
 {3,36,12,28,6,205,205,210},{3,32,18,36,70,215,35,45},{3,36,88,28,5,205,205,210},{3,32,44,36,12,255,255,255},{3,36,22,6,62,250,105,110},
 // kopi
 {4,42,8,6,16,235,235,235},{4,56,5,6,20,235,235,235},{4,66,44,16,30,245,245,245},{4,22,34,46,48,245,245,245},{4,26,34,38,9,115,72,40},{4,28,82,34,7,210,210,215},{4,14,89,62,5,230,230,235},
 // minuman energi
 {5,36,9,28,6,205,205,210},{5,32,15,36,74,35,35,45},{5,32,15,36,9,250,215,40},{5,50,32,12,20,250,215,40},{5,40,48,22,9,250,215,40},{5,40,55,12,22,250,215,40},
 // tas
 {6,38,6,24,18,225,125,55},{6,46,13,8,11,40,42,45},{6,6,48,14,34,100,62,42},{6,80,48,14,34,100,62,42},{6,16,24,68,66,135,92,46},
 {6,20,20,60,6,185,136,72},{6,16,26,68,30,185,136,72},{6,22,56,56,6,160,115,60},{6,24,29,30,6,222,190,135},
 {6,42,46,16,16,115,72,46},{6,38,57,24,16,232,182,65},{6,43,60,14,10,135,92,46},{6,44,62,12,20,115,72,46},
};
static void ikon(int id, float x, float y, float w, float h) {
    for (const K& k : IKON)   // garis tepi dulu
        if (k.id == id) rect(x + w * k.x / 100 - 0.0025f, y + h * k.y / 100 - 0.0045f, w * k.w / 100 + 0.005f, h * k.h / 100 + 0.009f, 30, 30, 34, 255);
    for (const K& k : IKON)
        if (k.id == id) rect(x + w * k.x / 100, y + h * k.y / 100, w * k.w / 100, h * k.h / 100, k.r, k.g, k.b, 255);
}

// Grid 4 x 3, slot kira-kira persegi di layar lebar
static const float GX = 0.06f, GY = 0.22f, SW = 0.075f, SH = 0.16f, DY = 0.72f;
static void slotPos(int i, float& x, float& y) { x = GX + (i % 4) * (SW + 0.005f); y = GY + (i / 4) * (SH + 0.008f); }

static void menu() {
    char teks[96];
    rect(0.05f, 0.11f, 0.335f, 0.82f, 20, 20, 25, 200);
    rect(GX, 0.205f, 0.315f, 0.006f, 70, 140, 220, 255);
    tulis(belanja ? "Minimarket" : "Inventaris", GX, 0.125f, 0.75f);
    for (int i = 0; i < 12; i++) {
        float x, y; slotPos(i, x, y);
        rect(x, y, SW, SH, i == sel ? 70 : 90, i == sel ? 140 : 90, i == sel ? 220 : 95, i == sel ? 220 : 150);
        rect(x, y, SW, 0.004f, 255, 255, 255, 90); rect(x, y + SH - 0.004f, SW, 0.004f, 255, 255, 255, 90);
        rect(x, y, 0.002f, SH, 255, 255, 255, 90); rect(x + SW - 0.002f, y, 0.002f, SH, 255, 255, 255, 90);
        if (i >= N) continue;
        ikon(i, x, y, SW, SH);
        snprintf(teks, sizeof(teks), "%d", tas[i]);
        tulis(teks, x + SW - 0.018f, y + SH - 0.045f, 0.38f);
    }
    rect(GX, DY, 0.315f, 0.10f, 50, 110, 200, 230);
    tulis(ITEM[sel].nama, GX + 0.008f, DY + 0.005f, 0.55f);
    snprintf(teks, sizeof(teks), "$%d   Lapar +%.0f  Haus +%.0f  Energi +%.0f", ITEM[sel].harga, ITEM[sel].lapar, ITEM[sel].haus, ITEM[sel].energi);
    tulis(teks, GX + 0.008f, DY + 0.055f, 0.34f);
    rect(GX, 0.835f, 0.155f, 0.07f, 0, 0, 0, 230);
    tulis(belanja ? "BELI" : "PAKAI", GX + 0.055f, 0.848f, 0.5f);
    rect(GX + 0.16f, 0.835f, 0.155f, 0.07f, 0, 0, 0, 230);
    tulis("TUTUP", GX + 0.212f, 0.848f, 0.5f);
}

EXPORT bool luvhub_plugin_init() {
    void* lib = dlopen("libshv_ext.so", RTLD_NOW);
    if (!lib) return false;
    g_call = (CallNative)dlsym(lib, "luvhub_call_native_name");
    muatData();
    last = msgMs = 0;
    buka = false;
    return g_call != nullptr;
}

EXPORT void luvhub_plugin_tick() {
    if (!g_call) return;
    int now = native("GET_GAME_TIMER");
    int dt = last ? now - last : 0;
    last = now;
    if (dt < 0 || dt > 250) dt = 0;
    int me = native("PLAYER_PED_ID");
    if (native("IS_PED_DEAD_OR_DYING", A(me), A(1)) & 0xff) { lapar = haus = energi = 100; buka = false; return; }

    float m = dt / 60000.0f;
    bool lari = (native("IS_PED_SPRINTING", A(me)) & 0xff) || (native("IS_PED_SWIMMING", A(me)) & 0xff);
    float kali = lari ? 2.0f : 1.0f;
    lapar = batas(lapar - TURUN_LAPAR * m * kali);
    haus = batas(haus - TURUN_HAUS * m * kali);
    energi = batas(energi - TURUN_ENERGI * m * kali);

    if (lapar <= 0 || haus <= 0) {
        dmgAcc += dt;
        if (dmgAcc >= 5000) { native("APPLY_DAMAGE_TO_PED", A(me), A(5), A(0)); dmgAcc = 0; }
    }
    saveAcc += dt;
    if (saveAcc > 30000) { simpan(); saveAcc = 0; }

    bar("Lapar", lapar, 0.235f, 240, 150, 40);
    bar("Haus", haus, 0.273f, 50, 160, 240);
    bar("Energi", energi, 0.311f, 90, 210, 90);

    static int blipMs = 0;
    if ((blipMs -= dt) <= 0) { pasangBlip(); blipMs = 3000; }

    float jarak;
    int t = terdekat(jarak);
    if (jarak < 60) native("DRAW_MARKER", A(1), F(TOKO[t][0]), F(TOKO[t][1]), F(TOKO[t][2] - 1.0f),
        F(0), F(0), F(0), F(0), F(0), F(0), F(1.2f), F(1.2f), F(0.6f), A(230), A(120), A(30), A(150),
        A(0), A(0), A(2), A(0), A(0), A(0), A(0));
    bool diToko = jarak < 3.0f;
    if (msgMs > 0) { msgMs -= dt; tulis(pesan, 0.27f, 0.17f, 0.45f); }

    bacaSentuh();
    if (tesMs > 0) {                   // info tes, buang kalo udah beres
        static char t[48];
        snprintf(t, sizeof(t), "tap x=%.2f y=%.2f", tx, ty);
        tesMs -= dt; tulis(t, 0.45f, 0.93f, 0.45f);
    }
    if (!buka && (native("IS_ENTITY_IN_WATER", A(me)) & 0xff)) {
        rect(0.44f, 0.70f, 0.12f, 0.07f, 30, 120, 210, 220);
        tulis("MINUM", 0.474f, 0.712f, 0.55f);
        if (kena(0.44f, 0.70f, 0.12f, 0.07f)) {
            if (diLaut()) { haus = batas(haus + 10); info("Minum air laut (Haus +10)"); }
            else info("Lu dodol atau gimana sih empruy, air danau diisep");
        }
    }
    if (!buka) {
        ikon(6, 0.905f, 0.355f, 0.065f, 0.13f);
        if (diToko) tulis("Ketuk tas buat belanja", 0.40f, 0.82f, 0.45f);
        if (kena(0.905f, 0.355f, 0.065f, 0.13f)) { buka = true; belanja = diToko; sel = 0; }
        return;
    }
    native("DISABLE_CONTROL_ACTION", A(0), A(24), A(1));
    for (int i = 0; i < N; i++) {
        float x, y; slotPos(i, x, y);
        if (kena(x, y, SW, SH)) sel = i;
    }
    if (kena(GX, 0.835f, 0.155f, 0.07f)) { if (belanja) beli(sel); else pakai(sel); }
    if (kena(GX + 0.16f, 0.835f, 0.155f, 0.07f)) buka = false;
    if (buka) menu();
}

EXPORT void luvhub_plugin_unload() {
    simpan();
    for (int& b : blip) {
        static int h;
        h = b;
        if (h) native("REMOVE_BLIP", (uint64_t)(uintptr_t)&h);
        b = 0;
    }
    g_call = nullptr;
}
