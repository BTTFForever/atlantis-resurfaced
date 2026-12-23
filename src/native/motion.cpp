// Smooth motion: remembers the camera and the place of every mesh of the last drawn step (docs/SMOOTH_MOTION.md). A mesh is known by what it belongs to
// (character, object, shadow; none for the level), its address and how often it came up before in this picture.
//   ATLANTIS_FRAME_RATE=60     instead of the "frame_rate" line in settings.ini: original, screen, or pictures a second
//   ATLANTIS_MOTION_LOG=FILE   tests: a line for each picture: time, refreshes, steps, how far the camera and the objects moved, cuts, things whose turning started again (last)
#include "camera.h"
#include "calls.h"
#include "motion.h"
#include "menu.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>

namespace atl {
namespace {
constexpr u32 Refreshes = at(0x80091ce4, 0x80092054), Steps = at(0x800963d8, 0x8009675c), Rotation = at(0x80096b60, 0x80096ee0), CameraFine = at(0x80096c50, 0x80096fd0), CameraWhole = at(0x80096c60, 0x80096fe0), Root = at(0x80099694, 0x80099a14), LevelData = at(0x800967a4, 0x80096b24);
struct Matrix { float m[3][3]; };
Matrix times(const Matrix& a, const Matrix& b) { Matrix r{}; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) for (int k = 0; k < 3; ++k) r.m[i][j] += a.m[i][k] * b.m[k][j]; return r; }
void turn(const Matrix& a, const float* v, float* to) { for (int i = 0; i < 3; ++i) to[i] = a.m[i][0] * v[0] + a.m[i][1] * v[1] + a.m[i][2] * v[2]; }
Matrix inverse(const Matrix& a) {
    const auto& m = a.m; Matrix r; const float d = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]), k = std::fabs(d) > 1e-9f ? 1 / d : 0;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { const int a1 = (j + 1) % 3, a2 = (j + 2) % 3, b1 = (i + 1) % 3, b2 = (i + 2) % 3; r.m[i][j] = (m[a1][b1] * m[a2][b2] - m[a1][b2] * m[a2][b1]) * k; }
    return r;
}
Matrix rough{}, mend{};                                 // the camera's direction as the game rounded it, and what turns that into the exact one
struct Eye { Matrix turned, back; double at[3]; u32 picture; } now{}, was{};     // the camera; back: from the eye to the world
struct Key { u32 owner, mesh, nth; bool operator==(const Key&) const = default; };
struct Hash { size_t operator()(const Key& k) const { return (size_t(k.owner) * 0x9e3779b1u ^ k.mesh) * 31 + k.nth; } };
struct Known { Past past; Matrix turned; double at[3]; float moved = 0; u32 picture = 0; Matrix step{}; float speed = 0; u32 steady = 0; float dx = 0, dy = 0; bool twice = false; };    // turned, at: its place in the world
struct Place { s32 at[3]; float moved; u32 picture; float gone[3]; bool good; int left; };
std::unordered_map<Key, Known, Hash> known; std::unordered_map<Key, u32, Hash> counted; std::unordered_map<u32, Place> places; std::unordered_set<u32> waving;
u32 picture = 8, owner = 0; bool world = false, cut = true; Matrix over; float shift[3]; float way = 0, angle = 0; u32 steps = 0;
Key last{}; Past half;                                              // for things drawn only every second step
std::FILE* file = nullptr; bool seen = false; u32 repeats = 0, jumps = 0, fresh = 0, jumped = 0, met = 0; float furthest = 0, off = 0, fastest = 0; u32 fast_mesh = 0;      // fastest: most degrees anything turned in this step

Matrix from_game(u32 a) { Matrix m; for (int i = 0; i < 9; ++i) m.m[i / 3][i % 3] = s16(r16(a + i * 2)) / 4096.0f; return m; }
Matrix mending(const Matrix& rounded, const double* right) {
    Matrix e; for (int i = 0; i < 9; ++i) e.m[i / 3][i % 3] = float(right[i]); const Matrix r = times(e, inverse(rounded));
    for (int i = 0; i < 9; ++i) if (!(std::fabs(r.m[i / 3][i % 3] - (i % 4 == 0)) < 0.02f)) return {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};       // not the same direction: then the game's
    return r;
}
void mended(const Matrix& by, Camera& c) { Matrix m; std::memcpy(m.m, c.m, sizeof m.m); m = times(by, m); std::memcpy(c.m, m.m, sizeof m.m); float t[3]; turn(by, c.t, t); std::copy(t, t + 3, c.t); }
float length(const float* v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
float degrees(const Matrix& r) { return std::acos(std::clamp((r.m[0][0] + r.m[1][1] + r.m[2][2] - 1) / 2, -1.0f, 1.0f)) * 57.29578f; }
// Propellers, turning crystals: the animation is only a half, a quarter, ... of a turn, because the thing looks the same from there, and then starts again.
// The game shows no jump, but moving the corners from the last pose to the first would sweep everything back in one step. So: something that turned
// steadily for a while and now stands that much off, about the same axis, went on turning. The pose before is then given in the place that looks the same.
bool starts_again(const Known& k, const Matrix& now_, Matrix& before) {
    const Matrix step = times(now_, inverse(k.turned)); if (k.steady < 8 || k.speed < 0.5f || k.speed > 45 || degrees(step) < std::max(20.0f, 1.8f * k.speed)) return false;
    const Matrix off = times(step, inverse(k.step)); const float by = degrees(off), room = std::clamp(0.4f * k.speed, 3.0f, 8.0f); float part = 0;
    for (float n : {2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f}) if (by - 360 / n > -room && by - 360 / n < std::max(room, k.speed + 1)) part = 360 / n;     // it may also stand still for that step, or slow down
    auto about = [](const Matrix& r, float* v) { const auto& m = r.m; v[0] = m[2][1] - m[1][2]; v[1] = m[0][2] - m[2][0]; v[2] = m[1][0] - m[0][1]; };
    float a[3], to[3]; about(k.step, a); const float l = length(a); if (part == 0 || l < 1e-6f) return false;
    for (float& v : a) v /= l; turn(off, a, to); if (a[0] * to[0] + a[1] * to[1] + a[2] * to[2] < 0.995f) return false;
    about(off, to); const float angle_ = (a[0] * to[0] + a[1] * to[1] + a[2] * to[2] < 0 ? -part : part) / 57.29578f, c = std::cos(angle_), s = std::sin(angle_), d = 1 - c;
    before = times({{{c + a[0] * a[0] * d, a[0] * a[1] * d - a[2] * s, a[0] * a[2] * d + a[1] * s}, {a[1] * a[0] * d + a[2] * s, c + a[1] * a[1] * d, a[1] * a[2] * d - a[0] * s}, {a[2] * a[0] * d - a[1] * s, a[2] * a[1] * d + a[0] * s, c + a[2] * a[2] * d}}}, k.turned);
    return true;
}
// A thing in a menu or on the HUD: where it is on the screen counts.
u32 gliding = 0, gliding_nth = 0; bool in_order = false;        // see Gliding
bool stays_near(const Camera& a, const Camera& b, const Known& k, Known& next) {
    if (a.t[2] < 1 || b.t[2] < 1) return true;
    // The rings behind the book on the main menu are copies of one model. A ring that came near starts again far away; for one picture it is missing, and the other one takes its number.
    const float deeper = std::max(a.t[2], b.t[2]) / std::min(a.t[2], b.t[2]);
    if (!gliding && (deeper > 2 || (deeper > 1.25f && degrees(times(next.turned, inverse(k.turned))) > 60))) return false;
    next.dx = b.t[0] * b.h / b.t[2] + b.ox - a.t[0] * a.h / a.t[2] - a.ox; next.dy = b.t[1] * b.h / b.t[2] + b.oy - a.t[1] * a.h / a.t[2] - a.oy; next.twice = true;
    return std::hypot(next.dx, next.dy) <= (gliding ? 200 : !k.twice ? 48 : next.dx * k.dx + next.dy * k.dy > 0 ? 3 * std::hypot(k.dx, k.dy) + 40 : 40);
}
template <u32 Bit> u32 jump() { jumps |= Bit; return wrapped(); }
u32 shadow() { const u32 o = motion_object(arg(0) | 1); const u32 v = wrapped(); motion_object(o); return v; }
u32 animate() { waving.insert(arg(0)); return wrapped(); }
}

bool motion_wanted() { static int read = -1; static bool on; if (read != settings_version) { read = settings_version; const std::string v = setting("frame_rate", "ATLANTIS_FRAME_RATE"); on = v != "original"; } return on; }
u32 motion_object(u32 o) { const u32 before = owner; owner = o; return before; }
void motion_flat() { world = false; }
bool motion_waves(u32 mesh) { return waving.count(mesh) != 0; }

Seen motion_still(const Seen& p, const float* moved) {
    if (!world || cut) return p;
    const u32* c = cpu->gte_ctrl; const float ox = s32(c[24]) / 65536.0f, oy = s32(c[25]) / 65536.0f, h = float(c[26] & 0xffff); if (h <= 0) return p;
    const float q[3] = {(p.x - ox * p.z) / h, (p.y - oy * p.z) / h, p.z}; float r[3]; turn(over, q, r); for (int i = 0; i < 3; ++i) r[i] += shift[i];
    if (moved) { float m[3]; turn(was.turned, moved, m); for (int i = 0; i < 3; ++i) r[i] += m[i]; }
    return {r[0] * h + ox * r[2], r[1] * h + oy * r[2], r[2]};
}

static const FinePlace* exact_place = nullptr;
void motion_exact(const FinePlace* p) { exact_place = motion_wanted() ? p : nullptr; }
void motion_fine_turn(Camera& c) { if (world && motion_wanted()) mended(mend, c); }
static bool near_to(const float* a, const float* b) { return std::fabs(a[0] - b[0]) < 3.5f && std::fabs(a[1] - b[1]) < 3.5f && std::fabs(a[2] - b[2]) < 3.5f; }
static double sky_up = 0; void motion_sky(double up) { sky_up = up; }
void motion_fine_sky(Camera& c) {                       // it goes along with the camera, so it only turns; and it turns as the level does
    if (!world || !motion_wanted()) return;
    const float up[3] = {0, 0, float(sky_up)}; float t[3]; turn(rough, up, t); if (near_to(t, c.t)) std::copy(t, t + 3, c.t); motion_fine_turn(c);
}
bool motion_fine_still(const double* turned, const double* place, FinePlace& to) {
    if (!world || !motion_wanted()) return false;
    const float d[3] = {float(place[0] - now.at[0]), float(place[1] - now.at[1]), float(place[2] - now.at[2])}; float t[3]; turn(rough, d, t);
    const float rounded[3] = {float(s32(cpu->gte_ctrl[5])), float(s32(cpu->gte_ctrl[6])), float(s32(cpu->gte_ctrl[7]))}; if (!near_to(t, rounded)) return false;
    for (int i = 0; i < 3; ++i) { to.t[i] = t[i]; for (int j = 0; j < 3; ++j) { to.m[i * 3 + j] = 0; for (int k = 0; k < 3; ++k) to.m[i * 3 + j] += rough.m[i][k] * turned[k * 3 + j]; } }
    return true;
}
static void place_finely(Camera& c) {
    if (exact_place) { for (int i = 0; i < 9; ++i) c.m[i / 3][i % 3] = float(exact_place->m[i]); for (int i = 0; i < 3; ++i) c.t[i] = float(exact_place->t[i]); return; }
    if (!world || !motion_wanted() || owner == SkyOwner) return;
    float t[3]; auto seen_from = [&](double x, double y, double z) { const float d[3] = {float(x - now.at[0]), float(y - now.at[1]), float(z - now.at[2])}; turn(rough, d, t); };
    auto close = [&](const float* a) { return std::fabs(t[0] - a[0]) < 3.5f && std::fabs(t[1] - a[1]) < 3.5f && std::fabs(t[2] - a[2]) < 3.5f; };
    if (owner & 1) {                                    // a shadow: below its owner, at a height only the caller knows
        const u32 b = owner & ~1u; const s32 z = s32(r32(b + (r32(b + 0x94) ? 8 : 0x84))); seen_from(s32(r32(b)) / 1024.0, s32(r32(b + 4)) / 1024.0, z / 1024.0); if (close(c.t)) std::copy(t, t + 3, c.t); return;
    }
    if (owner) {
        const float root[3] = {float(s32(r32(Root))), float(s32(r32(Root + 4))), float(s32(r32(Root + 8)))}; seen_from(s32(r32(owner)) / 1024.0, s32(r32(owner + 4)) / 1024.0, s32(r32(owner + 8)) / 1024.0);
        if (close(root)) for (int i = 0; i < 3; ++i) c.t[i] += t[i] - root[i];
        return;
    }
    if (const u32 level = r32(LevelData); level && !std::memcmp(c.m, rough.m, sizeof c.m)) for (u32 i = 0, n = std::min<u32>(r16(level), 256); i < n; ++i) if (const u32 d = r32(level + i * 0x1c + 0x2c)) {
        seen_from(s32(r32(d + 0x30)), s32(r32(d + 0x34)), s32(r32(d + 0x38))); if (close(c.t)) { std::copy(t, t + 3, c.t); return; }
    }
    const float part[3] = {float(now.at[0] - std::floor(now.at[0])), float(now.at[1] - std::floor(now.at[1])), float(now.at[2] - std::floor(now.at[2]))}; turn(rough, part, t); for (int i = 0; i < 3; ++i) c.t[i] += 0.5f - t[i];
}
void motion_fine(Camera& c) { place_finely(c); if (owner != SkyOwner) motion_fine_turn(c); }
void motion_fine_world(Camera& c) {
    if (!world || !motion_wanted()) return;
    float d[3]; for (int i = 0; i < 3; ++i) d[i] = float(s32(r32(CameraWhole + i * 4)) - now.at[i]); turn(rough, d, c.t); motion_fine_turn(c);
}

const Past* motion_past(u32 mesh, const Camera& cam, s32 frame) {
    if (!motion_wanted() && !file) return nullptr;
    const Key first{owner, mesh, 0}; const Key key{owner, mesh, counted[first]++}; Known& k = known[key]; ++met;
    Matrix m; std::memcpy(m.m, cam.m, sizeof m.m); Known next; next.turned = m; std::copy(cam.t, cam.t + 3, next.at); next.picture = picture;
    if (world) { next.turned = times(now.back, m); float o[3]; turn(now.back, cam.t, o); for (int i = 0; i < 3; ++i) next.at[i] = o[i] + now.at[i]; }
    // Several copies are told apart by their order. When one of them ends, the ones behind it move up: then each is found again as the nearest of those still to come.
    if (world && k.picture && picture - k.picture <= 2) {
        auto off = [&](const Known& o) { float d[3]; for (int i = 0; i < 3; ++i) d[i] = float(next.at[i] - o.at[i]); return length(d); };
        if (float nearest = off(k); nearest > k.moved + 8) {
            Known* found = nullptr; for (u32 j = key.nth + 1; j < key.nth + 64; ++j) { const auto o = known.find({owner, mesh, j}); if (o == known.end() || o->second.picture != k.picture) break; if (const float d = off(o->second); d < nearest) { nearest = d; found = &o->second; } }
            if (found) std::swap(k, *found);
        }
    }
    const u32 age = picture - k.picture; const Past* result = nullptr; half = std::move(k.past);
    if (k.picture && age && age <= 2 && !(world && cut)) {
        float d[3]; for (int i = 0; i < 3; ++i) d[i] = float(next.at[i] - k.at[i]); const float far = length(d) / float(age);
        const float most = owner == SkyOwner || !world ? 1e30f : owner ? 3 * k.moved + 250 : 8;     // the level stands still: anything else is another copy of the same mesh
        if (far <= most && (world || owner == SkyOwner || stays_near(half.cam, cam, k, next))) {
            next.moved = far; result = &half;
            if (age == 1) {
                Matrix before = k.turned; const bool again = starts_again(k, next.turned, before); next.step = times(next.turned, inverse(before)); next.speed = degrees(next.step); if (file && next.speed > fastest) { fastest = next.speed; fast_mesh = mesh; }
                next.steady = again ? k.steady : next.speed > 0.5f && degrees(times(next.step, inverse(k.step))) < std::max(1.5f, 0.3f * k.speed) ? k.steady + 1 : 0;
                if (again) { ++repeats; const Matrix seen_ = world ? times(was.turned, before) : before; std::memcpy(half.cam.m, seen_.m, sizeof seen_.m); }
            }
            if (file && !owner && world) { const Seen e = motion_still(cam.at(0, 0, 0)), f = half.cam.at(0, 0, 0); if (f.z > 200 && std::fabs(f.x / f.z - 256) < 300) off = std::max(off, std::fabs(e.x / e.z - f.x / f.z)); }
            if (age == 2 && world) {                    // half way back, seen by the last camera
                Matrix t; float o[3]; for (int i = 0; i < 9; ++i) t.m[i / 3][i % 3] = (next.turned.m[i / 3][i % 3] + k.turned.m[i / 3][i % 3]) / 2;
                for (int i = 0; i < 3; ++i) o[i] = float((next.at[i] + k.at[i]) / 2 - was.at[i]);
                t = times(was.turned, t); std::memcpy(half.cam.m, t.m, sizeof t.m); turn(was.turned, o, half.cam.t); half.frame = frame; half.corners.clear();
            }
        } else ++jumped;
        if (owner) furthest = std::max(furthest, far);
    } else ++fresh;
    next.past.cam = cam; next.past.frame = frame; last = key; k = std::move(next); return result;
}
void motion_corners(u32 mesh, std::vector<s16>* corners, std::vector<u32>& colours) {
    if (last.mesh != mesh) return; Past& p = known[last].past; if (corners) p.corners = *corners;
    p.colours = std::move(colours); colours = std::move(half.colours);      // the memory of the step before goes round
}
u32 motion_mesh() { const u32 h = last.mesh * 0x9e3779b1u ^ last.owner * 0x85ebca6bu ^ last.nth * 0xc2b2ae35u; return h ? h : 1; }

u32 motion_glides(u32 before, u32 now, int most) {
    if (before == now) return now;
    for (int k = 0; k < 24; k += 8) if (std::abs(int(before >> k & 255) - int(now >> k & 255)) > most) return now;
    return before;
}
namespace {
struct Coloured { u32 picture = 0, now = 0, before = 0; }; std::unordered_map<u32, Coloured> coloured;
struct Shaped { u32 picture = 0; Shape2D now{}; }; std::unordered_map<u32, Shaped> shaped;
struct Triangle { u32 picture = 0, colour[3]{}, look = 0; u16 u[3]{}, v[3]{}; }; struct Triangles { u32 picture = 0; bool mirror = false; std::vector<Triangle> of; }; std::unordered_map<u32, Triangles> triangles; u32 last_mesh = 0; Triangles* last_triangles = nullptr;
struct Piece { float x[4], y[4]; u32 colour[4]; u32 count; };
struct Item { u32 picture = 0; float x = 0, y = 0, dx = 0, dy = 0; bool twice = false; std::vector<Piece> pieces; };
std::unordered_map<u32, Item> flat; std::unordered_map<u32, u32> flat_counted; Item* item = nullptr; std::vector<Piece> old_pieces; bool item_goes_on = false; float item_dx = 0, item_dy = 0;
}
u32 motion_colour(u32 thing, u32 now_) {
    Coloured& c = coloured[thing]; if (c.picture == picture) return c.before;
    c.before = c.picture && picture - c.picture <= 2 ? motion_glides(c.now, now_) : now_; c.now = now_; c.picture = picture; return c.before;
}
u32 motion_colour_before(u32 thing, u32 otherwise) {
    const auto f = coloured.find(thing); if (f == coloured.end()) return otherwise;
    const Coloured& c = f->second; return c.picture == picture ? c.before : picture - c.picture <= 2 ? c.now : otherwise;
}
bool motion_shape(u32 thing, const Shape2D& now_, Shape2D& before) {
    Shaped& s = shaped[thing]; const bool known_ = s.picture && picture - s.picture == 1 && s.now.what == now_.what; bool good = known_;
    if (known_) {                                       // a corner may go as far as half the sprite's size
        float size = 0, far = 0; for (int i = 0; i < 4; ++i) { float d[3]; for (int k = 0; k < 3; ++k) d[k] = now_.off[i][k] - s.now.off[i][k]; far = std::max(far, length(d)); size = std::max({size, length(now_.off[i]), length(s.now.off[i])}); }
        good = far <= size / 2 + 2; if (good) before = s.now;
    }
    s.now = now_; s.picture = picture; return good;
}
void motion_reflects() { if (motion_wanted()) triangles[motion_mesh()].mirror = true; }
void motion_model_colours(u32 mesh, u32 nth, const rec::Face& f, std::array<rec::Place, 4>& to) {
    if (mesh != last_mesh || !last_triangles) { last_mesh = mesh; last_triangles = &triangles[mesh]; }
    last_triangles->picture = picture; auto& all = last_triangles->of; if (nth >= all.size()) all.resize(nth + 1); Triangle& t = all[nth]; const bool good = t.picture && picture - t.picture <= 2;
    for (int i = 0; i < 3; ++i) { to[size_t(i)].colour = good ? motion_glides(t.colour[i], f.c[i].colour) : f.c[i].colour; t.colour[i] = f.c[i].colour; }
    if (last_triangles->mirror) { const u32 look = f.page | u32(f.palette) << 16; for (int i = 0; i < 3; ++i) { if (good && look == t.look) { to[size_t(i)].u = t.u[i]; to[size_t(i)].v = t.v[i]; } t.u[i] = f.c[i].u; t.v[i] = f.c[i].v; } t.look = look; }
    t.picture = picture;
}

void motion_item(u32 what, float x, float y) {
    item = nullptr; if (!motion_wanted()) return;
    if (gliding && in_order) what = gliding * 31 + ++gliding_nth; const u32 key = (what * 0x9e3779b1u ^ u32(pin & rec::Layers)) + flat_counted[what]++ * 0x85ebca6bu;
    Item& i = flat[key]; item_dx = x - i.x; item_dy = y - i.y; const float far = std::hypot(item_dx, item_dy); const bool there = i.picture && picture - i.picture == 1;
    item_goes_on = there && far <= (gliding ? 48 : !i.twice ? 24 : item_dx * i.dx + item_dy * i.dy > 0 ? 3 * std::hypot(i.dx, i.dy) + 6 : 6);      // new things have no speed yet, so the first step of a slide counts as well
    old_pieces.swap(i.pieces); i.pieces.clear(); if (!there) old_pieces.clear();
    i.twice = there; i.dx = there ? item_dx : 0; i.dy = there ? item_dy : 0; i.x = x; i.y = y; i.picture = picture; item = &i;
}
void motion_item_ends() { item = nullptr; }
void motion_flat_face(const rec::Face& f, int layer, std::array<rec::Place, 4>& to) {
    if (!motion_wanted()) return;
    const bool alone = !item; if (alone) { u32 what = u32(f.page) << 16 ^ f.palette ^ u32(f.flags) << 8 ^ f.count ^ u32(layer) << 24; for (int i = 0; i < f.count; ++i) what = what * 31 + (u32(f.c[i].u) << 8 | f.c[i].v); motion_item(what, f.c[0].x, f.c[0].y); }
    Piece now_{}; now_.count = f.count; for (int i = 0; i < f.count; ++i) { now_.x[i] = f.c[i].x; now_.y[i] = f.c[i].y; now_.colour[i] = f.c[i].colour; }
    if (const size_t n = item->pieces.size(); n < old_pieces.size() && old_pieces[n].count == f.count) {
        const Piece& p = old_pieces[n]; bool goes_on = item_goes_on; for (int i = 0; i < f.count; ++i) goes_on &= std::fabs(now_.x[i] - p.x[i] - item_dx) <= 8 && std::fabs(now_.y[i] - p.y[i] - item_dy) <= 8;
        if (goes_on) for (int i = 0; i < f.count; ++i) { to[size_t(i)].x = p.x[i]; to[size_t(i)].y = p.y[i]; to[size_t(i)].colour = motion_glides(p.colour[i], now_.colour[i], gliding ? 96 : 40); }
    }
    item->pieces.push_back(now_); if (alone) item = nullptr;
}
Gliding::Gliding(u32 what, bool by_order) : before(gliding), ordered(in_order) { gliding = what; in_order = by_order; gliding_nth = 0; }
Gliding::~Gliding() { gliding = before; in_order = ordered; }
bool motion_place(u32 thing, const s32* at, float* moved, int left) {
    if (!motion_wanted() && !file) return false;
    Place& p = places[thing]; const u32 age = picture - p.picture; if (!age) { std::copy(p.gone, p.gone + 3, moved); return p.good; }      // asked again
    for (int i = 0; i < 3; ++i) moved[i] = float(double(p.at[i]) - at[i]) / 1024 / float(std::max(age, 1u));
    const float far = length(moved); const bool good = p.picture && age <= 2 && age && left <= p.left && far <= 3 * p.moved + 100; p = {{at[0], at[1], at[2]}, good ? far : 0, picture, {moved[0], moved[1], moved[2]}, good, left}; return good;
}

void motion_shown() {
    if (file) {
        static const auto start = std::chrono::steady_clock::now(); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::fprintf(file, "%.2f %u %u %d %.1f %.2f %x %u %u %u %.1f %.3f %u %.1f %x\n", ms, r32(Refreshes), r32(Steps), int(seen), way, angle, jumps, met, fresh, jumped, furthest, off, repeats, fastest, fast_mesh); std::fflush(file);
    }
    flat_counted.clear(); item = nullptr; gliding = 0; seen = false; repeats = jumps = fresh = jumped = met = 0; furthest = off = fastest = 0; counted.clear(); world = false; owner = 0;
    if (++picture % 256 == 0) { std::erase_if(known, [](auto& e) { return picture - e.second.picture > 8; }); std::erase_if(places, [](auto& e) { return picture - e.second.picture > 8; }); if (waving.size() > 4096) waving.clear();
        const auto old = [](auto& e) { return picture - e.second.picture > 8; }; std::erase_if(coloured, old); std::erase_if(shaped, old); std::erase_if(flat, old); std::erase_if(triangles, old); last_triangles = nullptr; }
}
void add_motion() {
    if (const char* e = std::getenv("ATLANTIS_MOTION_LOG")) file = std::fopen(e, "w");
    add("motion", "build_view_matrices", at(0x80041278, 0x80041438), by_table<to::build_view_matrices>);
    add("motion", "draw_actor_shadow", at(0x8005ed24, 0x8005efd4), shadow);
    add("motion", "run_mesh_animators", at(0x80048a78, 0x80048c38), animate);
    if (file) {
        add("motion", "camera_jump_to", at(0x8002b554, 0x8002b748), jump<1>); add("motion", "camera_snap_current", at(0x800530e0, 0x800532d8), jump<2>);
        add("motion", "camera_set_mode", at(0x80055ad0, 0x80055cc8), jump<4>); add("motion", "cutscene_camera_end", at(0x80055e34, 0x8005602c), jump<8>);
    }
}
}

// For the other files: calls.h.
namespace atl::to {
u32 build_view_matrices() {
    camera::build_view(); const u32 v = 0; if (!motion_wanted() && !file) return v;
    was = now; now.picture = picture; rough = from_game(Rotation); mend = mending(rough, camera::exact.view); now.turned = times(mend, rough);
    for (int i = 0; i < 3; ++i) now.at[i] = s32(r32(CameraFine + i * 4)) / 1024.0;
    now.back = inverse(now.turned); over = times(was.turned, now.back); float d[3]; for (int i = 0; i < 3; ++i) d[i] = float(now.at[i] - was.at[i]); turn(was.turned, d, shift);
    // After a cut the camera may well go on fast: then the next step is no cut again.
    // A cut: much further, or much more turned, than the step before. A normal run stays far below: 60 units and 5 degrees; vehicles 240 and 22.
    float dot = 0, a = 0, b = 0; for (int k = 0; k < 3; ++k) { const float p = now.turned.m[2][k], q = was.turned.m[2][k]; dot += p * q; a += p * p; b += q * q; }
    const float far = length(d), turned = a * b > 0 ? std::acos(std::clamp(dot / std::sqrt(a * b), -1.0f, 1.0f)) * 57.29578f : 180; const u32 step = r32(Steps);
    cut = picture - was.picture > 2 || step - steps > 6 || far > 3 * way + 150 || turned > 3 * angle + 8; way = cut ? std::min(far, 100.0f) : far; angle = cut ? std::min(turned, 8.0f) : turned; steps = step;
    world = seen = true; if (file) std::fprintf(file, "%s", cut ? "cut " : ""); return v;
}
}
