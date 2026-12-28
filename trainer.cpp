// Trainer ala Menyoo buat LuvHub. Cara panggil native ngikutin LSPatrol.
#include <string.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "daftar_ped.h"
#include <dlfcn.h>
#include <dirent.h>
#include <algorithm>
#include <math.h>
#include <SLES/OpenSLES.h>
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



// Kontrol: ganti senjata 2x = buka. Pas kebuka: analog = pilih, HP (27) = OK, ganti karakter (19) = tutup.
enum Hal { UTAMA, PLAYER, MOBIL, KATEGORI, PED, TELEPORT, SENJATA, CUACA, WAKTU, MODKEN, MISC, PLAYERS, SPOONER, SETELAN, PROP_GRUP, PROP_ITEM };
struct Tempat { const char* nama; float x, y, z; };
static const Tempat TEMPAT[] = { {"Rumah Michael",-802,175,72}, {"Bandara LS",-1037,-2737,20}, {"Sandy Shores",1747,3273,41}, {"Gunung Chiliad",450,5566,796} };
static const char* SENJATA_[] = { "WEAPON_PISTOL", "WEAPON_SMG", "WEAPON_ASSAULTRIFLE", "WEAPON_PUMPSHOTGUN", "WEAPON_RPG", "WEAPON_KNIFE", "WEAPON_COMBATPISTOL", "WEAPON_MICROSMG", "WEAPON_CARBINERIFLE", "WEAPON_SNIPERRIFLE", "WEAPON_MINIGUN", "WEAPON_GRENADE", "WEAPON_BAT" };
static const char* CUACA_[] = { "EXTRASUNNY", "CLEAR", "CLOUDS", "RAIN", "THUNDER", "FOGGY", "XMAS", "OVERCAST", "SMOG", "CLEARING", "BLIZZARD" };
static const int JAM[] = { 0, 3, 6, 9, 12, 15, 18, 21 };
static bool g_mele = false, g_boom = false, g_api = false, g_lari = false;
static bool g_lambat = false, g_bulan = false, g_malam = false, g_panas = false, g_jamStop = false, g_mobilKebal = false;
static bool g_noHud = false;
static int g_cam = 0;
static float g_pos[3], g_pitch = 0, g_yaw = 0;
static float MENU_X = 0.305f;  // titik tengah menu, ubah kalau masih ketutup tombol
static std::vector<std::string> g_mod;
static int g_terkunci = 0;  // jumlah dlc.rpf yang gak kebaca
static bool g_ammo = false, g_jump = false, g_noWanted = false, g_hilang = false;
static Hal hal = UTAMA;
static bool g_open = false, g_god = false;
static int sel = 0, last = 0, mauPed = 0, mauMobil = 0, tungguMs = 0;
static const char* kat = "";
static int mauObjek = 0;
static const char* OBJEK[] = { "prop_mp_ramp_01", "prop_mp_ramp_02", "prop_roadcone02a", "prop_barrier_work05", "prop_bench_01a", "prop_container_01a", "prop_beach_fire" };
static const char* MODEL_MOBIL[] = { "adder", "sultan", "banshee", "futo", "police", "bati", "zentorno", "t20", "elegy2", "dominator", "sanchez", "buzzard", "lazer", "rhino" };

static std::vector<std::string> g_prop;  // isi PropList.txt (cuma yang prop_)
static char g_huruf = 'a';
static std::string g_grup;

static std::string grup(const std::string& p) { return p.substr(5, p.find('_', 5) - 5); }

static void muatProp() {
    if (!g_prop.empty()) return;
    Dl_info info;
    if (!dladdr((void*)&muatProp, &info) || !info.dli_fname) return;
    std::string d = info.dli_fname;
    FILE* f = fopen((d.substr(0, d.find_last_of('/') + 1) + "PropList.txt").c_str(), "r");
    if (!f) return;
    char b[128];
    while (fgets(b, sizeof(b), f)) {
        b[strcspn(b, "\r\n ")] = 0;
        std::string n = b;
        for (char& c : n) if (c >= 'A' && c <= 'Z') c += 32;
        if (n.size() > 5 && n.compare(0, 5, "prop_") == 0) g_prop.push_back(n);
    }
    fclose(f);
    std::sort(g_prop.begin(), g_prop.end());
}

static std::vector<std::string> daftarProp(Hal h) {
    std::vector<std::string> v;
    for (const std::string& p : g_prop) {
        std::string x;
        if (h == SPOONER) x = std::string(1, p[5]);
        else if (h == PROP_GRUP) { if (p[5] != g_huruf) continue; x = grup(p); }
        else { if (grup(p) != g_grup) continue; x = p.substr(5); }
        if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(x);
    }
    return v;
}

static std::vector<std::string> isi() {
    if (hal == UTAMA) return {"Players", "Player Options", "Vehicle Options", "Teleport Options", "Weapon Options", "Weather Options", "Time Options", "Object Spooner", "Misc Options", "Settings"};
    if (hal == PLAYER) return {"< Kembali", g_god ? "God Mode: ON" : "God Mode: OFF", "Isi Darah", "Ganti Model", "Isi Armor"};
    std::vector<std::string> v = {"< Kembali"};
    if (hal == PLAYERS) v.push_back("Player 1 (lu)");
    else if (hal == SPOONER || hal == PROP_GRUP || hal == PROP_ITEM) {
        if (g_prop.empty()) { for (const char* o : OBJEK) v.push_back(o + 5); }
        else for (auto& x : daftarProp(hal)) v.push_back(x);
    }
    else if (hal == SETELAN) { v.push_back("Geser Menu Kiri"); v.push_back("Geser Menu Kanan"); v.push_back("Tutup Menu"); }
    else if (hal == TELEPORT) { for (const Tempat& t : TEMPAT) v.push_back(t.nama); v.push_back("Ke Waypoint"); }
    else if (hal == SENJATA) { v.push_back(g_mele ? "Explosive Melee: ON" : "Explosive Melee: OFF"); v.push_back(g_boom ? "Peluru Ledak: ON" : "Peluru Ledak: OFF"); v.push_back(g_api ? "Peluru Api: ON" : "Peluru Api: OFF"); v.push_back("Semua Senjata"); for (const char* w : SENJATA_) v.push_back(w + 7); }
    else if (hal == CUACA) { for (const char* c : CUACA_) v.push_back(c); }
    else if (hal == WAKTU) { for (int j : JAM) v.push_back("Jam " + std::to_string(j)); }
    else if (hal == MODKEN) { for (auto& m : g_mod) v.push_back(m); if (g_terkunci) v.push_back("Gak kebaca: " + std::to_string(g_terkunci) + " dlc"); }
    else if (hal == MISC) {
        v.push_back(g_ammo ? "Peluru Tak Habis: ON" : "Peluru Tak Habis: OFF");
        v.push_back(g_jump ? "Super Jump: ON" : "Super Jump: OFF");
        v.push_back(g_noWanted ? "Anti Buronan: ON" : "Anti Buronan: OFF");
        v.push_back(g_hilang ? "Tak Terlihat: ON" : "Tak Terlihat: OFF");
        v.push_back("Balikin Mobil");
        v.push_back("Ngebut!");
        v.push_back(g_lari ? "Lari Cepat: ON" : "Lari Cepat: OFF");
        auto t = [&](const char* n, bool on) { v.push_back(std::string(n) + (on ? ": ON" : ": OFF")); };
        t("Slow Motion", g_lambat); t("Gravitasi Bulan", g_bulan); t("Night Vision", g_malam);
        t("Thermal Vision", g_panas); t("Stop Waktu", g_jamStop); t("Mobil Kebal", g_mobilKebal);
        v.push_back("Free Camera"); t("Sembunyiin HUD", g_noHud);
    }
    else if (hal == MOBIL) { v.push_back("Benerin Mobil"); v.push_back("Mod Vehicles"); for (const char* m : MODEL_MOBIL) v.push_back(m); }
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



static void tambahMod(const std::string& nama) {
    if (std::find(g_mod.begin(), g_mod.end(), nama) != g_mod.end()) return;
    int h = native("GET_HASH_KEY", S(nama.c_str()));
    if (h && (native("IS_MODEL_IN_CDIMAGE", A(h)) & 0xff) && (native("IS_MODEL_A_VEHICLE", A(h)) & 0xff))
        g_mod.push_back(nama);
}

// Baca daftar nama di RPF7 (yang OPEN / gak dienkripsi). Nama file .yft = nama spawn
static bool bacaRpf(FILE* f, long awal, int dalam) {
    uint32_t h[4];
    if (fseek(f, awal, SEEK_SET) || fread(h, 4, 4, f) != 4 || h[0] != 0x52504637) return false;
    if (h[3] != 0x4E45504F && h[3] != 0) return false;
    uint32_t n = h[1], pjg = h[2] & 0x0FFFFFFF, geser = (h[2] >> 28) & 7;
    if (n > 100000 || pjg > 4000000) return false;
    std::vector<uint8_t> e((size_t)n * 16);
    std::vector<char> nm(pjg + 1, 0);
    if (fread(e.data(), 1, e.size(), f) != e.size() || fread(nm.data(), 1, pjg, f) != pjg) return false;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t* p = &e[(size_t)i * 16];
        uint32_t dua;
        memcpy(&dua, p + 4, 4);
        if (dua == 0x7FFFFF00) continue;  // folder
        uint32_t no = (uint32_t)(p[0] | p[1] << 8) << geser;
        if (no >= pjg) continue;
        std::string nama = &nm[no];
        for (char& c : nama) if (c >= 'A' && c <= 'Z') c += 32;
        size_t titik = nama.find_last_of('.');
        if (titik == std::string::npos) continue;
        std::string ext = nama.substr(titik), dasar = nama.substr(0, titik);
        if (ext == ".rpf" && dalam < 4) {
            long off = (long)((p[5] | p[6] << 8 | p[7] << 16) & 0x7FFFFF) * 512;
            bacaRpf(f, awal + off, dalam + 1);
        } else if (ext == ".yft") {
            if (dasar.size() > 3 && dasar.compare(dasar.size() - 3, 3, "_hi") == 0) dasar.resize(dasar.size() - 3);
            tambahMod(dasar);
        }
    }
    return true;
}

static std::string folderPlugin() {
    Dl_info info;
    if (!dladdr((void*)&folderPlugin, &info) || !info.dli_fname) return "";
    std::string d = info.dli_fname;
    return d.substr(0, d.find_last_of('/') + 1);
}

// Telusuri isi satu dlcpack: baca semua .rpf, plus .yft yang udah diekstrak
static void telusuri(const std::string& dir, int dalam) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    while (dirent* x = readdir(d)) {
        if (x->d_name[0] == '.') continue;
        std::string path = dir + "/" + x->d_name, nama = x->d_name;
        for (char& c : nama) if (c >= 'A' && c <= 'Z') c += 32;
        std::string ext = nama.size() > 4 ? nama.substr(nama.size() - 4) : "";
        if (ext == ".rpf") {
            if (FILE* f = fopen(path.c_str(), "rb")) {
                if (!bacaRpf(f, 0, 0)) g_terkunci++;
                fclose(f);
            }
        } else if (ext == ".yft") {
            std::string dasar = nama.substr(0, nama.size() - 4);
            if (dasar.size() > 3 && dasar.compare(dasar.size() - 3, 3, "_hi") == 0) dasar.resize(dasar.size() - 3);
            tambahMod(dasar);
        } else if (dalam < 5) telusuri(path, dalam + 1);
    }
    closedir(d);
}

// Default: lokasi mod di HP. Bisa diganti lewat lokasi_dlcpacks.txt
static void scanDlc() {
    std::string root = "/storage/emulated/0/Download/files/game/mods/update/android/dlcpacks";
    if (FILE* f = fopen((folderPlugin() + "lokasi_dlcpacks.txt").c_str(), "r")) {
        char b[512];
        if (fgets(b, sizeof(b), f)) { b[strcspn(b, "\r\n")] = 0; if (b[0]) root = b; }
        fclose(f);
    }
    telusuri(root, 0);
}

// Gabungan: hasil scan dlcpacks + daftar manual mod_kendaraan.txt
static void scanMod() {
    g_mod.clear();
    g_terkunci = 0;
    scanDlc();
    FILE* f = fopen((folderPlugin() + "mod_kendaraan.txt").c_str(), "r");
    if (!f) return;
    char baris[64];
    while (fgets(baris, sizeof(baris), f)) {
        baris[strcspn(baris, "\r\n ")] = 0;
        if (baris[0]) tambahMod(baris);
    }
    fclose(f);
}

static void beriSenjata(int me, const char* nama, bool pakai) {
    native("GIVE_WEAPON_TO_PED", A(me), A(native("GET_HASH_KEY", S(nama))), A(250), A(0), A(pakai));
}

// Dijatuhin dari atas pake parasut, jadi gak nembus tanah
static void keWaypoint(int me) {
    if (!(native("IS_WAYPOINT_ACTIVE") & 0xff)) return;
    const uint64_t in[] = { A(native("GET_FIRST_BLIP_INFO_ID", A(8))) };
    uint64_t out[8] = {0};
    if (!g_call("GET_BLIP_INFO_ID_COORD", in, 1, out)) return;
    float x, y;
    memcpy(&x, &out[0], 4);
    memcpy(&y, &out[1], 4);
    beriSenjata(me, "GADGET_PARACHUTE", false);
    native("SET_PED_COORDS_KEEP_VEHICLE", A(me), F(x), F(y), F(600.0f));
}

static float analog(int c);

static void vektor(const char* nama, int argumen, int jumlah, float* hasil) {
    const uint64_t in[] = { A(argumen) };
    uint64_t out[8] = {0};
    if (g_call(nama, in, jumlah, out))
        for (int i = 0; i < 3; i++) memcpy(&hasil[i], &out[i], 4);
}

static void mulaiCam() {
    float rot[3] = {0, 0, 0};
    vektor("GET_GAMEPLAY_CAM_COORD", 0, 0, g_pos);
    vektor("GET_GAMEPLAY_CAM_ROT", 2, 1, rot);
    g_pitch = rot[0];
    g_yaw = rot[2];
    g_cam = native("CREATE_CAM", S("DEFAULT_SCRIPTED_CAMERA"), A(1));
    if (!g_cam) return;
    native("RENDER_SCRIPT_CAMS", A(1), A(0), A(0), A(1), A(0));
    native("FREEZE_ENTITY_POSITION", A(native("PLAYER_PED_ID")), A(1));
    g_open = false;
}

static void stopCam() {
    if (!g_cam) return;
    native("RENDER_SCRIPT_CAMS", A(0), A(0), A(0), A(1), A(0));
    native("DESTROY_CAM", A(g_cam), A(0));
    native("CLEAR_FOCUS");
    native("FREEZE_ENTITY_POSITION", A(native("PLAYER_PED_ID")), A(0));
    g_cam = 0;
}

// Analog = maju/geser, usap layar = liat, lari = naik, lompat = turun
static void jalanCam(int dt) {
    for (int c : {19, 21, 22, 30, 31, 37}) native("DISABLE_CONTROL_ACTION", A(0), A(c), A(1));
    float t = dt / 1000.0f;
    g_yaw -= analog(1) * 3.0f;
    g_pitch = std::max(-89.0f, std::min(89.0f, g_pitch - analog(2) * 3.0f));
    float yaw = g_yaw * 0.0174533f, pitch = g_pitch * 0.0174533f;
    float maju = -analog(31) * 15.0f * t, geser = analog(30) * 15.0f * t;
    g_pos[0] += -sinf(yaw) * cosf(pitch) * maju + cosf(yaw) * geser;
    g_pos[1] += cosf(yaw) * cosf(pitch) * maju + sinf(yaw) * geser;
    g_pos[2] += sinf(pitch) * maju + (analog(21) - analog(22)) * 10.0f * t;
    native("SET_CAM_COORD", A(g_cam), F(g_pos[0]), F(g_pos[1]), F(g_pos[2]));
    native("SET_CAM_ROT", A(g_cam), F(g_pitch), F(0.0f), F(g_yaw), A(2));
    native("SET_FOCUS_POS_AND_VEL", F(g_pos[0]), F(g_pos[1]), F(g_pos[2]), F(0.0f), F(0.0f), F(0.0f));
}

static void ok() {
    std::vector<std::string> v = isi();
    int me = native("PLAYER_PED_ID");
    if (hal == UTAMA) {
        const Hal tujuan[] = { PLAYERS, PLAYER, MOBIL, TELEPORT, SENJATA, CUACA, WAKTU, SPOONER, MISC, SETELAN };
        if (tujuan[sel] == SPOONER) muatProp();
        pindah(tujuan[sel]);
        return;
    }
    if (sel == 0) { pindah(hal == PED ? KATEGORI : hal == KATEGORI ? PLAYER : hal == MODKEN ? MOBIL : hal == PROP_ITEM ? PROP_GRUP : hal == PROP_GRUP ? SPOONER : UTAMA); return; }
    if (hal == PLAYERS) pindah(PLAYER);
    else if (hal == SPOONER || hal == PROP_GRUP || hal == PROP_ITEM) {
        if (g_prop.empty()) minta(mauObjek, OBJEK[sel - 1]);
        else if (hal == SPOONER) { g_huruf = v[sel][0]; pindah(PROP_GRUP); }
        else if (hal == PROP_GRUP) { g_grup = v[sel]; pindah(PROP_ITEM); }
        else minta(mauObjek, ("prop_" + v[sel]).c_str());
    }
    else if (hal == SETELAN) {
        if (sel == 1) MENU_X = std::max(0.12f, MENU_X - 0.05f);
        else if (sel == 2) MENU_X = std::min(0.88f, MENU_X + 0.05f);
        else g_open = false;
    } else if (hal == MODKEN) { if (sel <= (int)g_mod.size()) minta(mauMobil, g_mod[sel - 1].c_str()); }
    else if (hal == MISC) {
        int car = (native("IS_PED_IN_ANY_VEHICLE", A(me), A(0)) & 0xff) ? native("GET_VEHICLE_PED_IS_IN", A(me), A(0)) : 0;
        if (sel == 1) { g_ammo = !g_ammo; native("SET_PED_INFINITE_AMMO_CLIP", A(me), A(g_ammo)); }
        else if (sel == 2) g_jump = !g_jump;
        else if (sel == 3) g_noWanted = !g_noWanted;
        else if (sel == 4) { g_hilang = !g_hilang; native("SET_ENTITY_VISIBLE", A(me), A(!g_hilang), A(0)); }
        else if (sel == 5 && car) native("SET_VEHICLE_ON_GROUND_PROPERLY", A(car));
        else if (sel == 6 && car) native("SET_VEHICLE_FORWARD_SPEED", A(car), F(60.0f));
        else if (sel == 7) { g_lari = !g_lari; native("SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER", A(native("PLAYER_ID")), F(g_lari ? 1.49f : 1.0f)); }
        else if (sel == 8) { g_lambat = !g_lambat; native("SET_TIME_SCALE", F(g_lambat ? 0.4f : 1.0f)); }
        else if (sel == 9) { g_bulan = !g_bulan; native("SET_GRAVITY_LEVEL", A(g_bulan ? 2 : 0)); }
        else if (sel == 10) { g_malam = !g_malam; native("SET_NIGHTVISION", A(g_malam)); }
        else if (sel == 11) { g_panas = !g_panas; native("SET_SEETHROUGH", A(g_panas)); }
        else if (sel == 12) { g_jamStop = !g_jamStop; native("PAUSE_CLOCK", A(g_jamStop)); }
        else if (sel == 13) { g_mobilKebal = !g_mobilKebal; if (car) native("SET_ENTITY_INVINCIBLE", A(car), A(g_mobilKebal)); }
        else if (sel == 14) mulaiCam();
        else if (sel == 15) g_noHud = !g_noHud;
    } else if (hal == TELEPORT) {
        if (sel <= (int)(sizeof(TEMPAT) / sizeof(TEMPAT[0]))) {
            const Tempat& t = TEMPAT[sel - 1];
            native("SET_PED_COORDS_KEEP_VEHICLE", A(me), F(t.x), F(t.y), F(t.z));
        } else keWaypoint(me);
    } else if (hal == SENJATA) {
        if (sel == 1) g_mele = !g_mele;
        else if (sel == 2) g_boom = !g_boom;
        else if (sel == 3) g_api = !g_api;
        else if (sel == 4) for (const char* w : SENJATA_) beriSenjata(me, w, false);
        else beriSenjata(me, SENJATA_[sel - 5], true);
    } else if (hal == CUACA) native("SET_WEATHER_TYPE_NOW_PERSIST", S(CUACA_[sel - 1]));
    else if (hal == WAKTU) native("SET_CLOCK_TIME", A(JAM[sel - 1]), A(0), A(0));
    else if (hal == PLAYER) {
        if (sel == 1) { g_god = !g_god; native("SET_ENTITY_INVINCIBLE", A(me), A(g_god)); }
        else if (sel == 2) native("SET_ENTITY_HEALTH", A(me), A(native("GET_ENTITY_MAX_HEALTH", A(me))), A(0));
        else if (sel == 3) pindah(KATEGORI);
        else native("SET_PED_ARMOUR", A(me), A(100));
    } else if (hal == MOBIL) {
        if (sel == 2) { scanMod(); pindah(MODKEN); }
        else if (sel > 2) minta(mauMobil, MODEL_MOBIL[sel - 3]);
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
    int* slot = mauPed ? &mauPed : mauMobil ? &mauMobil : mauObjek ? &mauObjek : nullptr;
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
            if (slot == &mauObjek) {
                int obj = native("CREATE_OBJECT", A(model), F(at[0]), F(at[1]), F(at[2]), A(0), A(0), A(0));
                if (obj) native("PLACE_OBJECT_ON_GROUND_PROPERLY", A(obj));
            } else {
            int veh = native("CREATE_VEHICLE", A(model), F(at[0]), F(at[1]), F(at[2]), F(h), A(0), A(0));
            if (veh) native("SET_VEHICLE_ON_GROUND_PROPERLY", A(veh));
            }
        }
    }
    native("SET_MODEL_AS_NO_LONGER_NEEDED", A(model));
    *slot = 0;
}

static void kotak(float y, float h, int r, int g, int b, int a) {  // y = tepi atas
    native("DRAW_RECT", F(MENU_X), F(y + h / 2), F(0.23f), F(h), A(r), A(g), A(b), A(a));
}

static void tulis(const char* s, float x, float y, float skala, int font) {
    native("SET_TEXT_FONT", A(font));
    native("SET_TEXT_SCALE", F(0.0f), F(skala));
    native("SET_TEXT_COLOUR", A(255), A(255), A(255), A(255));
    native("BEGIN_TEXT_COMMAND_DISPLAY_TEXT", S("STRING"));
    native("ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME", S(s));
    native("END_TEXT_COMMAND_DISPLAY_TEXT", F(x), F(y), A(0));
}

// Gaya Menyoo: header biru, logo gede, baris terpilih oranye, footer biru + nomor
static void gambar() {
    std::vector<std::string> v = isi();
    int n = (int)v.size(), awal = sel / 10 * 10;
    float y = 0.08f, kiri = MENU_X - 0.108f;
    kotak(y, 0.11f, 70, 190, 215, 255);
    kotak(y + 0.070f, 0.040f, 255, 255, 255, 25);
    kotak(y + 0.092f, 0.018f, 255, 255, 255, 45);
    kotak(y + 0.106f, 0.004f, 255, 255, 255, 110);
    tulis("menyoo", MENU_X - 0.055f, y + 0.018f, 1.1f, 7);
    y += 0.11f;
    for (int i = awal; i < n && i < awal + 10; i++, y += 0.042f) {
        if (i == sel) kotak(y, 0.042f, 230, 70, 20, 255);
        else kotak(y, 0.042f, 0, 0, 0, 160);
        std::string baris = v[i];
        bool sub = hal == UTAMA || hal == KATEGORI || (hal == MOBIL && i == 2) || (hal == PLAYER && i == 3);
        if (sub) baris += i == sel ? " >" : " ~b~>";
        tulis(baris.c_str(), kiri, y + 0.003f, 0.50f, 4);
    }
    kotak(y, 0.004f, 255, 255, 255, 255);
    y += 0.004f;
    kotak(y, 0.04f, 70, 190, 215, 255);
    std::string nomor = std::to_string(sel + 1) + " / " + std::to_string(n);
    tulis(nomor.c_str(), MENU_X + 0.07f, y + 0.006f, 0.35f, 0);
}

// Nilai analog -1..1. Sumbu 31: minus = atas, plus = bawah
static float analog(int c) {
    const uint64_t in[] = { A(0), A(c) };
    uint64_t out[8] = {0};
    if (!g_call("GET_DISABLED_CONTROL_NORMAL", in, 2, out)) return 0;
    float v;
    memcpy(&v, &out[0], 4);
    return v;
}
static int g_arah = 0, g_ulang = 0;

static bool tekan(int c) { return native("IS_DISABLED_CONTROL_JUST_PRESSED", A(0), A(c)) & 0xff; }

// Suara pas pertama kali buka menu. OpenSL dimuat lewat dlopen, jadi gak perlu flag link
static SLObjectItf g_sl = nullptr, g_mix = nullptr, g_player = nullptr;
static bool g_sudahBunyi = false;

static void bunyi() {
    if (g_sudahBunyi) return;
    g_sudahBunyi = true;
    void* lib = dlopen("libOpenSLES.so", RTLD_NOW);
    if (!lib) return;
    typedef SLresult (*Buat)(SLObjectItf*, SLuint32, const SLEngineOption*, SLuint32, const SLInterfaceID*, const SLboolean*);
    Buat buat = (Buat)dlsym(lib, "slCreateEngine");
    SLInterfaceID* idEngine = (SLInterfaceID*)dlsym(lib, "SL_IID_ENGINE");
    SLInterfaceID* idPlay = (SLInterfaceID*)dlsym(lib, "SL_IID_PLAY");
    if (!buat || !idEngine || !idPlay || buat(&g_sl, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return;
    SLEngineItf engine;
    if ((*g_sl)->Realize(g_sl, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
        (*g_sl)->GetInterface(g_sl, *idEngine, &engine) != SL_RESULT_SUCCESS) return;
    if ((*engine)->CreateOutputMix(engine, &g_mix, 0, nullptr, nullptr) != SL_RESULT_SUCCESS ||
        (*g_mix)->Realize(g_mix, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;
    static std::string uri;
    uri = "file://" + folderPlugin() + "gta-5-notification.mp3";
    SLDataLocator_URI lokasi = { SL_DATALOCATOR_URI, (SLchar*)uri.c_str() };
    SLDataFormat_MIME format = { SL_DATAFORMAT_MIME, nullptr, SL_CONTAINERTYPE_UNSPECIFIED };
    SLDataSource sumber = { &lokasi, &format };
    SLDataLocator_OutputMix keluar = { SL_DATALOCATOR_OUTPUTMIX, g_mix };
    SLDataSink tujuan = { &keluar, nullptr };
    SLPlayItf play;
    if ((*engine)->CreateAudioPlayer(engine, &g_player, &sumber, &tujuan, 0, nullptr, nullptr) != SL_RESULT_SUCCESS ||
        (*g_player)->Realize(g_player, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
        (*g_player)->GetInterface(g_player, *idPlay, &play) != SL_RESULT_SUCCESS) return;
    (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
}

static void matikanSuara() {
    for (SLObjectItf* o : { &g_player, &g_mix, &g_sl })
        if (*o) { (**o)->Destroy(*o); *o = nullptr; }
    g_sudahBunyi = false;
}

EXPORT bool luvhub_plugin_init() {
    void* lib = dlopen("libshv_ext.so", RTLD_NOW);
    if (!lib) return false;
    g_call = (CallNative)dlsym(lib, "luvhub_call_native_name");
    pindah(UTAMA);
    g_open = g_god = false;
    last = mauPed = mauMobil = mauObjek = 0;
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

    if (g_mele) native("SET_EXPLOSIVE_MELEE_THIS_FRAME", A(native("PLAYER_ID")));
    if (g_boom) native("SET_EXPLOSIVE_AMMO_THIS_FRAME", A(native("PLAYER_ID")));
    if (g_api) native("SET_FIRE_AMMO_THIS_FRAME", A(native("PLAYER_ID")));

    if (g_noHud || g_cam) native("HIDE_HUD_AND_RADAR_THIS_FRAME");
    if (g_cam) {
        jalanCam(dt);
        if (tekan(37) || tekan(19)) stopCam();  // ganti senjata / beralih karakter = balik normal
        return;
    }

    if (!g_open) {
        // Ketuk tombol ganti senjata (37) 2x dalam 0,6 detik = buka
        static int ketukan = 0;
        if (tekan(37) || (native("IS_CONTROL_JUST_PRESSED", A(0), A(37)) & 0xff)) {
            if (ketukan && now - ketukan < 600) { ketukan = 0; g_open = true; pindah(UTAMA); bunyi(); }
            else ketukan = now;
        }
        return;
    }

    for (int c : {0, 19, 27, 30, 31, 37}) native("DISABLE_CONTROL_ACTION", A(0), A(c), A(1));
    if (tekan(19)) { g_open = false; return; }  // beralih karakter = tutup
    int n = (int)isi().size();
    float y = analog(31);
    int arah = y < -0.5f ? -1 : y > 0.5f ? 1 : 0;
    g_ulang -= dt;
    // Sekali dorong = 1 langkah, ditahan = jalan terus
    if (arah && (arah != g_arah || g_ulang <= 0)) {
        sel = (sel + n + arah) % n;
        g_ulang = arah != g_arah ? 400 : 150;
    }
    g_arah = arah;
    if (tekan(27)) ok();
    if (!g_open) return;

    gambar();
}

EXPORT void luvhub_plugin_unload() {
    if (g_god) native("SET_ENTITY_INVINCIBLE", A(native("PLAYER_PED_ID")), A(0));
    native("SET_TIME_SCALE", F(1.0f));
    native("SET_GRAVITY_LEVEL", A(0));
    native("SET_NIGHTVISION", A(0));
    native("SET_SEETHROUGH", A(0));
    native("PAUSE_CLOCK", A(0));
    stopCam();
    matikanSuara();
    g_call = nullptr;
}
