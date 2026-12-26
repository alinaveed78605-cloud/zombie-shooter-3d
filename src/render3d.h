// 3D renderer for Zombie Shooter: skinned characters, real shadows, photo-projected street, fire and smoke, glow.
// World: x right, y up, -z into the street. Game code uses "distance" (positive); W3() converts.
#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#if defined(__ANDROID__) || defined(ES_TEST)
#define PHONE_GFX 1 // phone graphics (OpenGL ES 3); -DES_TEST runs the same shaders on a PC
#else
#define PHONE_GFX 0
#endif
#ifdef __ANDROID__
#include <GLES3/gl31.h>
#include <GLES2/gl2ext.h>
#else
#include "glad.h"
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef Vector3 V3; typedef Quaternion Qt;
static inline V3 W3(float x, float y, float dist) { return { x, y, -dist }; }
static inline V3 mulv(V3 a, V3 b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
static inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 norm3(V3 a) { float l = sqrtf(dot3(a, a)); return l > 1e-8f ? a * (1 / l) : V3{ 0, 1, 0 }; }
static inline V3 mix3(V3 a, V3 b, float t) { return a + (b - a) * t; }
static inline V3 rotq(Qt q, V3 v) { V3 u{ q.x, q.y, q.z }, t = Vector3CrossProduct(u, v) * 2.f; return v + t * q.w + Vector3CrossProduct(u, t); }
static inline Qt mulq(Qt a, Qt b) { return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z }; }
static inline Qt axis(V3 a, float r) { float s = sinf(r / 2); return { a.x * s, a.y * s, a.z * s, cosf(r / 2) }; }
static inline Qt rotv(V3 r) { float l = sqrtf(dot3(r, r)); return l < 1e-5f ? Qt{ 0, 0, 0, 1 } : axis(r * (1 / l), l); }
static inline Qt rotY(float r) { return axis({ 0, 1, 0 }, r); }
static inline Qt rotX(float r) { return axis({ 1, 0, 0 }, r); }
static inline Qt rotZ(float r) { return axis({ 0, 0, 1 }, r); }
static inline Qt inv(Qt q) { return { -q.x, -q.y, -q.z, q.w }; }
static inline Qt nlerp(Qt a, Qt b, float t) { float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -1.f : 1.f; Qt q{ a.x + (b.x * s - a.x) * t, a.y + (b.y * s - a.y) * t, a.z + (b.z * s - a.z) * t, a.w + (b.w * s - a.w) * t }; float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return { q.x * l, q.y * l, q.z * l, q.w * l }; }
static inline Qt fromTo(V3 a, V3 b) { a = norm3(a); b = norm3(b); float d = dot3(a, b); if (d > .99999f) return { 0, 0, 0, 1 }; if (d < -.9999f) return axis(norm3(Vector3CrossProduct(a, fabsf(a.x) < .9f ? V3{ 1, 0, 0 } : V3{ 0, 1, 0 })), PI); V3 c = Vector3CrossProduct(a, b); Qt q{ c.x, c.y, c.z, 1 + d }; float l = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return { q.x * l, q.y * l, q.z * l, q.w * l }; }
static inline Qt lookq(V3 d) { return mulq(rotY(atan2f(d.x, d.z)), rotX(-asinf(Clamp(d.y, -1, 1)))); } // turns +z toward d

// ---------- models and movement clips ----------
enum Bone { PELVIS, SPINE, SPINE1, SPINE2, NECK, HEAD, JAW, LCLAV, LUARM, LFARM, LHAND, RCLAV, RUARM, RFARM, RHAND, LTHIGH, LCALF, LFOOT, LTOE, RTHIGH, RCALF, RFOOT, RTOE, NB };
struct Sub { GLuint vao = 0; int n = 0, ln[4] = {}; size_t lo[4] = {}; int pn[11][2] = {}; size_t po[11][2] = {}; Texture2D tex{}, nrm{}; int flags = 0; float gloss = .3f; };
struct Model3 { std::vector<Sub> s; bool skin = false; int par[NB]; V3 rest[NB]; Qt A[NB]; V3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f }; };
// a body can come apart in 11 pieces: head, chest, hips, then upper and lower halves of the arms and legs
static const unsigned SEG[11] = { 1u << HEAD | 1u << JAW, 1u << SPINE1 | 1u << SPINE2 | 1u << NECK | 1u << LCLAV | 1u << RCLAV, 1u << PELVIS | 1u << SPINE, 1u << LUARM, 1u << LFARM | 1u << LHAND, 1u << RUARM, 1u << RFARM | 1u << RHAND, 1u << LTHIGH, 1u << LCALF | 1u << LFOOT | 1u << LTOE, 1u << RTHIGH, 1u << RCALF | 1u << RFOOT | 1u << RTOE };
struct Clip { int n = 0; bool loop = false; float fps = 30, speed = 1, low = 0; std::vector<V3> p; std::vector<Qt> q; float len() const { return n / fps; } };
struct Pose { V3 p; Qt q[NB]; };                       // p: hip offset in leg lengths, q: turn of every bone from a T-pose, facing +z
struct Body { V3 h[NB]; Qt R[NB]; Vector4 m[NB * 3]; float scale = 1; }; // solved skeleton in the world

static std::string dir3;
static std::map<std::string, Texture2D> texCache;
static Texture2D tex3(const std::string& f, bool premul = false, bool clampIt = false) {
    auto it = texCache.find(f); if (it != texCache.end()) return it->second; Image i;
    if (!f.empty() && f[0] == '#') { unsigned v = 0; sscanf(f.c_str() + 1, "%x", &v); i = GenImageColor(1, 1, Color{ (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255 }); }
    else i = LoadImage((dir3 + f).c_str());
    if (!i.data) { TraceLog(LOG_WARNING, "GAME: missing picture %s", f.c_str()); i = GenImageColor(1, 1, MAGENTA); }
    ImageFormat(&i, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); if (premul) ImageAlphaPremultiply(&i);
    Texture2D t = LoadTextureFromImage(i); UnloadImage(i); GenTextureMipmaps(&t); SetTextureFilter(t, t.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR); if (!premul) { SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X); glBindTexture(GL_TEXTURE_2D, t.id); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glBindTexture(GL_TEXTURE_2D, 0); }
    if (clampIt || premul) SetTextureWrap(t, TEXTURE_WRAP_CLAMP); else SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    return texCache[f] = t;
}
struct Rd { FILE* f; bool ok = true; template <class T> T get() { T v{}; if (fread(&v, sizeof(T), 1, f) != 1) ok = false; return v; } std::string str(int n) { char b[65] = {}; if (fread(b, 1, n, f) != (size_t)n) ok = false; return b; } };
// simpler copy of a shape: points in the same small cell (and same part of the picture) become one
static std::vector<unsigned> simpler(const std::vector<float>& v, int st, const std::vector<unsigned>& ix, float cell, float uv, bool sides) {
    std::map<std::array<int, 6>, unsigned> cells; std::vector<unsigned> to(v.size() / st), out; for (size_t i = 0; i < to.size(); i++) { const float* p = &v[i * st]; int side = !sides ? 0 : (p[3] > 0) | (p[4] > 0) << 1 | (p[5] > 0) << 2; to[i] = cells.insert({ { (int)floorf(p[0] / cell), (int)floorf(p[1] / cell), (int)floorf(p[2] / cell), (int)floorf(p[6] * uv), (int)floorf(p[7] * uv), side }, (unsigned)i }).first->second; }
    for (size_t i = 0; i + 2 < ix.size(); i += 3) { unsigned a = to[ix[i]], b = to[ix[i + 1]], c = to[ix[i + 2]]; if (a != b && b != c && a != c) { out.push_back(a); out.push_back(b); out.push_back(c); } } return out;
}
static Model3 loadModel3(const char* f) {
    Model3 m; Rd r{ fopen((dir3 + f).c_str(), "rb") }; if (!r.f) { TraceLog(LOG_WARNING, "GAME: missing model %s", f); return m; }
    r.get<int>(); int ns = r.get<int>(), nb = r.get<int>(); m.skin = nb > 0; if (nb) for (int i = 0; i < NB; i++) { m.par[i] = r.get<int>(); m.rest[i] = r.get<V3>(); m.A[i] = r.get<Qt>(); }
    for (int k = 0; k < ns; k++) {
        std::string t = r.str(64), n = r.str(64); Sub s; s.flags = r.get<int>(); s.gloss = r.get<float>(); int nv = r.get<int>(), ni = r.get<int>(), st = nb ? 16 : 8;
        std::vector<float> v(nv * st); std::vector<unsigned> ix(ni); if (fread(v.data(), 4, v.size(), r.f) != v.size() || fread(ix.data(), 4, ix.size(), r.f) != ix.size()) { TraceLog(LOG_WARNING, "GAME: broken model %s", f); break; }
        for (int i = 0; i < nv; i++) { float* p = &v[i * st]; m.lo = Vector3Min(m.lo, { p[0], p[1], p[2] }); m.hi = Vector3Max(m.hi, { p[0], p[1], p[2] }); }
        s.n = s.ln[0] = ni; if (nb || ni > 6000) for (int l = 1; l < 4; l++) { bool sh = l == 3 && !(s.flags & 1); std::vector<unsigned> e = simpler(v, st, std::vector<unsigned>(ix.begin(), ix.begin() + ni), l == 1 ? (nb ? .016f : .012f) : sh ? .045f : nb ? .040f : .034f, sh ? 0 : l == 2 ? 12 : 20, !sh); s.lo[l] = ix.size() * 4; s.ln[l] = (int)e.size(); ix.insert(ix.end(), e.begin(), e.end()); } else for (int l = 1; l < 4; l++) s.ln[l] = ni;
        if (nb) for (int g = 0; g < 11; g++) for (int l = 0; l < 2; l++) { std::vector<unsigned> e; size_t a = s.lo[l + 1] / 4; for (int i = 0; i + 2 < s.ln[l + 1]; i += 3) { float w = 0; for (int c = 0; c < 3; c++) { const float* p = &v[ix[a + i + c] * st]; for (int q = 0; q < 4; q++) if (SEG[g] >> (int)(p[8 + q] + .5f) & 1) w += p[12 + q]; } if (w > .01f) for (int c = 0; c < 3; c++) e.push_back(ix[a + i + c]); } s.po[g][l] = ix.size() * 4; s.pn[g][l] = (int)e.size(); ix.insert(ix.end(), e.begin(), e.end()); }
        TraceLog(LOG_INFO, "GAME: shape %s %d %d %d %d", f, s.ln[0] / 3, s.ln[1] / 3, s.ln[2] / 3, s.ln[3] / 3); s.tex = tex3(t); s.nrm = tex3(n.empty() ? "#8080ff" : n); if (n.empty()) s.flags |= 4;
        GLuint b[2]; glGenVertexArrays(1, &s.vao); glBindVertexArray(s.vao); glGenBuffers(2, b); glBindBuffer(GL_ARRAY_BUFFER, b[0]); glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW);
        const int sz[5] = { 3, 3, 2, 4, 4 }; size_t o = 0; for (int a = 0; a < (nb ? 5 : 3); a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, sz[a], GL_FLOAT, GL_FALSE, st * 4, (void*)(o * 4)); o += sz[a]; }
        glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); m.s.push_back(s);
    }
    fclose(r.f); return m;
}
// a lump of torn meat with a broken bone standing out of it (or, without the bone, a piece of road)
static Model3 makeLump(int seed, bool meat) {
    const int S = 64; Image im = GenImageColor(S, S, BLACK); Color* q = (Color*)im.data; auto H = [&](int a, int b) { unsigned h = (unsigned)(a * 374761393 + b * 668265263 + seed * 97531); h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; };
    auto N = [&](float x, float y) { int a = (int)floorf(x), b = (int)floorf(y); float u = x - a, w = y - b; return (H(a, b) * (1 - u) + H(a + 1, b) * u) * (1 - w) + (H(a, b + 1) * (1 - u) + H(a + 1, b + 1) * u) * w; };
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float n = N(x * .16f, y * .16f) * .6f + N(x * .5f, y * .5f) * .4f; if (!meat) { unsigned char g = (unsigned char)(58 + 60 * n); q[y * S + x] = { g, (unsigned char)(g * .97f), (unsigned char)(g * .92f), 255 }; } else if (y < 8) q[y * S + x] = { (unsigned char)(120 + 50 * n), (unsigned char)(72 + 55 * n), (unsigned char)(52 + 45 * n), 255 }; else { n = N(x * .3f, y * .12f) * .5f + N(x * .8f, y * .5f) * .5f; bool fat = n > .74f; q[y * S + x] = fat ? Color{ 104, 58, 46, 255 } : Color{ (unsigned char)(30 + 78 * n * n), (unsigned char)(8 + 14 * n * n), (unsigned char)(8 + 12 * n * n), 255 }; } }
    Texture2D t = LoadTextureFromImage(im); UnloadImage(im); GenTextureMipmaps(&t); SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR); std::vector<float> v; std::vector<unsigned> ix; const int U = 18, V = 12;
    for (int j = 0; j <= V; j++) for (int i = 0; i <= U; i++) { float a = (i % U) * 2 * PI / U, b = j * PI / V; V3 d{ sinf(b) * cosf(a), cosf(b), sinf(b) * sinf(a) }; float k1 = N(d.x * 2.1f + 9 + d.y * 1.3f, d.z * 2.1f + 9 - d.y * 1.7f), k2 = N(d.x * 5.3f + 19 + d.y * 3.1f, d.z * 5.3f + 19 - d.y * 3.7f), r = meat ? .62f + .40f * k1 + .34f * k2 : .74f + .48f * k1; V3 p = d * r; if (!meat) p.y *= .7f; else { p.y *= .55f; d = norm3({ d.x + (k2 - .5f) * 1.5f, d.y * 1.5f + (k1 - .5f), d.z + (.5f - k2) * 1.2f }); } float e[8] = { p.x, p.y, p.z, d.x, d.y, d.z, i * 2.f / U, .16f + .8f * j / V }; v.insert(v.end(), e, e + 8); }
    for (int j = 0; j < V; j++) for (int i = 0; i < U; i++) { unsigned a = j * (U + 1) + i, b = a + 1, c = a + U + 1, d = c + 1; for (unsigned k : { a, b, d, a, d, c }) ix.push_back(k); }
    if (meat) { unsigned o = (unsigned)v.size() / 8; for (int i = 0; i <= 8; i++) for (int j = 0; j < 3; j++) { float a = (i % 8) * PI / 4, r = j == 2 ? .0f : .27f, y = j == 0 ? 0 : j == 1 ? 1.15f + .35f * H(i % 8, 3) : 1.12f; float e[8] = { cosf(a) * r, y, sinf(a) * r, j == 2 ? 0 : cosf(a), j == 2 ? 1.f : 0, j == 2 ? 0 : sinf(a), i / 8.f, j == 2 ? .16f : .04f }; v.insert(v.end(), e, e + 8); } for (unsigned i = 0; i < 8; i++) for (unsigned j = 0; j < 2; j++) { unsigned a = o + i * 3 + j, b = a + 1, c = a + 3, d = a + 4; for (unsigned k : { a, b, d, a, d, c }) ix.push_back(k); } }
    Model3 m; Sub s; s.flags = 4; s.gloss = meat ? .34f : .12f; s.tex = t; s.nrm = tex3("#8080ff"); s.n = (int)ix.size(); for (int& l : s.ln) l = s.n; GLuint b[2]; glGenVertexArrays(1, &s.vao); glBindVertexArray(s.vao); glGenBuffers(2, b); glBindBuffer(GL_ARRAY_BUFFER, b[0]); glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW);
    for (int a = 0; a < 3; a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, a == 2 ? 2 : 3, GL_FLOAT, GL_FALSE, 32, (void*)(size_t)(a * 12)); } glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); m.lo = { -1, -1, -1 }; m.hi = { 1, 1, 1 }; m.s.push_back(s); return m;
}
static std::map<std::string, Clip> clips;
static void loadClips(const char* f) {
    Rd r{ fopen((dir3 + f).c_str(), "rb") }; if (!r.f) return; r.get<int>(); int n = r.get<int>(); r.get<int>();
    for (int i = 0; i < n; i++) { std::string nm = r.str(32); Clip c; c.n = r.get<int>(); c.loop = r.get<int>(); c.fps = r.get<float>(); for (int k = 0; k < c.n; k++) { c.p.push_back(r.get<V3>()); for (int j = 0; j < NB; j++) c.q.push_back(r.get<Qt>()); } clips[nm] = c; }
    fclose(r.f);
}
static void sample(const Clip& c, float t, Pose& o) {
    float f = t * c.fps; int a, b; if (c.loop) { f = fmodf(f, (float)c.n); if (f < 0) f += c.n; a = (int)f % c.n; b = (a + 1) % c.n; } else { f = Clamp(f, 0, c.n - 1.001f); a = (int)f; b = std::min(a + 1, c.n - 1); }
    float w = f - floorf(f); o.p = mix3(c.p[a], c.p[b], w); for (int j = 0; j < NB; j++) o.q[j] = nlerp(c.q[a * NB + j], c.q[b * NB + j], w);
}
static void mixPose(Pose& a, const Pose& b, float t) { if (t <= 0) return; a.p = mix3(a.p, b.p, t); for (int j = 0; j < NB; j++) a.q[j] = nlerp(a.q[j], b.q[j], t); }
// places every joint; R[] already holds the world turn of each bone
static void joints(const Model3& m, Body& b, V3 hip) { b.h[0] = hip; for (int j = 1; j < NB; j++) { int p = m.par[j]; b.h[j] = b.h[p] + rotq(b.R[p], m.rest[j] - m.rest[p]) * b.scale; } }
static float lowest(const Model3& m, const Body& b) { float lo = 1e9f; for (int j : { LFOOT, LTOE, RFOOT, RTOE }) lo = std::min(lo, b.h[j].y - m.rest[j].y * b.scale); return lo; }
static void shift(Body& b, V3 d) { for (auto& h : b.h) h = h + d; }
static void matrices(const Model3& m, Body& b) {
    for (int j = 0; j < NB; j++) { Qt q = b.R[j]; float s = b.scale; V3 x = rotq(q, { s, 0, 0 }), y = rotq(q, { 0, s, 0 }), z = rotq(q, { 0, 0, s }), r = m.rest[j], t = b.h[j] - (x * r.x + y * r.y + z * r.z);
        b.m[j * 3] = { x.x, y.x, z.x, t.x }; b.m[j * 3 + 1] = { x.y, y.y, z.y, t.y }; b.m[j * 3 + 2] = { x.z, y.z, z.z, t.z }; }
}
static void ik(const Model3& m, Body& b, int u, V3 target, V3 pole) { // bends arm u,u+1 so the hand u+2 reaches the target
    V3 A = b.h[u]; float l1 = Vector3Length(m.rest[u + 1] - m.rest[u]) * b.scale, l2 = Vector3Length(m.rest[u + 2] - m.rest[u + 1]) * b.scale; V3 d = target - A; float L = std::min(Vector3Length(d), (l1 + l2) * .995f); V3 dn = norm3(d);
    float x = (l1 * l1 - l2 * l2 + L * L) / (2 * L), y = sqrtf(std::max(0.f, l1 * l1 - x * x)); V3 pv = pole - A; pv = norm3(pv - dn * dot3(pv, dn)); V3 e = A + dn * x + pv * y, w = A + dn * L;
    b.R[u] = mulq(fromTo(rotq(b.R[u], m.rest[u + 1] - m.rest[u]), e - A), b.R[u]); b.h[u + 1] = e; b.R[u + 1] = b.R[u]; b.R[u + 1] = mulq(fromTo(rotq(b.R[u + 1], m.rest[u + 2] - m.rest[u + 1]), w - e), b.R[u + 1]); b.h[u + 2] = w; b.R[u + 2] = b.R[u + 1];
}
static void measureClips(const Model3& m) { // walking speed (m/s) and lowest foot of every clip, so feet do not slide or float
    for (auto& kv : clips) { Clip& c = kv.second; Body b; Pose p; float sp = 0, lo = 1e9f; int cnt = 0; V3 pl{}, pr{};
        for (int k = 0; k <= c.n * 2; k++) { sample(c, k * .5f / c.fps, p); for (int j = 0; j < NB; j++) b.R[j] = mulq(p.q[j], m.A[j]); joints(m, b, m.rest[0] + p.p * m.rest[0].y); lo = std::min(lo, lowest(m, b)); V3 l = b.h[LTOE], r = b.h[RTOE]; if (k) { bool left = l.y < r.y; float v = (left ? pl.z - l.z : pr.z - r.z) * c.fps * 2; if (v > 0) { sp += v; cnt++; } } pl = l; pr = r; }
        c.low = lo; c.speed = cnt ? std::max(.3f, sp / cnt) : 1; }
}

// ---------- shaders ----------
#if PHONE_GFX
#define GLSL_HEAD "#version 300 es\nprecision highp float; precision highp int; precision highp sampler2D; precision highp sampler2DShadow;\n#define PHONE\n"
#else
#define GLSL_HEAD "#version 330\n#extension GL_ARB_sample_shading : enable\n"
#endif
static const char* COMMON = R"(
uniform sampler2D uPano; uniform sampler2DShadow uShadow; uniform vec3 uAmb[6]; uniform vec3 uSunDir, uSunCol, uEye, uFog; uniform mat4 uLightVP; uniform vec4 uLP[6]; uniform vec3 uLC[6]; uniform vec2 uPanoFov; uniform float uTime;
vec3 lin(vec3 c){ return c*c*(c*.3+.7); }
vec3 amb(vec3 n){ vec3 s=n*n; return (n.x>0.?uAmb[0]:uAmb[1])*s.x+(n.y>0.?uAmb[2]:uAmb[3])*s.y+(n.z>0.?uAmb[4]:uAmb[5])*s.z; }
vec2 panoUV(vec3 d){ float lo=atan(d.x,-d.z), la=asin(clamp(d.y/length(d),-1.,1.)); return vec2(clamp(lo/(2.*uPanoFov.x)+.5,.002,.998), clamp(.5-la/(2.*uPanoFov.y),.002,.998)); }
float hash(vec2 p){ return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453); }
float shadowAt(vec3 p, vec3 n){ vec4 q=uLightVP*vec4(p+n*.02,1); vec3 s=q.xyz*.5+.5; if(s.x<.01||s.x>.99||s.y<.01||s.y>.99||s.z>1.) return 1.; float a=hash(gl_FragCoord.xy)*6.283, r=0.; mat2 m=mat2(cos(a),sin(a),-sin(a),cos(a));
  
#ifdef PHONE
#define TAPS 6
#else
#define TAPS 12
#endif
  for(int i=0;i<TAPS;i++){ float f=(float(i)+.5)/float(TAPS); float t=float(i)*2.39996; vec2 o=m*vec2(cos(t),sin(t))*sqrt(f)*.0032; r+=texture(uShadow,vec3(s.xy+o,s.z-.0012)); } return r/float(TAPS); }
vec3 lights(vec3 p, vec3 n, vec3 v, float gl, float wrap, out vec3 sp){ vec3 c=vec3(0); sp=vec3(0); for(int i=0;i<6;i++){ if(uLP[i].w<=0.) continue; vec3 d=uLP[i].xyz-p; float l2=dot(d,d), l=sqrt(l2), k=clamp(1.-l/uLP[i].w,0.,1.); k*=k/(l2*.35+.35); vec3 L=d/l; c+=uLC[i]*k*max((dot(n,L)+wrap)/(1.+wrap),0.); vec3 h=normalize(L+v); sp+=uLC[i]*k*pow(max(dot(n,h),0.),mix(8.,90.,gl))*gl; } return c; }
vec3 fog(vec3 c, vec3 p, float cap){ float d=length(p-uEye); float w=.95+.12*sin(p.x*.3+uTime*.25)*sin(p.z*.12-uTime*.17); float f=1.-exp(-max(0.,d-7.)*.021*w*exp(-max(0.,p.y)*.10)); return mix(c,uFog,min(f,cap)); }
)";
static const char* MESH_VS = GLSL_HEAD R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aN; layout(location=2) in vec2 aUV; layout(location=3) in vec4 aBI; layout(location=4) in vec4 aBW;
uniform mat4 uVP; uniform vec4 uB[69]; uniform float uFat; uniform int uMask; out vec3 vP; out vec3 vN; out vec2 vUV; out vec3 vR;
#ifdef PHONE
out float vIn;
#endif
void main(){ vec4 a=vec4(0),b=vec4(0),c=vec4(0); for(int i=0;i<4;i++){ int k=int(aBI[i]+.5)*3; a+=uB[k]*aBW[i]; b+=uB[k+1]*aBW[i]; c+=uB[k+2]*aBW[i]; }
  vec4 p=vec4(aPos,1); if(uFat>0.){ float y=aPos.y, no=0., lim=0.; for(int i=0;i<4;i++){ int j=int(aBI[i]+.5); float w=aBW[i]; if(j==5||j==6||j==10||j==14) no+=w; else if(j==9||j==13){ lim+=w; no+=w*.45; } else if(j==8||j==12||j>=15) lim+=w; }
    vec3 q=vec3(aPos.x,0,aPos.z+.02), rd=q/max(length(q),.05); float k=(.30*smoothstep(.10,.45,y)+.70*smoothstep(.72,1.05,y))*(1.-smoothstep(1.45,1.56,y)*(1.-lim))*max(0.,1.-no); p.xyz+=mix(rd,aN,min(lim,1.))*uFat*k; p.z+=uFat*1.1*max(rd.z,0.)*exp(-pow((y-1.08)/.17,2.))*(1.-min(lim,1.)); } // giants: thick body, heavy belly
  vP=vec3(dot(a,p),dot(b,p),dot(c,p)); vN=vec3(dot(a.xyz,aN),dot(b.xyz,aN),dot(c.xyz,aN)); vUV=aUV; vR=aPos; gl_Position=uVP*vec4(vP,1); float in_=1.; if(uMask!=0){ in_=0.; for(int i=0;i<4;i++) if(((uMask>>int(aBI[i]+.5))&1)!=0) in_+=aBW[i]; } 
#ifdef PHONE
  vIn=in_;
#else
  gl_ClipDistance[0]=in_-.5;
#endif
 } // only the piece that is still there
)";
static const char* MESH_FS = R"(
in vec3 vP; in vec3 vN; in vec2 vUV; in vec3 vR; out vec4 o; uniform sampler2D uTex, uNrm; uniform int uFlags; uniform float uGloss, uFlash, uSeen, uChar; uniform vec3 uTint; uniform vec4 uW[8]; uniform int uMask;
#if defined(PHONE) && defined(FADE)
in float vIn;
#endif
float n3(vec3 p){ vec3 i=floor(p), f=fract(p); f=f*f*(3.-2.*f); float a=0.; for(int k=0;k<8;k++){ vec3 c=vec3(k&1,(k>>1)&1,(k>>2)&1); vec3 w=mix(1.-f,f,c); a+=w.x*w.y*w.z*fract(sin(dot(i+c,vec3(12.99,78.23,37.72)))*43758.5); } return a; }
void main(){ vec4 t=texture(uTex,vUV); 
#ifdef FADE
  if((uFlags&1)!=0){ if(t.a<.45) discard; } 
#ifdef PHONE
  if(vIn<.5||uSeen<fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))))+.004) discard;
#else
  if(uSeen<1.){ int n=int(uSeen*4.+fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))))); if(n<1) discard; gl_SampleMask[0]=(1<<n)-1; } else gl_SampleMask[0]=15;
#endif
#endif
 
  vec3 N=normalize(vN), V=normalize(uEye-vP); if(!gl_FrontFacing) N=-N; float gl=uGloss, skin=0.; bool dead=(uFlags&2)!=0;
  if((uFlags&4)==0){ vec4 m=texture(uNrm,vUV); if(dead) skin=clamp((m.a-.25)/.75,0.,1.); gl=m.z; vec2 x=(m.xy*2.-1.)*1.1; vec3 dx=dFdx(vP), dy=dFdy(vP); vec2 ux=dFdx(vUV), uy=dFdy(vUV); vec3 r1=cross(dy,N), r2=cross(N,dx); vec3 T=r1*ux.x+r2*uy.x, B=r1*ux.y+r2*uy.y; float s=inversesqrt(max(max(dot(T,T),dot(B,B)),1e-12)); N=normalize(T*s*x.x-B*s*x.y+N*sqrt(max(.05,1.-dot(x,x)))); }
  vec3 alb=lin(t.rgb)*uTint; float wet=0.; for(int i=0;i<8;i++) if(uW[i].w>0.){ float d=length(vR-uW[i].xyz)/uW[i].w; if(d<3.){ d+=(n3(vR*38.)-.5)*1.3+(n3(vR*90.)-.5)*.5; wet=max(wet,smoothstep(1.25,.75,d)); alb=mix(alb,vec3(.012,.001,.001),smoothstep(.45,.2,d)); } } alb=mix(alb,min(alb,vec3(.085,.004,.003)),wet); gl=mix(gl,.8,wet);
  if(uMask!=0&&!gl_FrontFacing&&(uFlags&1)==0){ alb=vec3(.085,.006,.005)*(.35+n3(vR*60.)); gl=.55; } // the inside, seen through the cut
  float coal=0., yy=0.; if(uChar>0.){ yy=vR.y/uChar; float n=n3(vR*9.)*.6+n3(vR*31.)*.4, rust=smoothstep(.42,.62,n3(vR*5.)*.65+n*.35+(yy-.5)*.35), soot=smoothstep(.42,.95,yy+(n-.5)*.8); alb=mix(alb,vec3(.13,.048,.018)*(.4+1.1*n),rust*.9); alb=mix(alb,vec3(.013,.011,.010),soot*.92); gl*=1.-.85*max(rust,soot); if(vN.y>.6&&yy>.8){ alb=vec3(.012,.010,.009); coal=smoothstep(.42,.72,n3(vR*30.+vec3(0,uTime*.2,0)))*(.75+.25*sin(uTime*2.7+vR.x*25.)); } }
  float sh=shadowAt(vP,normalize(vN)), nl=dot(N,uSunDir); vec3 sp; vec3 pl=lights(vP,N,V,gl,.25,sp); float ao=.55+.45*smoothstep(0.,1.1,vP.y);
  vec3 wr=dead?mix(vec3(.12),vec3(.50,.24,.17),skin):vec3(.18); vec3 c=alb*(amb(N)*ao*1.9+uSunCol*sh*max((vec3(nl)+wr)/(1.+wr),vec3(0))+pl); float F=.04+.5*pow(1.-max(dot(N,V),0.),5.)*gl; if(dead) F=min(F*mix(.30,1.,max(skin,smoothstep(.35,.6,gl))),.10); vec3 H=normalize(uSunDir+V);
  c+=uSunCol*sh*pow(max(dot(N,H),0.),mix(6.,120.,gl))*gl*gl*.9+sp*.6; c+=lin(textureLod(uPano,panoUV(reflect(-V,N)),mix(7.5,3.,gl)).rgb)*F*(.4+gl)*1.6*ao;
  c+=vec3(.9,.25,.18)*uFlash*.035; if(uChar>0.) c+=vec3(3.2,.75,.09)*coal+vec3(.42,.045,.004)*smoothstep(.90,1.,yy)*(1.-coal)*smoothstep(.3,.7,n3(vR*7.+vec3(0,uTime*.12,0))); o=vec4(fog(c,vP,.8),1); }
)";
static const char* ENV_VS = GLSL_HEAD "layout(location=0) in vec3 aPos; layout(location=1) in vec3 aN; uniform mat4 uVP; out vec3 vP; out vec3 vN; void main(){ vP=aPos; vN=aN; gl_Position=uVP*vec4(aPos,1); }";
static const char* ENV_FS = R"(
in vec3 vP; in vec3 vN; out vec4 o; uniform sampler2D uMarks;
void main(){ vec3 d=vP-vec3(0,1.6,0); vec3 raw=texture(uPano,panoUV(d)).rgb; vec3 c=lin(raw)*1.30; vec3 N=normalize(vN), V=normalize(uEye-vP); float wet=0.;
  if(N.y>.5){ vec4 k=texture(uMarks,vec2((vP.x+8.)/16.,(-vP.z-1.)/32.)); if(abs(vP.x)<8.&&-vP.z>1.&&-vP.z<33.){ c=mix(c,lin(k.rgb),k.a); wet=smoothstep(.6,.95,k.a); } N=normalize(vec3(sin(vP.x*5.+sin(vP.z*3.))*.008,1,cos(vP.z*4.+sin(vP.x*5.))*.008)); c*=mix(.50,1.,shadowAt(vP,vec3(0,1,0))); float F=.03+.6*pow(1.-max(dot(N,V),0.),5.); c+=lin(textureLod(uPano,panoUV(reflect(-V,N)),wet>.1?3.5:6.).rgb)*F*(wet*.45+.10); }
  vec3 sp; vec3 pl=lights(vP,N,V,.2+wet*.6,.1,sp); c+=pl*(lin(raw)*1.5+.02)*(1.-wet*.6)+sp*(.08+wet*.5); float sky=smoothstep(.62,.78,min(raw.b,raw.r))*smoothstep(4.,9.,vP.y); o=vec4(fog(c,vP,mix(.78,.12,sky)),1); }
)";
static const char* FX_VS = GLSL_HEAD "layout(location=0) in vec3 aPos; layout(location=1) in vec4 aUV; layout(location=2) in vec4 aC; layout(location=3) in vec4 aX; uniform mat4 uVP; uniform vec3 uFwd, uEye; out vec4 vUV,vC,vX; out float vD; out vec3 vP; void main(){ vUV=aUV; vC=aC; vX=aX; vP=aPos; vD=dot(aPos-uEye,uFwd); gl_Position=uVP*vec4(aPos,1); }";
static const char* FX_FS = GLSL_HEAD R"(in vec4 vUV,vC,vX; in float vD; out vec4 o; uniform sampler2D uTex, uDepth; uniform vec2 uSize; uniform vec2 uNF; // vX: frame blend, additive, softness, lit
void main(){ vec4 t=mix(texture(uTex,vUV.xy),texture(uTex,vUV.zw),vX.x); float z=texture(uDepth,gl_FragCoord.xy/uSize).r*2.-1.; float s=2.*uNF.x*uNF.y/(uNF.y+uNF.x-z*(uNF.y-uNF.x)); float k=clamp((s-vD)/max(vX.z,.002),0.,1.)*clamp((vD-.35)*2.,0.,1.); o=vec4(t.rgb*t.rgb/max(t.a,.02)*vC.rgb,t.a*(1.-vX.y))*vC.a*k; o.rgb=mix(o.rgb,t.a*vC.rgb*vC.a*k,vX.w); }
)";
static const char* DEC_FS = R"(in vec4 vUV,vC,vX; in float vD; in vec3 vP; out vec4 o; uniform sampler2D uTex;
void main(){ float a=texture(uTex,vUV.xy).a*vC.a; vec3 V=normalize(uEye-vP); vec3 sp; vec3 L=amb(vec3(0,1,0))*1.6*mix(.5,1.,shadowAt(vP,vec3(0,1,0)))+lights(vP,vec3(0,1,0),V,.7,.2,sp); vec3 c=vC.rgb*L; if(vX.w>0.){ float F=.03+.6*pow(1.-max(V.y,0.),5.); c+=lin(textureLod(uPano,panoUV(reflect(-V,vec3(0,1,0))),3.5).rgb)*F*vX.w+sp*vX.w*.5; } o=vec4(fog(c,vP,.7)*a,a); }
)";
static const char* QUAD_VS = GLSL_HEAD "out vec2 uv; void main(){ uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2); gl_Position=vec4(uv*2.-1.,0,1); }";
static const char* BLUR_FS = GLSL_HEAD "in vec2 uv; out vec4 o; uniform sampler2D uTex; uniform vec2 uDir; uniform float uCut; uniform vec2 uS; vec4 T(vec2 p){ return texture(uTex,clamp(p,.004,.992)*uS); } void main(){ vec3 c=vec3(0); if(uCut>0.){ for(int i=0;i<4;i++){ vec3 t=min(T(uv+uDir*vec2(float(i&1)-.5,float(i>>1)-.5)).rgb,vec3(12)); float l=max(t.r,max(t.g,t.b)); c+=t*smoothstep(uCut,uCut*1.8,l)*.25; } } else { float w[5]=float[](.227,.1946,.1216,.0541,.0162); c=T(uv).rgb*w[0]; for(int i=1;i<5;i++) c+=(T(uv+uDir*float(i)*1.4).rgb+T(uv-uDir*float(i)*1.4).rgb)*w[i]; } o=vec4(c,1); }";
// The jet flies behind the photo walls. Each of its pixels looks up what the photo shows there: open sky lets it through, houses and wires hide it.
static const char* SKYGATE = R"(
uniform vec4 uWall[14]; uniform sampler2D uBg; uniform vec3 uFwd; uniform vec2 uNF; uniform float uJetZ;
float gate(vec3 p){ vec3 r=p-uEye; vec2 e=vec2(uEye.x,-uEye.z), d=vec2(r.x,-r.z); float t=1e9; for(int i=0;i<14;i++){ vec2 a=uWall[i].xy-e, b=uWall[i].zw-uWall[i].xy; float k=d.x*b.y-d.y*b.x; if(abs(k)<1e-5) continue; float s=(a.x*b.y-a.y*b.x)/k, u=(a.x*d.y-a.y*d.x)/k; if(s>0.&&u>=0.&&u<=1.) t=min(t,s); }
  vec3 P=uEye+r*min(t,1.); float m=t>=1.||P.y>59.5?1.:textureLod(uBg,panoUV(P-vec3(0,1.6,0)),0.).a; float z=max(dot(P-uEye,uFwd),uNF.x*1.1), v=dot(r,uFwd); gl_FragDepth=((uNF.y+uNF.x-2.*uNF.x*uNF.y/z)/(uNF.y-uNF.x))*.5+.5-2e-4+1.9e-4*clamp((v-uJetZ+15.)/45.,0.,1.); return m; }
)";
static const char* JET_FS = R"(
in vec3 vP; in vec3 vN; in vec2 vUV; in vec3 vR; out vec4 o; uniform sampler2D uTex, uNrm; uniform int uFlags; uniform float uGloss, uBurn;
void main(){ float m=gate(vP); if(m<.03) discard; vec3 N=normalize(vN), V=normalize(uEye-vP); if(!gl_FrontFacing) N=-N; float gl=uGloss; vec3 alb=lin(texture(uTex,vUV).rgb); bool glass=(uFlags&4)!=0;
  if(!glass){ vec4 q=texture(uNrm,vUV); gl=q.z*.62; vec2 x=q.xy*2.-1.; vec3 dx=dFdx(vP), dy=dFdy(vP); vec2 ux=dFdx(vUV), uy=dFdy(vUV); vec3 r1=cross(dy,N), r2=cross(N,dx); vec3 T=r1*ux.x+r2*uy.x, B=r1*ux.y+r2*uy.y; float s=inversesqrt(max(max(dot(T,T),dot(B,B)),1e-14)); N=normalize(T*s*x.x-B*s*x.y+N*sqrt(max(.05,1.-dot(x,x)))); }
  vec3 c=alb*(amb(N)*1.9+vec3(.19,.18,.17)*max(-N.y,0.)+uSunCol*max((dot(N,uSunDir)+.15)/1.15,0.)); float F=.04+.5*pow(1.-max(dot(N,V),0.),5.)*(.3+gl); vec3 R=reflect(-V,N); vec3 env=R.y>0.?lin(textureLod(uPano,panoUV(R),mix(7.,3.5,gl)).rgb)*1.3:uAmb[3]*1.6; c+=env*F*(glass?2.4:.5+gl); vec3 H=normalize(uSunDir+V); c+=uSunCol*pow(max(dot(N,H),0.),mix(8.,140.,gl))*gl*gl*(glass?2.:.7);
  float nz=smoothstep(-5.6,-6.6,vR.z)*smoothstep(1.35,.95,abs(vR.x)); c+=vec3(3.0,.85,.17)*nz*uBurn*(.35+.65*max(dot(V,normalize(vP-uEye))*-1.,0.))*.55;
  vec3 d=vP-vec3(0,1.6,0); float far_=length(vP-uEye); vec3 sky=lin(textureLod(uBg,panoUV(d),6.).rgb)*1.25; c=mix(c,sky,min(.80,1.-exp(-far_/620.))); o=vec4(c,m); }
)";
static const char* JETFX_FS = R"(in vec4 vUV,vC,vX; in float vD; in vec3 vP; out vec4 o; uniform sampler2D uTex;
void main(){ vec4 t=texture(uTex,vUV.xy); float k=gate(vP)*vC.a; if(k<.002) discard; float far_=length(vP-uEye); k*=exp(-far_/900.); o=vec4(t.a*vC.rgb,t.a*(1.-vX.y))*k; }
)";
static const char* POST_FS = GLSL_HEAD R"(in vec2 uv; out vec4 o; uniform sampler2D uTex,uB1,uB2,uDepth; uniform vec2 uPx,uNF; uniform float uTime,uSat,uHurt; uniform vec2 uS; uniform vec4 uHeat[2]; uniform float uHeatD[2]; uniform vec4 uWave; uniform float uAsp;
vec4 T(sampler2D t,vec2 p){ return texture(t,min(p*uS,uS-uPx*1.5)); }
float ld(vec2 p){ float z=T(uDepth,p).r*2.-1.; return 2.*uNF.x*uNF.y/(uNF.y+uNF.x-z*(uNF.y-uNF.x)); }
vec2 heat(){ vec2 r=uv; for(int i=0;i<2;i++){ if(uHeat[i].w<=0.) continue; vec2 q=(uv-uHeat[i].xy)/uHeat[i].zw; float m=exp(-dot(q,q)*1.6)*(1.-float(i)*.65); if(m<.01||ld(uv)<uHeatD[i]) continue; r+=m*.00055*vec2(sin(uv.y*260.-uTime*17.+sin(uv.x*90.)*2.)+sin(uv.y*131.-uTime*11.+uv.x*190.),.6*sin(uv.x*170.+uv.y*60.-uTime*9.)); } if(uWave.w>0.&&ld(uv)>4.2){ vec2 q=(uv-uWave.xy)*vec2(uAsp,1); float d=length(q), b=(d-uWave.z)/(.02+.22*uWave.z); r-=q/max(d,1e-3)/vec2(uAsp,1)*exp(-b*b*3.)*uWave.w; } return r; } // blast wave bends the picture
void main(){ vec2 c=uv-.5, uv=heat(); vec3 h=T(uTex,uv).rgb; vec3 s=(T(uTex,uv+vec2(uPx.x,0)/uS).rgb+T(uTex,uv-vec2(uPx.x,0)/uS).rgb+T(uTex,uv+vec2(0,uPx.y)/uS).rgb+T(uTex,uv-vec2(0,uPx.y)/uS).rgb)*.25; h=max(h+(h-min(s,vec3(1.5)))*.28*step(h.g,1.2),0.);

  h+=T(uB1,uv).rgb*.35+T(uB2,uv).rgb*.55; h*=1.24; vec3 x=h; x=mix(x,1.-exp(-(x-.6)*1.25)*.4,step(.6,x)); x=clamp(x,0.,1.); vec3 g=pow(x,vec3(1./2.2)); float l=dot(g,vec3(.3,.59,.11)); g=mix(vec3(l),g,.86*uSat); g=mix(g,g*g*(3.-2.*g),.30); g*=mix(vec3(.985,1.,1.03),vec3(1.035,1.,.95),smoothstep(.15,.7,l)); g*=1.-dot(c,c)*.42; g+=(fract(sin(dot(gl_FragCoord.xy+fract(uTime)*91.,vec2(12.9898,78.233)))*43758.5)-.5)*.022; o=vec4(g,1); }
)";

struct Prog { GLuint id = 0; std::map<std::string, GLint> u; GLint loc(const char* n) { auto it = u.find(n); if (it != u.end()) return it->second; return u[n] = glGetUniformLocation(id, n); } };
static GLuint shaderOf(GLenum t, const std::string& s) { GLuint h = glCreateShader(t); const char* c = s.c_str(); glShaderSource(h, 1, &c, nullptr); glCompileShader(h); GLint ok; glGetShaderiv(h, GL_COMPILE_STATUS, &ok); if (!ok) { char b[2000]; glGetShaderInfoLog(h, 2000, nullptr, b); TraceLog(LOG_ERROR, "GAME: shader: %s", b); } return h; }
static Prog program(const char* vs, const std::string& fs) { Prog p; p.id = glCreateProgram(); GLuint a = shaderOf(GL_VERTEX_SHADER, vs), b = shaderOf(GL_FRAGMENT_SHADER, fs); glAttachShader(p.id, a); glAttachShader(p.id, b); glLinkProgram(p.id); GLint ok; glGetProgramiv(p.id, GL_LINK_STATUS, &ok); if (!ok) { char l[2000]; glGetProgramInfoLog(p.id, 2000, nullptr, l); TraceLog(LOG_ERROR, "GAME: link: %s", l); } glDeleteShader(a); glDeleteShader(b); return p; }

// ---------- scene ----------
struct Light { V3 p; float r; V3 c; };
struct Draw { const Model3* m; const Vector4* bones; Vector4 own[3]; V3 tint{ 1, 1, 1 }; float flash = 0, seen = 1, burnt = 0, fat = 0; Vector4 w[8] = {}; unsigned mask = 0, segs = 0; }; // mask: bones still there (0: all), segs: pieces to draw (0: the whole shape)
struct FxV { V3 p; Vector4 uv, c, x; };
struct FxQ { Texture2D t; float d; FxV v[4]; };
struct View3 { V3 eye{ 0, 1.6f, 0 }, fwd{ 0, 0, -1 }, right{ 1, 0, 0 }, up{ 0, 1, 0 }; float tanY = .4f, aspect = 1.78f; Matrix vp; } ;
static View3 view;
static std::vector<Draw> draws; static std::vector<Light> lights3; static std::vector<FxQ> fxs, decs;
static Texture2D panoTex, panoBg, marksTex; static V3 ambC[6]; static Vector2 panoFov; static const V3 SUN = norm3({ -.62f, 1.0f, .34f }); static float sat3 = 1, renderScale = 1;
static Prog pJet, pJetFx, pMesh, pFade, pShadow, pEnv, pFx, pDec, pBlur, pPost; static GLuint envVao, fxVao, fxVbo, quadVao, shFbo, shTex; static int envN, cutN;
static GLuint msFbo, msCol, msDep, rsFbo, rsCol, rsDep, fxFbo, blFbo[4], blTex[4]; static int rw, rh, aw, ah; static GLuint gpuQ[4]; static int gpuI = 0; static float gpuMs = 0;
static const float NEAR3 = .12f, FAR3 = 150; static const int SHN = PHONE_GFX ? 1024 : 2048;

static void setView(V3 eye, float yaw, float pitch, float roll, float tanY, float aspect) {
    view.eye = eye; Qt q = mulq(rotY(yaw), mulq(rotX(pitch), rotZ(roll))); view.fwd = rotq(q, { 0, 0, -1 }); view.right = rotq(q, { 1, 0, 0 }); view.up = rotq(q, { 0, 1, 0 }); view.tanY = tanY; view.aspect = aspect;
    view.vp = MatrixMultiply(MatrixLookAt(eye, eye + view.fwd, view.up), MatrixPerspective(2 * atanf(tanY), aspect, NEAR3, FAR3));
}
static void drawStatic(const Model3& m, V3 p, Qt q, float s, V3 tint = { 1, 1, 1 }, float flash = 0, V3 pivot = { 0, 0, 0 }) {
    Draw d; d.m = &m; d.bones = nullptr; V3 x = rotq(q, { s, 0, 0 }), y = rotq(q, { 0, s, 0 }), z = rotq(q, { 0, 0, s }), t = p - (x * pivot.x + y * pivot.y + z * pivot.z); d.own[0] = { x.x, y.x, z.x, t.x }; d.own[1] = { x.y, y.y, z.y, t.y }; d.own[2] = { x.z, y.z, z.z, t.z }; d.tint = tint; d.flash = flash; draws.push_back(d);
}
static bool jetOn = false, jetHeatOn = false; static Vector4 jetM[3]; static float jetBurn = 1; static V3 jetPos, jetHeat; static const Model3* jetModel = nullptr; static std::vector<FxQ> skyFx; // the fly-past
static V3 wavePos; static float waveAge = 9, waveBig = 1; static V3 heatPos; static bool heatOn = false; // hot air above a fire makes the picture behind it shimmer
static void light3(V3 p, float r, V3 c) { lights3.push_back({ p, r, c }); }
// camera-facing picture; cells: cols x rows flipbook, frame may be fractional
static void sprite3(Texture2D t, V3 p, float w, float h, float rot, V3 c, float a, float add = 0, float soft = .3f, int cols = 1, int rows = 1, float frame = 0, bool flip = false, bool flat = false) {
    if (a <= .002f) return; FxQ q; q.t = t; q.d = dot3(p - view.eye, view.fwd); if (q.d < .3f) return; float cs = cosf(rot * DEG2RAD), sn = sinf(rot * DEG2RAD); int n = cols * rows, f0 = (int)frame % n, f1 = (f0 + 1) % n; float fb = frame - floorf(frame); if (n == 1) f1 = f0;
    const float ux[4] = { -.5f, .5f, .5f, -.5f }, uy[4] = { -.5f, -.5f, .5f, .5f };
    for (int i = 0; i < 4; i++) { float x = ux[i] * w, y = uy[i] * h, X = x * cs - y * sn, Y = x * sn + y * cs; q.v[i].p = p + view.right * X + view.up * Y; float u = flip ? .5f - ux[i] : ux[i] + .5f, v = .5f - uy[i]; q.v[i].uv = { (f0 % cols + u) / cols, (f0 / cols + v) / rows, (f1 % cols + u) / cols, (f1 / cols + v) / rows }; q.v[i].c = { c.x, c.y, c.z, a }; q.v[i].x = { fb, add, soft, flat ? 1.f : 0.f }; }
    fxs.push_back(q);
}
static void streak3(Texture2D t, V3 a, V3 b, float w, V3 c, float al, float add = 1) { // line facing the camera
    FxQ q; q.t = t; V3 mid = (a + b) * .5f; q.d = dot3(mid - view.eye, view.fwd); if (q.d < .2f || dot3(a - view.eye, view.fwd) < .1f || dot3(b - view.eye, view.fwd) < .1f) return; V3 s = norm3(Vector3CrossProduct(b - a, mid - view.eye)) * (w * .5f); V3 p[4] = { a - s, a + s, b + s, b - s }; const float u[4] = { .5f, .5f, .5f, .5f }, v[4] = { 0, 1, 1, 0 };
    for (int i = 0; i < 4; i++) { q.v[i].p = p[i]; q.v[i].uv = { u[i], v[i], u[i], v[i] }; q.v[i].c = { c.x, c.y, c.z, al }; q.v[i].x = { 0, add, .02f, 1 }; } fxs.push_back(q);
}
static void ribbon3(Texture2D t, V3 a, V3 b, float wa, float wb, V3 c, float aa, float ab, float add, bool strip) { // soft-edged band between two points; strip: no fading at its ends
    V3 mid = (a + b) * .5f, e = mid - view.eye; if (dot3(a - view.eye, view.fwd) < 1 || dot3(b - view.eye, view.fwd) < 1) return; FxQ q; q.t = t; q.d = dot3(e, view.fwd); V3 s = norm3(Vector3CrossProduct(b - a, e)); V3 p[4] = { a - s * (wa * .5f), a + s * (wa * .5f), b + s * (wb * .5f), b - s * (wb * .5f) }; const float u[4] = { 0, 1, 1, 0 }, v[4] = { 0, 0, 1, 1 };
    for (int i = 0; i < 4; i++) { float vv = strip ? .5f : v[i]; q.v[i].p = p[i]; q.v[i].uv = { u[i], vv, u[i], vv }; q.v[i].c = { c.x, c.y, c.z, i < 2 ? aa : ab }; q.v[i].x = { 0, add, .02f, 1 }; } fxs.push_back(q);
}
static void decal3(Texture2D t, float x, float dist, float sx, float sz, float rot, V3 c, float a, float wet, int layer) {
    FxQ q; q.t = t; q.d = (float)layer; float cs = cosf(rot * DEG2RAD), sn = sinf(rot * DEG2RAD); const float ux[4] = { -1, 1, 1, -1 }, uy[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) { float X = ux[i] * sx, Z = uy[i] * sz; q.v[i].p = W3(x + X * cs - Z * sn, .004f, dist + X * sn + Z * cs); q.v[i].uv = { ux[i] * .5f + .5f, uy[i] * .5f + .5f, 0, 0 }; q.v[i].c = { c.x, c.y, c.z, a }; q.v[i].x = { 0, 0, 0, wet }; } decs.push_back(q);
}
static GLuint makeTex(int w, int h, GLenum in, GLenum fmt, GLenum type, GLenum filt) { GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, in, w, h, 0, fmt, type, nullptr); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); return t; }
static void targets(int w, int h) {
    if (w == aw && h == ah) return; if (aw) { glDeleteFramebuffers(1, &msFbo); glDeleteFramebuffers(1, &rsFbo); glDeleteFramebuffers(1, &fxFbo); glDeleteFramebuffers(4, blFbo); glDeleteRenderbuffers(1, &msCol); glDeleteRenderbuffers(1, &msDep); glDeleteTextures(1, &rsCol); glDeleteTextures(1, &rsDep); glDeleteTextures(4, blTex); }
    aw = w; ah = h; glGenRenderbuffers(1, &msCol); glBindRenderbuffer(GL_RENDERBUFFER, msCol); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_R11F_G11F_B10F, w, h); glGenRenderbuffers(1, &msDep); glBindRenderbuffer(GL_RENDERBUFFER, msDep); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, w, h);
    glGenFramebuffers(1, &msFbo); glBindFramebuffer(GL_FRAMEBUFFER, msFbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msCol); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDep); if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) TraceLog(LOG_ERROR, "GAME: ms target incomplete");
    rsCol = makeTex(w, h, GL_R11F_G11F_B10F, GL_RGB, GL_FLOAT, GL_LINEAR); rsDep = makeTex(w, h, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    glGenFramebuffers(1, &rsFbo); glBindFramebuffer(GL_FRAMEBUFFER, rsFbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rsCol, 0); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, rsDep, 0); if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) TraceLog(LOG_ERROR, "GAME: target incomplete");
    glGenFramebuffers(1, &fxFbo); glBindFramebuffer(GL_FRAMEBUFFER, fxFbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rsCol, 0);
    glGenFramebuffers(4, blFbo); for (int i = 0; i < 4; i++) { int k = i < 2 ? 4 : 16; blTex[i] = makeTex(std::max(1, w / k), std::max(1, h / k), GL_R11F_G11F_B10F, GL_RGB, GL_FLOAT, GL_LINEAR); glBindFramebuffer(GL_FRAMEBUFFER, blFbo[i]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blTex[i], 0); }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glBindTexture(GL_TEXTURE_2D, 0); glBindRenderbuffer(GL_RENDERBUFFER, 0);
}
static const float WALL[][2] = { { -6.2f, -4 }, { -5.6f, 3 }, { -5.35f, 6.5f }, { -4.66f, 9 }, { -3.9f, 15 }, { -3.5f, 20.3f }, { -2.6f, 34 }, { -2.0f, 60 }, { 4.6f, 60 }, { 5.4f, 41 }, { 7.6f, 25 }, { 8.8f, 17 }, { 9.3f, 11.7f }, { 9.0f, 7 }, { 9.0f, -4 } }; // building fronts seen from above (x, distance)
static void init3d(const char* street) {
    std::string fs = std::string(GLSL_HEAD) + COMMON; pMesh = program(MESH_VS, fs + MESH_FS); pFade = program(MESH_VS, std::string(GLSL_HEAD) + "#define FADE\n" + COMMON + MESH_FS); pShadow = program(MESH_VS, std::string(GLSL_HEAD) + "in vec2 vUV; uniform sampler2D uTex; uniform int uFlags;\n#ifdef PHONE\nin float vIn;\n#endif\nvoid main(){\n#ifdef PHONE\nif(vIn<.5) discard;\n#endif\nif((uFlags&1)!=0 && texture(uTex,vUV).a<.45) discard; }"); pEnv = program(ENV_VS, fs + ENV_FS); pFx = program(FX_VS, FX_FS); pDec = program(FX_VS, fs + DEC_FS); pJet = program(MESH_VS, fs + SKYGATE + JET_FS); pJetFx = program(FX_VS, fs + SKYGATE + JETFX_FS); pBlur = program(QUAD_VS, BLUR_FS); pPost = program(QUAD_VS, POST_FS);
    std::vector<float> v; auto vert = [&](V3 p, V3 n) { for (float f : { p.x, p.y, p.z, n.x, n.y, n.z }) v.push_back(f); }; auto quad = [&](V3 a, V3 b, V3 c, V3 d, V3 n) { vert(a, n); vert(b, n); vert(c, n); vert(a, n); vert(c, n); vert(d, n); };
    quad(W3(-30, 0, -6), W3(30, 0, -6), W3(30, 0, 70), W3(-30, 0, 70), { 0, 1, 0 }); int nw = sizeof(WALL) / sizeof(WALL[0]);
    for (int i = 0; i + 1 < nw; i++) { V3 a = W3(WALL[i][0], 0, WALL[i][1]), b = W3(WALL[i + 1][0], 0, WALL[i + 1][1]), h{ 0, 60, 0 }; V3 n = norm3(Vector3CrossProduct(b - a, h)); if (dot3(n, W3(0, 0, 10) - a) < 0) n = n * -1; quad(a, b, b + h, a + h, n); }
    envN = (int)v.size() / 6; std::string cut = dir3 + street + "_cut.txt"; // things of the photo that stand up on their own: outline rows (left, right, height in degrees)
    if (FILE* f = fopen(cut.c_str(), "r")) { int n = 0; if (fscanf(f, "%d", &n) != 1) n = 0; for (int i = 0; i < n; i++) { int m = 0; if (fscanf(f, "%d", &m) != 1 || m < 2 || m > 64) break; std::vector<V3> L, R; for (int k = 0; k < m; k++) { float a, b, e; if (fscanf(f, "%f %f %f", &a, &b, &e) != 3) break; auto ray = [&](float lo) { lo *= DEG2RAD; float la = e * DEG2RAD; return V3{ sinf(lo) * cosf(la), sinf(la), -cosf(lo) * cosf(la) }; }; L.push_back(ray(a)); R.push_back(ray(b)); }
        if ((int)L.size() < m) break; V3 g = norm3(L.back() + R.back()), base = g * (1.6f / std::max(.02f, -g.y)), nn = norm3({ -base.x, 0, -base.z }); float D = -(nn.x * base.x + nn.z * base.z); auto put = [&](V3 r) { float t = D / std::max(.05f, -(nn.x * r.x + nn.z * r.z)); return V3{ 0, 1.6f, 0 } + r * t; }; for (int k = 0; k + 1 < m; k++) quad(put(L[k]), put(R[k]), put(R[k + 1]), put(L[k + 1]), nn); } fclose(f); }
    cutN = (int)v.size() / 6 - envN; GLuint b; glGenVertexArrays(1, &envVao); glBindVertexArray(envVao); glGenBuffers(1, &b); glBindBuffer(GL_ARRAY_BUFFER, b); glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STATIC_DRAW); glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, nullptr); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void*)12);
    glGenVertexArrays(1, &fxVao); glBindVertexArray(fxVao); glGenBuffers(1, &fxVbo); glBindBuffer(GL_ARRAY_BUFFER, fxVbo); const int sz[4] = { 3, 4, 4, 4 }; size_t o = 0; for (int a = 0; a < 4; a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, sz[a], GL_FLOAT, GL_FALSE, sizeof(FxV), (void*)(o * 4)); o += sz[a]; } glGenVertexArrays(1, &quadVao); glBindVertexArray(0);
    shTex = makeTex(SHN, SHN, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL); glGenFramebuffers(1, &shFbo); glBindFramebuffer(GL_FRAMEBUFFER, shFbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shTex, 0); { GLenum none = GL_NONE; glDrawBuffers(1, &none); } glReadBuffer(GL_NONE); glBindFramebuffer(GL_FRAMEBUFFER, 0); glBindBuffer(GL_ARRAY_BUFFER, 0); glBindTexture(GL_TEXTURE_2D, 0);
}
static void loadStreet(const char* n) {
    panoTex = tex3(std::string(n) + ".jpg", false, true); { Image a = LoadImage((dir3 + n + "_bg.jpg").c_str()), s = LoadImage((dir3 + n + "_sky.png").c_str()); if (!a.data) a = GenImageColor(4, 4, GRAY); ImageFormat(&a, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); if (s.data && s.width == a.width && s.height == a.height) { ImageFormat(&s, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE); unsigned char *p = (unsigned char*)a.data, *q = (unsigned char*)s.data; for (int i = 0; i < a.width * a.height; i++) p[i * 4 + 3] = q[i]; } else TraceLog(LOG_WARNING, "GAME: no sky mask"); if (s.data) UnloadImage(s); // alpha: where the photo shows open sky
        panoBg = LoadTextureFromImage(a); UnloadImage(a); GenTextureMipmaps(&panoBg); SetTextureFilter(panoBg, TEXTURE_FILTER_ANISOTROPIC_8X); glBindTexture(GL_TEXTURE_2D, panoBg.id); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glBindTexture(GL_TEXTURE_2D, 0); SetTextureWrap(panoBg, TEXTURE_WRAP_CLAMP); } marksTex = tex3(std::string(n) + "_marks.png", false, true); if (FILE* f = fopen((dir3 + n + ".txt").c_str(), "r")) { bool ok = fscanf(f, "%f %f", &panoFov.x, &panoFov.y) == 2; for (auto& a : ambC) ok = ok && fscanf(f, "%f %f %f", &a.x, &a.y, &a.z) == 3; if (!ok) TraceLog(LOG_WARNING, "GAME: bad street file"); panoFov.x *= DEG2RAD; panoFov.y *= DEG2RAD; fclose(f); }
}
static void bindTex(int u, GLuint t) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, t); }
static void common(Prog& p, const Matrix& lvp, float time) {
    glUseProgram(p.id); float16 a = MatrixToFloatV(view.vp), l = MatrixToFloatV(lvp); glUniformMatrix4fv(p.loc("uVP"), 1, GL_FALSE, a.v); glUniformMatrix4fv(p.loc("uLightVP"), 1, GL_FALSE, l.v); glUniform3fv(p.loc("uAmb"), 6, &ambC[0].x); glUniform3f(p.loc("uSunDir"), SUN.x, SUN.y, SUN.z); glUniform3f(p.loc("uSunCol"), .62f, .58f, .50f); glUniform3f(p.loc("uEye"), view.eye.x, view.eye.y, view.eye.z); glUniform3f(p.loc("uFwd"), view.fwd.x, view.fwd.y, view.fwd.z); glUniform3f(p.loc("uFog"), .47f, .43f, .37f); glUniform2f(p.loc("uPanoFov"), panoFov.x, panoFov.y); glUniform1f(p.loc("uTime"), time);
    float lp[24] = {}, lc[18] = {}; for (int i = 0; i < 6 && i < (int)lights3.size(); i++) { lp[i * 4] = lights3[i].p.x; lp[i * 4 + 1] = lights3[i].p.y; lp[i * 4 + 2] = lights3[i].p.z; lp[i * 4 + 3] = lights3[i].r; lc[i * 3] = lights3[i].c.x; lc[i * 3 + 1] = lights3[i].c.y; lc[i * 3 + 2] = lights3[i].c.z; } glUniform4fv(p.loc("uLP"), 6, lp); glUniform3fv(p.loc("uLC"), 6, lc);
    glUniform1i(p.loc("uPano"), 2); glUniform1i(p.loc("uShadow"), 3); bindTex(2, panoTex.id); bindTex(3, shTex); glActiveTexture(GL_TEXTURE0); glUniform1i(p.loc("uTex"), 0);
}
static int triCount = 0;
#if PHONE_GFX
static void clipOn(bool) {}
#else
static void clipOn(bool on) { if (on) glEnable(GL_CLIP_DISTANCE0); else glDisable(GL_CLIP_DISTANCE0); }
#endif
static void drawList(Prog& p, bool shadow, bool soft = false) { // soft: only what fades or has cut-out hair; it needs the slower shader
    glUniform1i(p.loc("uTex"), 0); if (!shadow) glUniform1i(p.loc("uNrm"), 1); glVertexAttrib4f(3, 0, 0, 0, 0); glVertexAttrib4f(4, 1, 0, 0, 0);
    for (auto& d : draws) { const Vector4* b0 = d.bones ? d.bones : d.own; float z = dot3(V3{ b0[0].w, b0[1].w, b0[2].w } - view.eye, view.fwd); float busy = Clamp((renderScale - .5f) * 2.5f, 0, 1); int lod = d.bones ? (shadow ? 3 : z < 4.5f + 4 * busy ? 0 : z < 8 + 6 * busy ? 1 : 2) : shadow ? 3 : z < 6 ? 0 : z < 13 ? 1 : 2; if (d.bones) glUniform4fv(p.loc("uB"), NB * 3, &d.bones[0].x); else glUniform4fv(p.loc("uB"), 3, &d.own[0].x);
        glUniform1f(p.loc("uFat"), d.fat); glUniform1i(p.loc("uMask"), (int)d.mask); clipOn(d.mask != 0); if (!shadow) { glUniform3f(p.loc("uTint"), d.tint.x, d.tint.y, d.tint.z); glUniform1f(p.loc("uFlash"), d.flash); glUniform1f(p.loc("uSeen"), d.seen); glUniform1f(p.loc("uChar"), d.burnt); glUniform4fv(p.loc("uW"), 8, &d.w[0].x); }
        for (auto& s : d.m->s) { if (!shadow && soft != (d.seen < 1 || (s.flags & 1) || (PHONE_GFX && d.mask))) continue; glUniform1i(p.loc("uFlags"), s.flags); if ((s.flags & 1) || (d.mask && !shadow)) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE); if (!shadow) { glUniform1f(p.loc("uGloss"), s.gloss); bindTex(1, s.nrm.id); } bindTex(0, s.tex.id); glBindVertexArray(s.vao); if (d.segs) { int l = shadow || lod > 1; for (int g = 0; g < 11; g++) if (d.segs >> g & 1 && s.pn[g][l]) { glDrawElements(GL_TRIANGLES, s.pn[g][l], GL_UNSIGNED_INT, (void*)s.po[g][l]); triCount += s.pn[g][l] / 3; } } else { glDrawElements(GL_TRIANGLES, s.ln[lod], GL_UNSIGNED_INT, (void*)s.lo[lod]); triCount += s.ln[lod] / 3; } } }
    clipOn(false);
}
static void drawFx(std::vector<FxQ>& q) {
    if (q.empty()) return; std::vector<FxV> v; v.reserve(q.size() * 6); for (auto& f : q) for (int i : { 0, 1, 2, 0, 2, 3 }) v.push_back(f.v[i]); glBindVertexArray(fxVao); glBindBuffer(GL_ARRAY_BUFFER, fxVbo); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(FxV), v.data(), GL_STREAM_DRAW);
    for (size_t a = 0; a < q.size();) { size_t b = a; while (b < q.size() && q[b].t.id == q[a].t.id) b++; bindTex(0, q[a].t.id); glDrawArrays(GL_TRIANGLES, (int)a * 6, (int)(b - a) * 6); a = b; }
}
static void tri() { glDrawArrays(GL_TRIANGLES, 0, 3); }
static void drawJet(const Matrix& lvp, float time) { // after the street, before road marks and smoke
    Matrix far_ = MatrixMultiply(MatrixLookAt(view.eye, view.eye + view.fwd, view.up), MatrixPerspective(2 * atanf(view.tanY), view.aspect, .5f, 4000)); float16 vp = MatrixToFloatV(far_); float w[56]; for (int i = 0; i < 14; i++) for (int k = 0; k < 4; k++) w[i * 4 + k] = WALL[i + k / 2][k % 2];
    auto set = [&](Prog& p) { common(p, lvp, time); glUniformMatrix4fv(p.loc("uVP"), 1, GL_FALSE, vp.v); glUniform4fv(p.loc("uWall"), 14, w); glUniform1i(p.loc("uBg"), 4); bindTex(4, panoBg.id); glUniform3f(p.loc("uFwd"), view.fwd.x, view.fwd.y, view.fwd.z); glUniform2f(p.loc("uNF"), NEAR3, FAR3); glUniform1f(p.loc("uJetZ"), dot3(jetPos - view.eye, view.fwd)); };
    glEnable(GL_BLEND); if (jetModel) { set(pJet); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glUniform4fv(pJet.loc("uB"), 3, &jetM[0].x); glUniform1f(pJet.loc("uFat"), 0); glUniform1f(pJet.loc("uBurn"), jetBurn); glUniform1i(pJet.loc("uNrm"), 1); glVertexAttrib4f(3, 0, 0, 0, 0); glVertexAttrib4f(4, 1, 0, 0, 0); for (auto& s : jetModel->s) { glUniform1i(pJet.loc("uFlags"), s.flags); glUniform1f(pJet.loc("uGloss"), s.gloss); bindTex(1, s.nrm.id); bindTex(0, s.tex.id); glBindVertexArray(s.vao); glDrawElements(GL_TRIANGLES, s.ln[0], GL_UNSIGNED_INT, nullptr); triCount += s.ln[0] / 3; } }
    if (!skyFx.empty()) { std::stable_sort(skyFx.begin(), skyFx.end(), [](const FxQ& a, const FxQ& b) { return a.d > b.d; }); set(pJetFx); glDepthMask(GL_FALSE); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); drawFx(skyFx); glDepthMask(GL_TRUE); } glDisable(GL_BLEND); bindTex(4, 0); glActiveTexture(GL_TEXTURE0);
}
// draws everything queued this frame into the window rectangle (pixels from the bottom-left corner)
static void render3d(int X, int Y, int WW, int HH, float time) {
    rlDrawRenderBatchActive(); targets(std::max(16, WW), std::max(16, HH)); rw = std::max(16, (int)(aw * renderScale)); rh = std::max(16, (int)(ah * renderScale)); triCount = 0;
#ifndef __ANDROID__
    if (!gpuQ[0]) { glGenQueries(4, gpuQ); for (GLuint q : gpuQ) { glBeginQuery(GL_TIME_ELAPSED, q); glEndQuery(GL_TIME_ELAPSED); } } gpuI = (gpuI + 1) % 4; { GLint ok = 0; glGetQueryObjectiv(gpuQ[gpuI], GL_QUERY_RESULT_AVAILABLE, &ok); if (ok) { GLuint64 ns = 0; glGetQueryObjectui64v(gpuQ[gpuI], GL_QUERY_RESULT, &ns); gpuMs = ns * 1e-6f; } } glBeginQuery(GL_TIME_ELAPSED, gpuQ[gpuI]);
#endif
    V3 c = W3(0, 0, 13); Matrix lv = MatrixLookAt(c + SUN * 30.f, c, { 0, 0, -1 }), lp = MatrixOrtho(-13, 13, -14, 14, 1, 60), lvp = MatrixMultiply(lv, lp);
    glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    glBindFramebuffer(GL_FRAMEBUFFER, shFbo); glViewport(0, 0, SHN, SHN); glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 3); glUseProgram(pShadow.id); float16 m = MatrixToFloatV(lvp); glUniformMatrix4fv(pShadow.loc("uVP"), 1, GL_FALSE, m.v); drawList(pShadow, true); glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo); glViewport(0, 0, rw, rh); glClearColor(.5f, .48f, .45f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
#ifndef __ANDROID__
    glEnable(GL_MULTISAMPLE);
#endif
    common(pMesh, lvp, time); drawList(pMesh, false); common(pFade, lvp, time); drawList(pFade, false, true); glDisable(GL_CULL_FACE);
    common(pEnv, lvp, time); glUniform1i(pEnv.loc("uMarks"), 0); bindTex(0, marksTex.id); glBindVertexArray(envVao); bindTex(2, panoBg.id); glDrawArrays(GL_TRIANGLES, 0, envN); bindTex(2, panoTex.id); if (cutN > 0) glDrawArrays(GL_TRIANGLES, envN, cutN);
    if (jetOn) drawJet(lvp, time);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glBlendEquation(GL_FUNC_ADD); glDepthMask(GL_FALSE); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -2); std::stable_sort(decs.begin(), decs.end(), [](const FxQ& a, const FxQ& b) { return a.d < b.d; }); common(pDec, lvp, time); drawFx(decs); glDisable(GL_POLYGON_OFFSET_FILL); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, rsFbo); 
#ifdef __ANDROID__
    { static int wholeDepth = -1; glBlitFramebuffer(0, 0, rw, rh, 0, 0, rw, rh, GL_COLOR_BUFFER_BIT, GL_NEAREST); if (wholeDepth < 1) glBlitFramebuffer(0, 0, rw, rh, 0, 0, rw, rh, GL_DEPTH_BUFFER_BIT, GL_NEAREST); // some phones copy depth only as a whole
      if (wholeDepth < 0) { bool part = rw < aw || rh < ah, bad = glGetError() != 0; if (part || bad) wholeDepth = bad; if (bad) { glBlitFramebuffer(0, 0, aw, ah, 0, 0, aw, ah, GL_DEPTH_BUFFER_BIT, GL_NEAREST); if (glGetError()) wholeDepth = 2; TraceLog(LOG_WARNING, "GAME: depth way %d", wholeDepth); } }
      else if (wholeDepth == 1) glBlitFramebuffer(0, 0, aw, ah, 0, 0, aw, ah, GL_DEPTH_BUFFER_BIT, GL_NEAREST); const GLenum drop[2] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT }; glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, drop);
      if (wholeDepth == 2) { // cannot be copied here: draw the depth once more
          glBindFramebuffer(GL_FRAMEBUFFER, rsFbo); glClear(GL_DEPTH_BUFFER_BIT); glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); glUseProgram(pShadow.id); float16 e = MatrixToFloatV(view.vp); glUniformMatrix4fv(pShadow.loc("uVP"), 1, GL_FALSE, e.v); drawList(pShadow, true); glDisable(GL_CULL_FACE); glUseProgram(pEnv.id); glBindVertexArray(envVao); glDrawArrays(GL_TRIANGLES, 0, envN + std::max(0, cutN)); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); } }
#else
    glBlitFramebuffer(0, 0, rw, rh, 0, 0, rw, rh, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
#endif
    glBindFramebuffer(GL_READ_FRAMEBUFFER, rsFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fxFbo); glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); std::stable_sort(fxs.begin(), fxs.end(), [](const FxQ& a, const FxQ& b) { return a.d > b.d; });
    glUseProgram(pFx.id); float16 a = MatrixToFloatV(view.vp); glUniformMatrix4fv(pFx.loc("uVP"), 1, GL_FALSE, a.v); glUniform3f(pFx.loc("uEye"), view.eye.x, view.eye.y, view.eye.z); glUniform3f(pFx.loc("uFwd"), view.fwd.x, view.fwd.y, view.fwd.z); glUniform2f(pFx.loc("uSize"), (float)aw, (float)ah); glUniform2f(pFx.loc("uNF"), NEAR3, FAR3); glUniform1i(pFx.loc("uTex"), 0); glUniform1i(pFx.loc("uDepth"), 1); bindTex(1, rsDep); drawFx(fxs); glDisable(GL_BLEND);
    glBindVertexArray(quadVao); glUseProgram(pBlur.id); glUniform1i(pBlur.loc("uTex"), 0); glUniform2f(pBlur.loc("uS"), (float)rw / aw, (float)rh / ah); auto blur = [&](GLuint src, int dst, float dx, float dy, float cut) { int k = dst < 2 ? 4 : 16; glBindFramebuffer(GL_FRAMEBUFFER, blFbo[dst]); glViewport(0, 0, std::max(1, rw / k), std::max(1, rh / k)); bindTex(0, src); glUniform2f(pBlur.loc("uDir"), dx, dy); glUniform1f(pBlur.loc("uCut"), cut); tri(); };
    float px4 = 4.f / rw, py4 = 4.f / rh; blur(rsCol, 0, px4 * .5f, py4 * .5f, 1.05f); blur(blTex[0], 1, px4, 0, 0); blur(blTex[1], 0, 0, py4, 0); blur(blTex[0], 2, px4 * 2, py4 * 2, .0001f); for (int i = 0; i < 2; i++) { blur(blTex[2], 3, px4 * 4, 0, 0); blur(blTex[3], 2, 0, py4 * 4, 0); }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(X, Y, WW, HH); glUseProgram(pPost.id); glUniform1i(pPost.loc("uTex"), 0); glUniform1i(pPost.loc("uB1"), 1); glUniform1i(pPost.loc("uB2"), 2); glUniform1i(pPost.loc("uDepth"), 3); bindTex(0, rsCol); bindTex(1, blTex[0]); bindTex(2, blTex[2]); bindTex(3, rsDep); glUniform2f(pPost.loc("uPx"), 1.f / aw, 1.f / ah); glUniform2f(pPost.loc("uNF"), NEAR3, FAR3); glUniform1f(pPost.loc("uTime"), time); glUniform1f(pPost.loc("uSat"), sat3); { float hv[8] = {}, hd[2] = {}; auto hot = [&](int i, V3 at, bool on, float w, float h) { V3 r = at - view.eye; float z = dot3(r, view.fwd); on = on && z > .5f; float s = on ? .5f / (z * view.tanY) : 0; hv[i * 4] = on ? .5f + dot3(r, view.right) * s / view.aspect : 0; hv[i * 4 + 1] = on ? .5f + dot3(r, view.up) * s : 0; hv[i * 4 + 2] = w * s / view.aspect; hv[i * 4 + 3] = h * s; hd[i] = std::min(z - .3f, 7.f + 1e3f * (i == 0)); }; hot(0, heatPos, heatOn, .55f, 1.1f); hot(1, jetHeat, jetHeatOn, 6, 5); glUniform4fv(pPost.loc("uHeat"), 2, hv); glUniform1fv(pPost.loc("uHeatD"), 2, hd); heatOn = jetHeatOn = false; V3 r = wavePos - view.eye; float z = dot3(r, view.fwd), s = .5f / (std::max(z, .5f) * view.tanY), k = waveAge / .34f; bool on = k < 1 && z > 1; glUniform1f(pPost.loc("uAsp"), view.aspect); glUniform4f(pPost.loc("uWave"), .5f + dot3(r, view.right) * s / view.aspect, .5f + dot3(r, view.up) * s, (.6f + 30 * waveAge) * s, on ? .030f * waveBig * (1 - k) * (1 - k) * std::min(1.f, 9 / z) : 0); } glUniform2f(pPost.loc("uS"), (float)rw / aw, (float)rh / ah); tri();
#ifndef __ANDROID__
    glEndQuery(GL_TIME_ELAPSED);
#endif
    for (int i = 3; i >= 0; i--) bindTex(i, 0); glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0); glUseProgram(0); glEnable(GL_BLEND); glDisable(GL_CULL_FACE); glViewport(0, 0, GetRenderWidth(), GetRenderHeight());
    draws.clear(); lights3.clear(); fxs.clear(); decs.clear(); skyFx.clear(); jetOn = false;
}
