// Zombie Shooter 3D - behind-the-soldier street shooter (C++17 + raylib + OpenGL)
#include "render3d.h"
#include <ctime>
#ifdef __ANDROID__
#include <android_native_app_glue.h>
#include <cstdlib>
#include <unistd.h>
extern "C" struct android_app* GetAndroidApp(void);
static const bool ON_PHONE = true;
#else
static const bool ON_PHONE = false;
#endif

static float plz = 4.2f; // how far down the street the soldier stands; on an upright screen the player can walk it back and forth
static const float WALK_BACK = 2.45f, WALK_START = 2.6f, WALK_FRONT = 5.6f;
static float stepDir = 0, stepLeft = 0; // a short tap on the up or down arrow is still a full step
static float VW = 1280, VH = 720; // the drawing area: 1280 x 720, or 720 wide and higher when a phone is held upright
static bool tall = false, portrait = ON_PHONE; // upright picture now / upright chosen by the player
static float rnd(float a, float b) { return a + (b - a) * GetRandomValue(0, 100000) / 100000.0f; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float ease(float a, float b, float k, float dt) { return a + (b - a) * (1 - expf(-k * dt)); }
static float angDiff(float a, float b) { float d = fmodf(a - b, 2 * PI); if (d > PI) d -= 2 * PI; if (d < -PI) d += 2 * PI; return d; }
static Color pm(Color c, float a) { a = clampf(a, 0, 1) * c.a / 255.0f; return { (unsigned char)(c.r * a), (unsigned char)(c.g * a), (unsigned char)(c.b * a), (unsigned char)(255 * a) }; }
static float frac(float x) { return x - floorf(x); }
static float sstep(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static float ox = 0; // extra view on each side for screens wider than 16:9
static float viewL() { return -ox; }
static float viewR() { return VW + ox; }
static void fullRect(Color c) { DrawRectangle((int)viewL() - 1, 0, (int)(VW + 2 * ox) + 2, (int)VH, c); }
static Vector2 project(V3 p) { V3 d = p - view.eye; float z = std::max(.05f, dot3(d, view.fwd)); return { VW / 2 + dot3(d, view.right) / z / view.tanY * VH / 2, VH / 2 - dot3(d, view.up) / z / view.tanY * VH / 2 }; }
static Vector2 project(float x, float y, float dist) { return project(W3(x, y, dist)); }
static V3 rayOf(Vector2 s) { return norm3(view.fwd + view.right * ((s.x - VW / 2) / (VH / 2) * view.tanY) + view.up * ((VH / 2 - s.y) / (VH / 2) * view.tanY)); }
static std::string dataDir;
static std::string path(const char* f) { return dataDir + f; }

// ---------- assets ----------
struct Voice { std::vector<Sound> s; int n = 0; };
static Texture2D texMuzzle[3], texSplat[4], texShadow, texDot, texPaper, texScorch, fxFlame, fxBoom[2], fxSmoke;
static const int SKINS = 8; // 0 nurse 1 doctor 2 builder 3 firefighter 4 hoodie 5 woman 6 businessman 7 jeans
static Model3 mZ[SKINS], mSoldier, mRifle, mShotgun, mMed, mAmmo, mNade, mCasing, mShell, mJet, mMeat, mStone; static Texture2D texJetShade; static Sound sJet;
static Font fTitle, fUI;
static Voice vRifle[3], vShotgun, vBoom, vHit, vHead, vEmpty, vStep, vHurt, vPick, vWave, vReload, vSwap;
static std::vector<Sound> groans; static Music music; static bool muted = false;

static Texture2D loadPremul(const char* f, bool lum = false) {
    Image i = LoadImage(path(f).c_str()); ImageFormat(&i, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (lum) { Color* p = (Color*)i.data; for (int n = 0; n < i.width * i.height; n++) { int v = std::max({ p[n].r, p[n].g, p[n].b }) * p[n].a / 255; p[n] = { 255, 255, 255, (unsigned char)v }; } } // white-on-black art: brightness is opacity
    ImageAlphaPremultiply(&i);
    Texture2D t = LoadTextureFromImage(i); UnloadImage(i); GenTextureMipmaps(&t); SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR); return t;
}
static Voice loadVoice(const char* f, int n, float vol) {
    Voice v; Sound s = LoadSound(path(f).c_str()); v.s.push_back(s); for (int i = 1; i < n; i++) v.s.push_back(LoadSoundAlias(s));
    for (auto& x : v.s) SetSoundVolume(x, vol); return v;
}
static void play(Voice& v, float pitch = 1, float vol = -1) {
    Sound& s = v.s[v.n++ % v.s.size()]; SetSoundPitch(s, pitch * rnd(.96f, 1.04f)); if (vol >= 0) SetSoundVolume(s, vol); PlaySound(s);
}
static void groan(float vol) {
    Sound& s = groans[GetRandomValue(0, (int)groans.size() - 1)]; if (IsSoundPlaying(s)) return;
    SetSoundPitch(s, rnd(.65f, 1.0f)); SetSoundVolume(s, vol); PlaySound(s);
}
static Texture2D makeSplat(int seed) { // procedural blood splat
    SetRandomSeed(seed); const int S = 128; std::vector<float> a(S * S, 0);
    auto blob = [&](float cx, float cy, float r) { for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float d = hypotf(x - cx, y - cy); a[y * S + x] = std::max(a[y * S + x], clampf((r - d) / 2.5f, 0, 1)); } };
    blob(64, 64, rnd(17, 24)); for (int i = 0; i < 26; i++) { float an = rnd(0, 6.283f), d = rnd(14, 54); blob(64 + cosf(an) * d, 64 + sinf(an) * d, rnd(1.5f, 13) * (1 - d / 75)); }
    Image im = GenImageColor(S, S, BLANK); Color* p = (Color*)im.data; for (int i = 0; i < S * S; i++) { unsigned char v = (unsigned char)(a[i] * 255); p[i] = { v, v, v, v }; }
    Texture2D t = LoadTextureFromImage(im); UnloadImage(im); GenTextureMipmaps(&t); SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR); return t;
}
static Texture2D makeShadow() {
    Image im = GenImageColor(64, 64, BLANK); Color* p = (Color*)im.data;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float d = hypotf(x - 31.5f, y - 31.5f) / 31.5f; float v = clampf(1 - d, 0, 1); v = v * v * (3 - 2 * v); p[y * 64 + x] = { 0, 0, 0, (unsigned char)(v * 255) }; }
    Texture2D t = LoadTextureFromImage(im); UnloadImage(im); SetTextureFilter(t, TEXTURE_FILTER_BILINEAR); return t;
}

// ---------- game state ----------
enum Kind { WALKER, RUNNER, BRUTE, BOSS };
struct Anim { const Clip* c = nullptr; const Clip* pc = nullptr; float t = 0, pt = 0, k = 1, dur = .2f; void go(const char* n, float d = .2f, float at = 0) { const Clip* x = &clips[n]; if (x == c) return; pc = c; pt = t; c = x; t = at; k = pc ? 0.f : 1.f; dur = d; } void step(float dt, float rate = 1) { t += dt * rate; pt += dt * .5f; k = std::min(1.f, k + dt / dur); } void pose(Pose& p) const { sample(*c, t, p); if (k < 1 && pc) { Pose q; sample(*pc, pt, q); mixPose(p, q, 1 - k * k * (3 - 2 * k)); } } };
struct Zombie { Kind kind; int skin; float x, z, hp, maxhp, speed, scale, side; float flash = 0, stun = 0, atk = -1, dead = -1, age = 0, yaw = 0, vx = 0, vz = 0, y = 0, vy = 0, burn = 0, down = -1, near_ = 0, seed = 0; bool hitDone = false, pooled = false; Anim an; const char* walk = "zwalk"; V3 lean{}, leanV{}; Body b; Vector4 w[8] = {}; int nw = 0; float crawl = -1, cph = 0, trail = 0, bestZ = 99, stuck = 0, rise = 0; V3 hand[2]{}, lift[2]{}, leg[4]{}, legP[4]{}; bool grip[2] = {}, legOn = false, thud = false; bool bodyHit = false; unsigned gone = 0; bool gibbed = false; Qt from[NB]; V3 hip0{}; }; // crawl: seconds since the legs gave way
struct Part { int type; V3 p, v; float life, max, size, rot, vr; V3 c; float a; }; // 0 blood 1 smoke 2 spark 3 mist 4 casing 5 dust 6 ember 7 paper 8 meat 9 stone
struct Decal { float x, z, sx, sz, rot, a, wet; int t; V3 c; float grow = 1, age = 0; };
struct Item { int type; float x, z, life; };        // 0 health 1 shells 2 grenade
struct Nade { V3 p, v; float t; Qt q; };
struct Pop { Vector2 p; std::string s; float t; Color c; float size; };
struct Boom { V3 p; float t, s; int k; float rot; };
struct Tracer { V3 a, b; float t; };
struct Prop { const Model3* m; V3 p; Qt q; float s; bool dyn; int kind; float hp; V3 v{}, w{}; bool sleep = true; float fuse = -1; V3 p0{}; Qt q0{}; V3 tint{ 1, 1, 1 }; bool gone = false; }; // kind 1: red fuel drum, 2: burning drum
struct Cap { V3 l; Qt q; float r; }; struct Touch { V3 l; float r; };
struct Gib { int skin; Kind kind; unsigned segs, mask; V3 p, v{}, w{}; Qt q{ 0, 0, 0, 1 }; V3 h0[NB]; Qt R0[NB]; Body b; Vector4 wd[8] = {}; Cap caps[6]; int nc = 0; Touch tp[12]; int nt = 0; float I = .02f, age = 0, still = 0, drip = 0, hit = 0, burn = 0, smear = 0; bool rest = false; }; // a piece of a body
struct Obst { float x, z, hw, hd; const Prop* pr; };
enum State { MENU, PLAY, PAUSE, OVER };

static State state = MENU;
static std::vector<Zombie> zs; static std::vector<Part> parts; static std::vector<Decal> decals; static std::vector<Item> items; static std::vector<Nade> nades; static std::vector<Pop> pops; static std::vector<Boom> booms; static std::vector<Tracer> tracers; static std::vector<Prop> props; static std::vector<Gib> gibs; static int blownUp = 0, limbsOff = 0;
static std::map<std::string, Model3> propModels;
static float px, hp, fireT, reloadT, dashT, dashCd, dashDir, recoil, flashT, shake, hurtT, deadT, stepT, time_, waveT, spawnT, comboT, bannerT, fade, groanT, pvx, pvz, camX, camYaw, camPitch, kick, aimYaw = PI, aimPitch, moveAmt, legYaw = PI, bobT;
static int mag, shells, shotMag, weapon, nadesLeft, wave, toSpawn, score, best, combo, kills, headshots, level, pdir, muzzleTex, shotsFired, shotsHit;
static bool waveActive, bossPending; static std::string banner, bannerSub; static Anim pAn; static Body pB; static V3 gunPos, gunDir{ 0, 0, -1 }, muzzleW, aimPoint; static Qt gunRot{ 0, 0, 0, 1 };
static bool demo = false, demoIdle = false, touch = ON_PHONE, autoFire = true; static Vector2 aim;

static float roadHalf() { return 2.6f; }
static void addShake(float s) { shake = std::max(shake, s); }
static void pop(Vector2 p, std::string s, Color c, float size = 26) { pops.push_back({ p, std::move(s), 0, c, size }); }
static void showBanner(std::string a, std::string b, float t = 2.6f) { banner = std::move(a); bannerSub = std::move(b); bannerT = t; }
static std::string turnPath() { return ON_PHONE ? "screen.txt" : std::string(GetApplicationDirectory()) + "screen.txt"; } // GameActivity.java reads this file when the app starts
static const char* turnName() { return portrait ? "SCREEN: PORTRAIT" : "SCREEN: LANDSCAPE"; }
#ifdef __ANDROID__
extern "C" void AndroidFitWindow(void); // added to raylib by build3d.sh
static void turnActivity(bool up) { ANativeActivity* a = GetAndroidApp()->activity; JNIEnv* e = nullptr; if (a->vm->AttachCurrentThread(&e, nullptr) != JNI_OK) return; jclass c = e->GetObjectClass(a->clazz); jmethodID m = e->GetMethodID(c, "turn", "(Z)V"); if (m) e->CallVoidMethod(a->clazz, m, (jboolean)up); if (e->ExceptionCheck()) e->ExceptionClear(); e->DeleteLocalRef(c); a->vm->DetachCurrentThread(); }
#endif
static void turnScreen() {
    portrait = !portrait;
#ifdef __ANDROID__
    if (FILE* f = fopen(turnPath().c_str(), "w")) { fputc(portrait ? '1' : '0', f); fclose(f); } turnActivity(portrait);
#endif
}
static std::string savePath() { return ON_PHONE ? "highscore3d.txt" : std::string(GetApplicationDirectory()) + "highscore3d.txt"; }
static void loadBest() { best = 0; if (FILE* f = fopen(savePath().c_str(), "r")) { if (fscanf(f, "%d", &best) != 1) best = 0; fclose(f); } }
static void saveBest() { if (score > best && !demo) { best = score; if (FILE* f = fopen(savePath().c_str(), "w")) { fprintf(f, "%d\n", best); fclose(f); } } }


static void addProp(const char* n, float x, float z, float rot, int kind = 0, bool dyn = false, bool lying = false, float s = 1, float y = 0) {
    if (!propModels.count(n)) propModels[n] = loadModel3((std::string(n) + ".m3d").c_str()); const Model3* m = &propModels[n]; Prop p{ m, W3(x, y, z), rotY(-rot * DEG2RAD), s, dyn, kind, kind == 1 ? 90.f : 1e9f }; p.p.y += m->hi.y * s * .5f; if (lying) { p.q = mulq(p.q, rotZ(PI / 2)); p.p.y = y + (m->hi.x - m->lo.x) * s * .5f; } p.p0 = p.p; p.q0 = p.q; props.push_back(p);
}
static void buildStreet() {
    props.clear(); addProp("concrete_road_barrier", -3.75f, 9, 78); addProp("concrete_road_barrier", -3.6f, 11.4f, 95); addProp("concrete_road_barrier", 3.5f, 14.4f, 100); addProp("concrete_road_barrier", -1.5f, 13.6f, 14); addProp("concrete_road_barrier", 1.55f, 11.2f, -11); addProp("concrete_road_barrier", -3.0f, 24, 4); addProp("concrete_road_barrier", .3f, 25, -8); addProp("concrete_road_barrier", 3.4f, 24.4f, 10);
    addProp("covered_car", 4.9f, 19, 28); addProp("barrel_03", -2.85f, 7.3f, 20, 2); addProp("Barrel_01", 2.55f, 9.5f, 40, 1, true); addProp("Barrel_01", -2.35f, 12.4f, 200, 1, true); addProp("Barrel_01", .5f, 17.4f, 100, 1, true); addProp("Barrel_02", 3.75f, 8.7f, 25, 0, true, true); addProp("Barrel_02", -3.2f, 8.0f, 80, 0, true);
    addProp("trashbag", 3.5f, 7.4f, 20, 0, true, false, 1.2f); addProp("trashbag", 4.1f, 7.0f, 120, 0, true, false, 1.1f); addProp("trashbag", 4.0f, 7.8f, 220, 0, true, false, 1.3f); addProp("trashbag", -4.0f, 14.2f, 50, 0, true, false, 1.3f); addProp("trashbag", -3.6f, 14.9f, 150, 0, true, false, 1.1f); addProp("old_tyre", 2.95f, 8.1f, 30, 0, true); addProp("old_tyre", -3.3f, 17, 80, 0, true); addProp("metal_trash_can", 4.4f, 10.4f, 25); addProp("wooden_crate_02", -3.75f, 16.6f, 30); addProp("wooden_military_crate", -3.3f, 10.2f, 80); addProp("wooden_military_crate", 5.1f, 9.4f, 65); addProp("wooden_military_crate", 5.1f, 9.42f, 50, 0, false, false, .8f, .47f); addProp("metal_jerrycan_green", 4.45f, 9.0f, 30, 0, true); addProp("ammo_box", 4.7f, 8.7f, 60);
}
static bool isLoose(const Prop& p) { return p.dyn && !p.gone; }
static Obst obstOf(const Prop& p) { V3 e = (p.m->hi - p.m->lo) * (p.s * .5f), a = rotq(p.q, { e.x, 0, 0 }), b = rotq(p.q, { 0, e.y, 0 }), c = rotq(p.q, { 0, 0, e.z }); return { p.p.x, -p.p.z, fabsf(a.x) + fabsf(b.x) + fabsf(c.x), fabsf(a.z) + fabsf(b.z) + fabsf(c.z), &p }; }

static void startWave(int w) {
    wave = w; level = 0; if (w > 1 && (w - 1) % 3 == 0) for (auto& p : props) if (p.gone) { p.gone = false; p.p = p.p0; p.q = p.q0; p.v = p.w = {}; p.sleep = true; p.hp = 90; p.fuse = -1; } // new fuel drums every third wave
    toSpawn = std::min(50, 5 + w * 3); bossPending = w % 3 == 0; waveActive = true; spawnT = 1.2f; nadesLeft = std::min(5, nadesLeft + 1);
    showBanner("WAVE " + std::to_string(w), bossPending ? "Something big is coming..." : w == 1 ? "They are coming down the road" : w == 2 ? "Shoot the red drums!" : "Aim for the head"); play(vWave);
}
static float gust = 0; // wind behind the jet
struct Puff { V3 p; float t; };
static struct { bool on = false, dust = false; int way = 0; float t = 0, side = 1, next = 14, tick = 0; V3 p{}, f{}; Qt q{ 0, 0, 0, 1 }; std::vector<Puff> trail[2]; } fly; static int flights = 0, jetTest = -1;
static void stopJet() { fly.on = false; StopSound(sJet); gust = 0; }
static void newGame() {
    zs.clear(); parts.clear(); decals.clear(); items.clear(); nades.clear(); pops.clear(); booms.clear(); tracers.clear(); gibs.clear(); waveAge = 9; buildStreet(); pAn = Anim(); pAn.go("idle");
    px = 0; plz = tall ? WALK_START : 4.2f; pvz = stepLeft = 0; hp = 100; fireT = reloadT = dashT = dashCd = recoil = flashT = shake = hurtT = deadT = comboT = waveT = pvx = kick = moveAmt = 0; pdir = 0;
    mag = 30; shotMag = 6; shells = 18; weapon = 0; nadesLeft = 2; score = combo = kills = headshots = shotsFired = shotsHit = 0; level = 0; fade = 1; state = PLAY; if (fly.on) stopJet(); fly.next = jetTest >= 0 ? .3f : 14; flights = 0; startWave(1);
}
static int pickSkin(Kind k) { // the look seen least right now, never the one that came just before
    static int last = -1; if (k == BOSS) return last = 3; int use[SKINS] = {}; for (auto& z : zs) use[z.skin] += 2; if (last >= 0) use[last] += 9;
    int best = -1; float bs = 1e9f; for (int i = 0; i < SKINS; i++) { bool big = i == 1 || i == 2 || i == 3 || i == 6; float s = use[i] + rnd(0, 1.9f) + ((k == RUNNER && big) || (k == BRUTE && !big) ? 5 : 0); if (s < bs) { bs = s; best = i; } }
    return last = best;
}

static void spawn(Kind k) {
    Zombie z{}; z.kind = k; z.skin = pickSkin(k); float h = 1 + wave * .06f; bool f = z.skin == 0 || z.skin == 5; z.seed = rnd(0, 100);
    if (k == WALKER) { z.hp = 100 * h; z.speed = rnd(1.0f, 1.35f) + std::min(.6f, wave * .04f); z.scale = rnd(1.08f, 1.18f); const char* w[] = { "zwalk", f ? "f_walk_injured" : "m_walk_bruised", f ? "f_walk_drunk" : "m_walk_drunk" }; z.walk = w[GetRandomValue(0, 2)]; }
    if (k == RUNNER) { z.hp = 70 * h; z.speed = rnd(2.6f, 3.2f) + std::min(.9f, wave * .05f); z.scale = rnd(1.06f, 1.12f); z.walk = GetRandomValue(0, 2) ? (f ? "f_run_injured" : "m_run_injured") : "sprint"; }
    if (k == BRUTE)  { z.hp = 420 * h; z.speed = 1.05f; z.scale = 1.38f; z.walk = "m_walk_slow_01"; }
    if (k == BOSS)   { z.hp = 1500 * h; z.speed = .95f; z.scale = 1.62f; z.walk = "zwalk"; }
    z.maxhp = z.hp; z.z = rnd(18, 22.5f); z.x = rnd(-2.4f, 2.9f); z.side = rnd(-1, 1); z.an.go(z.walk, .2f, rnd(0, 2)); zs.push_back(z);
}
static void part(int t, V3 p, V3 v, float max, float size, V3 c, float a = 1, float rot = 0, float vr = 0) { if (parts.size() < 900) parts.push_back({ t, p, v, 0, max, size, rot, vr, c, a }); }
static void blood(V3 p, V3 dir, int n, float pw) {
    for (int i = 0; i < n; i++) part(0, p, dir * rnd(.3f, 2.6f) * pw + V3{ rnd(-1.3f, 1.3f), rnd(-.3f, 2.4f), rnd(-1.3f, 1.3f) } * pw, 2.5f, rnd(.008f, .022f), { rnd(.07f, .12f), .003f, .003f });
    for (int i = 0; i < 2; i++) part(3, p, dir * rnd(.4f, 1.2f) + V3{ rnd(-.3f, .3f), rnd(0, .4f), rnd(-.3f, .3f) }, rnd(.25f, .45f), rnd(.28f, .5f) * pw, { .11f, .004f, .004f }, .55f, rnd(0, 360), rnd(-60, 60));
}
static Vector2 headPt(const Zombie& z) { return project(z.b.h[HEAD] + rotq(z.b.R[HEAD], { 0, .09f, .02f }) * z.b.scale); }
static Rectangle zRect(const Zombie& z) { if (z.crawl >= 0) { Vector2 c = headPt(z); float s = fabsf(project(z.b.h[HEAD] + V3{ 0, .3f, 0 }).y - project(z.b.h[HEAD]).y); return { c.x - s, c.y - s * .8f, s * 2, s * 2 }; } Vector2 h = headPt(z), f = project(z.x, 0, z.z); float H = f.y - h.y; return { std::min(h.x, f.x) - H * .16f, h.y - H * .09f, H * .32f + fabsf(h.x - f.x), H * 1.09f }; }
static void killZombie(Zombie& z, bool head, V3 push, bool blast) {
    z.dead = 0; z.down = z.atk = -1; if (z.crawl >= 0) push = push * .25f; kills++; combo++; comboT = 2.6f; int mult = 1 + std::min(9, combo / 5); int base = z.kind == WALKER ? 50 : z.kind == RUNNER ? 80 : z.kind == BRUTE ? 250 : 1500;
    if (head) { base = base * 3 / 2; headshots++; } score += base * mult; Vector2 p = headPt(z); p.y -= 30;
    pop(p, (head ? "HEADSHOT +" : "+") + std::to_string(base * mult), head ? Color{ 255, 210, 60, 255 } : RAYWHITE, head ? 30.f : 24.f); groan(.35f);
    push.y = std::min(push.y, 4.f); { float h = hypotf(push.x, push.z); if (h > 5.5f) { push.x *= 5.5f / h; push.z *= 5.5f / h; } } z.vx = push.x; z.vz = -push.z; z.vy = push.y; float hard = sqrtf(push.x * push.x + push.z * push.z); z.an.go(blast || hard > 2.2f ? "knock" : head && rnd(0, 1) < .6f ? "death2" : GetRandomValue(0, 2) ? "death1" : "death2", .14f, blast ? .1f : 0); z.yaw += rnd(-.45f, .45f);
    float c = z.kind >= BRUTE ? 1.f : .13f; if (rnd(0, 1) < c) { int t = hp < 45 && rnd(0, 1) < .6f ? 0 : GetRandomValue(0, 9); items.push_back({ t == 0 ? 0 : t < 3 ? 0 : t < 8 ? 1 : 2, z.x, z.z, 14 }); }
}
static bool allCrawl = false, botBody = false; static int uprightDead = 0, bodyHits = 0, crawls = 0; static float crawlMax = 0; // tests
static bool crawlTurn() { // of every ten zombies hit in the body, one loses its legs (a random one, but always one)
    static int n = 0, pick = GetRandomValue(1, 5); bool yes = n == pick; if (++n == 10) { n = 0; pick = GetRandomValue(0, 9); } return yes || allCrawl;
}
static void startCrawl(Zombie& z) {
    z.crawl = 0; z.cph = rnd(0, 1); z.atk = z.down = -1; z.hitDone = false; z.stun = 0; z.hp = std::max(z.hp, 1.f); z.vx = z.vz = 0; for (int j = 0; j < NB; j++) z.from[j] = z.b.R[j]; z.hip0 = z.b.h[0] - W3(z.x, 0, z.z);
    for (int k : { LCALF, RCALF }) blood(z.b.h[k], V3{ 0, .3f, .4f }, 9, .8f); groan(.8f);
}
static void hurtZombie(Zombie& z, float dmg, bool head, V3 at, V3 dir, float force, bool blast = false) {
    if (z.dead >= 0) return; if (z.crawl >= 0 && !blast) { dmg = head ? z.hp + 1 : 0; if (!head) { z.stun = std::max(z.stun, .35f); z.vx += dir.x * force * 1.6f; z.vz -= dir.z * force * 1.6f; } } // a crawling one only stops with a shot in the head
    if (!blast && !head && z.kind < BRUTE && z.crawl < 0 && z.down < 0 && !z.bodyHit) { z.bodyHit = true; bodyHits++; if (crawlTurn()) { crawls++; startCrawl(z); dmg = 0; } }
    z.hp -= dmg; z.flash = 1; float big = z.kind == BOSS ? .15f : z.kind == BRUTE ? .35f : 1; if (z.kind < BRUTE) z.stun = std::max(z.stun, head ? .22f : .1f);
    V3 arm = at - W3(z.x, 1.0f * z.scale, z.z); z.leanV = z.leanV + Vector3CrossProduct(arm, dir) * (force * 7 * big) + Vector3CrossProduct(V3{ 0, 1, 0 }, dir) * (force * 3.2f * big); float l = Vector3Length(z.leanV); if (l > 11) z.leanV = z.leanV * (11 / l);
    if (z.hp <= 0) killZombie(z, head, dir * (force * 1.6f * big) + V3{ 0, blast ? 2.4f + force * .5f : 0, 0 }, blast);
    else if (force > 1.1f && z.kind < BRUTE && z.down < 0 && z.crawl < 0 && rnd(0, 1) < .6f) { z.down = 0; z.atk = -1; z.vx = dir.x * 2; z.vz = -dir.z * 2; z.an.go("knock", .1f); }
}
static float hitCapsule(V3 o, V3 d, V3 a, V3 b, float r) { // distance along the ray to a rounded stick, or -1
    V3 u = b - a, w = o - a; float A = 1, B = dot3(d, u), C = dot3(u, u), D = dot3(d, w), E = dot3(u, w), q = A * C - B * B, t = q > 1e-6f ? clampf((A * E - B * D) / q, 0, 1) : 0; float s = std::max(0.f, B * t - D); t = C > 1e-6f ? clampf((E + B * s) / C, 0, 1) : 0; s = std::max(0.f, B * t - D);
    V3 m = (o + d * s) - (a + u * t); float d2 = dot3(m, m); return d2 > r * r ? -1 : std::max(0.f, s - sqrtf(r * r - d2));
}
static float hitZombie(const Zombie& z, V3 o, V3 d, int& bone) {
    float best = 1e9f, s = z.b.scale; const V3* h = z.b.h; auto test = [&](int j, V3 a, V3 b, float r) { for (int g = 0; z.gone && g < 11; g++) if (z.gone >> g & 1 && SEG[g] >> j & 1) return; float t = hitCapsule(o, d, a, b, r * s); if (t >= 0 && t < best) { best = t; bone = j; } };
    V3 c = h[HEAD] + rotq(z.b.R[HEAD], { 0, .09f, .02f }) * s; float th = hitCapsule(o, d, c, c, .15f * s); test(SPINE1, h[PELVIS], h[SPINE1], .165f); test(SPINE2, h[SPINE1], h[NECK], .19f); for (int k : { LUARM, RUARM }) { test(k, h[k], h[k + 1], .065f); test(k + 1, h[k + 1], h[k + 2], .06f); } for (int k : { LTHIGH, RTHIGH }) { test(k, h[k], h[k + 1], .095f); test(k + 1, h[k + 1], h[k + 2], .07f); }
    if (th >= 0 && th < best + .25f) { best = th; bone = HEAD; } return best < 1e8f ? best : -1;
}
static float hitProp(const Prop& p, V3 o, V3 d, V3& n) {
    if (p.gone) return -1; Qt iq = inv(p.q); V3 c = (p.m->hi + p.m->lo) * .5f, e = (p.m->hi - p.m->lo) * (.5f * p.s); (void)c; V3 lo = rotq(iq, o - p.p), ld = rotq(iq, d); float t0 = 0, t1 = 1e9f; int ax = 0; float sg = 1; const float O[3] = { lo.x, lo.y, lo.z }, D[3] = { ld.x, ld.y, ld.z }, E[3] = { e.x, e.y, e.z };
    for (int i = 0; i < 3; i++) { if (fabsf(D[i]) < 1e-6f) { if (fabsf(O[i]) > E[i]) return -1; continue; } float a = (-E[i] - O[i]) / D[i], b = (E[i] - O[i]) / D[i], s = -1; if (a > b) { std::swap(a, b); s = 1; } if (a > t0) { t0 = a; ax = i; sg = s; } t1 = std::min(t1, b); } if (t0 > t1 || t0 <= 0) return -1;
    V3 ln{ ax == 0 ? sg : 0, ax == 1 ? sg : 0, ax == 2 ? sg : 0 }; n = rotq(p.q, ln); return t0;
}
static void push(Prop& p, V3 at, V3 imp) { if (!p.dyn) return; p.sleep = false; V3 r = at - p.p; p.v = p.v + imp; p.w = p.w + Vector3CrossProduct(r, imp) * 5.f; }
static void sparks(V3 p, V3 n, int k, V3 c) { for (int i = 0; i < k; i++) part(2, p, n * rnd(1, 3.5f) + V3{ rnd(-2, 2), rnd(-.5f, 2.5f), rnd(-2, 2) }, rnd(.12f, .4f), .010f, c); }
// one bullet: finds the first thing it meets, returns the end point
static V3 shootRay(V3 o, V3 d, float dmg, float force, bool& hit, bool& anyHead) {
    float best = 1e9f; int zi = -1, bone = 0, pi = -1; V3 n{ 0, 1, 0 };
    for (int i = 0; i < (int)zs.size(); i++) if (zs[i].dead < 0) { int b = 0; float t = hitZombie(zs[i], o, d, b); if (t >= 0 && t < best) { best = t; zi = i; bone = b; } }
    for (int i = 0; i < (int)props.size(); i++) { V3 m; float t = hitProp(props[i], o, d, m); if (t > 0 && t < best) { best = t; pi = i; zi = -1; n = m; } }
    if (d.y < -1e-4f) { float t = o.y / -d.y; if (t < best && t < 60) { best = t; zi = pi = -1; V3 p = o + d * t; if (p.x > -4 && p.x < 6) { sparks(p, { 0, 1, 0 }, 3, { 5, 3, 1.4f }); for (int i = 0; i < 2; i++) part(5, p, { rnd(-.3f, .3f), rnd(.5f, 1.4f), rnd(-.2f, .4f) }, rnd(.4f, .8f), rnd(.18f, .34f), { .24f, .22f, .19f }, .5f, rnd(0, 360), rnd(-40, 40)); decals.push_back({ p.x, -p.z, .035f, .035f, rnd(0, 360), .8f, 0, 4, { .01f, .01f, .01f } }); } return p; } }
    if (best > 1e8f) return o + d * 60; V3 p = o + d * best;
    if (zi >= 0) { Zombie& z = zs[zi]; bool head = bone == HEAD; float limb = bone >= LUARM && bone <= RHAND ? .7f : bone >= LTHIGH ? .75f : 1; hit = true; anyHead |= head; V3 c = z.b.h[bone]; V3 rs = mZ[z.skin].rest[bone] + rotq(inv(z.b.R[bone]), p + d * .03f - c) * (1 / z.b.scale); z.w[z.nw++ % 8] = { rs.x, rs.y, rs.z, head ? .042f : rnd(.034f, .05f) };
        blood(p, d * -.5f + V3{ 0, .1f, 0 }, head ? 16 : 7, head ? 1.15f : .8f); blood(p + d * .25f, d, head ? 12 : 4, 1.1f); if (rnd(0, 1) < .5f) decals.push_back({ p.x + d.x * 1.2f + rnd(-.3f, .3f), -p.z + rnd(.4f, 1.6f), rnd(.12f, .34f), rnd(.2f, .6f), rnd(-20, 20), .9f, .5f, GetRandomValue(0, 3), { .06f, .003f, .003f } }); hurtZombie(z, dmg * (head ? 3.f : limb), head, p, d, force); return p; }
    Prop& q = props[pi]; bool metal = q.dyn || q.kind; if (metal) sparks(p, n, 7, { 9, 5.5f, 2 }); else { sparks(p, n, 2, { 5, 3, 1.5f }); for (int i = 0; i < 3; i++) part(5, p, n * rnd(.4f, 1.3f) + V3{ rnd(-.3f, .3f), rnd(0, .8f), rnd(-.2f, .2f) }, rnd(.4f, .9f), rnd(.2f, .4f), { .36f, .34f, .30f }, .6f, rnd(0, 360), rnd(-40, 40)); }
    push(q, p, d * (force * 1.1f)); if (q.kind == 1) { q.hp -= dmg; if (q.hp <= 0 && q.fuse < 0) q.fuse = .03f; else if (q.hp < 60) part(6, p, { 0, 1, 0 }, 1, .02f, { 4, 2, .6f }); } return p;
}
static void fire() {
    if (weapon == 0 ? mag <= 0 : shotMag <= 0) { if (fireT <= 0) { play(vEmpty); fireT = .25f; } return; }
    int n = weapon == 0 ? 1 : 9; float spread = weapon == 0 ? 3 + recoil * 8 : 34; bool head = false, hit = false; shotsFired++;
    if (weapon == 0) { mag--; fireT = .105f; play(vRifle[GetRandomValue(0, 2)]); addShake(1.6f); kick += .010f; } else { shotMag--; fireT = .75f; play(vShotgun); addShake(6); kick += .05f; }
    recoil = std::min(2.f, recoil + (weapon == 0 ? .55f : 2.f)); flashT = .05f; muzzleTex = GetRandomValue(0, 2);
    for (int i = 0; i < n; i++) { float a = rnd(0, 6.283f), d = spread * sqrtf(rnd(0, 1)); V3 r = rayOf({ aim.x + cosf(a) * d, aim.y + sinf(a) * d }), o = view.eye + r * ((plz + .3f + (tall ? view.eye.z : 0)) / std::max(.2f, -r.z)); V3 e = shootRay(o, r, weapon == 0 ? 36.f : 27.f, weapon == 0 ? .42f : .30f, hit, head); if (i % 2 == 0) tracers.push_back({ muzzleW, e, 0 }); }
    if (hit) { shotsHit++; play(head ? vHead : vHit); if (weapon == 1) for (auto& z : zs) if (z.dead < 0 && z.flash > .9f && z.z < 9 && z.kind < BRUTE && z.down < 0 && z.crawl < 0) { z.down = 0; z.atk = -1; z.vz = 2.4f; z.an.go("knock", .1f); } }
    V3 side = rotq(gunRot, { -1, 0, 0 }); part(4, gunPos + rotq(gunRot, { -.03f, .09f, .06f }), side * rnd(1.1f, 2) + V3{ 0, rnd(1.4f, 2.3f), rnd(.1f, .5f) }, 5, weapon ? 1.f : 0.f, { 1, 1, 1 }, 1, rnd(0, 360), rnd(700, 1200)); part(1, muzzleW, gunDir * rnd(.6f, 1.4f) + V3{ 0, .35f, 0 }, rnd(.4f, .7f), weapon ? .7f : .3f, { .42f, .40f, .37f }, weapon ? .30f : .13f, rnd(0, 360), rnd(-50, 50));
}
// ---------- bodies torn apart by a blast ----------
struct Cut { int a, b, bone; float r; }; // piece a hangs on piece b at this joint
static const Cut CUTS[10] = { { 0, 1, HEAD, .056f }, { 1, 2, SPINE1, .112f }, { 3, 1, LUARM, .060f }, { 4, 3, LFARM, .042f }, { 5, 1, RUARM, .060f }, { 6, 5, RFARM, .042f }, { 7, 2, LTHIGH, .084f }, { 8, 7, LCALF, .054f }, { 9, 2, RTHIGH, .084f }, { 10, 9, RCALF, .054f } };
static unsigned bonesOf(unsigned segs) { unsigned m = 0; for (int g = 0; g < 11; g++) if (segs >> g & 1) m |= SEG[g]; return m; }
static Qt stumpDir(const Zombie& z, const Cut& c, bool child) { V3 d = c.bone == SPINE1 ? z.b.h[NECK] - z.b.h[SPINE1] : c.bone == HEAD ? rotq(z.b.R[HEAD], { 0, 1, 0 }) : z.b.h[c.bone + 1] - z.b.h[c.bone]; return fromTo({ 0, 1, 0 }, child ? d * -1.f : d); }
static void throwGib(Zombie& z, unsigned segs, V3 from, float pw) {
    segs &= ~z.gone; if (!segs) return; Gib g{}; g.skin = z.skin; g.kind = z.kind; g.segs = segs; g.mask = bonesOf(segs); const Body& b = z.b; float s = b.scale; g.b.scale = s;
    auto add = [&](V3 p, float r) { if (g.nt < 12) g.tp[g.nt++] = { p, r * s }; }; auto on = [&](int k) { return segs >> k & 1; };
    if (on(0)) { add(b.h[HEAD] + rotq(b.R[HEAD], { 0, .10f, .02f }) * s, .098f); add(b.h[HEAD], .045f); } if (on(1)) { add(b.h[SPINE2], .135f); add(b.h[LUARM], .06f); add(b.h[RUARM], .06f); add(b.h[NECK], .05f); add(b.h[SPINE1], .115f); } if (on(2)) { add(b.h[LTHIGH], .09f); add(b.h[RTHIGH], .09f); add(b.h[SPINE1], .10f); }
    for (int k : { 3, 5 }) { int j = k == 3 ? LUARM : RUARM; if (on(k)) { add(b.h[j], .05f); add(b.h[j + 1], .042f); } if (on(k + 1)) { add(b.h[j + 1], .042f); add(b.h[j + 2], .032f); add(b.h[j + 2] + (b.h[j + 2] - b.h[j + 1]) * .45f, .022f); } } for (int k : { 7, 9 }) { int j = k == 7 ? LTHIGH : RTHIGH; if (on(k)) { add(b.h[j], .085f); add(b.h[j + 1], .058f); } if (on(k + 1)) { add(b.h[j + 1], .055f); add(b.h[j + 2], .048f); add(b.h[j + 3], .028f); } }
    V3 c{}; for (int i = 0; i < g.nt; i++) c = c + g.tp[i].l * (1.f / g.nt); float I = 0; for (int i = 0; i < g.nt; i++) { g.tp[i].l = g.tp[i].l - c; I += dot3(g.tp[i].l, g.tp[i].l) / g.nt; } g.I = std::max(.004f, I * .8f + .002f); g.p = c;
    for (int j = 0; j < NB; j++) { g.h0[j] = b.h[j] - c; g.R0[j] = b.R[j]; } int nw = 0;
    for (auto& k : CUTS) { bool A = on(k.a), B = on(k.b); if (A == B) continue; g.caps[g.nc < 6 ? g.nc++ : 5] = { b.h[k.bone] - c, stumpDir(z, k, A), k.r * s }; if (nw < 6) { V3 r = mZ[z.skin].rest[k.bone]; g.wd[nw++] = { r.x, r.y, r.z, k.r * (k.bone == SPINE1 ? .62f : 1.05f) }; } }
    for (int i = 0; i < 8 && nw < 8; i++) if (z.w[i].w > 0) g.wd[nw++] = z.w[i];
    V3 out = c - from; out.y = std::max(out.y, 0.f) * .5f; out = norm3(out + V3{ rnd(-.45f, .45f), 0, rnd(-.45f, .45f) }); bool heavy = on(1) || on(2); float v = pw * (heavy ? rnd(.45f, .7f) : rnd(.7f, 1.35f)) / sqrtf(std::max(1.f, s)); g.v = out * v + V3{ 0, (heavy ? rnd(1.4f, 2.6f) : rnd(1.8f, 4.4f)) * std::min(1.2f, .4f + pw * .12f), 0 };
    V3 ax = norm3(Vector3CrossProduct({ 0, 1, 0 }, out) + V3{ rnd(-.6f, .6f), rnd(-.6f, .6f), rnd(-.6f, .6f) }); g.w = ax * (heavy ? rnd(2, 6) : rnd(6, 17)); g.burn = rnd(0, 1) < .28f ? rnd(1.5f, 4.5f) : 0; blood(c, out, heavy ? 9 : 6, 1.2f); limbsOff++; gibs.push_back(g);
}
static void sever(Zombie& z, unsigned segs, V3 from, float pw) { // the rest of the body stays in one piece
    segs &= ~z.gone; if (!segs) return; throwGib(z, segs, from, pw); z.gone |= segs; for (auto& k : CUTS) if (segs >> k.a & 1 && !(z.gone >> k.b & 1)) { V3 r = mZ[z.skin].rest[k.bone]; z.w[z.nw++ % 8] = { r.x, r.y, r.z, k.r * 1.15f }; blood(z.b.h[k.bone], rotq(stumpDir(z, k, false), { 0, 1, 0 }), 16, 1.f); }
}
static void breakUp(Zombie& z, V3 from, float pw) {
    if (z.gibbed) return; blownUp++; V3 c = z.b.h[SPINE1]; auto odd = [](float k) { return rnd(0, 1) < k; };
    throwGib(z, 1u << 0, from, pw); for (int k : { 3, 5 }) { if (odd(.5f)) throwGib(z, 3u << k, from, pw); else { throwGib(z, 1u << k, from, pw); throwGib(z, 2u << k, from, pw); } } for (int k : { 7, 9 }) { if (odd(.45f)) throwGib(z, 3u << k, from, pw); else { throwGib(z, 1u << k, from, pw); throwGib(z, 2u << k, from, pw); } } if (odd(.3f)) throwGib(z, 6u, from, pw); else { throwGib(z, 2u, from, pw); throwGib(z, 4u, from, pw); }
    z.gibbed = true; V3 d = norm3(c - from + V3{ 0, .3f, 0 }); float s = z.b.scale; blood(c, d, 40, 1.7f); for (int i = 0; i < 6; i++) part(3, c + V3{ rnd(-.3f, .3f), rnd(-.5f, .5f), rnd(-.2f, .2f) }, d * rnd(.5f, 2.6f) + V3{ rnd(-1, 1), rnd(0, 1), rnd(-1, 1) }, rnd(.35f, .75f), rnd(.5f, .95f) * s, { .10f, .005f, .004f }, .62f, rnd(0, 360), rnd(-60, 60));
    for (int i = 0; i < 13; i++) part(8, c + V3{ rnd(-.2f, .2f), rnd(-.4f, .4f), rnd(-.15f, .15f) }, d * rnd(.5f, 5.5f) + V3{ rnd(-2.4f, 2.4f), rnd(1, 5), rnd(-2.4f, 2.4f) }, rnd(5, 9), rnd(.012f, .036f) * s, { .8f, .8f, .8f }, 1, rnd(0, 360), rnd(-900, 900));
    for (int i = 0; i < 5; i++) { float a = atan2f(d.x, -d.z) + rnd(-.9f, .9f), r = i ? rnd(.4f, 2.1f) : 0.f, l = i ? rnd(.35f, .8f) : rnd(.6f, .85f); Decal k{ c.x + sinf(a) * r, -c.z + cosf(a) * r, i ? l * .45f : l, l, -a * RAD2DEG, .95f, .7f, GetRandomValue(0, 3), { .05f, .002f, .002f } }; k.grow = .5f; decals.push_back(k); }
    play(vHead, .62f, .9f);
}
static void updateGibs(float dt) {
    static std::vector<Obst> ob; ob.clear(); if (!gibs.empty()) for (auto& p : props) if (!p.gone && !p.dyn) ob.push_back(obstOf(p)); static float quiet = 0; quiet -= dt; float h = dt / 3;
    for (auto& g : gibs) { g.age += dt; g.hit -= dt; g.burn -= dt; if (g.burn > 0 && rnd(0, 1) < dt * 6) part(1, g.p + V3{ 0, .1f, 0 }, { rnd(-.1f, .1f), rnd(.5f, .9f), 0 }, rnd(.8f, 1.5f), rnd(.14f, .24f), { .07f, .065f, .06f }, .35f, rnd(0, 360), rnd(-30, 30)); if (g.rest) continue; float vy = 0; bool ground = false;
        for (int s = 0; s < 3; s++) { g.v.y -= 9.8f * h; g.p = g.p + g.v * h; Qt q = mulq(rotv(g.w * h), g.q); float n = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); g.q = { q.x * n, q.y * n, q.z * n, q.w * n };
            for (int i = 0; i < g.nt; i++) { V3 r = rotq(g.q, g.tp[i].l); float rad = g.tp[i].r; auto hitN = [&](V3 nn, float deep, float bounce, float rub) { // one contact: bounce, then friction that makes it roll or slide
                    V3 rc = r - nn * rad; g.p = g.p + nn * (deep * .5f); V3 vp = g.v + Vector3CrossProduct(g.w, rc); float vn = dot3(vp, nn); if (vn >= 0) return; vy = std::max(vy, -vn); V3 rn = Vector3CrossProduct(rc, nn); float j = -(vn < -1.f ? 1 + bounce : 1.f) * vn / (1 + dot3(rn, rn) / g.I); g.v = g.v + nn * j; g.w = g.w + rn * (j / g.I); V3 t = vp - nn * vn; float tl = Vector3Length(t); if (tl > 1e-4f) { t = t * (-1 / tl); V3 rt = Vector3CrossProduct(rc, t); float f = std::min(rub * j, tl / (1 + dot3(rt, rt) / g.I)); g.v = g.v + t * f; g.w = g.w + rt * (f / g.I); } };
                V3 w = g.p + r; if (w.y < rad) { ground = true; hitN({ 0, 1, 0 }, rad - w.y, .26f, .75f); }
                for (auto& o : ob) { float dx = w.x - o.x, dz = -w.z - o.z, top = o.pr->p.y * 2, ex = o.hw * .92f + rad - fabsf(dx), ez = o.hd * .92f + rad - fabsf(dz), ey = top + rad - w.y; if (ex <= 0 || ez <= 0 || ey <= 0) continue; if (ey < ex && ey < ez) { ground = true; hitN({ 0, 1, 0 }, ey, .2f, .75f); } else if (ex < ez) hitN({ dx > 0 ? 1.f : -1.f, 0, 0 }, std::min(ex, .08f), .3f, .4f); else hitN({ 0, 0, dz > 0 ? -1.f : 1.f }, std::min(ez, .08f), .3f, .4f); } }
            if (g.p.x < -3.8f) { g.p.x = -3.8f; g.v.x = fabsf(g.v.x) * .35f; } if (g.p.x > 6.3f) { g.p.x = 6.3f; g.v.x = -fabsf(g.v.x) * .35f; } if (g.p.z > -(plz + 1.1f)) { g.p.z = -(plz + 1.1f); g.v.z = -fabsf(g.v.z) * .3f; } }
        float damp = expf(-(ground ? 2.6f : .25f) * dt); g.w = g.w * damp; if (ground) { g.v.x *= expf(-.8f * dt); g.v.z *= expf(-.8f * dt); } float wl = Vector3Length(g.w); if (wl > 22) g.w = g.w * (22 / wl); float sp = Vector3Length(g.v); bool big = g.segs & 6;
        if (vy > 1.6f && g.hit <= 0) { g.hit = .16f; float s = (big ? .24f : .12f) * rnd(.7f, 1.4f) * std::min(1.5f, .6f + vy * .12f); if (g.p.y < .5f) decals.push_back({ g.p.x, -g.p.z, s, s * rnd(1, 1.7f), rnd(0, 360), .95f, .55f, GetRandomValue(0, 3), { .055f, .003f, .003f } }); for (int i = 0; i < (big ? 6 : 3); i++) part(0, g.p, { rnd(-1.2f, 1.2f), rnd(.4f, 2.f), rnd(-1.2f, 1.2f) }, 2, rnd(.007f, .016f), { rnd(.07f, .11f), .003f, .003f }); if (quiet <= 0) { quiet = .05f; play(big ? vStep : vHit, big ? .5f : .62f, std::min(.6f, .1f + vy * .05f)); } }
        g.drip -= dt; if (g.drip <= 0 && g.age < 1.6f && sp > 1.2f) { g.drip = .035f; V3 c = g.nc ? g.p + rotq(g.q, g.caps[0].l) : g.p; part(0, c, g.v * rnd(.25f, .6f) + V3{ rnd(-.5f, .5f), rnd(-.3f, .5f), rnd(-.5f, .5f) }, 2, rnd(.007f, .017f), { rnd(.07f, .12f), .003f, .003f }); }
        if (ground && g.p.y < .4f) { g.smear += hypotf(g.v.x, g.v.z) * dt; if (g.smear > .22f) { g.smear = 0; decals.push_back({ g.p.x, -g.p.z, big ? .13f : .06f, .20f, -atan2f(g.v.x, -g.v.z) * RAD2DEG, .8f, .5f, GetRandomValue(0, 3), { .05f, .003f, .003f } }); } }
        if (ground && sp < .16f && wl < .7f) g.still += dt; else g.still = 0; if (g.still > .25f || (g.age > 5 && ground)) { g.rest = true; if (g.nc && g.p.y < .4f) { V3 c = g.p + rotq(g.q, g.caps[0].l); float s = big ? rnd(.30f, .45f) : rnd(.13f, .22f); Decal d{ c.x, -c.z, s, s * .9f, rnd(0, 360), .95f, .75f, GetRandomValue(0, 3), { .045f, .002f, .002f } }; d.grow = .1f; decals.push_back(d); } }
        for (int j = 0; j < NB; j++) { g.b.R[j] = mulq(g.q, g.R0[j]); g.b.h[j] = g.p + rotq(g.q, g.h0[j]); } matrices(mZ[g.skin], g.b); }
    int n = 0; for (size_t i = gibs.size(); i-- > 0;) if (++n > 70 && gibs[i].age < 11) gibs[i].age = 11; // many pieces: the oldest fade first
    gibs.erase(std::remove_if(gibs.begin(), gibs.end(), [](const Gib& g) { return g.age > 12.5f; }), gibs.end());
}
static void lookOf(Kind k, Draw& d) { if (k == BRUTE) { d.fat = .050f; d.tint = { .80f, .72f, .68f }; } if (k == BOSS) { d.fat = .062f; d.tint = { .70f, .58f, .55f }; } }
static void drawGibs() {
    for (auto& g : gibs) { if (g.age <= 0) continue; Draw d; d.m = &mZ[g.skin]; d.bones = g.b.m; d.mask = g.mask; d.segs = g.segs; lookOf(g.kind, d); d.tint = d.tint * .66f; d.seen = clampf((12.5f - g.age) / 1.5f, 0, 1); memcpy(d.w, g.wd, sizeof d.w); draws.push_back(d); bool big = g.segs & 6;
        for (int i = 0; i < g.nc; i++) { drawStatic(mMeat, g.p + rotq(g.q, g.caps[i].l), mulq(g.q, g.caps[i].q), g.caps[i].r * .86f); draws.back().seen = d.seen; }
        float r = big ? .42f : .24f; decal3(texShadow, g.p.x, -g.p.z, r, r * .8f, 0, { 0, 0, 0 }, clampf(.62f - g.p.y * .45f, 0, .6f) * d.seen, 0, 900); if (g.burn > 0) sprite3(fxFlame, g.p + V3{ 0, .17f, .04f }, .30f, .56f, 0, { 2.2f, 2.7f, 2.f }, clampf(g.burn, 0, 1) * .95f, .5f, .15f, 16, 10, time_ * 54 + g.I * 9000); }
}
static void explode(V3 p, float s) {
    p.y = std::max(p.y, .12f); float dist = -p.z, R = 3.6f * s; play(vBoom, 1.06f - .04f * s); addShake(clampf(190 / dist, 10, 28) * s); wavePos = p + V3{ 0, .4f, 0 }; waveAge = 0; waveBig = s;
    booms.push_back({ p + V3{ 0, .60f * s, 0 }, 0, s, GetRandomValue(0, 1), rnd(-25, 25) }); for (int i = 0; i < 3; i++) booms.push_back({ p + V3{ (i - 1) * .75f * s + rnd(-.2f, .2f), rnd(.45f, 1.15f) * s, rnd(-.4f, .3f) }, -.03f - .045f * i, s * rnd(.52f, .72f), GetRandomValue(0, 1), rnd(0, 360) }); // several fireballs inside each other
    decals.push_back({ p.x, dist, 1.75f * s, 1.55f * s, rnd(0, 360), .92f, 0, 5, { .012f, .011f, .010f } });
    for (int i = 0; i < 60; i++) { float a = rnd(0, 6.283f), v = rnd(3, 14) * s; part(2, p, { cosf(a) * v, rnd(1.5f, 11) * s, sinf(a) * v }, rnd(.3f, 1.3f), rnd(.005f, .011f), { 18, 9, 2.6f }); } // white-hot metal
    for (int i = 0; i < 18; i++) part(6, p + V3{ rnd(-.7f, .7f), rnd(0, 1), rnd(-.7f, .7f) }, { rnd(-1.4f, 1.4f), rnd(1.5f, 4), rnd(-1.4f, 1.4f) }, rnd(1, 3.2f), rnd(.010f, .02f), { 10, 4, 1 });
    for (int i = 0; i < 22; i++) { float a = i * 6.283f / 22 + rnd(-.1f, .1f), v = rnd(5, 9.5f) * s; part(5, p + V3{ cosf(a) * .5f, .12f, sinf(a) * .5f }, { cosf(a) * v, rnd(.1f, .8f), sinf(a) * v }, rnd(.9f, 1.9f), rnd(.55f, 1.0f) * s, { .25f, .23f, .20f }, .42f, rnd(0, 360), rnd(-50, 50)); } // dust pushed out over the road
    for (int i = 0; i < 9; i++) { float a = rnd(0, 6.283f), v = rnd(.5f, 2.4f) * s; part(1, p + V3{ cosf(a) * .4f, rnd(.1f, 1.1f), sinf(a) * .4f }, { cosf(a) * v, rnd(.5f, 1.4f), sinf(a) * v }, rnd(1.6f, 3), rnd(1.1f, 1.9f) * s, { .070f, .066f, .062f }, .66f, rnd(0, 360), rnd(-25, 25)); }
    for (int i = 0; i < 8; i++) part(1, p + V3{ rnd(-.3f, .3f), .5f + i * .24f, rnd(-.3f, .3f) }, { rnd(-.25f, .35f), 1.1f + i * .30f, rnd(-.25f, .25f) }, rnd(3.2f, 5.2f), rnd(1.0f, 1.5f) * s, { .060f, .056f, .052f }, .62f, rnd(0, 360), rnd(-16, 16)); // black pillar that rises
    for (int i = 0; i < 26; i++) { float a = rnd(0, 6.283f), v = rnd(1.5f, 7) * s; part(9, p + V3{ 0, .1f, 0 }, { cosf(a) * v, rnd(3, 9) * s, sinf(a) * v }, rnd(5, 8), i < 7 ? rnd(.045f, .075f) : rnd(.012f, .035f), { 1, 1, 1 }, 1, rnd(0, 360), rnd(-1100, 1100)); } // pieces of road
    for (auto& q : zs) if (!q.gibbed && q.dead < 8.5f) { V3 c = q.dead >= 0 || q.crawl >= 0 ? q.b.h[SPINE1] : W3(q.x, .9f, q.z), t = c - p; float d = Vector3Length(t); if (d >= R || q.b.scale <= 0 || q.b.m[0].x == 0) continue; V3 dir = norm3(t + V3{ 0, .2f, 0 }); float k = d / R, pw = (6.6f - 4.2f * k) * s; bool was = q.dead >= 0;
        if (!was) { blood(c, dir, 14, 1.4f); if (k < .7f) q.burn = rnd(3, 6); hurtZombie(q, 520 * (1.15f - k), false, W3(q.x, .8f, q.z), dir, 3.6f * (1.2f - k), true); }
        if (q.dead >= 0) { if (k < .56f) breakUp(q, p, pw); else if (k < .9f && !was) { bool left = rnd(0, 1) < .5f; float x = rnd(0, 1); sever(q, x < .35f ? 3u << (left ? 3 : 5) : x < .6f ? 2u << (left ? 7 : 9) : x < .8f ? 3u << (left ? 7 : 9) : x < .9f ? 1u : 2u << (left ? 3 : 5), p, pw); if (rnd(0, 1) < .4f) sever(q, 2u << (left ? 5 : 3), p, pw); } }
        else if (q.kind < BRUTE && !q.gone && q.crawl < 0) { float x = rnd(0, 1); bool left = rnd(0, 1) < .5f; if (x < .45f) sever(q, (x < .25f ? 3u : 2u) << (left ? 3 : 5), p, pw); else if (x < .65f) { sever(q, 2u << (left ? 7 : 9), p, pw); q.bodyHit = true; startCrawl(q); } } }
    for (auto& g : gibs) if (g.age > .1f && g.age < 11) { V3 t = g.p - p; float d = Vector3Length(t); if (d < R) { g.rest = false; g.still = 0; g.age = std::min(g.age, 4.f); g.v = g.v + norm3(t + V3{ 0, .6f, 0 }) * (7 * (1.1f - d / R)); g.w = g.w + V3{ rnd(-8, 8), rnd(-8, 8), rnd(-8, 8) }; } }
    for (auto& q : props) if (isLoose(q)) { V3 t = q.p - p; float d = Vector3Length(t); if (d > .05f && d < R * 1.2f) { push(q, q.p + V3{ rnd(-.2f, .2f), -.2f, rnd(-.2f, .2f) }, norm3(t + V3{ 0, .7f, 0 }) * (6.f * (1.25f - d / (R * 1.2f)))); if (q.kind == 1 && q.fuse < 0 && d < R) q.fuse = rnd(.12f, .3f); } }
}
static void throwNade() {
    if (nadesLeft <= 0) return; nadesLeft--; play(vSwap); V3 r = rayOf(aim); V3 g = r.y < -.02f ? view.eye + r * (view.eye.y / -r.y) : view.eye + r * 24.f; float gz = clampf(-g.z, 6.5f, 24), gx = clampf(g.x * gz / std::max(1.f, -g.z), -3.6f, 5);
    V3 a = W3(px + .25f, 1.75f, plz + .2f), b = W3(gx, .05f, gz); float t = .5f + gz * .028f; V3 v = (b - a) * (1 / t); v.y += .5f * 9.8f * t; nades.push_back({ a, v, t + .25f, { 0, 0, 0, 1 } });
}
static void hurtPlayer(float d) {
    if (dashT > 0 || hp <= 0) return; hp -= d; hurtT = 1; addShake(12); play(vHurt); combo = 0; kick += .04f;
    if (hp <= 0) { hp = 0; deadT = .001f; saveBest(); groan(.7f); pAn.go("death1", .15f); }
}

// ---------- controls ----------
enum Role { R_NONE, R_MOVE, R_AIM, R_FIRE, R_RELOAD, R_NADE, R_DODGE, R_SWAP, R_PAUSE, R_COUNT };
struct Raw { int id; Vector2 p; };
struct Finger { int id; Vector2 p, start, prev; Role role; bool fresh; };
static std::vector<Finger> fingers; static bool tapped = false; static Vector2 tapPos;
struct Pad { float x, y, r; };
static float padS() { return tall ? .8f : 1.f; } // buttons are a little smaller on an upright screen
static Pad pad(int role) { // places are for a 720 high screen, measured from the lower corners
    float R = viewR() - 24, L = viewL() + 24, S = padS(); auto at = [&](float x, float y, float r) { return Pad{ x, tall ? VH - 60 - (720 - y) * S : y, r * S }; };
    switch (role) { case R_FIRE: return at(R - 110 * S, 560, 78); case R_RELOAD: return at(R - 268 * S, 640, 46); case R_NADE: return at(R - 272 * S, 524, 46); case R_SWAP: return at(R - 196 * S, 424, 46);
        case R_DODGE: return tall ? at(L + 60 * S, 420, 46) : at(L + 300, 640, 46); case R_PAUSE: return tall ? Pad{ R - 14, 94, 26 } : Pad{ R - 14, 46, 30 }; case R_MOVE: return at(L + (tall ? 110 : 130) * S, 580, 84); default: return { 0, 0, 0 }; }
}
static void fitView(float sw, float sh) { // chooses the drawing area for the shape of the screen
    bool t = touch && sh > sw; VW = t ? 720 : 1280; VH = t ? clampf(720 * sh / sw, 1080, 1760) : 720; if (t != tall) { tall = t; aim = { VW / 2, t ? VH * .42f : 300 }; fingers.clear(); }
}
static bool inPad(Vector2 p, int role) { Pad b = pad(role); return hypotf(p.x - b.x, p.y - b.y) < b.r * (tall ? 1.24f : 1.12f); }
static void updateFingers(const std::vector<Raw>& raw) {
    tapped = false; std::vector<Finger> next;
    for (auto& r : raw) {
        const Finger* old = nullptr; for (auto& f : fingers) if (f.id == r.id) old = &f;
        if (old && hypotf(r.p.x - old->p.x, r.p.y - old->p.y) < 300) { Finger f = *old; f.prev = f.p; f.p = r.p; f.fresh = false; next.push_back(f); continue; }
        Finger f{ r.id, r.p, r.p, r.p, R_NONE, true }; tapped = true; tapPos = r.p;
        if (state == PLAY) { for (int k = R_FIRE; k < R_COUNT; k++) if (inPad(r.p, k)) f.role = (Role)k; if (f.role == R_NONE) f.role = (tall ? r.p.x < 330 && r.p.y > VH - 380 : r.p.x < viewL() + 380 && r.p.y > 400) ? R_MOVE : R_AIM; }
        next.push_back(f);
    }
    fingers = next;
}
// Touch aiming: the aim goes where the finger is and sticks to a zombie close to it, because a fingertip is less exact than a mouse.
static Vector2 touchAim(Vector2 p) {
    Vector2 best = p; float bd = 85;
    for (auto& z : zs) if (z.dead < 0) {
        Rectangle r = zRect(z); Vector2 H = headPt(z); float hx = H.x, hy = H.y, h = r.y + r.height - hy, y = clampf(p.y, hy, hy + h * .85f), d = hypotf(p.x - hx, p.y - y);
        if (d < bd) { bd = d; best = { hx, y < hy + h * .3f ? hy : y }; }
    }
    return { clampf(best.x, viewL(), viewR()), clampf(best.y, 0, VH) };
}
static bool onTarget() { for (auto& z : zs) if (z.dead < 0) { Rectangle r = zRect(z); if (CheckCollisionPointRec(aim, { r.x + r.width * .2f, r.y, r.width * .6f, r.height * .9f })) return true; } return false; }


struct Input { float move, walk; bool fireHeld, firePressed, reload, dash, nade; int weapon; };
static Input readTouch() {
    Input in{}; in.weapon = -1; bool hot = onTarget();
    for (auto& f : fingers) {
        if (f.role == R_MOVE) { in.move = 0; float d = (f.p.x - f.start.x) / 55; if (fabsf(d) > .2f) in.move = clampf(d, -1, 1); if (f.p.x - f.start.x > 90) f.start.x = f.p.x - 90; if (f.start.x - f.p.x > 90) f.start.x = f.p.x + 90;
            if (tall) { Pad m = pad(R_MOVE); if (f.fresh && hypotf(f.p.x - m.x, f.p.y - m.y) < m.r * 1.2f) f.start = { m.x, m.y }; // the arrows can be pressed like buttons
                Vector2 v = { (f.p.x - f.start.x) / 42, (f.p.y - f.start.y) / 42 }; in.move = fabsf(v.x) > .3f ? clampf(v.x, -1, 1) : 0; in.walk = fabsf(v.y) > .4f ? (v.y > 0 ? -1.f : 1.f) : 0; if (f.fresh && in.walk != 0) { stepDir = in.walk; stepLeft = .3f; } f.start.y = clampf(f.start.y, f.p.y - 80, f.p.y + 80); } }
        if (f.role == R_AIM) { aim = touchAim(f.p); in.fireHeld = true; in.firePressed |= f.fresh || weapon == 1; hot = false; }
        if (f.role == R_FIRE) { float s = hot ? 1.15f : 1.8f; aim.x = clampf(aim.x + (f.p.x - f.prev.x) * s, viewL(), viewR()); aim.y = clampf(aim.y + (f.p.y - f.prev.y) * s, 0, VH); }
        if (f.role == R_FIRE) { in.fireHeld = true; in.firePressed |= f.fresh || weapon == 1; }
        if (!f.fresh) continue;
        if (f.role == R_RELOAD) in.reload = true; if (f.role == R_NADE) in.nade = true; if (f.role == R_SWAP) in.weapon = 1 - weapon; if (f.role == R_DODGE) in.dash = true; if (f.role == R_PAUSE) state = PAUSE;
    }
    if (in.dash && in.move == 0) in.move = px > 0 ? -1.f : 1.f;
    if (autoFire && hot) in.fireHeld = in.firePressed = true;
    if (weapon == 0 ? mag == 0 : shotMag == 0) { in.reload = true; if (weapon == 1 && shells == 0 && !in.fireHeld) in.weapon = 0; }
    return in;
}
static std::vector<Raw> botTouches() { // plays with pretend fingers so the touch code can be tested automatically
    static Vector2 fing = { 900, 300 }; static float t = 0; t += 1 / 60.f; std::vector<Raw> r; Pad m = pad(R_MOVE);
    if (fmodf(t, 5) < 4.6f) r.push_back({ 1, { m.x + (fmodf(t, 5) < .05f ? 0 : 60 * sinf(t * .9f)), m.y + (tall ? 60 * sinf(t * .5f) : 0) } });
    const Zombie* n = nullptr; for (auto& z : zs) if (z.dead < 0 && (!n || z.z < n->z)) n = &z;
    if (n) { Vector2 q = headPt(*n); fing.x += (q.x + 30 - fing.x) * .2f; fing.y += (q.y + 20 - fing.y) * .2f; if (n->z < 14) r.push_back({ 2, fing }); }
    int s = (int)(t / 2.5f) % 4; if (fmodf(t, 2.5f) < .1f && t > 6) { Pad b = pad(s == 0 ? R_DODGE : s == 1 ? R_NADE : s == 2 ? R_SWAP : R_RELOAD); r.push_back({ 3, { b.x, b.y } }); }
    return r;
}
static Input readInput() {
    Input in{}; if (demoIdle) { in.weapon = -1; in.walk = tall ? -1.f : 0.f; return in; } if (touch) return readTouch(); if (demo) { // simple bot, used for automated testing
        const Zombie* t = nullptr; for (auto& z : zs) if (z.dead < 0 && (!t || z.z < t->z)) t = &z;
        if (t) { Vector2 g = (allCrawl || botBody) && t->crawl < 0 ? project(t->b.h[SPINE1]) : headPt(*t); if (allCrawl && t->crawl >= 0 && t->crawl < 3.5f) g = { 640, 90 }; aim.x += (g.x - aim.x) * .22f; aim.y += (g.y - aim.y) * .22f; in.fireHeld = in.firePressed = hypotf(g.x - aim.x, g.y - aim.y) < 22 && t->z < 15.f; if (t->z < 5.6f) in.move = t->x > px ? -1.f : 1.f; }
        in.move += sinf(time_ * .6f) > .2f ? 1.f : sinf(time_ * .6f) < -.2f ? -1.f : 0.f; in.move = clampf(in.move, -1, 1); in.reload = mag == 0; in.nade = zs.size() > 7 && GetRandomValue(0, 200) == 0; in.weapon = -1; return in; }
    in.move = (float)(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - (float)(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
    in.fireHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT); in.firePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT); in.reload = IsKeyPressed(KEY_R); in.dash = IsKeyPressed(KEY_SPACE);
    in.nade = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_G); in.weapon = IsKeyPressed(KEY_ONE) ? 0 : IsKeyPressed(KEY_TWO) ? 1 : GetMouseWheelMove() != 0 ? 1 - weapon : -1; return in;
}


static bool legBack = false; // walking backwards: the same steps, played in reverse
static void updatePlayer(float dt, const Input& in) {
    kick = ease(kick, 0, 9, dt); recoil = std::max(0.f, recoil - dt * 6); flashT -= dt;
    if (hp <= 0) { pvx = ease(pvx, 0, 6, dt); pvz = 0; pAn.step(dt); deadT += dt; hurtT = std::max(0.f, hurtT - dt * .6f); reloadT = 0; if (deadT > 3.2f) state = OVER; return; }
    float want = in.move * (reloadT > 0 ? 2.5f : 3.4f); if (in.dash && dashCd <= 0 && fabsf(in.move) > .1f) { dashT = .62f; dashCd = 1.25f; dashDir = in.move > 0 ? 1.f : -1.f; reloadT = 0; pAn.go("roll", .08f, .06f); play(vStep, .7f, .8f); }
    if (dashT > 0) { dashT -= dt; want = dashDir * 5.2f; pvx = ease(pvx, want, 22, dt); if (dashT <= 0) pAn.go(moveAmt > .3f ? "jog" : "idle", .16f); } else pvx = ease(pvx, want, 11, dt); dashCd -= dt;
    float old = px; px = clampf(px + pvx * dt, -2.15f, 2.3f); if (px == old && fabsf(pvx) > .1f && (px < -2.1f || px > 2.25f)) pvx = 0; 
    if (tall) { // forward and back; a zombie right in front blocks the way
        float walk = in.walk != 0 ? in.walk : stepLeft > 0 ? stepDir : 0; stepLeft -= dt; pvz = ease(pvz, dashT > 0 ? 0 : walk * 2.8f * (reloadT > 0 ? .75f : 1.f), 14, dt); float front = WALK_FRONT; for (auto& z : zs) if (z.dead < 0 && fabsf(z.x - px) < .7f) front = std::min(front, z.z - (z.crawl >= 0 ? 1.35f : .95f));
        float was = plz; plz = clampf(plz + pvz * dt, WALK_BACK, std::max(plz, front)); plz = std::min(plz, WALK_FRONT); if (plz == was) pvz = 0;
    } else { plz = ease(plz, 4.2f, 6, dt); pvz = 0; }
    float spd = hypotf(pvx, pvz); pdir = spd < .25f ? 0 : pvx > 0 ? 1 : -1; moveAmt = ease(moveAmt, clampf(spd / 2.4f, 0, 1), 12, dt);
    if (pdir && dashT <= 0) { stepT -= spd * dt; if (stepT <= 0) { stepT = 1.05f; play(vStep, rnd(.9f, 1.1f), .35f); } }
    if (dashT <= 0) { const char* w = moveAmt > .25f ? "jog" : "idle"; pAn.go(w, .18f); pAn.step(dt, moveAmt > .25f ? clampf(spd / (clips["jog"].speed), .6f, 1.5f) * (legBack ? -1.f : 1.f) : 1); } else pAn.step(dt, 2.1f);
    fireT -= dt; hurtT = std::max(0.f, hurtT - dt * 1.6f); if (in.weapon >= 0 && in.weapon != weapon) { weapon = in.weapon; reloadT = 0; fireT = .3f; play(vSwap); }
    if (reloadT > 0) { reloadT -= dt; if (reloadT <= 0) { if (weapon == 0) mag = 30; else { int n = std::min(6 - shotMag, shells); shotMag += n; shells -= n; } } }
    else if (dashT <= 0) {
        bool can = weapon == 0 ? mag < 30 : (shotMag < 6 && shells > 0), empty = weapon == 0 ? mag == 0 : shotMag == 0;
        if (can && (in.reload || (empty && in.firePressed))) { reloadT = 1.35f; play(vReload); }
        else if ((weapon == 0 ? in.fireHeld : in.firePressed) && fireT <= 0) fire();
    }
    if (in.nade && dashT <= 0) throwNade();
}
static void poseSoldier(float dt) {
    const Model3& m = mSoldier; Pose P; pAn.pose(P); Body& b = pB; b.scale = 1.04f; bool aimed = hp > 0 && dashT <= 0; V3 root = W3(px, 0, plz);
    V3 r = rayOf(aim); aimPoint = view.eye + r * 14.f; float bt = 14; for (auto& z : zs) if (z.dead < 0) { int bn; float t = hitZombie(z, view.eye, r, bn); if (t > (tall ? plz + view.eye.z + .5f : 4.6f) && t < bt) { bt = t; aimPoint = view.eye + r * t; } } if (r.y < -.02f) { float t = view.eye.y / -r.y; if (t < bt) aimPoint = view.eye + r * std::max(t, 6.f); }
    V3 d = norm3(aimPoint - (root + V3{ 0, 1.42f, 0 })); if (hp > 0) { aimYaw += angDiff(atan2f(d.x, d.z), aimYaw) * (1 - expf(-22 * dt)); aimPitch = ease(aimPitch, asinf(clampf(d.y, -1, 1)), 22, dt); }
    float go = tall ? atan2f(pvx, -pvz) : pvx > 0 ? PI / 2 : -PI / 2, turn = angDiff(go, aimYaw); legBack = tall && pdir && dashT <= 0 && fabsf(turn) > (legBack ? 1.7f : 2.f); if (legBack) turn = angDiff(go + PI, aimYaw);
    float lw = aimYaw + (pdir ? clampf(turn, -1.15f, 1.15f) * moveAmt : .25f); if (dashT > 0) lw = dashDir > 0 ? PI / 2 : -PI / 2; if (hp > 0) legYaw += angDiff(lw, legYaw) * (1 - expf(-(dashT > 0 ? 30 : 13) * dt)); float fold = hp > 0 ? recoil * .035f : 0;
    Qt leg = rotY(legYaw), up = mulq(rotY(aimYaw - .22f), rotX(-aimPitch * .75f + .07f - fold)); static float ready = 1; ready = ease(ready, aimed ? 1.f : 0.f, 14, dt); Pose I; sample(clips["idle"], time_, I);
    for (int j = 0; j < NB; j++) { bool low = j == PELVIS || j >= LTHIGH; float w = low ? 0.f : j == SPINE ? .35f : j == SPINE1 ? .7f : 1.f; w *= ready; Qt a = mulq(leg, P.q[j]); if (w > 0) { Qt u = mulq(up, nlerp(I.q[j], P.q[j], moveAmt * .25f)); a = nlerp(a, u, w); } b.R[j] = mulq(a, m.A[j]); }
    if (ready > .5f) { Qt h = mulq(rotY(aimYaw), rotX(-aimPitch * .9f + .05f)); h = mulq(h, rotZ(.10f)); b.R[HEAD] = nlerp(b.R[HEAD], mulq(h, m.A[HEAD]), .85f); b.R[NECK] = nlerp(b.R[NECK], b.R[HEAD], .5f); } b.R[JAW] = b.R[HEAD];
    joints(m, b, root + rotq(leg, P.p) * (m.rest[0].y * b.scale) + V3{ 0, m.rest[0].y * b.scale - .02f, 0 }); if (dashT <= 0 && hp > 0) shift(b, { 0, -lowest(m, b) - (moveAmt > .25f ? clips["jog"].low * .4f : 0.f), 0 }); else { float lo = 1e9f; for (auto& h : b.h) lo = std::min(lo, h.y); if (lo < .07f) shift(b, { 0, .07f - lo, 0 }); }
    Qt fl = rotY(aimYaw), g = mulq(fl, rotX(-aimPitch)); V3 C{ b.h[SPINE2].x, b.h[RUARM].y, b.h[SPINE2].z }; float rl = reloadT > 0 ? 1 - reloadT / 1.35f : 0, low = reloadT > 0 ? sinf(clampf(rl * 1.15f, 0, 1) * PI) : 0; low = clampf(low * 1.6f, 0, 1); low = std::max(low, clampf((fireT > .06f && weapon == 1 ? sinf((.75f - fireT) / .75f * PI) * .22f : 0), 0, 1)); static float swing = 0; swing = ease(swing, weapon ? 1 : 0, 9, dt); float sw = sinf(swing * PI);
    V3 off = mix3({ -.155f, -.035f, .315f }, { -.10f, -.19f, .29f }, low); off.y -= sw * .3f; off.x += sinf(bobT * 2) * .006f * moveAmt; off.y += cosf(bobT * 4) * .006f * moveAmt + sinf(time_ * 1.7f) * .003f; off.z -= recoil * .028f; V3 gp = C + rotq(g, off); V3 gd = norm3(aimPoint - gp); Qt gr = mulq(lookq(gd), mulq(rotX(-recoil * .02f + low * -.22f + sw * .6f), rotZ(low * -.5f)));
    if (ready > .05f) {
        V3 hr = gp + rotq(gr, { -.008f, -.03f, -.03f }), hl; V3 fore = weapon ? V3{ .012f, .035f, .40f } : V3{ .012f, .035f, .33f }; if (weapon && fireT > .1f && fireT < .6f) fore.z -= .09f * sinf((.6f - fireT) / .5f * PI);
        V3 magp{ .02f, -.10f, .14f }, belt{ .12f, -.42f, -.02f }; if (reloadT > 0) { float t = rl; fore = t < .18f ? mix3(fore, magp, t / .18f) : t < .42f ? mix3(magp, belt, (t - .18f) / .24f) : t < .66f ? mix3(belt, magp, (t - .42f) / .24f) : t < .78f ? magp : mix3(magp, fore, (t - .78f) / .22f); } hl = gp + rotq(gr, fore) + rotq(g, { .02f, -.02f, 0 });
        hr = mix3(b.h[RHAND], hr, ready); hl = mix3(b.h[LHAND], hl, ready); ik(m, b, RUARM, hr, C + rotq(fl, { -.75f, -.62f, -.12f })); ik(m, b, LUARM, hl, C + rotq(fl, { .45f, -.85f, .10f }));
    }
    if (ready < .5f) { gp = b.h[RHAND]; gr = nlerp(mulq(b.R[RHAND], inv(m.A[RHAND])), gr, 0); gr = mulq(gr, rotY(-PI / 2)); } gunPos = gp; gunRot = gr; gunDir = rotq(gr, { 0, 0, 1 }); muzzleW = gp + rotq(gr, { 0, weapon ? .092f : .078f, .82f }); matrices(m, b);
}
static float stagger(const Zombie& z) { return z.kind == RUNNER ? 0.f : sstep(.90f, .985f, sinf(time_ * .62f + z.seed * 7)); } // now and then a zombie almost falls
static float stride(const Zombie& z) { return z.an.c && z.an.c->n > 1 ? z.an.t * z.an.c->fps / z.an.c->n * 2 * PI : 0; }
// Crawling, moved by simple physics: gravity pulls the body down, hands grip a fixed spot of the road, legs are loose and drag behind.
static float bodyUnder(const Zombie& me, V3 p) { // height of a corpse lying at this place
    float h = 0; for (auto& q : zs) if (&q != &me && q.dead > 1.2f && q.dead < 9.5f) for (int j : { PELVIS, SPINE2, LCALF, RCALF }) { float x = q.b.h[j].x - p.x, y = q.b.h[j].z - p.z, r = j < LTHIGH ? .075f : .03f; h = std::max(h, (j < LTHIGH ? .20f : .10f) * q.scale * expf(-(x * x + y * y) / r)); } return h;
}
static void crawlPose(Zombie& z, float dt) {
    const Model3& m = mZ[z.skin]; Body& b = z.b; float s = b.scale, t0 = z.crawl, sgn = z.side > 0 ? 1.f : -1.f, w = z.cph * 2 * PI;
    float k1 = clampf(t0 / .32f, 0, 1), k2 = clampf((t0 - .22f) / .52f, 0, 1), hit = t0 - .74f; k1 *= k1; k2 = powf(k2, 2.3f); // free fall: slow at first, then faster and faster
    float bounce = hit > 0 && hit < 1 ? expf(-7 * hit) * sinf(hit * 17) * 9 : 0, dd = z.dead >= 0 ? clampf(z.dead / .30f, 0, 1) : 0; dd *= dd; float flop_ = z.dead > .30f && z.dead < 1.3f ? expf(-9 * (z.dead - .3f)) * sinf((z.dead - .3f) * 20) * 5 : 0, up = (1 - dd) * (.72f + .42f * z.rise);
    Qt yw = rotY(z.yaw); V3 F = rotq(yw, { 0, 0, 1 }), pos = W3(z.x, z.y, z.z); auto X = [](float d) { return rotX(d * DEG2RAD); }; Qt kn[NB], pr[NB]; float sway = sinf(w) * .15f * (1 - dd);
    float gp = bodyUnder(z, pos + F * (.34f * s)), gc = bodyUnder(z, pos + F * (.80f * s)), tilt = -clampf((gc - gp) / .46f, -.5f, .5f) * RAD2DEG - bounce - flop_;
    Qt S = mulq(rotY(sway * .6f), rotZ(-sway * .5f)), S2 = mulq(rotY(-sway), rotZ(sway * .9f)); float ch = 88 - 30 * up + tilt;
    for (int j = 0; j < NB; j++) { kn[j] = X(24); pr[j] = mulq(S2, X(ch)); }
    kn[PELVIS] = X(6); kn[SPINE] = X(12); kn[SPINE1] = X(20); pr[PELVIS] = mulq(S, X(88 + tilt * .5f)); pr[SPINE] = mulq(S, X(88 - 10 * up + tilt)); pr[SPINE1] = X(88 - 22 * up + tilt); pr[NECK] = mulq(S2, X(88 - 45 * up + tilt));
    for (int j : { LUARM, LFARM, LHAND, RUARM, RFARM, RHAND }) { kn[j] = mulq(X(-14), rotZ(j < RCLAV ? -1.1f : 1.1f)); pr[j] = mulq(S2, mulq(X(ch), rotZ(j < RCLAV ? 1.9f : -1.9f))); }
    for (int l = 0; l < 2; l++) { int t = l ? RTHIGH : LTHIGH; float sg = l ? -1.f : 1.f; bool lame = sg == sgn; float e = .5f + .5f * sinf(w + 1), a = lame ? .10f : .30f + .70f * e, k = lame ? -.08f : .25f + 1.45f * e;
        kn[t] = X(-4); kn[t + 1] = X(86); kn[t + 2] = kn[t + 3] = X(140); pr[t] = mulq(S, mulq(X(84), rotZ(sg * a))); pr[t + 1] = mulq(S, mulq(X(86), rotZ(sg * (a - k)))); pr[t + 2] = pr[t + 3] = mulq(pr[t + 1], mulq(rotY(sg * (lame ? .7f : .3f)), X(58))); }
    V3 to = norm3(W3(px, 1.35f, plz) - (pos + F * (.95f * s) + V3{ 0, .42f * s, 0 })); to.y = std::min(to.y, .62f); to = norm3(to);
    for (int j = 0; j < NB; j++) { Qt q = nlerp(nlerp(z.from[j], mulq(mulq(yw, kn[j]), m.A[j]), k1), mulq(mulq(yw, pr[j]), m.A[j]), k2); float lw = j >= SPINE1 && j <= RHAND ? .55f : 0; b.R[j] = lw > 0 ? mulq(rotv(z.lean * lw), q) : q; }
    Qt look = mulq(mulq(lookq(to), mulq(X(10 - 14 * z.rise), rotZ(sinf(z.seed + time_ * 1.1f) * .16f + sgn * .16f + sinf(w) * .10f))), m.A[HEAD]), flop = mulq(mulq(yw, mulq(X(82), rotY(sgn * 1.0f))), m.A[HEAD]); b.R[HEAD] = mulq(rotv(z.lean * .5f), nlerp(b.R[HEAD], nlerp(look, flop, dd), std::max(.55f * k1, k2 * .92f))); b.R[NECK] = nlerp(b.R[NECK], b.R[HEAD], .35f * (1 - dd));
    b.R[JAW] = mulq(b.R[HEAD], rotX(.24f + .12f * sinf(time_ * 3.3f + z.seed) * (1 - dd) + (z.atk >= 0 ? .2f : 0)));
    V3 hip = pos + z.hip0 * (1 - k1) + F * (.34f * s * k2); hip.y = 1; joints(m, b, hip);
    float lo = 1e9f; for (int j = 0; j < NB; j++) { if ((j >= LUARM && j <= RHAND && j != RCLAV) || (k2 >= 1 && j >= LTHIGH)) continue; float r = j == HEAD ? .085f : j <= SPINE2 ? .125f : j == LFOOT || j == RFOOT ? .06f : j == LTOE || j == RTOE ? .025f : .065f; lo = std::min(lo, b.h[j].y - r * s - (j <= SPINE1 ? gp : j < LTHIGH ? gc : 0)); }
    shift(b, { 0, z.y - lo, 0 });
    if (hit > 0 && !z.thud) { z.thud = true; play(vStep, .5f, .2f); for (int i = 0; i < 5; i++) part(5, b.h[SPINE2] + V3{ rnd(-.25f, .25f), -.15f, rnd(-.1f, .25f) }, { rnd(-.6f, .6f), rnd(.1f, .4f), rnd(-.1f, .6f) }, rnd(.5f, .9f), rnd(.2f, .36f), { .24f, .22f, .19f }, .35f, rnd(0, 360), rnd(-40, 40)); z.rise = 0; }
    // legs: loose sticks with weight. The lame one only trails, the other still has some strength.
    if (k2 >= 1) for (int l = 0; l < 2; l++) { int t = l ? RTHIGH : LTHIGH; V3 *p = z.leg + l * 2, *o = z.legP + l * 2; if (!z.legOn) for (int i = 0; i < 2; i++) p[i] = o[i] = b.h[t + 1 + i];
        float l1 = Vector3Length(m.rest[t + 1] - m.rest[t]) * s, l2 = Vector3Length(m.rest[t + 2] - m.rest[t + 1]) * s, h = std::min(dt, .033f), mus = (l ? -1.f : 1.f) == sgn || z.dead >= 0 ? 0.f : 1 - expf(-9 * h); V3 H = b.h[t]; const float R[2] = { .065f * s, .055f * s };
        for (int i = 0; i < 2; i++) { V3 v = p[i] - o[i]; float g = bodyUnder(z, p[i]) + R[i]; float fr = expf(-(p[i].y < g + .012f ? 14.f : 1.5f) * h); v.x *= fr; v.z *= fr; float mx = .09f; if (Vector3Length(v) > mx) v = norm3(v) * mx; o[i] = p[i]; p[i] = p[i] + v + V3{ 0, -9.8f * h * h, 0 }; p[i] = mix3(p[i], b.h[t + 1 + i], mus); }
        for (int it = 0; it < 6; it++) { p[0] = H + norm3(p[0] - H) * l1; V3 d = p[1] - p[0]; float L = Vector3Length(d); V3 e = d * ((L - l2) / std::max(L, .01f)); p[0] = p[0] + e * .35f; p[1] = p[1] - e * .65f; V3 a = p[1] - H; float A = Vector3Length(a), mn = (mus > 0 ? .55f : .86f) * (l1 + l2); if (A < mn) p[1] = p[1] + a * ((mn - A) / std::max(A, .01f)); // a knee bends only so far
            for (int i = 0; i < 2; i++) { p[i].y = std::max(p[i].y, bodyUnder(z, p[i]) + R[i]); float back = dot3(p[i] - H, F), lim = -.15f * s * (i + 1); if (back > lim) p[i] = p[i] + F * (lim - back); } }
        p[0] = H + norm3(p[0] - H) * l1; p[1] = p[0] + norm3(p[1] - p[0]) * l2;
        Qt d1 = fromTo(b.h[t + 1] - H, p[0] - H), d2 = fromTo(b.h[t + 2] - b.h[t + 1], p[1] - p[0]); b.R[t] = mulq(d1, b.R[t]); b.R[t + 1] = mulq(d2, b.R[t + 1]); b.R[t + 2] = mulq(d2, b.R[t + 2]); b.R[t + 3] = mulq(d2, b.R[t + 3]); b.h[t + 1] = p[0]; b.h[t + 2] = p[1]; b.h[t + 3] = p[1] + rotq(b.R[t + 2], m.rest[t + 3] - m.rest[t + 2]) * s; }
    if (k2 >= 1) z.legOn = true;
    for (int i = 0; i < 2; i++) { int k = i ? RUARM : LUARM; float sg = i ? -1.f : 1.f, c = frac(z.cph + (i ? .5f : 0.f)); V3 Sh = b.h[k], front = Sh + rotq(yw, { sg * (.10f + .06f * z.rise), 0, .50f }) * s; front.y = bodyUnder(z, front) + .035f * s; bool grab = z.atk >= 0 && sg == sgn && z.dead < 0;
        if (k2 < 1 || !z.legOn) { z.hand[i] = z.lift[i] = mix3(b.h[k + 2], front, k2); z.grip[i] = false; } // the arms go out to break the fall
        else if (z.dead >= 0) { z.hand[i].y = std::max(bodyUnder(z, z.hand[i]) + .035f * s, z.hand[i].y - 9.8f * z.dead * dt); z.grip[i] = true; }
        else if (c < .46f && !grab) { if (!z.grip[i]) { z.grip[i] = true; z.hand[i].y = front.y; } z.lift[i] = z.hand[i]; } // holds on to one spot of the road
        else { z.grip[i] = false; float u = clampf((c - .46f) / .50f, 0, 1), e = u * u * (3 - 2 * u); V3 g = mix3(z.lift[i], front, e); g.y += .15f * s * sinf(u * PI); if (grab) { float a = clampf(z.atk / 1.15f, 0, 1), hh = sinf(a * PI); V3 leg = Sh + rotq(yw, { 0, 0, .56f }) * s; leg.y = (.62f - .25f * a) * s; g = mix3(z.lift[i], leg, hh); } z.hand[i] = g; }
        V3 tg = z.hand[i], a = tg - Sh; float far_ = .60f * s; V3 fl{ a.x, 0, a.z }; float fd_ = Vector3Length(fl); if (z.dead < 0 && z.legOn && fd_ > far_) { tg = Sh + fl * (far_ / fd_); tg.y = z.hand[i].y; z.hand[i] = tg; } // too far: the grip slips
        ik(m, b, k, tg, Sh + rotq(yw, { sg * .8f, .28f * (1 - dd), -.15f }) * s); V3 d0 = m.rest[k + 2] - m.rest[k + 1], fdir = norm3(rotq(yw, { -sg * .15f, grab ? .25f : z.grip[i] ? -.10f : -.45f, 1 })); b.R[k + 2] = nlerp(b.R[k + 2], mulq(fromTo(rotq(b.R[k + 2], d0), fdir), b.R[k + 2]), k2); }
    matrices(m, b);
}
static void animate(Zombie& z, float dt) {
    const Model3& m = mZ[z.skin]; Pose P; z.an.pose(P); Body& b = z.b; b.scale = z.scale; bool alive = z.dead < 0 && z.down < 0; Qt yw = rotY(z.yaw);
    V3 acc = z.lean * -95.f + z.leanV * -9.f; z.leanV = z.leanV + acc * dt; z.lean = z.lean + z.leanV * dt; float l = Vector3Length(z.lean); if (l > .95f) z.lean = z.lean * (.95f / l);
    if (z.crawl >= 0) { crawlPose(z, dt); return; }
    V3 root = W3(z.x, z.y, z.z), to = norm3(W3(px, 1.45f, plz) - (root + V3{ 0, 1.55f * z.scale, 0 }));
    // every zombie is broken in its own way: limp, hanging head, sudden twitches, one arm up
    float s1 = frac(z.seed * .37f), s2 = frac(z.seed * .71f), s3 = frac(z.seed * 1.13f), big = z.kind == BRUTE || z.kind == BOSS ? 1.f : 0.f, tw = sstep(.72f, .95f, sinf(time_ * 1.3f + z.seed * 5) * sinf(time_ * .77f + z.seed * 3)) * sinf(time_ * 29 + z.seed), st = stagger(z), sgn = z.side > 0 ? 1.f : -1.f; V3 keep = z.lean;
    if (alive) { V3 F = rotq(yw, { 0, 0, 1 }), X = rotq(yw, { 1, 0, 0 }); float ph = stride(z), lm = z.kind == RUNNER ? .03f : .05f + .10f * s1 + big * .03f; z.lean = z.lean + F * (sinf(ph + s2 * 6) * lm + sgn * .10f * s3 + tw * .07f) + X * (.05f + .13f * s2 + big * .13f + st * .32f); }
    for (int j = 0; j < NB; j++) { float w = j == SPINE ? .3f : j == SPINE1 ? .6f : j >= SPINE2 && j <= RHAND ? 1.f : j == PELVIS ? .06f : 0.f; Qt q = mulq(yw, P.q[j]); if (w > 0) q = mulq(rotv(z.lean * w), q); if (j == HEAD) q = mulq(rotv(z.lean * .5f), q); b.R[j] = mulq(q, m.A[j]); }
    if (alive) { Qt face = mulq(lookq(to), mulq(rotX((.10f + .34f * s1) * (1 - z.near_ * .8f)), rotZ(sinf(z.seed + time_ * .9f) * .14f + sgn * (.10f + .30f * s3) + tw * .24f))); b.R[HEAD] = nlerp(b.R[HEAD], mulq(rotv(z.lean), mulq(face, m.A[HEAD])), .62f); b.R[NECK] = nlerp(b.R[NECK], b.R[HEAD], .3f); }
    float open = z.dead >= 0 ? .30f : .16f + .09f * sinf(time_ * 3.1f + z.seed) + (z.atk >= 0 ? .3f : 0) + z.near_ * .1f; b.R[JAW] = mulq(b.R[HEAD], rotX(open));
    V3 rest0 = m.rest[0] * z.scale; joints(m, b, root + rotq(yw, P.p) * rest0.y + rotq(yw, { rest0.x, 0, rest0.z }) + V3{ 0, rest0.y, 0 });
    z.lean = keep;
    float reach = alive && z.atk < 0 ? clampf(z.near_ * .85f + (z.kind == RUNNER ? .55f : 0), 0, .95f) : 0; if (alive && z.atk < 0) for (int k : { LUARM, RUARM }) { float sg = k == LUARM ? 1.f : -1.f, len = .56f * z.scale, rc = std::max(reach, s2 > .45f && sg * sgn > 0 ? .30f + .35f * s3 + tw * .15f : 0.f); if (rc < .02f) continue; V3 S = b.h[k], t = S + rotq(yw, { sg * .02f + sinf(time_ * 2.3f + z.seed + sg) * .07f, (.02f + sinf(time_ * 3.1f + z.seed * 2 + sg * 1.4f) * .10f) - .10f * (sg * z.side > 0 ? 1.f : 0.f), 1 }) * (len * (.82f + .1f * sinf(time_ * 2.7f + sg + z.seed))); ik(m, b, k, mix3(b.h[k + 2], t, rc), S + rotq(yw, { sg * .5f, -.55f, .1f }) * z.scale); }
    if (alive) { bool run = z.kind == RUNNER && z.an.c->speed > 2; shift(b, { 0, run ? -z.an.c->low * z.scale : -lowest(m, b), 0 }); }
    else { float lo = 1e9f; for (int j = 0; j < NB; j++) { float r = j == HEAD ? .10f : j == PELVIS || j == SPINE1 || j == SPINE2 ? .115f : j == LFOOT || j == RFOOT ? .07f : .045f; lo = std::min(lo, b.h[j].y - r * z.scale); } if (lo < 0) shift(b, { 0, -lo, 0 }); }
    matrices(m, b);
}
static void updateZombies(float dt) {
    static std::vector<Obst> ob; ob.clear(); for (auto& p : props) if (!p.gone && (!p.dyn || Vector3Length(p.v) < 1.5f)) ob.push_back(obstOf(p));
    for (size_t i = 0; i < zs.size(); i++) {
        Zombie& z = zs[i]; if (z.gibbed) continue; z.flash = std::max(0.f, z.flash - dt * 7); z.stun -= dt; z.age += dt; z.burn -= dt; if (z.burn > 0 && rnd(0, 1) < dt * 9) part(6, z.b.h[SPINE1] + V3{ rnd(-.2f, .2f), 0, rnd(-.2f, .2f) }, { rnd(-.3f, .3f), rnd(.8f, 1.8f), rnd(-.2f, .2f) }, rnd(.6f, 1.3f), .012f, { 9, 3.6f, .9f });
        if (z.dead >= 0 || z.down >= 0) { // falling or lying: carried by the force of the shot
            bool air = z.y > 0 || z.vy > 0; z.vy -= 9.8f * dt; z.y = std::max(0.f, z.y + z.vy * dt); if (z.y <= 0) z.vy = 0; float fr = air ? .4f : 4.5f; z.vx = ease(z.vx, 0, fr, dt); z.vz = ease(z.vz, 0, fr, dt); z.x = clampf(z.x + z.vx * dt, -3.4f, 5); z.z = std::max(4.9f, z.z + z.vz * dt); z.an.step(dt, z.dead >= 0 ? 1.12f : 1);
            if (z.dead >= 0) { if (z.dead < 2.8f && z.dead + dt >= 2.8f && z.b.h[HEAD].y > .55f * z.scale) { uprightDead++; if (demo > 0) printf("up skin=%d kind=%d head=%.2f crawl=%.2f y=%.2f clip=%s t=%.2f\n", z.skin, z.kind, z.b.h[HEAD].y, z.crawl, z.y, z.an.c == &clips["knock"] ? "knock" : z.an.c == &clips["death1"] ? "death1" : z.an.c == &clips["death2"] ? "death2" : "other", z.an.t); } z.dead += dt; if (z.crawl >= 0) z.crawl += dt; if (z.dead > .9f && !z.pooled) { z.pooled = true; V3 c = z.b.h[SPINE2]; Decal d{ c.x, -c.z, rnd(.5f, .75f) * z.scale, rnd(.4f, .6f) * z.scale, rnd(0, 360), .95f, .75f, GetRandomValue(0, 3), { .045f, .002f, .002f } }; d.grow = .15f; decals.push_back(d); play(vStep, .55f, .3f); } }
            else { z.down += dt; if (z.down > 1.5f && z.an.c != &clips["getup"]) z.an.go("getup", .35f); if (z.down > 2.9f) { z.down = -1; z.an.go(z.walk, .3f); } }
            if (z.crawl >= 0) { float mz = plz + 1.2f; if (z.z < mz) z.z = ease(z.z, mz, 5, dt); }
            animate(z, dt); continue; }
        bool cr = z.crawl >= 0; if (cr) { z.crawl += dt; crawlMax = std::max(crawlMax, z.crawl); }
        bool still = cr && z.crawl < .95f; float sp = cr ? 1.f : z.speed * (z.z > 13 ? 1.7f : 1.f) * (z.kind == RUNNER ? 1.f : (1 + .30f * sinf(stride(z))) * (1 - .6f * stagger(z))), vx = 0, vz = 0, near_ = clampf((15 - z.z) / 8, 0, 1), tx = px * near_ + z.side * roadHalf() * .8f * (1 - near_) + z.side * .95f * near_, dx = tx - z.x; z.near_ = ease(z.near_, clampf((9.5f - z.z) / 3.2f, 0, 1), 4, dt);
        if (z.atk >= 0) { z.atk += dt; still = true; if (!z.hitDone && z.atk > .55f) { z.hitDone = true; if (fabsf(z.x - px) < 1.4f * z.scale && z.z - plz < 1.9f * std::max(1.f, z.scale)) hurtPlayer(cr ? 6.f : z.kind == WALKER ? 10.f : z.kind == RUNNER ? 8.f : z.kind == BRUTE ? 22.f : 32.f); } if (z.atk > 1.15f) { z.atk = -1; z.hitDone = false; z.stun = rnd(.15f, .5f); z.an.go("zidle", .25f); } }
        else if (z.stun > 0) still = true;
        else if (!still) {
            if (cr) tx = px + (z.side > 0 ? .62f : -.62f) * near_ + z.side * .6f * (1 - near_), dx = tx - z.x;
            int ahead = 0; for (auto& q : zs) ahead += &q != &z && q.dead < 0 && q.crawl < 0 && q.z < z.z - .02f; if (cr) ahead = 0; float reach = (plz + .95f) + (cr ? .62f : (ahead / 3) * 1.05f); // three attack, the others wait their turn behind
            if (z.z > reach + .05f) { vz = -sp; vx = clampf(dx * 1.2f, -sp * .75f, sp * .75f); } else if (fabsf(z.x - px) > (cr ? .95f : 1.15f)) vx = clampf((px - z.x) * 3, -sp * .8f, sp * .8f); else if (ahead >= 3) still = true; else { z.atk = 0; still = true; z.an.go("zscratch", .16f, .12f); z.an.t = .12f; if (rnd(0, 1) < .5f) groan(.6f); }
            for (size_t j = 0; j < zs.size(); j++) if (j != i && zs[j].dead < 0) { float ax = z.x - zs[j].x, az = z.z - zs[j].z, d2 = ax * ax + az * az; if (d2 < 1.f && d2 > 1e-4f) { float k = (1.f - d2) * 2.2f; vx += ax / sqrtf(d2) * k; vz += az / sqrtf(d2) * k * .6f; } }
            for (auto& o : ob) { float ah = z.z - o.z, ex = z.x - o.x, w = o.hw + .42f; if (ah > -o.hd && ah < o.hd + 2.6f && fabsf(ex) < w) { float s = o.x < -2.2f ? 1.f : o.x > 3 ? -1.f : fabsf(ex) < .12f ? (z.side > 0 ? 1.f : -1.f) : ex > 0 ? 1.f : -1.f, k = 1 - clampf((ah - o.hd) / 2.6f, 0, 1); vx = vx * (1 - k) + s * sp * (.35f + k * .75f); if (ah < o.hd + .5f) vz *= .35f; } }
        }
        if (cr) { if (z.z < z.bestZ - .15f || z.z < (plz + .95f) + 1.3f) { z.bestZ = std::min(z.bestZ, z.z); z.stuck = 0; } else if (!still) z.stuck += dt; if (z.stuck > 2) { vx = clampf((.5f - z.x) * 2, -sp, sp); vz = fabsf(z.x - .5f) > .5f ? .25f * sp : -sp; if (z.stuck > 6) { z.stuck = 0; z.bestZ = z.z; } } } // caught on something: back off to the middle of the road
        float ax = still ? 0 : vx, az = still ? 0 : vz; if (cr) { // each arm pulls in turn, the road brakes all the time
            float power = z.kind == RUNNER ? 1.35f : 1.f, len = hypotf(ax, az), pull = 0; if (z.z > 12) power *= 1.3f; if (len > .05f && z.crawl > 1.1f) { z.cph += dt * .60f * sqrtf(power); for (float o : { 0.f, .5f }) { float c = frac(z.cph + o); if (c < .5f) pull += sinf(c * 2 * PI); } }
            z.rise = ease(z.rise, pull, 9, dt); if (len > .05f) { z.vx += ax / len * pull * 11 * power * dt; z.vz += az / len * pull * 11 * power * dt; } float v = hypotf(z.vx, z.vz); if (v > 1e-4f) { float k = std::max(0.f, v - (4.6f + 3 * v) * dt) / v; z.vx *= k; z.vz *= k; } }
        else { z.vx = ease(z.vx, ax, 7, dt); z.vz = ease(z.vz, az, 7, dt); } z.x += z.vx * dt; z.z = std::max((plz + .95f) - .25f, z.z + z.vz * dt); if (z.z > 7) z.x = clampf(z.x, -3.1f, 4.0f);
        for (auto& q : zs) if (&q != &z && q.dead < 0 && q.down < 0) { float ex = z.x - q.x, ez = z.z - q.z, d = hypotf(ex, ez), m = .31f * (z.scale + q.scale); if (d < m && d > .01f) { float k = (m - d) * std::min(.5f, dt * 8) / d; z.x += ex * k; z.z = std::max((plz + .95f) - .25f, z.z + ez * k); } } // bodies do not pass through each other
        for (auto& o : ob) { float ex = z.x - o.x, ez = z.z - o.z, w = o.hw + .24f, h = o.hd + .24f; if (fabsf(ex) < w && fabsf(ez) < h) { float qx = w - fabsf(ex), qz = h - fabsf(ez); if (qx < qz) z.x += (ex > 0 ? qx : -qx) * std::min(1.f, dt * 12); else z.z += (ez > 0 ? qz : -qz) * std::min(1.f, dt * 12); if (o.pr->dyn) push(const_cast<Prop&>(*o.pr), o.pr->p, { -ex * .02f, 0, .03f }); } }
        if (cr) { float mz = plz + (fabsf(z.x - px) < .75f ? 1.5f : 1.2f) * std::min(z.scale, 1.2f); if (z.z < mz) z.z = ease(z.z, mz, 5, dt); } // it lies in front of the soldier, not through the legs
        float mv = hypotf(z.vx, z.vz), face = atan2f(px - z.x, std::max(.2f, z.z - plz)), dir = mv > .3f ? atan2f(z.vx, -z.vz) : face; z.yaw += clampf(angDiff(dir * (1 - z.near_ * .6f) + face * z.near_ * .6f, z.yaw), -4 * dt, 4 * dt);
        if (cr) { z.trail += mv * dt; if (z.trail > .20f && z.crawl > .9f) { z.trail = 0; V3 c = z.b.h[PELVIS]; Decal d{ c.x + rnd(-.05f, .05f), -c.z + .12f, rnd(.10f, .17f), rnd(.20f, .30f), z.yaw * RAD2DEG + rnd(-14, 14), rnd(.55f, .85f), .5f, GetRandomValue(0, 3), { .05f, .003f, .003f } }; decals.push_back(d); } } // leaves a trail of blood
        if (z.atk < 0) { if (mv > .22f || z.stun <= 0) z.an.go(z.walk, .25f, rnd(0, 1)); else z.an.go("zidle", .22f); } z.an.step(dt, z.an.c->loop && z.an.c != &clips["zidle"] ? clampf(mv / (z.an.c->speed * z.scale), .45f, 1.9f) : z.atk >= 0 ? 1.45f : 1); animate(z, dt);
    }
    int bodies = 0; for (size_t i = zs.size(); i-- > 0;) if (zs[i].dead >= 0 && ++bodies > 12 && zs[i].dead > 2.5f && zs[i].dead < 9) zs[i].dead = 9; // many bodies: the extra ones fade away earlier
    zs.erase(std::remove_if(zs.begin(), zs.end(), [](const Zombie& z) { return z.dead > 11 || z.gibbed; }), zs.end());
}
static void updateProps(float dt) {
    for (size_t i = 0; i < props.size(); i++) { Prop& p = props[i]; if (p.gone) continue; if (p.fuse >= 0) { p.fuse -= dt; if (p.fuse <= 0) { V3 c = p.p; p.gone = true; p.fuse = -1; explode(c, 1.12f); continue; } } if (!p.dyn || p.sleep) continue;
        V3 e = (p.m->hi - p.m->lo) * (.5f * p.s); float I = (e.x * e.x + e.y * e.y + e.z * e.z) * .42f; bool round_ = p.m == &propModels["Barrel_01"] || p.m == &propModels["Barrel_02"] || p.m == &propModels["old_tyre"];
        for (int s = 0; s < 4; s++) { float h = dt / 4; p.v.y -= 9.8f * h; p.p = p.p + p.v * h; Qt dq = rotv(p.w * h); p.q = mulq(dq, p.q); float n = 1 / sqrtf(p.q.x * p.q.x + p.q.y * p.q.y + p.q.z * p.q.z + p.q.w * p.q.w); p.q = { p.q.x * n, p.q.y * n, p.q.z * n, p.q.w * n };
            for (int c = 0; c < 16; c++) { V3 l; if (round_) { float a = (c & 7) * PI / 4, r = std::max(e.x, 1e-3f); if (p.m == &propModels["old_tyre"]) l = { cosf(a) * e.x, sinf(a) * e.y, c < 8 ? e.z : -e.z }; else l = { cosf(a) * r, c < 8 ? e.y : -e.y, sinf(a) * r }; } else { if (c > 7) break; l = { c & 1 ? e.x : -e.x, c & 2 ? e.y : -e.y, c & 4 ? e.z : -e.z }; }
                V3 r = rotq(p.q, l), w = p.p + r; if (w.y >= 0) continue; p.p.y -= w.y * .5f; V3 vp = p.v + Vector3CrossProduct(p.w, r); if (vp.y < 0) { V3 rn = Vector3CrossProduct(r, { 0, 1, 0 }); float j = -(vp.y < -1 ? 1.32f : 1.f) * vp.y / (1 + dot3(rn, rn) / I); if (vp.y < -2.2f && s == 0) play(vStep, .5f, .5f); p.v.y += j; p.w = p.w + rn * (j / I); V3 t{ -vp.x, 0, -vp.z }; float tl = Vector3Length(t); if (tl > 1e-4f) { t = t * (1 / tl); V3 rt = Vector3CrossProduct(r, t); float f = std::min(.55f * j, tl / (1 + dot3(rt, rt) / I)); p.v = p.v + t * f; p.w = p.w + rt * (f / I); } } } }
        p.w = p.w * (1 - .9f * dt); p.v = p.v * (1 - .25f * dt); if (p.p.x < -3.7f) { p.p.x = -3.7f; p.v.x = fabsf(p.v.x) * .4f; } if (p.p.x > 6.5f) { p.p.x = 6.5f; p.v.x = -fabsf(p.v.x) * .4f; } if (p.p.z > -5) { p.p.z = -5; p.v.z = -fabsf(p.v.z) * .4f; } if (Vector3Length(p.v) < .09f && Vector3Length(p.w) < .22f && p.p.y < e.x + e.y) p.sleep = true; }
}
static void updateWorld(float dt) {
    waveAge += dt; updateGibs(dt); static std::vector<V3> smokeAt; smokeAt.clear();
    for (auto& p : parts) { p.life += dt; p.p = p.p + p.v * dt; p.rot += p.vr * dt; if (p.type == 9 && p.size > .045f && p.life < .7f && p.v.y != 0 && rnd(0, 1) < dt * 45) smokeAt.push_back(p.p); if (p.type == 0 || p.type == 2 || p.type == 4 || p.type >= 8) p.v.y -= 9.8f * dt; if (p.type == 1 || p.type == 3 || p.type == 5) { p.v = p.v * (1 - 1.5f * dt); if (p.type == 1) p.v = p.v + V3{ .18f, .32f, 0 } * dt; } if (p.type == 6) p.v = p.v + V3{ sinf(p.life * 9 + p.max * 40) * 2.5f, .3f, cosf(p.life * 7 + p.max * 70) * 2 } * dt;
        if (p.type == 7) { p.v.x = .5f + .6f * sinf(p.life * .7f + p.size * 90); p.v.y = .25f * sinf(p.life * 1.3f + p.size * 50) - (p.p.y > .25f ? .15f : 0); p.p.y = std::max(p.p.y, .02f); p.v.z = gust * (.7f + .6f * frac(p.size * 531)); if (fabsf(gust) > .6f) p.v.y += fabsf(gust) * .25f * (.5f + .5f * sinf(p.life * 5 + p.size * 300)); }
        if (p.p.y < 0 && p.type == 0) { if (rnd(0, 1) < .4f) { float s = p.size * rnd(1.6f, 4.5f); decals.push_back({ p.p.x, -p.p.z, s, s * 1.3f, rnd(0, 360), .95f, .5f, GetRandomValue(0, 3), { .055f, .003f, .003f } }); } p.life = 99; }
        else if (p.type >= 8 && p.p.y < p.size * .6f) { if (p.type == 8 && p.v.y < -1.5f) { float s = p.size * rnd(2, 4); decals.push_back({ p.p.x, -p.p.z, s, s * 1.3f, rnd(0, 360), .95f, .5f, GetRandomValue(0, 3), { .055f, .003f, .003f } }); } p.p.y = p.size * .6f; float b = p.type == 9 ? .38f : .16f; p.v = { p.v.x * .55f, fabsf(p.v.y) * b, p.v.z * .55f }; p.vr *= .5f; if (p.v.y < .3f) { p.v = {}; p.vr = 0; } }
        else if (p.p.y < .02f && (p.type == 4 || p.type == 2)) { p.p.y = .02f; p.v = { p.v.x * .5f, fabsf(p.v.y) * .35f, p.v.z * .5f }; p.vr *= .45f; if (p.type == 4 && p.v.y < .2f) { p.v = {}; p.vr = 0; } } }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Part& p) { return p.life >= p.max; }), parts.end());
    for (V3 c : smokeAt) part(1, c, { rnd(-.1f, .1f), .1f, 0 }, rnd(.5f, 1.1f), rnd(.10f, .2f), { .12f, .11f, .10f }, .32f, rnd(0, 360), rnd(-40, 40));
    for (auto& d : decals) { d.age += dt; d.grow = std::min(1.f, d.grow + dt * .22f); } if (decals.size() > 320) decals.erase(decals.begin(), decals.begin() + (decals.size() - 320));
    for (auto& n : nades) { n.t -= dt; n.p = n.p + n.v * dt; n.v.y -= 9.8f * dt; n.q = mulq(rotv(V3{ -9, 2, 1 } * dt), n.q); if (n.p.y < .05f && n.v.y < 0) { n.p.y = .05f; n.v = { n.v.x * .45f, -n.v.y * .3f, n.v.z * .45f }; } if (n.t <= 0) explode(n.p, 1); } nades.erase(std::remove_if(nades.begin(), nades.end(), [](const Nade& n) { return n.t <= 0; }), nades.end());
    for (auto& b : booms) b.t += dt; booms.erase(std::remove_if(booms.begin(), booms.end(), [](const Boom& b) { return b.t > 1.15f; }), booms.end());
    for (auto& t : tracers) t.t += dt; tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.t > .09f; }), tracers.end());
    for (auto& p : pops) { p.t += dt; p.p.y -= 45 * dt; } pops.erase(std::remove_if(pops.begin(), pops.end(), [](const Pop& p) { return p.t > 1; }), pops.end());
    for (auto& it : items) { it.life -= dt; if (it.z > plz + .5f) it.z = std::max(plz + .5f, it.z - 6 * dt); it.x = clampf(it.x, -2.2f, 2.3f);
        if (hp > 0 && it.z < plz + .8f && fabsf(it.x - px) < .6f) { it.life = -1; play(vPick); Vector2 p = project(it.x, 1.2f, plz); if (it.type == 0) { hp = std::min(100.f, hp + 25); pop(p, "+25 HEALTH", GREEN); } else if (it.type == 1) { shells += 8; pop(p, "+8 SHELLS", ORANGE); } else { nadesLeft++; pop(p, "+1 GRENADE", Color{ 150, 220, 120, 255 }); } } }
    items.erase(std::remove_if(items.begin(), items.end(), [](const Item& i) { return i.life <= 0; }), items.end());
    static float emT = 0, smT = 0, paT = 0; emT -= dt; smT -= dt; paT -= dt; for (auto& p : props) if (p.kind == 2) { V3 t = p.p + V3{ 0, .47f, 0 }; if (emT <= 0) { emT = rnd(.05f, .2f); part(6, t + V3{ rnd(-.2f, .2f), .2f, rnd(-.2f, .2f) }, { rnd(-.2f, .3f), rnd(1, 2), rnd(-.2f, .2f) }, rnd(.6f, 1.6f), rnd(.004f, .007f), { 9, 2.9f, .5f }); } if (smT <= 0) { smT = .14f; part(1, t + V3{ rnd(-.1f, .1f), .95f, 0 }, { rnd(-.1f, .15f), rnd(.9f, 1.3f), rnd(-.1f, .1f) }, rnd(2.2f, 3.2f), rnd(.55f, .85f), { .10f, .095f, .09f }, .30f, rnd(0, 360), rnd(-20, 20)); } }
    if (paT <= 0) { paT = rnd(1.2f, 3); part(7, W3(-4, rnd(.02f, 1.2f), rnd(6, 18)), {}, 9, rnd(.10f, .17f), { .5f, .48f, .43f }, 1, rnd(0, 360), rnd(-120, 120)); }
    updateProps(dt); shake = std::max(0.f, shake - dt * 34); comboT -= dt; if (comboT <= 0) combo = 0; bannerT -= dt; fade = std::max(0.f, fade - dt * .9f);
}
static void updateWaves(float dt) {
    int alive = 0; for (auto& z : zs) alive += z.dead < 0;
    if (!waveActive) { waveT -= dt; if (waveT <= 0 && hp > 0) startWave(wave + 1); return; }
    spawnT -= dt; if (toSpawn > 0 && spawnT <= 0 && alive < std::min(26, 7 + wave * 2)) {
        float r = rnd(0, 1); Kind k = WALKER; if (wave >= 2 && r < std::min(.4f, .08f + wave * .04f)) k = RUNNER; else if (wave >= 4 && r > .93f - std::min(.08f, wave * .01f)) k = BRUTE;
        spawn(k); toSpawn--; spawnT = rnd(.5f, 1.1f) * std::max(.4f, 1.5f - wave * .09f); if (bossPending && toSpawn < (5 + wave * 3) / 2) { spawn(BOSS); bossPending = false; showBanner("GIANT!", "Keep shooting its head"); play(vWave, .7f); } }
    if (toSpawn == 0 && !bossPending && alive == 0 && hp > 0) { waveActive = false; waveT = 4; hp = std::min(100.f, hp + 20); int b = wave * 200; score += b; showBanner("STREET CLEAR", "Bonus +" + std::to_string(b)); play(vPick, .8f); }
    groanT -= dt; if (groanT <= 0 && alive) { groanT = rnd(1.2f, 3.2f); groan(rnd(.15f, .4f)); }
}


// ---------- F-22 fly-past ----------
static const float JET_V = 70, JET_IN = -5.6f; // speed (m/s), seconds before it is overhead
static const int JET_MOVES[] = { 0, 3, 1, 5, 2, 4, 6 }; // order of the shows: 3 full roll coming in, 4 full roll going away, 5 weaving left and right, 6 nose-high pass
static bool jetAway() { return fly.way == 1 || fly.way == 4; }
static V3 jetPath(float t) { // way 0: down the street and over our heads, 1: from behind, thundering away, 2: slanting in, banked
    float d = -JET_V * t, s = fly.side; if (fly.way == 4) { float a = JET_V * t, k = std::max(0.f, t - 2.6f); return { -2.5f - .035f * std::max(a, 0.f) - 1.2f * k * k, 16.5f + .125f * std::max(a, 0.f) + .8f * k * k, -a }; }
    if (fly.way == 1) { float a = JET_V * t, k = std::max(0.f, t - 1.3f); return { -2.5f - 2.3f * k * k, 16.5f + .125f * std::max(a, 0.f) + .9f * k * k, -a }; }
    float a = std::max(d, 0.f), over = std::max(-d, 0.f); if (fly.way == 5) return { -4.f - a * .034f + 9.f * sinf(t * 1.9f) * clampf(a / 90, 0, 1), 16.5f + a * .096f + over * .15f, -d };
    if (fly.way == 6) return { -3.f - a * .02f, 17 + a * .088f + over * .35f, -d };
    if (fly.way == 2) return { -3.f + s * (over * .25f + 9 * expf(-a / 60)) - a * .022f - s * a * .010f, 16.5f + a * .092f + over * .2f, -d }; return { -3.f - a * .016f, 16 + a * .094f + over * .12f, -d };
}
static V3 jetAt(V3 l) { return fly.p + rotq(fly.q, l); }
static void startJet(int way) { fly.on = true; fly.dust = false; fly.way = way; fly.t = JET_IN; fly.side = GetRandomValue(0, 1) ? 1.f : -1.f; for (auto& t : fly.trail) t.clear(); flights++; if (demo) printf("JET move=%d at %.1f\n", way, time_); SetSoundPitch(sJet, 1); SetSoundVolume(sJet, 1); PlaySound(sJet); }
static void updateJet(float dt) {
    gust = ease(gust, 0, 1.1f, dt); if (!fly.on) { fly.next -= dt; if (fly.next <= 0 && state == PLAY && hp > 0) startJet(jetTest >= 0 ? jetTest % 7 : JET_MOVES[flights % 7]); return; }
    fly.t += dt; float t = fly.t; if (t > (jetAway() ? 6.5f : 2.2f)) { fly.on = false; fly.next = 30 - (t - JET_IN); return; } // one show every 30 seconds
    V3 a = jetPath(t - .04f), b = jetPath(t + .04f), c = jetPath(t); fly.p = c; fly.f = norm3(b - a); float roll = .10f * sinf(t * 1.3f), nose = 0; // the jet leans into its turns
    if (fly.way == 1) roll = -.95f * sstep(.9f, 2.3f, t); if (fly.way == 2) roll = -fly.side * (.25f + .55f * sstep(-3.2f, -1.2f, t)); if (fly.way == 3) roll = fly.side * 2 * PI * sstep(-3.7f, -1.7f, t); if (fly.way == 4) roll = fly.side * 2 * PI * sstep(1.0f, 2.7f, t) - .7f * sstep(3.0f, 4.2f, t); if (fly.way == 5) roll = 1.15f * sinf(t * 1.9f) * clampf(-t * 1.2f, 0, 1); if (fly.way == 6) nose = .52f * sstep(-4.2f, -2.4f, t); roll += .012f * sinf(t * 2.6f) + .003f * sinf(t * 11);
    fly.q = mulq(lookq(fly.f), mulq(rotZ(roll), rotX(-.07f - nose - .05f * std::min(1.f, fabsf(sinf(roll)))))); fly.tick -= dt; if (fly.tick <= 0) { fly.tick = .018f; for (int i = 0; i < 2; i++) fly.trail[i].push_back({ jetAt({ i ? -6.75f : 6.75f, -.2f, -3.9f }), 0 }); }
    for (auto& r : fly.trail) { for (auto& q : r) q.t += dt; while (!r.empty() && r.front().t > 1.5f) r.erase(r.begin()); }
    float near2 = t - .15f, boom = expf(-near2 * near2 / (near2 < 0 ? .22f : 1.5f)); if (boom > .06f) addShake(10 * boom); // the ground trembles
    if (t > .22f && !fly.dust) { fly.dust = true; float dir = jetAway() ? -1.f : 1.f; gust = 5.5f * dir; for (int i = 0; i < 26; i++) part(5, W3(rnd(-3.2f, 4.5f), rnd(.05f, .35f), rnd(5.5f, 20)), { rnd(-.8f, .8f), rnd(.2f, .9f), dir * rnd(2.f, 5.f) }, rnd(1.1f, 2.4f), rnd(.5f, 1.1f), { .27f, .25f, .22f }, .26f, rnd(0, 360), rnd(-50, 50));
        for (int i = 0; i < 9; i++) part(7, W3(rnd(-3.5f, 4.5f), rnd(.1f, 1.8f), rnd(6, 17)), { 0, rnd(.4f, 1.6f), 0 }, rnd(4, 8), rnd(.10f, .17f), { .5f, .48f, .43f }, 1, rnd(0, 360), rnd(-420, 420)); }
}
static void drawJetScene() {
    if (!fly.on) return; jetOn = true; jetModel = &mJet; jetPos = fly.p; V3 x = rotq(fly.q, { 1, 0, 0 }), y = rotq(fly.q, { 0, 1, 0 }), z = rotq(fly.q, { 0, 0, 1 }); jetM[0] = { x.x, y.x, z.x, fly.p.x }; jetM[1] = { x.y, y.y, z.y, fly.p.y }; jetM[2] = { x.z, y.z, z.z, fly.p.z };
    float fl = .9f + .1f * sinf(time_ * 61) * sinf(time_ * 43), dist = Vector3Length(fly.p - view.eye), back = clampf(dot3(norm3(view.eye - fly.p), z) * -1, 0, 1); jetBurn = fl; jetHeat = jetAt({ 0, -.2f, -13 }); jetHeatOn = back < .3f; std::swap(fxs, skyFx);
    for (float s : { -.75f, .75f }) { V3 n = jetAt({ s, -.17f, -6.5f }), b = z * -1.f; // fire of the two engines: white-blue heart, orange coat, bright knots
        ribbon3(texDot, n + z * 1.4f, n + b * 8.5f, 1.05f, .85f, { 1.5f, .52f, .16f }, .55f * fl * (1 - .75f * back), .55f * fl * (1 - .75f * back), .92f, false); ribbon3(texDot, n + z * .9f, n + b * 5.2f, .66f, .45f, { 2.6f, 1.7f, 1.15f }, .8f * fl * (1 - .6f * back), .8f * fl * (1 - .6f * back), 1, false);
        for (int i = 0; i < 4; i++) sprite3(texDot, n + b * (1.0f + i * 1.15f), .62f - i * .07f, .5f - i * .06f, 0, { 3.f, 2.1f, 1.5f }, (.75f - i * .15f) * fl * (1 - .7f * back), 1, .3f, 1, 1, 0, false, true);
        sprite3(texDot, n + b * .2f, .95f, .72f, 0, { 5.f, 2.9f, 1.5f }, back * fl, 1, .3f, 1, 1, 0, false, true); sprite3(texDot, n + b * .5f, 3.0f, 2.4f, 0, { 1.4f, .58f, .2f }, back * .16f * fl, 1, .3f, 1, 1, 0, false, true); }
    float pull = fly.way == 1 ? sstep(.7f, 1.6f, fly.t) : fly.way == 2 || fly.way == 5 ? .8f : fly.way == 6 ? sstep(-4.f, -2.6f, fly.t) : .45f; // damp air turns white where the wing pulls hard
    for (int i = 0; i < 2; i++) { auto& r = fly.trail[i]; for (size_t k = 0; k + 1 < r.size(); k++) { auto al = [&](float a) { return (.34f + .55f * pull) * powf(clampf(1 - a / 1.5f, 0, 1), 1.4f) * clampf(a * 14, .25f, 1); }; ribbon3(texDot, r[k].p, r[k + 1].p, .16f + r[k].t * .75f, .16f + r[k + 1].t * .75f, { .93f, .94f, .97f }, al(r[k].t), al(r[k + 1].t), 0, true); } if (!r.empty()) { V3 tip = jetAt({ i ? -6.75f : 6.75f, -.2f, -3.9f }); ribbon3(texDot, r.back().p, tip, .16f, .10f, { .93f, .94f, .97f }, .1f, .12f, 0, true); } }
    if (pull > .3f) for (int i = 0; i < 10; i++) { float u = frac(sinf(i * 12.9f + floorf(time_ * 24 + i * .37f)) * 437.5f), sd_ = i & 1 ? 1.f : -1.f; sprite3(texDot, jetAt({ sd_ * (1.9f + 3.2f * u), .45f + .25f * u, -1.2f - 2.6f * u - (i / 2) * .3f }), 3.2f, 1.7f, 0, { .92f, .93f, .96f }, .13f * pull, 0, .3f, 1, 1, 0, false, true); }
    std::swap(fxs, skyFx); (void)dist; float h = fly.p.y, g = 13.5f; if (-fly.p.z > -12 && -fly.p.z < 60) decal3(texJetShade, fly.p.x + 1.5f, -fly.p.z, g, g, atan2f(z.x, z.z) * RAD2DEG, { 0, 0, 0 }, clampf(.62f - h * .004f, 0, 1), 0, 950); // its shadow races over the road
}

// ---------- drawing ----------
static int lookSkin = -1, lookShot = 0; // test view: one zombie close up
static void updateCamera(float dt, float aspect) { // behind the right shoulder: follows the soldier and leans toward the aim
    float wantX = tall ? px * .95f + .22f : px * .62f + .42f; if (state == MENU) wantX = tall ? -1.05f + sinf(time_ * .25f) * .15f : .5f + sinf(time_ * .25f) * .5f; camX = ease(camX, wantX, 5, dt); bobT += dt * (1.2f + moveAmt * 5); float ax = clampf((aim.x - VW / 2) / (VW / 2), -1, 1), ay = clampf((aim.y - VH / 2) / (VH / 2), -1, 1); if (state != PLAY || hp <= 0) ax = ay = 0;
    camYaw = ease(camYaw, -ax * (tall ? .13f : .085f), 5, dt); camPitch = ease(camPitch, (tall ? 0.f : -.034f) - ay * .035f + (fly.on && state == PLAY ? .055f * sstep(-4.6f, -2.8f, fly.t) * (1 - sstep(jetAway() ? 3.6f : .1f, jetAway() ? 5.4f : 1.2f, fly.t)) : 0), 5, dt); float s = shake * .0011f, n = time_ * 31; V3 e = W3(camX + sinf(bobT) * .012f, (tall ? 3.05f : 1.62f) + sinf(bobT * 2) * .008f * (1 + moveAmt), (hp <= 0 && state != MENU ? std::min(.6f, deadT * .25f) : 0) + kick * -1.2f - (tall ? 2.1f : 0)); // upright: the camera stands further back
    setView(e, camYaw + sinf(n * 1.3f) * s, camPitch + kick * .55f + sinf(n * 1.7f + 1) * s, sinf(n * 1.1f + 2) * s * .8f - pvx * .0022f, tall ? .34f / aspect : 360.f / 900, aspect);
}
static void drawScene() {
    drawJetScene();
    float fl = .82f + .18f * sinf(time_ * 13) * sinf(time_ * 7.3f) + .08f * sinf(time_ * 29);
    if (flashT > 0) light3(muzzleW + V3{ 0, .1f, 0 }, 9, V3{ 4.2f, 2.8f, 1.3f } * (weapon ? 1.7f : 1.f)); for (auto& b : booms) if (b.t >= 0 && b.t < .8f && b.s > .9f) light3(b.p + V3{ 0, .5f, .3f }, 17, V3{ 21, 10.f, 3.5f } * (b.s * powf(1 - b.t / .8f, 2.f) * (.85f + .15f * sinf(b.t * 70))));
    for (auto& p : props) if (p.kind == 2) { V3 t = p.p + V3{ 0, .42f, 0 }; light3(t + V3{ sinf(time_ * 9) * .06f, .55f, .12f + cosf(time_ * 11) * .05f }, 6.5f, V3{ 5.2f, 2.1f, .55f } * fl); float f = time_ * 54; V3 hot{ 2.3f, 2.9f, 2.2f }; // filmed flames: one behind, one in front
        sprite3(fxFlame, t + V3{ -.02f, .47f, -.12f }, .62f, 1.08f, 0, hot * .8f, .9f, .5f, .10f, 16, 10, f * .93f + 83, true); sprite3(fxFlame, t + V3{ .01f, .56f, .06f }, .68f, 1.26f, 0, hot, 1, .5f, .10f, 16, 10, f); heatPos = t + V3{ 0, 1.35f, 0 }; heatOn = true;
        sprite3(texDot, t + V3{ 0, .4f, 0 }, 2.4f, 2.4f, 0, { 1.f, .34f, .07f }, .10f * fl, 1, .6f, 1, 1, 0, false, true); }
    for (auto& z : zs) if (z.burn > 0 && !z.gibbed) { float a = clampf(z.burn, 0, 1); light3(z.b.h[SPINE1] + V3{ 0, .4f, .2f }, 4, V3{ 3, 1.2f, .3f } * (a * fl)); for (int k = 0; k < 4; k++) { int j[] = { SPINE2, PELVIS, LFARM, RCALF }; sprite3(fxFlame, z.b.h[j[k]] + V3{ 0, .28f, .05f }, .46f, .88f, 0, { 2.2f, 2.7f, 2.f }, a * .95f, .5f, .25f, 16, 10, time_ * 54 + k * 37 + z.seed, k & 1); } }
    auto blob = [](float x, float z, float r, float a) { decal3(texShadow, x, z, r, r * .8f, 0, { 0, 0, 0 }, a, 0, 900); };
    drawGibs(); for (auto& z : zs) { if (z.gibbed) continue; Draw d; d.m = &mZ[z.skin]; d.bones = z.b.m; d.flash = z.flash; if (z.gone) { d.mask = bonesOf(0x7ff & ~z.gone); float sn = clampf(1 - (z.dead - 9) / 1.9f, 0, 1); for (auto& k : CUTS) if ((z.gone >> k.a & 1) && !(z.gone >> k.b & 1)) { drawStatic(mMeat, z.b.h[k.bone], stumpDir(z, k, false), k.r * .86f * z.b.scale); draws.back().seen = sn; } } if (z.crawl > .5f) for (int k : { LHAND, RHAND, PELVIS, LCALF, RCALF }) blob(z.b.h[k].x, -z.b.h[k].z, (k == PELVIS ? .42f : .2f) * z.scale, clampf(.62f - z.b.h[k].y * 2, 0, .6f) * clampf(10 - z.dead, 0, 1)); if (z.kind == BRUTE) { d.fat = .050f; d.tint = { .80f, .72f, .68f }; } if (z.kind == BOSS) { d.fat = .062f; d.tint = { .70f, .58f, .55f }; } d.seen = clampf(z.age / .3f, 0, 1) * clampf(1 - (z.dead - 9) / 1.9f, 0, 1); memcpy(d.w, z.w, sizeof d.w); if (z.burn > 0 || (z.dead >= 0 && z.burn > -20 && z.burn < 0 && z.an.c == &clips["knock"] && z.burn != 0)) { float c = z.burn > 0 ? .55f : .7f; d.tint = { d.tint.x * c, d.tint.y * c * .95f, d.tint.z * c * .9f }; } draws.push_back(d); float up = clampf(1 - z.y, 0, 1); if (z.dead < 0 && z.down < 0 && z.crawl < .5f) { for (int k : { LFOOT, RFOOT }) blob(z.b.h[k].x, -z.b.h[k].z - .05f, .20f * z.scale, clampf(.75f - z.b.h[k].y * 1.6f, 0, .7f)); blob(z.x, z.z, .42f * z.scale, .45f); } else blob(z.b.h[SPINE1].x, -z.b.h[SPINE1].z, .75f * z.scale, clampf(.95f - z.b.h[SPINE1].y, 0, .6f) * up * clampf(10 - z.dead, 0, 1)); }
    if (lookSkin < 0) { Draw d; d.m = &mSoldier; d.bones = pB.m; draws.push_back(d); for (int k : { LFOOT, RFOOT }) blob(pB.h[k].x, -pB.h[k].z, .20f, .6f); blob(px, plz, .42f, .45f); } if (lookSkin < 0) drawStatic(weapon ? mShotgun : mRifle, gunPos, gunRot, 1.04f);
    for (auto& p : props) if (!p.gone) { V3 c = (p.m->hi + p.m->lo) * .5f; drawStatic(*p.m, p.p, p.q, p.s, p.tint, 0, c); if (p.kind == 2) draws.back().burnt = p.m->hi.y; Obst o = obstOf(p); if (p.p.y < 1.2f) decal3(texShadow, o.x, o.z, o.hw * 1.45f, o.hd * 1.45f, 0, { 0, 0, 0 }, .72f * clampf(1.5f - p.p.y, 0, 1), 0, 900); if (p.kind == 1 && p.hp < 60) sprite3(fxFlame, p.p + V3{ .05f, .62f, .1f }, .32f, .64f, 0, { 2.2f, 2.7f, 2.f }, .95f, .5f, .1f, 16, 10, time_ * 54); }
    for (auto& it : items) { if (it.life < 3 && fmodf(it.life, .3f) < .12f) continue; V3 p = W3(it.x, .22f + .05f * sinf(time_ * 3.4f + it.x), it.z); Qt q = rotY(time_ * 1.6f + it.x); V3 gc = it.type == 0 ? V3{ .3f, 1.6f, .4f } : it.type == 1 ? V3{ 1.7f, .8f, .2f } : V3{ .7f, 1.5f, .4f }; if (it.type == 0) drawStatic(mMed, p, q, 1.05f); else if (it.type == 1) drawStatic(mAmmo, p, q, 1.9f); else drawStatic(mNade, p, q, 2.4f); light3(p + V3{ 0, .5f, .3f }, 1.6f, gc); sprite3(texDot, p + V3{ 0, .15f, 0 }, .95f, .95f, 0, gc, .22f, 1, .3f, 1, 1, 0, false, true); blob(it.x, it.z, .25f, .5f); }
    for (auto& n : nades) drawStatic(mNade, n.p, n.q, 1.5f);
    int li = 0; for (auto& d : decals) { float a = d.a * (d.t == 5 ? 1.f : clampf(1 - (d.age - 40) / 20, 0, 1)), g = sqrtf(d.grow); decal3(d.t == 5 ? texScorch : d.t == 4 ? texDot : texSplat[d.t], d.x, d.z, d.sx * g, d.sz * g, d.rot, d.c, a, d.wet, li++); }
    for (auto& b : booms) { if (b.t < 0) continue; float f = b.t / 1.15f * 24.5f, w = 3.7f * b.s * (1 + .25f * sstep(0, .25f, b.t)); sprite3(fxBoom[b.k], b.p + V3{ 0, b.t * .8f, 0 }, w, w, b.rot, V3{ 1, .93f, .82f } * (b.t < .5f ? 6.f - b.t * 9 : 1.5f), clampf((1.15f - b.t) * 3, 0, 1), 0, 1.1f, 5, 5, std::min(f, 23.99f), b.k); if (b.t < .10f && b.s > .9f) { float k = 1 - b.t / .10f; sprite3(texDot, b.p, 13 * b.s, 9 * b.s, 0, { 4.2f, 3.f, 1.8f }, k * k, 1, 1, 1, 1, 0, false, true); sprite3(texDot, b.p, 3.4f * b.s, 3.4f * b.s, 0, { 16, 13, 9 }, k, 1, .6f, 1, 1, 0, false, true); } if (b.t < .7f) sprite3(texDot, b.p, 5.5f * b.s, 4.5f * b.s, 0, { 2.4f, .95f, .22f }, .5f * (1 - b.t / .7f), 1, 1, 1, 1, 0, false, true); }
    for (auto& t : tracers) { V3 d = t.b - t.a; float a = clampf(t.t / .09f, 0, 1); streak3(texDot, t.a + d * std::max(0.f, a - .35f), t.a + d * std::min(1.f, a + .2f), .022f, { 9, 6, 2.6f }, .8f); }
    if (flashT > 0) { float s = weapon ? .95f : .62f; sprite3(texMuzzle[muzzleTex], muzzleW + gunDir * .08f, s, s, (float)(muzzleTex * 97 + shotsFired * 53 % 360), { 8, 4.8f, 2.f }, 1, 1, .05f, 1, 1, 0, false, true); sprite3(texDot, muzzleW, s * 2.2f, s * 2.2f, 0, { 1.6f, .9f, .32f }, .4f, 1, .3f, 1, 1, 0, false, true); }
    for (auto& p : parts) { float t = p.life / p.max; switch (p.type) {
        case 0: streak3(texDot, p.p - p.v * .016f, p.p + V3{ 0, .004f, 0 }, p.size * 2.2f, p.c, 1, 0); break;
        case 1: sprite3(fxSmoke, p.p, p.size * (1 + t * 1.9f), p.size * (1 + t * 1.9f), p.rot, p.c, p.a * std::min(1.f, t * 7) * (1 - t) * (1 - t * .3f), 0, .5f, 8, 8, p.life * 14 + p.max * 100, (int)(p.max * 100) & 1, true); break;
        case 2: streak3(texDot, p.p - p.v * .022f, p.p, p.size * 2, p.c, 1 - t); break;
        case 3: case 5: sprite3(fxSmoke, p.p, p.size * (1 + t * 1.5f), p.size * (1 + t * 1.5f), p.rot, p.c, p.a * (1 - t), 0, .2f, 8, 8, p.life * 20 + p.max * 100, false, true); break;
        case 4: drawStatic(p.size > .5f ? mShell : mCasing, p.p, mulq(rotY(p.rot * .013f), rotX(p.rot * DEG2RAD)), 1.15f); break;
        case 8: case 9: drawStatic(p.type == 8 ? mMeat : mStone, p.p, mulq(axis(norm3({ sinf(p.max * 90), .3f, cosf(p.max * 70) }), p.rot * DEG2RAD), rotY(p.max * 50)), p.size * clampf((p.max - p.life) * 2, 0, 1)); break;
        case 6: { V3 d = norm3(p.v) * (p.size + Vector3Length(p.v) * .006f); streak3(texDot, p.p - d, p.p + d, p.size * 1.7f, p.c, (1 - t) * (.6f + .4f * sinf(p.life * 31 + p.max * 40))); break; }
        case 7: sprite3(texPaper, p.p + V3{ 0, .05f, 0 }, p.size, p.size * (.35f + .6f * fabsf(sinf(p.life * 2.3f))), p.rot, p.c, clampf((p.max - p.life), 0, 1) * std::min(1.f, p.life), 0, .02f, 1, 1, 0, false, true); break; } }
}
static void text(Font f, const std::string& s, float x, float y, float size, Color c, int align = 0, bool shadow = true) { if (tall && align == 1) { float w = MeasureTextEx(f, s.c_str(), size, 1).x; if (w > VW - 50) { float n = size * (VW - 50) / w; y += (size - n) / 2; size = n; } } // upright screens are narrow
    Vector2 m = MeasureTextEx(f, s.c_str(), size, 1); if (align == 1) x -= m.x / 2; if (align == 2) x -= m.x;
    if (shadow) DrawTextEx(f, s.c_str(), { x + size * .05f + 1, y + size * .05f + 1 }, size, 1, Color{ 0, 0, 0, (unsigned char)(c.a * .75f) }); DrawTextEx(f, s.c_str(), { x, y }, size, 1, c);
}
static void vignette(Color c, float a) { Color e = pm(c, a), z = BLANK; int l = (int)viewL() - 1, w = (int)(VW + 2 * ox) + 2; DrawRectangleGradientH(l, 0, 330, (int)VH, e, z); DrawRectangleGradientH(l + w - 330, 0, 330, (int)VH, z, e); DrawRectangleGradientV(l, 0, w, 190, e, z); DrawRectangleGradientV(l, (int)VH - 190, w, 190, z, e); }
static void drawPads() {
    BeginBlendMode(BLEND_ALPHA); bool held[R_COUNT] = {}; const Finger* mv = nullptr; for (auto& f : fingers) { held[f.role] = true; if (f.role == R_MOVE) mv = &f; }
    const float S = padS(); Pad m = pad(R_MOVE); Vector2 c = mv ? Vector2{ mv->start.x, mv->start.y } : Vector2{ m.x, m.y }; float kx = mv ? clampf(mv->p.x - mv->start.x, -60 * S, 60 * S) : 0;
    DrawCircleV(c, m.r, Color{ 0, 0, 0, (unsigned char)(mv ? 80 : 60) }); DrawRing(c, m.r - 3, m.r, 0, 360, 48, Color{ 255, 255, 255, 90 });
    for (int s = -1; s <= 1; s += 2) { Vector2 a = { c.x + s * 72 * S, c.y }, b = { c.x + s * 56 * S, c.y - 11 * S }, d = { c.x + s * 56 * S, c.y + 11 * S }; if (s > 0) DrawTriangle(a, b, d, Color{ 255, 255, 255, 150 }); else DrawTriangle(a, d, b, Color{ 255, 255, 255, 150 }); }
    if (tall) for (int s = -1; s <= 1; s += 2) { Vector2 a = { c.x, c.y + s * 72 * S }, b = { c.x - 11 * S, c.y + s * 56 * S }, d = { c.x + 11 * S, c.y + s * 56 * S }; if (s > 0) DrawTriangle(a, d, b, Color{ 255, 255, 255, 150 }); else DrawTriangle(a, b, d, Color{ 255, 255, 255, 150 }); }
    DrawCircleV({ c.x + kx, c.y + (mv && tall ? clampf(mv->p.y - mv->start.y, -60 * S, 60 * S) : 0) }, 34 * S, Color{ 255, 255, 255, (unsigned char)(mv ? 170 : 110) });
    const char* names[R_COUNT] = { "", "", "", "FIRE", "RELOAD", "GRENADE", "DODGE", weapon ? "RIFLE" : "SHOTGUN", "" };
    for (int k = R_FIRE; k <= R_SWAP; k++) { Pad b = pad(k); bool off = (k == R_NADE && !nadesLeft) || (k == R_DODGE && dashCd > 0) || (k == R_RELOAD && reloadT > 0); unsigned char a = off ? 90 : 230;
        DrawCircleV({ b.x, b.y }, b.r, k == R_FIRE ? Color{ 170, 30, 25, (unsigned char)(held[k] ? 210 : 130) } : Color{ 0, 0, 0, (unsigned char)(held[k] ? 170 : 105) }); DrawRing({ b.x, b.y }, b.r - 3, b.r, 0, 360, 48, Color{ 255, 255, 255, (unsigned char)(a / 2) });
        float s = (k == R_FIRE ? 34.f : k == R_NADE || k == R_SWAP ? 19.f : 22.f) * (tall ? .85f : 1); text(k == R_FIRE ? fTitle : fUI, names[k], b.x, b.y - s / 2 - (k == R_NADE ? 9 * S : 0), s, Color{ 255, 255, 255, a }, 1); if (k == R_NADE) text(fUI, std::to_string(nadesLeft), b.x, b.y + 4 * S, 26 * S, Color{ 170, 220, 130, a }, 1); }
    Pad b = pad(R_PAUSE); DrawCircleV({ b.x, b.y }, b.r, Color{ 0, 0, 0, 120 }); DrawRectangle((int)b.x - 10, (int)b.y - 11, 7, 22, RAYWHITE); DrawRectangle((int)b.x + 3, (int)b.y - 11, 7, 22, RAYWHITE); EndBlendMode();
}
static void drawTouchHud() { // health and ammo sit at the top, away from the thumbs
    float L = viewL() + 24, R = viewR() - 24, T = tall ? 48 : 0; int m = weapon ? shotMag : mag; bool low = m <= (weapon ? 1 : 7);
    DrawRectangleRounded({ L, 86 + T, 230, 26 }, .4f, 8, Color{ 0, 0, 0, 130 }); DrawRectangle((int)L + 5, 91 + (int)T, (int)(220 * hp / 100), 16, hp > 55 ? Color{ 90, 200, 90, 255 } : hp > 28 ? Color{ 230, 170, 50, 255 } : Color{ 220, 50, 40, 255 }); text(fUI, std::to_string((int)ceilf(hp)), L + 240, 86 + T, 26, WHITE);
    DrawRectangleRounded({ VW / 2 - 130, 12 + T, 260, 52 }, .3f, 8, Color{ 0, 0, 0, 130 }); text(fUI, reloadT > 0 ? "RELOADING" : weapon ? "SHOTGUN" : "RIFLE", VW / 2 - 114, 27 + T, 24, LIGHTGRAY); text(fTitle, std::to_string(m), VW / 2 + 58, 18 + T, 40, low ? Color{ 255, 90, 70, 255 } : WHITE, 2); text(fUI, weapon ? "/ " + std::to_string(shells) : "/ 30", VW / 2 + 66, 30 + T, 24, GRAY);
    if (reloadT > 0) { DrawRectangle((int)aim.x - 30, (int)aim.y + 26, 60, 5, Color{ 0, 0, 0, 150 }); DrawRectangle((int)aim.x - 30, (int)aim.y + 26, (int)(60 * (1 - reloadT / 1.35f)), 5, WHITE); }
    text(fTitle, "WAVE " + std::to_string(wave), L, 14 + T, 34, WHITE); int left = toSpawn + (bossPending ? 1 : 0); for (auto& z : zs) left += z.dead < 0; text(fUI, std::to_string(left) + " LEFT", L + 2, 52 + T, 24, LIGHTGRAY);
    text(fTitle, std::to_string(score), R - 60, 14 + T, 40, WHITE, 2); text(fUI, "BEST " + std::to_string(std::max(best, score)), R - 60, 58 + T, 22, LIGHTGRAY, 2); if (combo >= 5) text(fTitle, "x" + std::to_string(1 + std::min(9, combo / 5)), R - 60, 88 + T, 34, Color{ 255, 200, 60, 255 }, 2);
}
static void drawHud() {
    vignette(BLACK, .14f); if (hurtT > 0) vignette(Color{ 170, 0, 0, 255 }, hurtT * .36f); if (hp < 30 && hp > 0) vignette(Color{ 150, 0, 0, 255 }, .16f + .08f * sinf(time_ * 6));
    BeginBlendMode(BLEND_ALPHA);
    if (touch) drawTouchHud(); else {
    DrawRectangleRounded({ 24, 640, 300, 56 }, .25f, 8, Color{ 0, 0, 0, 130 }); text(fUI, "HEALTH", 38, 645, 20, LIGHTGRAY); DrawRectangle(38, 669, 272, 16, Color{ 60, 20, 20, 220 }); DrawRectangle(38, 669, (int)(272 * hp / 100), 16, hp > 55 ? Color{ 90, 200, 90, 255 } : hp > 28 ? Color{ 230, 170, 50, 255 } : Color{ 220, 50, 40, 255 }); text(fUI, std::to_string((int)ceilf(hp)), 308, 642, 24, WHITE, 2);
    DrawRectangleRounded({ 956, 624, 300, 72 }, .22f, 8, Color{ 0, 0, 0, 130 }); int m = weapon ? shotMag : mag; bool low = m <= (weapon ? 1 : 7);
    text(fUI, weapon ? "SHOTGUN" : "RIFLE", 972, 630, 22, LIGHTGRAY); text(fUI, reloadT > 0 ? "RELOADING" : low ? "PRESS R" : weapon ? "1  RIFLE" : "2  SHOTGUN", 972, 662, 20, low && reloadT <= 0 ? Color{ 255, 110, 80, 255 } : GRAY);
    text(fTitle, std::to_string(m), 1172, 632, 44, low ? Color{ 255, 90, 70, 255 } : WHITE, 2); text(fUI, weapon ? "/ " + std::to_string(shells) : "/ 30", 1180, 652, 24, GRAY); for (int i = 0; i < std::min(nadesLeft, 6); i++) DrawCircle(968 + i * 20, 608, 7, Color{ 105, 140, 75, 255 }); if (nadesLeft) text(fUI, "RIGHT CLICK", 972 + std::min(nadesLeft, 6) * 20, 598, 18, LIGHTGRAY);
    if (reloadT > 0) { DrawRectangle((int)aim.x - 30, (int)aim.y + 26, 60, 5, Color{ 0, 0, 0, 150 }); DrawRectangle((int)aim.x - 30, (int)aim.y + 26, (int)(60 * (1 - reloadT / 1.35f)), 5, WHITE); }
    text(fTitle, std::to_string(score), 1250, 18, 40, WHITE, 2); text(fUI, "BEST " + std::to_string(std::max(best, score)), 1250, 62, 22, LIGHTGRAY, 2); text(fTitle, "WAVE " + std::to_string(wave), 28, 18, 34, WHITE); int left = toSpawn + (bossPending ? 1 : 0); for (auto& z : zs) left += z.dead < 0; text(fUI, std::to_string(left) + " LEFT", 30, 56, 22, LIGHTGRAY);
    if (combo >= 5) text(fTitle, "x" + std::to_string(1 + std::min(9, combo / 5)), 1250, 92, 34, Color{ 255, 200, 60, 255 }, 2);
    }
    for (auto& p : pops) { Color c = p.c; c.a = (unsigned char)(255 * (1 - p.t * p.t)); text(fUI, p.s, clampf(p.p.x, viewL() + 90, viewR() - 90), std::max(90.f, p.p.y), p.size, c, 1); }
    if (bannerT > 0) { float a = clampf(bannerT * 2, 0, 1); unsigned char A = (unsigned char)(a * 255); text(fTitle, banner, VW / 2, tall ? 290 : 120, 72, Color{ 255, 240, 220, A }, 1); text(fUI, bannerSub, VW / 2, tall ? 368 : 198, 30, Color{ 235, 200, 150, A }, 1); }
    EndBlendMode();
}

static void bossBars() { for (auto& z : zs) if (z.dead < 0 && z.kind >= BRUTE) { Rectangle r = zRect(z); float w = std::max(60.f, r.height * .28f); Vector2 h = headPt(z); DrawRectangle((int)(h.x - w / 2), (int)r.y - 14, (int)w, 6, pm(BLACK, .6f)); DrawRectangle((int)(h.x - w / 2) + 1, (int)r.y - 13, (int)((w - 2) * z.hp / z.maxhp), 4, Color{ 210, 40, 30, 255 }); } }
static void drawCrosshair() {
    float g = (touch ? 16 : 7) + recoil * 9 + (weapon ? 20 : 0); Color c = { 255, 255, 255, 235 }; if (state == PLAY) { V3 r = rayOf(aim); for (auto& z : zs) { int b; if (z.dead < 0 && hitZombie(z, view.eye, r, b) >= 0) c = Color{ 255, 70, 50, 255 }; } }
    for (int s = 0; s < 2; s++) { Color k = s ? c : Color{ 0, 0, 0, 170 }; float w = s ? 2.f : 4.f, l = 11; DrawLineEx({ aim.x - g - l, aim.y }, { aim.x - g, aim.y }, w, k); DrawLineEx({ aim.x + g, aim.y }, { aim.x + g + l, aim.y }, w, k); DrawLineEx({ aim.x, aim.y - g - l }, { aim.x, aim.y - g }, w, k); DrawLineEx({ aim.x, aim.y + g }, { aim.x, aim.y + g + l }, w, k); DrawCircleV(aim, s ? 1.6f : 2.8f, k); }
}
static bool button(const char* s, float y) {
    Rectangle r = { VW / 2 - 150, y, 300, 56 }; bool h = touch ? tapped && CheckCollisionPointRec(tapPos, r) : CheckCollisionPointRec(aim, r); DrawRectangleRounded(r, .2f, 8, h ? Color{ 170, 30, 25, 235 } : Color{ 0, 0, 0, 165 }); DrawRectangleRoundedLinesEx(r, .2f, 8, 2, Color{ 255, 255, 255, (unsigned char)(h ? 220 : 80) }); float z = strlen(s) > 14 ? 26.f : 32.f; text(fTitle, s, VW / 2, y + 28 - z / 2, z, WHITE, 1); if (touch) { if (h) tapped = false; return h; } return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}



#ifdef __ANDROID__
// Android may first create the window the other way round and turn it a moment later. Wait for a steady window of the
// chosen shape, then hand raylib the "window ready" and "focused" messages that were read here.
static bool sawFocus = false;
static void earlyCmd(android_app*, int32_t c) { if (c == APP_CMD_GAINED_FOCUS) sawFocus = true; if (c == APP_CMD_LOST_FOCUS) sawFocus = false; }
static void waitForWindow() {
    android_app* app = GetAndroidApp(); app->onAppCmd = earlyCmd; int steady = 0, lw = 0, lh = 0;
    for (int i = 0; i < 500 && steady < 15; i++) {
        int ev; android_poll_source* s = nullptr; while (ALooper_pollOnce(0, nullptr, &ev, (void**)&s) >= 0) { if (s) s->process(app, s); s = nullptr; }
        if (app->destroyRequested) _exit(0);
        int w = app->window ? ANativeWindow_getWidth(app->window) : 0, h = app->window ? ANativeWindow_getHeight(app->window) : 0;
        steady = w && (portrait ? h > w : w > h) && w == lw && h == lh ? steady + 1 : 0; lw = w; lh = h; usleep(20000);
    }
    TraceLog(LOG_WARNING, "GAME: window %d x %d", lw, lh);
    int8_t c = APP_CMD_INIT_WINDOW; if (app->window) write(app->msgwrite, &c, 1); c = APP_CMD_GAINED_FOCUS; if (sawFocus) write(app->msgwrite, &c, 1);
}
#endif

int main(int argc, char** argv) {
#ifdef __ANDROID__
    if (FILE* f = fopen(turnPath().c_str(), "r")) { portrait = fgetc(f) == '1'; fclose(f); } waitForWindow(); static std::vector<std::string> words{ "game" }; static std::vector<char*> ptrs; // test builds bring their options in a small file
    if (FILE* f = fopen("args.txt", "r")) { char b[64]; while (fscanf(f, "%63s", b) == 1) words.push_back(b); fclose(f); } for (auto& s : words) ptrs.push_back(&s[0]); argc = (int)ptrs.size(); argv = ptrs.data();
#endif
    int demoSec = 0, startAt = 1, winW = 1280, winH = 720, nshots = 6; bool fixedScale = false, demoMenu = false, demoBoom = false; const char* data3Arg = nullptr; float forceAim = 0, goreEvery = 0, goreT = 0; for (int i = 1; i < argc; i++) { std::string a = argv[i]; bool m = i + 1 < argc; if (a == "--data3d" && m) data3Arg = argv[++i]; else if (a == "--gore" && m) goreEvery = (float)atof(argv[++i]); else if (a == "--demo" && m) { demo = true; demoSec = atoi(argv[++i]); } else if (a == "--wave" && m) startAt = atoi(argv[++i]); else if (a == "--size" && i + 2 < argc) { winW = atoi(argv[++i]); winH = atoi(argv[++i]); } else if (a == "--shots" && m) nshots = atoi(argv[++i]); else if (a == "--touch") touch = true; else if (a == "--idle") demoIdle = true; else if (a == "--menu") demoMenu = true; else if (a == "--boom") demoBoom = true; else if (a == "--crawl") allCrawl = true; else if (a == "--body") botBody = true; else if (a == "--jet" && m) jetTest = atoi(argv[++i]); else if (a == "--look" && m) lookSkin = atoi(argv[++i]); else if (a == "--mute") muted = true; else if (a == "--scale" && m) { renderScale = (float)atof(argv[++i]); fixedScale = true; } else if (a == "--weapon" && m) forceAim = (float)atoi(argv[++i]); }
    SetTraceLogLevel(LOG_WARNING); for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--info")) SetTraceLogLevel(LOG_INFO); if (ON_PHONE) InitWindow(0, 0, "Zombie Shooter 3D"); else { SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT); InitWindow(winW, winH, "Zombie Shooter 3D"); if (!touch) SetWindowMinSize(640, 360); SetTargetFPS(120); } SetExitKey(KEY_NULL); InitAudioDevice(); if (muted) SetMasterVolume(0);
    dataDir = ON_PHONE ? "" : std::string(GetApplicationDirectory()) + "data/"; dir3 = ON_PHONE ? "data3d/" : std::string(GetApplicationDirectory()) + "data3d/"; if (data3Arg) dir3 = data3Arg; if (!ON_PHONE && (!FileExists(path("title.ttf").c_str()) || !FileExists((dir3 + "anims.bin").c_str()))) { while (!WindowShouldClose()) { BeginDrawing(); ClearBackground(BLACK); DrawText("The 'data' and 'data3d' folders must be next to the game", 160, 340, 30, RAYWHITE); EndDrawing(); } CloseWindow(); return 1; }
    fTitle = LoadFontEx(path("title.ttf").c_str(), 96, nullptr, 0); fUI = LoadFontEx(path("ui.ttf").c_str(), 64, nullptr, 0); GenTextureMipmaps(&fTitle.texture); GenTextureMipmaps(&fUI.texture); SetTextureFilter(fTitle.texture, TEXTURE_FILTER_TRILINEAR); SetTextureFilter(fUI.texture, TEXTURE_FILTER_TRILINEAR);
    auto loading = [&](float f) { BeginDrawing(); ClearBackground(Color{ 18, 18, 20, 255 }); int w = GetScreenWidth(), h = GetScreenHeight(); DrawTextEx(fTitle, "LOADING", { w / 2.f - 80, h / 2.f - 50 }, 40, 1, RAYWHITE); DrawRectangle(w / 2 - 150, h / 2 + 10, 300, 8, DARKGRAY); DrawRectangle(w / 2 - 150, h / 2 + 10, (int)(300 * f), 8, RED); EndDrawing(); };
    loading(0); init3d("street1"); loadStreet("street1"); loading(.12f); loadClips("anims.bin"); for (int i = 0; i < SKINS; i++) { mZ[i] = loadModel3(TextFormat("zombie%d.m3d", i)); loading(.15f + i * .07f); } measureClips(mZ[1]); mSoldier = loadModel3("soldier.m3d"); mRifle = loadModel3("rifle.m3d"); mShotgun = loadModel3("shotgun.m3d"); mMed = loadModel3("medkit.m3d"); mAmmo = loadModel3("ammo_box.m3d"); mNade = loadModel3("nade.m3d"); mCasing = loadModel3("casing.m3d"); mShell = loadModel3("shell.m3d"); mJet = loadModel3("f22.m3d"); texJetShade = tex3("f22_shadow.png", true); sJet = LoadSound(path("jet.wav").c_str()); loading(.8f); buildStreet(); loading(.9f);
    fxFlame = tex3("fx_fire.png", true); fxBoom[0] = tex3("fx_Explosion01.png", true); fxBoom[1] = tex3("fx_Explosion02.png", true); fxSmoke = tex3("fx_WispySmoke01.png", true);
    texMuzzle[0] = loadPremul("muzzle_01.png", true); texMuzzle[1] = loadPremul("muzzle_03.png", true); texMuzzle[2] = loadPremul("muzzle_05.png", true); { Image g = GenImageColor(128, 128, BLANK); Color* q = (Color*)g.data; for (int i = 0; i < 128 * 128; i++) { float d = 1 - hypotf(i % 128 - 63.5f, i / 128 - 63.5f) / 63; unsigned char v = d > 0 ? (unsigned char)(255 * d * d) : 0; q[i] = { v, v, v, v }; } texDot = LoadTextureFromImage(g); SetTextureFilter(texDot, TEXTURE_FILTER_BILINEAR); UnloadImage(g); g = GenImageColor(4, 4, WHITE); texPaper = LoadTextureFromImage(g); UnloadImage(g); }
    for (int i = 0; i < 4; i++) texSplat[i] = makeSplat(11 + i * 7); texShadow = makeShadow(); mMeat = makeLump(3, true); mStone = makeLump(8, false); { const int S = 256; Image g = GenImageColor(S, S, BLANK); Color* q = (Color*)g.data; auto H = [](int a, int b) { unsigned h = (unsigned)(a * 374761393 + b * 668265263); h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; }; auto N = [&](float x, float y, int wrap) { int a = (int)floorf(x), b = (int)floorf(y); float u = x - a, w = y - b; int a1 = a + 1; if (wrap) { a %= wrap; a1 %= wrap; } return (H(a, b) * (1 - u) + H(a1, b) * u) * (1 - w) + (H(a, b + 1) * (1 - u) + H(a1, b + 1) * u) * w; }; for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float X = (x - 127.5f) / 127.5f, Y = (y - 127.5f) / 127.5f, r = hypotf(X, Y), a = (atan2f(Y, X) + PI) / (2 * PI) * .99999f, ray = N(a * 23, r * 2.f, 23) * .45f + N(a * 61, r * 4.f, 61) * .3f + N(x * .13f, y * .13f, 0) * .35f, n = N(x * .09f, y * .09f, 0) * .5f + N(x * .3f, y * .3f, 0) * .5f, core = 1 - sstep(.16f, .52f, r + (n - .5f) * .25f), sp = (1 - sstep(.25f, 1.f, r)) * sstep(.42f, .78f, ray) , v = clampf(core * .95f + sp * .85f * (.5f + n), 0, 1) * (1 - sstep(.9f, 1, r)); q[y * S + x] = { 255, 255, 255, (unsigned char)(255 * v) }; } ImageAlphaPremultiply(&g); texScorch = LoadTextureFromImage(g); UnloadImage(g); GenTextureMipmaps(&texScorch); SetTextureFilter(texScorch, TEXTURE_FILTER_TRILINEAR); } SetRandomSeed((unsigned)time(nullptr));
    for (int i = 0; i < 3; i++) vRifle[i] = loadVoice(TextFormat("rifle%d.wav", i), 4, .42f); vShotgun = loadVoice("shotgun.wav", 3, .8f); vBoom = loadVoice("blast.wav", 4, 1); vHit = loadVoice("hit.wav", 5, .45f); vHead = loadVoice("head.wav", 4, .75f); vEmpty = loadVoice("empty.wav", 2, .6f); vStep = loadVoice("step.wav", 4, .35f); vHurt = loadVoice("hurt.wav", 2, .7f); vPick = loadVoice("pickup.wav", 2, .5f); vWave = loadVoice("wave.wav", 2, .7f); vReload = loadVoice("reload.wav", 1, .8f); vSwap = loadVoice("swap.wav", 2, .6f);
    for (const char* n : { "zombienoise1.ogg", "zombienoise2.ogg", "zombienoise3.ogg", "fastzombie1.ogg", "01_zombey.mp3", "02_zombey.mp3", "03_zombey.mp3", "04_zombey.mp3", "06_zombey.mp3", "07_zombey.mp3" }) groans.push_back(LoadSound(path(n).c_str()));
    music = LoadMusicStream(path("music.wav").c_str()); music.looping = true; SetMusicVolume(music, .32f); PlayMusicStream(music); loadBest(); HideCursor(); aim = { VW / 2, 300 }; pAn.go("idle");
    if (demo && !demoMenu) { newGame(); weapon = (int)forceAim; if (startAt > 1) { startWave(startAt); fade = 0; } } bool quit = false, jetHeld = false, goMenu = false; int frame = 0; float fpsMin = 999, demoT = 0; double lastT = GetTime(); int shots = 0; float worst = 0; double sumScale = 0, sumGpu = 0; float minScale = 1, maxGpu = 0; int slow = 0;

    { // draw everything once while loading, so nothing is prepared in the middle of a fight
        updateCamera(.01f, VW / VH); for (auto& m : mZ) { Draw d; d.m = &m; d.bones = pB.m; draws.push_back(d); } for (auto* m : { &mRifle, &mShotgun, &mMed, &mAmmo, &mNade, &mCasing, &mShell, &mMeat, &mStone }) drawStatic(*m, W3(0, 1, 8), { 0, 0, 0, 1 }, 1);
        for (Texture2D t : { fxFlame, fxBoom[0], fxBoom[1], fxSmoke, texMuzzle[0], texMuzzle[1], texMuzzle[2], texDot, texPaper }) sprite3(t, W3(0, 1, 6), 1, 1, 0, { 1, 1, 1 }, 1, 1, .1f); for (auto& t : texSplat) decal3(t, 0, 8, 1, 1, 0, { 0, 0, 0 }, 1, 1, 0); fly.on = true; fly.p = W3(0, 30, 90); drawJetScene(); fly.on = false; BeginDrawing(); render3d(0, 0, GetRenderWidth(), GetRenderHeight(), 0); ClearBackground(Color{ 18, 18, 20, 255 }); EndDrawing(); }
    while (!WindowShouldClose() && !quit) {
        double T0 = GetTime(); float real = GetFrameTime(), dt = std::min(real, .04f); frame++; time_ += dt; UpdateMusicStream(music); 
#ifdef __ANDROID__
        AndroidFitWindow();
#endif
        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight(), k = (fitView(sw, sh), std::min(sw / VW, sh / VH)); Vector2 off = { (sw - VW * k) / 2, (sh - VH * k) / 2 }; ox = clampf((sw / k - VW) / 2, 0, 460); auto toView = [&](Vector2 m) { return Vector2{ (m.x - off.x) / k, (m.y - off.y) / k }; };
        double now = GetTime(); bool slept = now - lastT > .8 && frame > 3; lastT = now;
        if (ON_PHONE && !fixedScale) { // phones do not tell how long the picture took: watch the pace of the frames, aim for 60 a second
            static float sum = 0, cap = 1; static int n = 0, good = 0, lines = 0; static double sumAll = 0; static int nAll = 0; if (frame == 1) renderScale = .7f; if (!slept && frame > 20) { sum += real; n++; sumAll += real; nAll++; }
            if (n >= 20) { float avg = sum / n; sum = 0; n = 0; cap = std::min(1.f, cap + .004f); if (avg > .0185f) { cap = renderScale; renderScale = std::max(.45f, renderScale * (avg > .024f ? .85f : .94f)); good = 0; } else if (avg < .0174f && ++good > 6) { good = 0; renderScale = std::min(cap, renderScale + .03f); } }
            if (nAll >= 600) { if (++lines < 200) TraceLog(LOG_WARNING, "GAME: fps %.1f sharpness %.2f zombies %d", nAll / sumAll, renderScale, (int)zs.size()); sumAll = 0; nAll = 0; } }
        if (!ON_PHONE && !fixedScale && frame > 3) { // keep every frame inside one screen refresh: lower the sharpness at once when busy, bring it back slowly
            int hz = GetMonitorRefreshRate(GetCurrentMonitor()); float budget = 1000.f / (float)std::max(60, std::min(hz > 0 ? hz : 60, 120)), want = budget * .70f; if (gpuMs > budget * .78f) renderScale = std::max(.5f, renderScale * std::max(.9f, sqrtf(want / gpuMs))); else if (gpuMs < budget * .64f) renderScale = std::min(1.f, renderScale + dt * .12f); }
        if (touch) { std::vector<Raw> raw; if (demo) { if (!demoMenu) raw = botTouches(); } else if (ON_PHONE) { for (int i = 0; i < GetTouchPointCount(); i++) raw.push_back({ GetTouchPointId(i), toView(GetTouchPosition(i)) }); } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) raw.push_back({ 0, toView(GetMousePosition()) }); updateFingers(raw); }
        if (!demo && !touch) { Vector2 m = toView(GetMousePosition()); aim = { clampf(m.x, viewL(), viewR()), clampf(m.y, 0, VH) }; }
        if (ON_PHONE && slept && state == PLAY && !demo) state = PAUSE; if (ON_PHONE && IsKeyPressed(KEY_BACK)) { if (state == PLAY) state = PAUSE; else if (state == PAUSE) state = PLAY; else if (state == OVER) goMenu = true; else quit = true; }
        if (IsKeyPressed(KEY_F11) || (IsKeyDown(KEY_LEFT_ALT) && IsKeyPressed(KEY_ENTER))) ToggleBorderlessWindowed(); if (IsKeyPressed(KEY_M)) { muted = !muted; SetMasterVolume(muted ? 0.f : 1.f); }
        if (IsKeyPressed(KEY_ESCAPE)) state = state == PLAY ? PAUSE : state == PAUSE ? PLAY : state; if (state == PLAY && !demo && !IsWindowFocused()) state = PAUSE;
        float aspect = (VW + 2 * ox) / VH; if (state != PAUSE) updateCamera(dt, aspect);
        if (state == PLAY) { updatePlayer(dt, readInput()); poseSoldier(dt); updateZombies(dt); updateWorld(dt); updateWaves(dt); updateJet(dt); }
        else if (state == MENU) { px = -1.5f; plz = tall ? WALK_START : 4.2f; pvz = 0; hp = 100; moveAmt = 0; pvx = 0; pdir = 0; dashT = 0; pAn.go("idle"); pAn.step(dt); Vector2 keep = aim; aim = { 760 + 160 * sinf(time_ * .3f), 330 }; poseSoldier(dt); aim = keep; if (zs.size() < 7) { wave = 1; spawn(WALKER); zs.back().z = rnd(9, 24); } updateZombies(dt); for (auto& z : zs) if (z.z < 8 && z.atk < 0) { z.z = rnd(22, 27); z.age = 0; } updateWorld(dt); }
        else if (state == OVER) { pAn.step(dt); poseSoldier(dt); updateWorld(dt); if (fly.on) updateJet(dt); }
        if (state == PAUSE && !jetHeld && IsSoundPlaying(sJet)) { PauseSound(sJet); jetHeld = true; } else if (state != PAUSE && jetHeld) { jetHeld = false; if (state == MENU) stopJet(); else ResumeSound(sJet); }
        double T1 = GetTime(); if (lookSkin >= 40) { static Zombie z{}; static float lt = 0; static int st = 0; lt += dt; z.kind = lookSkin >= 50 ? BRUTE : WALKER; z.skin = lookSkin % 10; z.scale = 1.1f; z.x = .5f; z.z = 5.4f; z.age = 9; z.seed = 3; z.side = .3f; z.walk = "zwalk"; if (st < 2) { z.an.go("zwalk", .1f); z.an.step(dt); animate(z, dt); } if (st == 0 && lt > 1) { st = 1; sever(z, 3u << 3, W3(.9f, .8f, 5.2f), 1.2f); } if (st == 1 && lt > 2.5f) { st = 2; breakUp(z, W3(.4f, .2f, 5.6f), 1.5f); } zs.clear(); if (!z.gibbed) zs.push_back(z); px = 0; toSpawn = 0; bossPending = false; hp = 100; }
        else if (lookSkin >= 0) { static Zombie z{}; z.kind = lookSkin >= 10 ? BRUTE : WALKER; z.skin = lookSkin % 10; z.scale = 1.1f; z.x = .4f; if (lookSkin < 20 || z.crawl < 0) z.z = lookSkin < 20 ? 6.6f : 9.f; z.age = 9; z.seed = 3; z.side = .3f; z.walk = "zwalk"; z.an.go("zwalk", .1f); z.an.step(dt); if (lookSkin >= 20) { z.kind = WALKER; if (z.crawl < 0 && z.b.h[0].y > .5f) startCrawl(z); else if (z.crawl >= 0) { z.crawl += dt; if (z.crawl > 1.1f) { z.cph += dt * .6f; float pl = 0; for (float o : { 0.f, .5f }) { float c = frac(z.cph + o); if (c < .5f) pl += sinf(c * 2 * PI); } z.rise = ease(z.rise, pl, 9, dt); z.vz += pl * 11 * dt; z.vz = std::max(0.f, z.vz - (4.6f + 3 * z.vz) * dt); z.z -= z.vz * dt; } } } animate(z, dt); zs.clear(); zs.push_back(z); lookShot = shots % 4; V3 h = z.b.h[HEAD]; const float D[4] = { 2.75f, .62f, 1.25f, 1.35f }, A[4] = { .12f, .25f, -.55f, .5f }, Y[4] = { 1.0f, h.y + .07f, h.y - .22f, .75f }; float a = A[lookShot], r = D[lookShot]; V3 c{ lookShot ? h.x : z.x, Y[lookShot], lookShot ? h.z : -z.z }; if (lookSkin >= 20) { a = lookSkin >= 30 ? 1.25f : .3f; r = 2.9f; c = z.b.h[SPINE1]; c.y = .5f; lookShot = 3; } setView(c + V3{ sinf(a) * r, lookShot == 3 ? .25f : .05f, cosf(a) * r }, a, lookShot == 3 ? -.18f : -.04f, 0, .40f, aspect); }
        const float M = tall ? std::floor((VH - 720) * .42f) : 0, B = tall ? VH - 190 : 600; // where menus start, where the help starts
        BeginDrawing(); ClearBackground(BLACK); drawScene(); sat3 = state == OVER || hp <= 0 ? ease(sat3, .35f, 2, dt) : hp < 30 ? ease(sat3, .7f, 2, dt) : ease(sat3, 1, 3, dt); int X = (int)(off.x - ox * k), Y = (int)off.y; render3d(std::max(0, X), Y, std::min((int)sw, (int)((VW + 2 * ox) * k)), (int)(VH * k), time_);
        double T2 = GetTime(); Camera2D cam{}; cam.offset = off; cam.zoom = k; BeginMode2D(cam); BeginBlendMode(BLEND_ALPHA_PREMULTIPLY); if (state != MENU && lookSkin < 0) { bossBars(); drawHud(); } EndBlendMode();
        if (state == PLAY && touch && hp > 0) drawPads(); if (fade > 0) fullRect(Fade(BLACK, fade));
        auto toMenu = [&] { fly.on = false; if (!jetHeld) StopSound(sJet); zs.clear(); decals.clear(); parts.clear(); items.clear(); gibs.clear(); booms.clear(); buildStreet(); deadT = 0; state = MENU; }; if (goMenu) { goMenu = false; toMenu(); }
        if (state == MENU) {
            DrawRectangleGradientV((int)viewL() - 1, 0, (int)(VW + 2 * ox) + 2, 330, Color{ 0, 0, 0, 170 }, BLANK); text(fTitle, "ZOMBIE SHOOTER", VW / 2, 70 + M, 96, Color{ 225, 45, 35, 255 }, 1); text(fUI, "Hold the street", VW / 2, 172 + M, 34, RAYWHITE, 1); if (touch) text(fUI, "By Ali Naveed", VW / 2, 222 + M, 38, Color{ 255, 205, 70, 255 }, 1); { float y = touch ? 282 + M : 300, s = touch ? 66 : 72; if (button("PLAY", y)) newGame(); if (button("QUIT", y + s)) quit = true; if (touch && button(autoFire ? "AUTO FIRE ON" : "AUTO FIRE OFF", y + 2 * s)) autoFire = !autoFire; if (touch && button(turnName(), y + 3 * s)) turnScreen(); } if (best) text(fUI, "BEST SCORE  " + std::to_string(best), VW / 2, touch ? 554 + M : 446.f, 28, Color{ 255, 210, 90, 255 }, 1);
            DrawRectangle((int)viewL() - 1, (int)B, (int)(VW + 2 * ox) + 2, (int)(VH - B), Color{ 0, 0, 0, 165 }); if (touch) { text(fUI, "LEFT THUMB  move          TOUCH A ZOMBIE  aim and shoot", VW / 2, B + 18, 30, RAYWHITE, 1); text(fUI, "Hold and slide your finger to keep shooting. Touch the head for a headshot", VW / 2, B + 62, 27, LIGHTGRAY, 1); } else { text(fUI, "A / D  move     MOUSE  aim     LEFT CLICK  shoot     RIGHT CLICK  grenade     R  reload", VW / 2, 618, 27, RAYWHITE, 1); text(fUI, "SPACE  roll     1 / 2  weapon     ESC  pause     F11  full screen     M  sound     Shoot the red drums!", VW / 2, 662, 27, LIGHTGRAY, 1); }
        } else if (state == PAUSE) { fullRect(Color{ 0, 0, 0, 150 }); text(fTitle, "PAUSED", VW / 2, 170 + M, 80, RAYWHITE, 1); if (button("RESUME", 310 + M)) { state = PLAY; fireT = .25f; } if (button("MENU", 382 + M)) { saveBest(); toMenu(); } if (button("QUIT", 454 + M)) { saveBest(); quit = true; } if (touch && button(autoFire ? "AUTO FIRE ON" : "AUTO FIRE OFF", 526 + M)) autoFire = !autoFire; if (touch && button(turnName(), 598 + M)) turnScreen(); }
        else if (state == OVER) { fullRect(Color{ 40, 0, 0, 150 }); text(fTitle, "YOU DIED", VW / 2, 90 + M, 100, Color{ 225, 45, 35, 255 }, 1); text(fTitle, "SCORE " + std::to_string(score), VW / 2, 215 + M, 48, RAYWHITE, 1); text(fUI, TextFormat("Wave %d     Kills %d     Headshots %d     Accuracy %d%%", wave, kills, headshots, shotsFired ? shotsHit * 100 / shotsFired : 0), VW / 2, 280 + M, 30, LIGHTGRAY, 1); text(fUI, score >= best && score > 0 ? "NEW BEST SCORE!" : "Best " + std::to_string(best), VW / 2, 322 + M, 30, Color{ 255, 210, 90, 255 }, 1); if (button("PLAY AGAIN", 390 + M)) newGame(); if (button("MENU", 462 + M)) toMenu(); }
        if (!touch || state == PLAY) drawCrosshair(); EndMode2D(); double T3 = GetTime(); EndDrawing(); double T4 = GetTime(); if (frame > 5) { sumScale += renderScale; sumGpu += gpuMs; minScale = std::min(minScale, renderScale); maxGpu = std::max(maxGpu, gpuMs); slow += T4 - T0 > .0125; } if (demo && T4 - T0 > .0125) printf("SLOW f=%d t=%.1f total=%.1f update=%.1f render=%.1f hud=%.1f present=%.1f zs=%d parts=%d decals=%d booms=%d gpu=%.1f scale=%.2f tris=%d\n", frame, time_, (T4 - T0) * 1e3, (T1 - T0) * 1e3, (T2 - T1) * 1e3, (T3 - T2) * 1e3, (T4 - T3) * 1e3, (int)zs.size(), (int)parts.size(), (int)decals.size(), (int)booms.size(), gpuMs, renderScale, triCount);
        if (demo && goreEvery > 0 && state == PLAY) { goreT += dt; for (auto& p : props) if (p.kind == 1) p.gone = true; if (goreT > goreEvery) { const Zombie* n = nullptr; for (auto& z : zs) if (z.dead < 0 && z.z < 11 && z.z > 7 && (!n || z.z < n->z)) n = &z; if (n) { goreT = 0; printf("BLAST at %.2f z=%.1f\n", demoT, n->z); explode(W3(n->x + .3f, .1f, n->z - .7f), 1); } } }
        if (demo) { demoT += dt; if (demoBoom && demoT > 5) { demoBoom = false; for (auto& p : props) if (p.kind == 1) { p.fuse = .02f; break; } } if (frame > 60) { fpsMin = std::min(fpsMin, 1 / std::max(real, 1e-4f)); worst = std::max(worst, real); } if (demoT > (shots + 1) * demoSec / (float)nshots) { Image im = LoadImageFromScreen(); ExportImage(im, (std::string(GetApplicationDirectory()) + "demo" + std::to_string(shots) + ".png").c_str()); UnloadImage(im); shots++; } if (demoT > demoSec) quit = true; }
    }
    if (ON_PHONE && demo) TraceLog(LOG_WARNING, "GAME: demo end frames %d kills %d wave %d pieces %d scale %.2f", frame, kills, wave, limbsOff, renderScale);
    if (demo) printf("SPEED slow=%d of %d gpu avg=%.1f max=%.1f scale avg=%.2f min=%.2f\n", slow, frame, sumGpu / frame, maxGpu, sumScale / frame, minScale);
    if (demo) printf("UPRIGHT %d\n", uprightDead), printf("GORE blown=%d pieces=%d left=%d\n", blownUp, limbsOff, (int)gibs.size()); printf("CRAWL hits=%d crawls=%d longest=%.1f\n", bodyHits, crawls, crawlMax); printf("DEMO wave=%d score=%d kills=%d head=%d hp=%d state=%d fps=%d minfps=%d frames=%d gpu=%s\n", wave, score, kills, headshots, (int)hp, (int)state, GetFPS(), (int)fpsMin, frame, (const char*)glGetString(GL_RENDERER));
    CloseAudioDevice(); CloseWindow();
#ifdef __ANDROID__
    android_app* app = GetAndroidApp(); ANativeActivity_finish(app->activity); // let Android close the screen, then end the process so the next start is clean
    while (!app->destroyRequested) { int ev; android_poll_source* src = nullptr; if (ALooper_pollOnce(-1, nullptr, &ev, (void**)&src) >= 0 && src) src->process(app, src); }
    _exit(0);
#endif
    return 0;
}
