// The camera. See camera.h. Everything here gives the same numbers as the game's own code, down to its rounding.
#include "camera.h"
#include "controls.h"
#include "journal.h"
#include "maths.h"
#include <algorithm>
#include <cmath>

namespace atl::camera {
namespace {
using namespace atl::math;

// ---- Where things are
constexpr u32 PLAYER = at(0x80095e84, 0x800961f0), CAMERA = at(0x80095e88, 0x800961f4),
              PLAYER_BODY = at(0x80095c24, 0x80095f94), CAMERA_BODY = PLAYER_BODY + 4, SETTINGS = PLAYER_BODY + 8,      // set by set_mode
              LEVEL_NUMBER = at(0x800956ad, 0x80095a1d), NEARNESS = LEVEL_NUMBER + 3,     // 1 to 6: from 600 units away to 100. 1 in every level
              GHOST = at(0x80095a49, 0x80095db9),       // 1: the camera passes through everything
              IN_WATER = at(0x80095f85, 0x800962f1), HEADING_OUT = at(0x8009607c, 0x800963e8),
              VIEW = at(0x80096018, 0x80096384),        // the view being drawn: +4 and +6 its shape, +8 and +0xa its centre, +0xc how far the screen is, +0x22 and +0x24 its scale
              SECTION_MARKS = at(0x800967a8, 0x80096b28), STICK_X = at(0x800969e0, 0x80096d60), STICK_Y = STICK_X + 4,
              LOOK_X = at(0x80096f18, 0x80097298), LOOK_Y = LOOK_X + 2, BUTTONS = at(0x80096f28, 0x800972a8),
              FLOOR_RECORD = at(0x800968c8, 0x80096c48), WATER_RECORD = FLOOR_RECORD + 4, FLOOR_POLY = at(0x800968f0, 0x80096c70),
              BORDERS = at(0x8008a2a4, 0x8008a614), TRIGGERS = at(0x800966f8, 0x80096a78), PLACED_THINGS = at(0x80096690, 0x80096a10),
              GHOST_BODY = at(0x80099b38, 0x80099eb8);  // a body for trying places
// The matrices of the view
constexpr u32 VIEW_MATRIX = at(0x80096b60, 0x80096ee0), VIEW_OFFSET = VIEW_MATRIX + 0x14, VIEW_INVERSE = VIEW_MATRIX + 0x28,
              SCREEN_MATRIX = VIEW_MATRIX + 0x68, SKY_TURN = VIEW_MATRIX + 0x88, SCREEN_INVERSE = VIEW_MATRIX + 0xa8, TURN_MATRIX = VIEW_MATRIX + 0xc8,
              EYE = VIEW_MATRIX + 0xf0, SECTION_ORIGIN = VIEW_MATRIX + 0x100;

// How the camera follows Milo: one block of variables.
constexpr u32 FOLLOW = at(0x80096808, 0x80096b88),
              DISTANCE = FOLLOW, LEAST_PITCH = FOLLOW + 4, MOST_PITCH = FOLLOW + 8,   // now, moving slowly to what the place asks for. Pitch: 0 above Milo, 1024 level with him
              TURN = FOLLOW + 0xc, LAST_SIDE = FOLLOW + 0x10, LAST_HEIGHT = FOLLOW + 0x11, LAST_HEADING = FOLLOW + 0x12, LAST_PITCH = FOLLOW + 0x14,
              WISHES = FOLLOW + 0x18, ZONES = FOLLOW + 0x1c, CLEAR_STEPS = FOLLOW + 0x20, HOLD = FOLLOW + 0x22,
              REACH_GOAL = FOLLOW + 0x24, REACH = FOLLOW + 0x28,    // the part of the distance in use, 16.16
              STILL = FOLLOW + 0x2c, STILL_STEPS = FOLLOW + 0x30, ORIGIN = FOLLOW + 0x40, LAST_PLACE = FOLLOW + 0x50, LAST_TURNED = FOLLOW + 0x5c,
              FOLLOWED = FOLLOW + 0x60, FOLLOWER = FOLLOW + 0x64, FOLLOW_SETTINGS = FOLLOW + 0x68,     // player's body, camera's body, settings
              TAPPED = FOLLOW + 0x6c, HELD_STEPS = FOLLOW + 0x70, HEIGHT_GOAL = FOLLOW + 0x74, MOST_USUAL = FOLLOW + 0x78, LEAST_USUAL = FOLLOW + 0x7c,
              DISTANCE_USUAL = FOLLOW + 0x80, HEIGHT = FOLLOW + 0x84;
enum Wish : u32 { StickLeft = 1, StickRight = 2, StickDown = 4, StickUp = 8, BlockedWhileStill = 0x10, SelfLeft = 0x100, SelfRight = 0x200 };    // SelfLeft and SelfRight: the camera turns by itself
enum ZoneFlag : u32 { NoTurning = 4, NoTilting = 8, NoFirstPerson = 0x10, NearSurface = 0x20 };
// A camera trigger's moving shot
constexpr u32 SHOT_FROM = at(0x80096628, 0x800969a8), SHOT_TO = SHOT_FROM + 0x20, SHOT_DONE = SHOT_FROM + 0x3c, SHOT_STEP = SHOT_DONE + 4,     // each: eye, then look
              SHOT_THING = at(0x800959c8, 0x80095d38), KEPT_PLAYER_SETTINGS = at(0x80098cf8, 0x80099078), KEPT_CAMERA_BODY = KEPT_PLAYER_SETTINGS + 0xb0,
              KEPT_STATE = KEPT_PLAYER_SETTINGS + 0x170;
// A scripted shot of a cutscene
constexpr u32 SCENE = at(0x80099920, 0x80099ca0), SCENE_KEPT = SCENE + 4, SCENE_EYE = SCENE + 0x54, SCENE_EYE_TO = SCENE + 0x60, SCENE_LOOK = SCENE + 0x6c, SCENE_LOOK_TO = SCENE + 0x78,
              SCENE_ANGLE = SCENE + 0x84, SCENE_ANGLE_TO = SCENE + 0x86, SCENE_FLAGS = SCENE + 0x88, SCENE_LEFT = SCENE + 0x8c, SCENE_STEPS = SCENE + 0x8e,
              FADE_LEFT = SCENE + 0x90, FADE_STEP = SCENE + 0x92, FADE = SCENE + 0x93, FADE_TO = SCENE + 0x94, SCENE_WAITS = at(0x80095879, 0x80095be9);

// Entity and body (see collision.h)
constexpr u32 SCRIPT = 8, BODY = 0xc, SETUP = 0x18, PATH_BODY = 0x20, KIND = 0xa6, SORT = 0xa7,
              SPEED = 0x18, FACING = 0x2c, STANDING_ON = 0x58, PATH = 0x5c, NODE = 0x60, LAST_NODE = 0x44, SECTION = 0x6c, BODY_FLAGS = 0x74, WATER = 0x78, SURFACE = 0x88, SIZE = 0xa8, CENTRE = 0xaa;

// ---- Code of other parts
constexpr u32 section_at = at(0x80049658, 0x80049818), section_data = at(0x80049848, 0x80049a08), section_zone = at(0x80049878, 0x80049a38), find_marker = at(0x80049db0, 0x80049f70),
              apply_state = at(0x8002d4b0, 0x8002d6a4), despawn_check = at(0x8002e89c, 0x8002eab0), debug_print = at(0x8002fee0, 0x800300f4),
              set_animation = at(0x80039e24, 0x8003a06c), script_is_class = at(0x8003e098, 0x8003e2e0), set_borders = at(0x80051070, 0x80051244), set_fade = at(0x800510c0, 0x80051290),
              line_blocked = at(0x80053c8c, 0x80053e84), line_of_sight = at(0x800562e8, 0x800564e0), sphere_vs_section = at(0x80057b44, 0x80057d3c),
              vs_objects = at(0x80058d84, 0x80058f7c), vs_props = at(0x80059258, 0x80059450), find_sections = at(0x8005ca00, 0x8005ccb0), volume_flags = at(0x8005d43c, 0x8005d6ec),
              floor_below = at(0x8005df64, 0x8005e214), surface_above = at(0x8005e420, 0x8005e6d0), update_floor = at(0x8005e924, 0x8005ebd4),
              nearest_on_segment = at(0x800616ec, 0x8006199c), rumble = at(0x800688f4, 0x80068bcc),
              node_event = at(0x80027314, 0x80027438), path_of = at(0x8004a2f4, 0x8004a4b4), nearest_node = at(0x80027dcc, 0x80027ef0);

// ---- Numbers
s32 add(s32 a, s32 b) { return s32(u32(a) + u32(b)); }
s32 shl(s32 a, int n) { return s32(u32(a) << n); }
s32 quotient(s32 a, s32 b) { return !b ? (a < 0 ? 1 : -1) : b == -1 ? difference(0, a) : a / b; }      // as the console divides
s32 half_turn(s32 a) { return shl(a, 20) >> 20; }       // -2048 to 2047
s32 mul(s32 a, s32 b) { return multiply_16_16(a, b); }
s32 part(s32 a, s32 b) { return multiply_16_16_symmetric(a, b); }
s32 sine_16(s32 a) { return sine(a) * 16; }             // 16.16
s32 cosine_16(s32 a) { return cosine(a) * 16; }
Vector plus(Vector a, Vector b) { return {add(a.x, b.x), add(a.y, b.y), add(a.z, b.z)}; }
Vector whole(Vector a) { return {shl(a.x, 10), shl(a.y, 10), shl(a.z, 10)}; }
s32 l32(u32 a) { return s32(r32(a)); }
s32 h16(u32 a) { return s16(r16(a)); }
s32 b8(u32 a) { return s8(r8(a)); }
void change(u32 a, s32 by) { w32(a, r32(a) + u32(by)); }
void set_bits(u32 a, u32 on, u32 off = 0) { w32(a, (r32(a) & ~off) | on); }

// Memory for something the game's own code must see: on the game's stack.
struct Frame { u32 a, n; explicit Frame(u32 bytes) : n(bytes) { a = cpu->gpr[29] -= n; } ~Frame() { cpu->gpr[29] += n; } Frame(const Frame&) = delete; };

u32 player_body() { return r32(r32(PLAYER) + BODY); }
u32 zone_of(u32 body) { return guest(section_zone, u32(h16(body + SECTION))); }
void find_section(u32 body, s32 above) { w16(body + SECTION, guest(section_at, body, u32(above))); }
Vector chest(u32 body) { Vector v = load_vector(body); v.z = add(v.z, h16(body + CENTRE) * 1024); return v; }
bool player_script_is(u32 sort) { return (guest(script_is_class, r32(r32(r32(PLAYER) + SCRIPT) + 4), sort) & 0xff) != 0; }
void borders(u32 bars) { guest(set_borders, BORDERS, 0, bars); }

// ---- The matrices of the view
void set_rotation(const Matrix& m) {                    // of the vector unit
    for (u32 i = 0; i < 4; ++i) cpu->gte_ctrl[i] = u16(m.m[i * 2]) | u32(u16(m.m[i * 2 + 1])) << 16;
    cpu->gte_ctrl[4] = u32(s32(m.m[8]));
}
Matrix look_along(Vector d) {
    const s32 flat = square_root_16_16(add(mul(d.x, d.x), mul(d.y, d.y)));
    const Matrix r = rotation_xyz({s16(angle_of(d.z, flat)), s16(angle_of(d.x, d.y)), 0}); const s16* m = r.m;
    return {{m[0], m[3], m[6], s16(-m[2]), s16(-m[5]), s16(-m[8]), m[1], s16(-m[4]), s16(-m[7])}};
}
void look_along_exactly(double x, double y, double z, double* m) {       // look_along without the rounding
    const double a = std::atan2(z, std::hypot(x, y)), b = std::atan2(x, y), sx = std::sin(a), cx = std::cos(a), sy = std::sin(b), cy = std::cos(b);
    const double r[9] = {cy, sy * sx, -sy * cx, -sy, cy * sx, -cy * cx, 0, -cx, -sx}; std::copy(r, r + 9, m);
}
s32 part_of(s32 whole_part) { return quotient(0x40000000, whole_part); }     // 1 / it
Matrix projection(s32 degrees, s32 wide, s32 high, s32 close, s32 far) {     // the first three 16.16
    const s32 angle = mul(degrees, 0xb60b6), half = (add(angle >> 16, s32(u32(angle) >> 31)) >> 1) & 0xfff;     // half the angle of view
    const s32 s = sine(half), cotangent = s ? quotient(cosine(half) * 4096, s) : 0;
    Matrix m{};
    m.m[0] = s16(wide >> 2 ? shl(mul(cotangent, part_of(wide >> 2)), 1) : 0);
    m.m[4] = s16(high >> 2 ? mul(cotangent, part_of(high >> 2)) >> 1 : 0);
    const s32 sum = shl(add(close, far), 16), gap = shl(difference(close, far), 16) >> 2;
    m.m[8] = s16(gap ? mul(sum, part_of(gap)) >> 5 : 0);
    const u32 view = r32(VIEW); w16(view + 12, u32(quotient(times(close, shl(far, 1)), difference(far, close))));
    cpu->gte_ctrl[24] = u32(shl(h16(view + 8), 16)); cpu->gte_ctrl[25] = u32(shl(h16(view + 10), 16)); cpu->gte_ctrl[26] = u32(h16(view + 12));
    return m;
}
void store_inverse(u32 from, u32 to) { Matrix out; invert(load_matrix(from).m, out.m, 0); store_matrix(to, out); }

u32 build_look_matrix() { store_matrix(arg(0), look_along({s32(arg(1)), s32(arg(2)), s32(arg(3))})); return 0; }
u32 build_projection_matrix() {
    const u32 out = arg(0), more = cpu->gpr[29] + 16;
    store_matrix(out, projection(s32(arg(1)), s32(arg(2)), s32(arg(3)), l32(more), l32(more + 4))); return 0;
}
u32 world_to_screen() {
    const Vector d = minus(load_vector(arg(0)), load_vector(EYE)); const u32 out = arg(1), view = arg(2);
    set_rotation(load_matrix(VIEW_MATRIX)); for (int i = 5; i < 8; ++i) cpu->gte_ctrl[i] = 0;
    cpu->gte_data[0] = u16(d.x >> 10) | u32(d.y >> 10) << 16; cpu->gte_data[1] = u32(s32(s16(d.z >> 10)));
    vector_unit(0x180001);
    const s32 at = s32(cpu->gte_data[14]), depth = s32(cpu->gte_data[27]);
    w16(out, u32(quotient(s16(at) * 256, h16(view + 0x22)))); w16(out + 2, u32(quotient((at >> 16) * 256, h16(view + 0x24)))); w16(out + 4, u32(depth)); return 0;
}

// ---- Small steps of the camera
void ease_look() {
    const u32 c = r32(FOLLOW_SETTINGS), eye = r32(FOLLOWED);
    for (u32 i = 0; i < 12; i += 4) change(c + LOOK + i, difference(l32(c + GOAL_LOOK + i), l32(c + LOOK + i)) / 4);
    w16(c + HEADING, u32(angle_of(difference(l32(eye), l32(c + LOOK)), difference(l32(eye + 4), l32(c + LOOK + 4)))));
}
void spring_to_goal() {
    const u32 body = r32(FOLLOWER), c = r32(FOLLOW_SETTINGS); s32 speed[3];
    for (u32 i = 0; i < 3; ++i) speed[i] = mul(add(l32(body + SPEED + i * 4), difference(l32(body + i * 4), l32(c + GOAL_EYE + i * 4)) / 8), 0x9999);
    for (u32 i = 0; i < 3; ++i) { w32(body + SPEED + i * 4, u32(speed[i])); change(body + i * 4, difference(0, speed[i])); }
    ease_look();
}
void glide() {
    const u32 body = r32(FOLLOWER), c = r32(FOLLOW_SETTINGS);
    for (u32 i = 0; i < 12; i += 4) {
        const s32 d = difference(l32(body + i), l32(c + GOAL_EYE + i)), steps = l32(c + GLIDE_STEPS);
        const s32 way = steps ? quotient(magnitude(d), steps) : 0; change(body + i, d < 0 ? way : difference(0, way));
    }
    ease_look();
}
void snap() {
    const u32 c = r32(FOLLOW_SETTINGS); store_vector(r32(FOLLOWER), load_vector(c + GOAL_EYE)); store_vector(c + LOOK, load_vector(c + GOAL_LOOK));
}
void copy_state(u32 to, u32 from) {                     // blocks that begin at GOAL_EYE
    for (u32 a : {HEADING, VIEW_HEADING, VIEW_PITCH, ROLL}) w16(to + a - GOAL_EYE, r16(from + a - GOAL_EYE));
    w8(to + MODE - GOAL_EYE, r8(from + MODE - GOAL_EYE));
    for (u32 i = 0; i < 48; i += 12) store_vector(to + i, load_vector(from + i));
}
void shift_origin(s32 by) {                             // -1: count from the corner of the camera's section, 1: from the level's again
    const Vector o = load_vector(ORIGIN), d = {times(o.x, by), times(o.y, by), times(o.z, by)}; const u32 c = r32(FOLLOW_SETTINGS);
    auto shift = [&](u32 a) { store_vector(a, plus(load_vector(a), d)); };
    shift(r32(FOLLOWER)); shift(r32(FOLLOWED)); for (u32 i = 0; i < 48; i += 12) shift(c + GOAL_EYE + i);
}
s32 shake() {                                           // up and down, stronger and weaker again
    u32 c = r32(FOLLOW_SETTINGS); const s32 left = l32(c + SHAKE_LEFT); if (!left) return 0;
    const s32 steps = l32(c + SHAKE_STEPS), ramp = l32(c + SHAKE_RAMP), done = difference(steps, left); s32 strength = 1024;
    if (done < ramp) { if (ramp) strength = quotient(shl(done, 10), ramp); }
    else if (steps != ramp) strength = difference(1024, quotient(shl(difference(done, ramp), 10), difference(steps, ramp)));
    guest(rumble, 0, 3, 20, 0);
    c = r32(FOLLOW_SETTINGS); s32 by = times(l32(c + SHAKE_SIZE), strength); const u32 now = r32(c + SHAKE_LEFT) - 1; w32(c + SHAKE_LEFT, now);
    if (now & 1) by = difference(0, by);
    change(c + LOOK + 8, by); return by;
}
void check_tap() {                                      // a short press of a camera button: get behind Milo
    if (r32(BUTTONS) & 0xc0) { change(HELD_STEPS, 1); return; }
    const s32 held = l32(HELD_STEPS); w32(HELD_STEPS, 0); w8(TAPPED, r8(TAPPED) | (held && held < 6));
}
void update_reach() {
    const u32 body = r32(FOLLOWED); if (b8(r32(SETTINGS) + MODE) == FirstPerson) return;
    const u32 script = r32(r32(r32(PLAYER) + SCRIPT) + 4), wishes = r32(WISHES); bool still = false;
    if (script - 0x4000026 < 35 && (wishes & 0xf)) still = true;
    else if (script - 0x4000029 < 10 || script - 0x4000002 < 5) {
        auto close = [&](u32 i) { return magnitude(difference(l32(LAST_PLACE + i), l32(body + i))) <= 20480; };
        still = close(0) && close(4) && close(8) && magnitude(difference(l32(LAST_TURNED), h16(body + FACING))) < 6;
    } else w8(TAPPED, 0);
    w8(STILL, still); if (still) change(STILL_STEPS, 1);
    if (!still || (wishes & 0x303)) w32(STILL_STEPS, 0);
    store_vector(LAST_PLACE, load_vector(body)); w32(LAST_TURNED, u32(h16(body + FACING)));
    const s32 goal = std::clamp(l32(REACH_GOAL), 0x3333, 0x10000); w32(REACH_GOAL, u32(goal));
    s32 now = l32(REACH);
    if (now < goal) { const s32 next = add(now, still ? 0x28f : 0xa3d); now = goal < next ? goal : next; }
    if (goal < now) { const s32 next = add(now, -0xccc); now = next < goal ? goal : next; }
    w32(REACH, u32(now));
}
// Pushes a place out of walls and things. True: it touched the map.
bool collide(u32 body, u32 radius, bool shifted) {
    store_vector(body + SPEED, {0, 0, 0}); w32(body + SIZE, (r32(body + SIZE) & 0xffff0000) | (radius & 0x3fff) << 2); w16(body + CENTRE, 0);
    if (shifted) store_vector(body, plus(load_vector(body), load_vector(ORIGIN)));
    find_section(body, 0); guest(vs_objects, 0, body); guest(vs_props, 0, body); guest(sphere_vs_section, body, 8);
    if (shifted) store_vector(body, minus(load_vector(body), load_vector(ORIGIN)));
    return (r32(body + BODY_FLAGS) & 0x20000) != 0;
}

// ---- Following Milo
// Takes the place the camera should have, moves it out of walls, and brings camera and look a part of the way there.
void apply_goal(Vector goal) {
    const u32 c = r32(FOLLOW_SETTINGS), milo = r32(FOLLOWED), eye = r32(FOLLOWER);
    store_vector(GHOST_BODY, goal);
    if (b8(GHOST) == 1) w32(HELD_STEPS, 0);
    else if (collide(GHOST_BODY, 96, true)) {
        if (!(r32(WISHES) & BlockedWhileStill)) {       // 48 units closer to Milo, and again
            Vector d = minus(load_vector(milo), goal); d.z = add(d.z, l32(HEIGHT)); d = normalise_16_16(d);
            store_vector(GHOST_BODY, plus(goal, {part(d.x, 48 << 16) >> 6, part(d.y, 48 << 16) >> 6, part(d.z, 48 << 16) >> 6}));
            collide(GHOST_BODY, 96, true);
        } else {
            auto room = [&](u32 body) { const s32 top = s32(guest(surface_above, body)); return difference(top, l32(body + 8)) >> 10; };
            if ((room(eye) >= 100 || room(milo) >= 200) && l32(REACH) > 0x3333) change(REACH, -0xccc);
        }
    }
    const Vector to = load_vector(GHOST_BODY); store_vector(c + GOAL_EYE, to);
    const s32 goals[3] = {to.x, to.y, to.z}; s32 speed[3];
    for (u32 i = 0; i < 3; ++i) speed[i] = part(add(l32(eye + SPEED + i * 4), part(difference(l32(eye + i * 4), goals[i]), 0x2000)), 0x9999);
    for (u32 i = 0; i < 3; ++i) w32(eye + SPEED + i * 4, u32(speed[i]));
    for (u32 i = 0; i < 3; ++i) change(eye + i * 4, difference(0, speed[i]));
    const s32 pace = r32(r32(r32(PLAYER) + SCRIPT) + 4) == 0x4000022 ? 0x2000 : 0x6666;
    const Vector m = load_vector(milo); const s32 looks[3] = {m.x, m.y, add(m.z, l32(HEIGHT))};
    for (u32 i = 0; i < 3; ++i) change(c + LOOK + i * 4, part(difference(looks[i], l32(c + LOOK + i * 4)), pace));
    w16(c + HEADING, u32(angle_of(difference(l32(eye), l32(milo)), difference(l32(eye + 4), l32(milo + 4)))));
}

// Finds a place around Milo at the distance, height and heading asked for, or near it when something is in the way.
// Five places are tried: 0 the one asked for, 1 and 2 to either side, 3 and 4 higher and lower.
void orbit(u32 why) {                                   // 0 the fixed place is hidden, 1 normal, 2 getting behind Milo
    const u32 c = r32(FOLLOW_SETTINGS), milo = r32(FOLLOWED), body = r32(FOLLOWER);
    Vector middle = load_vector(milo); middle.z = add(middle.z, l32(HEIGHT)); const Vector fine = {shl(middle.x, 6), shl(middle.y, 6), shl(middle.z, 6)};
    s32 pitch; {
        const Vector goal = load_vector(c + GOAL_EYE); const s32 x = difference(middle.x, goal.x), y = difference(middle.y, goal.y);
        pitch = s16(angle_of(square_root_12(add(multiply_20_12_symmetric(x, x), multiply_20_12_symmetric(y, y))), difference(goal.z, middle.z)));
    }
    const u32 my_zone = zone_of(body), his_zone = zone_of(milo);        // these can ask for a distance and a height
    const s32 usual = l32(DISTANCE_USUAL); auto wanted = [&](u32 zone) { const s32 d = h16(zone + 2); return d ? shl(d, 16) : usual; };
    const s32 mine = wanted(my_zone), his = wanted(his_zone); const bool still = r8(STILL) != 0;
    if (!still || his == mine) {
        bool use_mine = his < usual || mine < usual; if (magnitude(difference(mine, usual)) < magnitude(difference(his, usual))) use_mine = !use_mine;
        const s32 height = h16((use_mine ? my_zone : his_zone) + 4); s32 low = height - 28, high = height + 28;
        if (!height) {
            low = l32(LEAST_USUAL); high = l32(MOST_USUAL);
            const s32 push = (s16(magnitude(h16(STICK_Y))) - 48) / 2; const u32 wishes = r32(WISHES);
            if (push > 0) { if (wishes & StickDown) pitch = std::max(pitch - push, 341); else if (wishes & StickUp) pitch = std::min(pitch + push, 910); }
        }
        change(DISTANCE, mul(difference(use_mine ? mine : his, l32(DISTANCE)), 0xccc));
        if (why == 1 && r8(IN_WATER) && !h16(his_zone + 4) && !h16(my_zone + 4)) { low = 910; high = 967; }
        const s32 pace = why == 2 ? 0x3333 : 0xccc;
        change(LEAST_PITCH, mul(difference(low, l32(LEAST_PITCH)), pace)); change(MOST_PITCH, mul(difference(high, l32(MOST_PITCH)), pace));
    }
    const s32 away = std::max(mul(l32(DISTANCE), l32(REACH)), 200 << 16);
    auto steady = [&](s32 angle, u32 last) { if (still && magnitude(angle - h16(last)) < 4) angle = h16(last); w16(last, u32(angle)); return angle; };     // no trembling
    pitch = steady(pitch, LAST_PITCH);
    const s32 heading = steady(s16(angle_of(difference(l32(c + GOAL_EYE), middle.x), difference(l32(c + GOAL_EYE + 4), middle.y))), LAST_HEADING);
    s32 turned = heading;
    if (r32(WISHES) & (SelfLeft | StickLeft)) turned = add(heading, l32(TURN)); else if (r32(WISHES) & (SelfRight | StickRight)) turned = difference(heading, l32(TURN));
    if (still && (r32(WISHES) & 0xf) && !(r32(ZONES) & NearSurface)) set_bits(WISHES, BlockedWhileStill);

    Frame f(0x80); s32 hit[5] = {}; Vector from[5], ray[5];     // 16.16: how far along the line something is in the way
    auto offset = [&](s32 round, s32 up) { const s32 s = sine_16(up); return Vector{mul(mul(sine_16(round), away), s), mul(mul(cosine_16(round), away), s), mul(cosine_16(up), away)}; };
    auto put = [&](int i, Vector o) { from[i] = plus(fine, o); ray[i] = minus({0, 0, 0}, o); };
    auto blocked = [&](int i) { store_vector(f.a, from[i]); store_vector(f.a + 16, ray[i]); return (hit[i] = s32(guest(line_blocked, f.a, f.a + 16))) != 0; };
    auto finish = [&](Vector o) { apply_goal(plus(middle, {o.x >> 6, o.y >> 6, o.z >> 6})); };
    auto finish_first = [&] { apply_goal({from[0].x >> 6, from[0].y >> 6, from[0].z >> 6}); };
    auto count_clear = [&] { const s32 n = s16(h16(CLEAR_STEPS) + 1); w16(CLEAR_STEPS, u32(n)); if (n > 10) change(REACH_GOAL, 0x1999); };

    bool tilted = false;                                    // back between the lowest and highest pitch, if nothing is in the way
    const int tilt = l32(MOST_PITCH) < pitch ? 3 : pitch < l32(LEAST_PITCH) ? 4 : 0;
    if (tilt) { const s32 next = pitch + (tilt == 3 ? -22 : 22); put(tilt, offset(turned, next)); if (!blocked(tilt)) { tilted = true; pitch = next; } }
    if (tilted || !still) w32(REACH_GOAL, 0x10000);
    else {                                              // Milo stands still: rather come closer than jump to another side
        put(0, offset(turned, pitch));
        if (!blocked(0)) { if (r32(WISHES) & 0x303) count_clear(); else w32(REACH_GOAL, 0x10000); finish_first(); return; }
        if (!(r32(WISHES) & BlockedWhileStill)) w32(REACH_GOAL, 0x10000);
        else if (const s32 free = difference(0xe667, hit[0]); free >= l32(REACH)) count_clear();
        else { if (free > 0x3333) w32(REACH_GOAL, u32(std::min(free, l32(REACH_GOAL)))); w16(CLEAR_STEPS, 0); }
        turned = heading;
    }
    put(0, offset(turned, pitch));
    if (tilted || !blocked(0)) { finish_first(); return; }

    for (u32 n = 0; n < 2; ++n) {                       // to the side, the one of the last time first
        const bool other = r8(LAST_SIDE) == n; const int i = other ? 2 : 1, way = other ? 1 : -1; const s32 aside = heading + 1024 * way, reach = 70 << 16;
        const Vector o = offset(heading + 182 * way, pitch); from[i] = plus(fine, o);
        ray[i] = {difference(mul(sine_16(aside), reach), o.x), difference(mul(cosine_16(aside), reach), o.y), difference(0, o.z)};
        if (!blocked(i)) { w8(LAST_SIDE, i & 1); finish(offset(heading + 91 * way, pitch)); return; }
    }
    for (u32 n = 0; n < 2; ++n) {
        const bool lower = r8(LAST_HEIGHT) == n; const int i = lower ? 4 : 3, way = lower ? 1 : -1;
        put(i, offset(turned, pitch + 182 * way));
        if (!blocked(i)) { w8(LAST_HEIGHT, i & 1); finish(offset(turned, pitch + 91 * way)); return; }
    }
    int best = 0; s32 least = 0x50000;                  // all blocked: the one with the most room, up to where it is blocked
    for (int i = 0; i < 5; ++i) if (hit[i] < least) { least = hit[i]; best = i; }
    if (best >= 3) w8(LAST_HEIGHT, best & 1); else if (best) w8(LAST_SIDE, best & 1);
    const s32 room = difference(0x10000, hit[best]); const Vector r = ray[best];
    apply_goal(minus(middle, {mul(room, r.x) >> 6, mul(room, r.y) >> 6, mul(room, r.z) >> 6}));
}

void mode_behind() {
    const s32 off = half_turn(h16(r32(FOLLOWED) + FACING) - h16(r32(FOLLOW_SETTINGS) + HEADING));
    if (off < -256) set_bits(WISHES, SelfRight); else if (off <= 256) set_bits(WISHES, 0, 0x303); else set_bits(WISHES, SelfLeft);
    w32(TURN, u32(std::min(magnitude(off) / 22, 80))); orbit(2);
}
void mode_normal() {
    const s32 off = half_turn(h16(r32(FOLLOWED) + FACING) - h16(r32(FOLLOW_SETTINGS) + HEADING)), size = magnitude(off);
    if (r8(TAPPED) == 1) {
        if (size < 64) { w8(TAPPED, 2); w32(HELD_STEPS, 0); return; }
        w32(TURN, u32(size / 8)); w32(WISHES, off > 0 ? StickLeft : StickRight);
    } else w32(TURN, u32(s16(magnitude(h16(STICK_X))) - 48));
    w32(TURN, u32(std::clamp(l32(TURN), 0, 90)));
    if (r32(WISHES) & (StickLeft | StickRight) && controls::camera_speed() != 1) w32(TURN, u32(l32(TURN) * controls::camera_speed()));
    const bool right = off < -256 && off >= -1791, left = off >= 257 && off < 1792;
    if (!(r32(WISHES) & 0x303) && (right || left)) {       // by itself, faster the faster Milo runs and the further it has to turn
        const s32 speed = l32(r32(FOLLOWED) + 0x24), run = std::clamp((speed > 0 ? square_root(speed) : 0) - 1, 0, 16);
        s32 far = (size - 128) * 4 / 3; if (far > 1024) far = 2048 - far;
        if (const s32 turn = far * (run * run) / 0x2400) { set_bits(WISHES, right ? SelfRight : SelfLeft); w32(TURN, u32(turn)); }
    }
    orbit(1);
}
void mode_first_person() {
    const u32 milo = r32(FOLLOWED), c = r32(FOLLOW_SETTINGS);
    Vector head = load_vector(milo); head.z = add(head.z, h16(milo + CENTRE) * 2048); store_vector(GHOST_BODY, head);
    collide(GHOST_BODY, 128, true); const Vector eye = load_vector(GHOST_BODY); store_vector(c + GOAL_EYE, eye);
    w16(c + VIEW_HEADING, u32(h16(c + VIEW_HEADING) + h16(LOOK_X) / 2)); w16(c + VIEW_PITCH, u32(std::clamp<s32>(s16(h16(c + VIEW_PITCH) + h16(LOOK_Y) / 2), 56, 1706)));
    const s32 heading = h16(c + VIEW_HEADING), pitch = h16(c + VIEW_PITCH), s = sine(pitch); constexpr s32 reach = 800 << 12;
    store_vector(c + GOAL_LOOK, plus(eye, {multiply_20_12(multiply_20_12(-sine(heading), reach), s), multiply_20_12(multiply_20_12(-cosine(heading), reach), s), multiply_20_12(cosine(pitch), reach)}));
    spring_to_goal();
}
void mode_fixed() {
    const u32 c = r32(FOLLOW_SETTINGS), milo = r32(FOLLOWED), body = r32(FOLLOWER); const Vector place = load_vector(c + FIXED_PLACE); bool hidden = false;
    if (place.x || place.y || place.z) {
        const Vector p = load_vector(body); Frame f(0x20);
        auto fine = [](s32 a) { return shl(a, 6); };
        store_vector(f.a, {fine(p.x), fine(p.y), fine(p.z)}); store_vector(f.a + 16, {difference(fine(place.x), fine(p.x)), difference(fine(place.y), fine(p.y)), difference(fine(place.z), fine(p.z))});
        hidden = guest(line_blocked, f.a, f.a + 16) != 0;
        if (hidden) orbit(0); else { store_vector(c + FIXED_PLACE, {0, 0, 0}); store_vector(c + GOAL_EYE, place); }
    }
    if (!hidden) {
        Vector look = load_vector(milo); look.z = add(look.z, h16(r32(PLAYER_BODY) + CENTRE) * 1024); store_vector(c + GOAL_LOOK, look);
        if (b8(r32(FOLLOW_SETTINGS) + MODE) == Snap) snap(); else glide();
    }
    w16(c + HEADING, u32(angle_of(difference(l32(body), l32(milo)), difference(l32(body + 4), l32(milo + 4)))));
}

// Leaving first person: a free place around Milo, first behind him, then further to both sides, then closer.
void find_free_spot() {
    const u32 goal = r32(FOLLOW_SETTINGS) + GOAL_EYE; const s32 behind = h16(r32(PLAYER_BODY) + FACING);
    for (s32 reach = 0x10000; reach >= 0; reach -= 0x4000) {
        const s32 away = mul(l32(DISTANCE_USUAL), reach);
        for (s32 aside = 0; aside < 2048; aside += 64) for (int way : {-1, 1}) {
            const s32 heading = behind + aside * way; const u32 milo = r32(PLAYER_BODY);
            store_vector(GHOST_BODY, {add(l32(milo), mul(sine_16(heading), away) >> 6), add(l32(milo + 4), mul(cosine_16(heading), away) >> 6), l32(r32(SETTINGS) + GOAL_EYE + 8)});
            if (guest(line_of_sight, GHOST_BODY, goal, 0) || collide(GHOST_BODY, 128, false)) continue;
            const u32 section = guest(section_at, GHOST_BODY, 0);
            if (r16(r32(SECTION_MARKS) + section * 10) & 0xf000) { store_vector(r32(SETTINGS) + GOAL_EYE, load_vector(GHOST_BODY)); return; }
        }
        w32(DISTANCE, 0);
    }
}

// ---- Starting
void reset() {
    if (b8(LEVEL_NUMBER) == 8) { w32(DISTANCE_USUAL, 512 << 16); w32(LEAST_USUAL, 682); w32(MOST_USUAL, 739); w32(HEIGHT_GOAL, 480 << 10); }
    else {
        const s32 option = b8(NEARNESS); w32(LEAST_USUAL, 910); w32(MOST_USUAL, 967);
        w32(DISTANCE_USUAL, u32(shl((option - 1) * -100 + 600, 16))); w32(HEIGHT_GOAL, u32((h16(player_body() + CENTRE) + 50) * 1024));
    }
    store_vector(LAST_PLACE, {0, 0, 0}); w32(LAST_TURNED, 0); w32(TURN, 56); set_bits(SCENE_FLAGS, 0, 1);
    for (u32 a : {LAST_SIDE, LAST_HEIGHT, STILL, TAPPED}) w8(a, 0);
    for (u32 a : {HOLD, LAST_HEADING, LAST_PITCH, CLEAR_STEPS}) w16(a, 0);
    for (u32 a : {STILL_STEPS, HEADING_OUT, HELD_STEPS}) w32(a, 0);
    w32(REACH, 0x10000); w32(REACH_GOAL, 0x10000);
    w32(DISTANCE, r32(DISTANCE_USUAL)); w32(LEAST_PITCH, r32(LEAST_USUAL)); w32(MOST_PITCH, r32(MOST_USUAL)); w32(HEIGHT, r32(HEIGHT_GOAL));
    set_bits(r32(PLAYER), 0x80);
}
void nearness(s32 to) {                                 // the usual distance of now changes with it, unless the place has its own
    const s32 was = b8(NEARNESS); if (was == to) return;
    w8(NEARNESS, u32(to)); if (l32(DISTANCE_USUAL) == shl((was - 1) * -100 + 600, 16)) w32(DISTANCE_USUAL, u32(shl((to - 1) * -100 + 600, 16)));
}
void init_level() {
    reset();
    const u32 c = r32(SETTINGS), eye = r32(CAMERA_BODY), milo = r32(PLAYER_BODY);
    store_vector(c + GOAL_EYE, load_vector(eye)); store_vector(c + LOOK, load_vector(milo)); store_vector(c + GOAL_LOOK, load_vector(milo));
    find_section(eye, 0); guest(update_floor, r32(CAMERA), r32(CAMERA_BODY), 1);
    if (const s32 d = h16(zone_of(r32(CAMERA_BODY)) + 2)) w32(DISTANCE, u32(shl(d, 16)));
}
void check_water() {
    find_section(r32(CAMERA_BODY), 0); const u32 flags = guest(volume_flags, r32(CAMERA_BODY)); bool under = flags == 2;
    if (!under && flags != 4) { guest(floor_below, r32(CAMERA_BODY)); under = r32(FLOOR_POLY) && !r32(WATER_RECORD) && (r8(r32(FLOOR_RECORD) + 10) & 2); }
    w8(r32(CAMERA_BODY) + WATER, under ? 2 : 0);
}
void reset_behind_player(u32 mode) {
    const u32 milo = player_body(); const s32 level = b8(LEVEL_NUMBER);
    const Vector way = rotate_by_pitch_yaw(load_angles(milo + 0x28), level == 13 ? Vector{0, 4000, 1000} : level == 5 ? Vector{0, 900, 290} : Vector{0, -2500, 1000});
    Frame f(16); store_vector(f.a, plus(load_vector(milo), whole(way)));
    set_mode(s32(mode), f.a, milo, 6, 50); jump_to(f.a, milo);
}

// ---- Scripted shots of cutscenes
void end_scene() {
    const u32 player = r32(PLAYER), body = r32(player + BODY);
    w32(SCENE_FLAGS, 0); set_bits(player, 0x80); w32(SCENE, 0);
    copy_state(r32(player + 0x14) + GOAL_EYE, SCENE_KEPT); set_mode(Normal, SCENE_KEPT, 0, 10, 52);
    borders(0); w8(body + 0x7a, 0); set_bits(r32(PLAYER), 0x20); guest(find_sections); guest(despawn_check);
}
void update_scene() {
    w8(player_body() + 0x7a, 54);
    if (const s32 left = h16(SCENE_LEFT); left < 0 && left > -999) { if (!r8(SCENE_WAITS)) end_scene(); return; }
    if (player_script_is(14)) { end_scene(); return; }
    if (h16(SCENE_LEFT) == -999 || (r32(SCENE_FLAGS) & 2)) return;
    borders(35);
    const s32 steps = h16(SCENE_STEPS), done = difference(steps, h16(SCENE_LEFT)), t = done < 0 ? 0 : std::min(done, steps);
    auto between = [&](s32 a, s32 b) { return steps ? add(a, quotient(times(difference(b, a), t), steps)) : a; };
    auto between3 = [&](u32 a, u32 b) { return Vector{between(l32(a), l32(b)), between(l32(a + 4), l32(b + 4)), between(l32(a + 8), l32(b + 8))}; };
    const Vector eye = between3(SCENE_EYE, SCENE_EYE_TO); Vector look = between3(SCENE_LOOK, SCENE_LOOK_TO); const s32 angle = between(r16(SCENE_ANGLE), r16(SCENE_ANGLE_TO));
    look.z = add(look.z, shake());
    { Frame f(0x20); store_vector(f.a, eye); store_vector(f.a + 16, look); set_mode(Snap, f.a, f.a + 16, 0, u32(angle)); }
    if (const u32 n = r16(FADE_LEFT)) {
        const s32 by = b8(FADE_STEP), next = r8(FADE) + by, end = r8(FADE_TO); w16(FADE_LEFT, n - 1);
        if (by > 0 ? next < end : end < next) w8(FADE, u32(next));
    } else w8(FADE, r8(FADE_TO));
    guest(set_fade, BORDERS, r8(FADE));
    if (const s32 left = h16(SCENE_LEFT); left >= 0) w16(SCENE_LEFT, u32(left - 1));
}

// ---- Each step of the game
void update() {
    w32(FOLLOWED, player_body()); w32(FOLLOW_SETTINGS, r32(r32(PLAYER) + 0x14)); const u32 mine = r32(CAMERA_BODY); w32(FOLLOWER, r32(r32(CAMERA) + BODY));
    store_vector(ORIGIN, whole(load_vector(guest(section_data, u32(h16(mine + SECTION))) + 0x30)));
    if (r32(SCENE_FLAGS) & 1) update_scene();
    if (!(r16(r32(SECTION_MARKS) + u32(h16(r32(FOLLOWER) + SECTION) * 10)) & 0xf00)) return;       // the camera's section is not in memory
    check_tap();
    const u32 his_zone = zone_of(r32(FOLLOWED)), zones = r16(his_zone) | r16(zone_of(r32(FOLLOWER))); u32 wishes = 0;
    if (!(zones & NoTurning)) {
        if (l32(HELD_STEPS) >= 6) { const u32 b = r32(BUTTONS); if (b & 0x80) w16(STICK_X, 96); else if (b & 0x40) w16(STICK_X, u32(-96)); }
        if (h16(STICK_X) > 48) wishes |= StickRight;
        if (h16(STICK_X) < -48) wishes |= StickLeft;
    }
    if (!(zones & NoTilting)) {
        if (h16(STICK_Y) > 48) wishes |= StickDown;
        if (h16(STICK_Y) < -48) wishes |= StickUp;
    }
    w32(WISHES, wishes); const s32 room = difference(l32(r32(FOLLOWER) + 8), l32(r32(FOLLOWER) + SURFACE)); w32(ZONES, zones | ((room < 0 ? ~(room >> 10) + 1 : room >> 10) < 144 ? u32(NearSurface) : 0));
    if (wishes) w8(TAPPED, 0);
    change(HEIGHT, mul(difference(l32(HEIGHT_GOAL), l32(HEIGHT)), 0x6666));
    shift_origin(-1); update_reach();
    if (const s32 hold = h16(HOLD); hold >= 0) w16(HOLD, u32(hold - 1));
    switch (b8(r32(FOLLOW_SETTINGS) + MODE)) {
        case Normal: mode_normal(); break; case FirstPerson: mode_first_person(); break; case Fixed: mode_fixed(); break;
        case Glide: glide(); break; case Behind: mode_behind(); break; case Snap: snap(); break;
    }
    w32(HEADING_OUT, u32(h16(r32(FOLLOW_SETTINGS) + HEADING))); if (!r32(SCENE_FLAGS)) shake();
    shift_origin(1);
}

// ---- Points on paths, for cameras on rails and for monsters
struct PathPlace { Vector at; s32 heading, first, second; };   // first and second: the two settings of the path's points
// path: count, then from +0xc points of 24 bytes: place in whole units, two settings.
PathPlace on_path(u32 body, u32 from, u32 entity) {
    const u32 path = guest(path_of, r32(body + PATH)); s32 here = s32(guest(nearest_node, path, from)), before = std::max(here - 1, 0);
    if (entity) {
        const u32 last = r32(body + NODE); w32(body + NODE, u32(here)); w32(body + LAST_NODE, last);
        if (last != u32(here)) { w32(body + LAST_NODE, u32(here)); guest(node_event, entity); w32(body + LAST_NODE, last); }
    }
    auto point = [&](s32 n) { return load_vector(path + 12 + u32(n) * 24); };
    auto following = [&](s32 n) { const s32 count = l32(path); return n + 1 < count ? n + 1 : count; };
    Frame f(0x40); const Vector p = load_vector(from); store_vector(f.a, {p.x >> 10, p.y >> 10, p.z >> 10});
    auto nearest = [&](s32 to, Vector& out) { store_vector(f.a + 16, point(here)); store_vector(f.a + 32, point(to)); const s32 far = s32(guest(nearest_on_segment, f.a, f.a + 16, f.a + 32, f.a + 48)); out = load_vector(f.a + 48); return far; };
    s32 next = following(here), after = following(next); Vector ahead, behind; const s32 far = nearest(next, ahead);
    if (nearest(before, behind) < far) { here = std::max(here - 1, 0); before = std::max(here - 1, 0); next = following(here); after = following(next); ahead = behind; }
    const Vector a = point(before), b = point(here), c = point(next), d = point(after);
    auto way = [](Vector from, Vector to) { return s16(angle_of(difference(to.x, from.x), difference(to.y, from.y))) + 2048; };
    const s32 in = way(a, b), along = way(b, c), out = way(c, d), start = (in + half_turn(along - in) / 2) & 0xfff, end = (along + half_turn(out - along) / 2) & 0xfff;
    PathPlace r; r.at = whole(ahead); const s32 length = distance(whole(b), whole(c)), done = distance(r.at, whole(b));
    auto between = [&](s32 v, s32 w) { return add(v, quotient(times(difference(w, v), done), length)); };
    auto setting = [&](s32 n, u32 which) { return s32(s16(magnitude(h16(path + u32(n) * 24 + which)))); };
    r.first = between(setting(before, 24), setting(here, 24)) / 2; r.second = between(setting(before, 26), setting(here, 26));
    r.heading = add(start, quotient(times(half_turn(end - start), done), length)); return r;
}

// ---- Camera triggers in the levels
// Setup of a trigger: +0x12 thing to look at (-1 Milo), +0x1a steps (-1 for ever), +0x1c and +0x1e markers of the shot's two ends, or on a path how far behind and 1 = Milo stops,
// +0x20 more steps, +0x22 what must have happened, +0x24 0 and 1 Milo stops, 3 one place, 4 along a path, +0x28 1 back to the camera kept by a trigger that has 2 here, +0x38 state.
enum : u32 { Active = 0x20, Fresh = 0x100 };            // entity flags: Fresh until the shot starts
void stop_player() {
    const u32 script = r32(r32(PLAYER) + SCRIPT), body = player_body();
    w32(script + 12, 0x4000002); w8(body + 0x79, 53); w8(body + 0x7a, 0);
    if (!(guest(script_is_class, r32(script + 4), 14) & 0xff)) guest(set_animation, r32(PLAYER), 1, 1, 4);
}
bool waiting(u32 trigger, u32 setup) {
    if (r32(setup + 0x38) & 8) return true;
    if (r8(trigger + SORT) != 4) return false;
    const s32 what = h16(setup + 0x22);
    return (what == 1 && !r32(at(0x80094ff8, 0x80095368))) || (what == 2 && !r32(at(0x80095a80, 0x80095df0))) || (what == 3 && !r32(at(0x80095a84, 0x80095df4)));
}
void update_trigger(u32 trigger) {
    const u32 setup = r32(trigger + SETUP), settings = r32(r32(PLAYER) + 0x14), milo = player_body(), eye = r32(r32(CAMERA) + BODY);
    if (b8(settings + MODE) == FirstPerson && (r32(trigger) & Active)) return;
    if (waiting(trigger, setup)) {
        set_bits(setup + 0x38, 0, 1); borders(0); set_bits(r32(PLAYER), 0xa0);
        if (!(r32(trigger) & Fresh)) set_mode(Normal, 0, 0, 0, 50);
        set_bits(trigger, Fresh, Active); set_bits(setup + 0x38, 0x80); guest(apply_state, trigger); return;
    }
    if (r32(trigger) & Fresh) set_mode(Normal, 0, 0, 0, 50);
    w8(trigger + 0xa8, 10); const bool on_rails = r8(trigger + SORT) == 4; if (on_rails) w16(setup + 0x24, 4);
    const u32 body = r32(trigger + BODY); if (r32(SCENE_FLAGS) & 1) return;
    if (!on_rails) for (u32 end : {0u, 1u}) if (!guest(find_marker, r16(setup + 0x1c + end * 2), end ? SHOT_TO : SHOT_FROM)) {
        guest(debug_print, 1, end ? at(0x800959f4, 0x80095d64) : at(0x800959cc, 0x80095d3c)); return;      // the original stopped the game here
    }
    if (r32(trigger) & Fresh) {
        for (u32 t = r32(TRIGGERS); t; t = r32(t + 0x80)) if (r8(t + SORT) - 3u < 2 && t != trigger) set_bits(t, Fresh, Active);
        w16(body + 0x68, r16(setup + 0x1a)); w16(body + 0x6e, r16(setup + 0x20)); w32(SHOT_THING, 0);
        if (h16(setup + 0x24) < 2) borders(35);
        w32(SHOT_DONE, 0); w32(SHOT_STEP, u32(quotient(0x100000, h16(setup + 0x1a))));
        if (r16(setup + 0x24) < 2) stop_player();
        if (h16(setup + 0x12) != -1) { set_bits(r32(PLAYER), 0, 0x20); w32(SHOT_THING, r32(r32(PLACED_THINGS) + u32(h16(setup + 0x12) * 20) + 4)); }
        if (h16(setup + 0x24) == 1) set_bits(r32(PLAYER), ~0x80u);
        if (h16(setup + 0x28) == 2) copy_state(KEPT_STATE, r32(SETTINGS) + GOAL_EYE);
        move(KEPT_PLAYER_SETTINGS, settings, 172); move(KEPT_CAMERA_BODY, eye, 180);
    }
    const bool fresh = r32(trigger) & Fresh; Frame f(0x40); const u32 place = f.a, look = f.a + 16, back = f.a + 32;
    if (h16(setup + 0x24) == 3) { set_mode(Snap, SHOT_FROM, milo, 1, 50); jump_to(SHOT_FROM, milo); snap_current(); set_mode(Fixed, SHOT_FROM, 0, 1, 50); }
    else if (h16(setup + 0x24) == 4) {
        const u32 path = r32(trigger + PATH_BODY); if (!path) { guest(debug_print, 1, at(0x80095a1c, 0x80095d8c)); return; }     // here too
        const u32 thing = r32(SHOT_THING), seen = thing ? r32(thing + BODY) : milo; if (thing) store_vector(look, chest(seen));
        PathPlace p = on_path(path, seen, trigger);
        if (const s32 behind = h16(setup + 0x1c)) {
            store_vector(back, {difference(p.at.x, times(sine(p.heading) * 4, behind)), difference(p.at.y, times(cosine(p.heading) * 4, h16(setup + 0x1c))), p.at.z});
            p = on_path(path, back, trigger);
        }
        store_vector(place, p.at);
        if (r32(trigger) & Fresh) { if (!thing) store_vector(look, chest(milo)); set_mode(Snap, place, look, 1, 50); jump_to(place, look); snap_current(); }
        if (thing && h16(setup + 0x1e) == 1) { stop_player(); borders(35); }
        if (thing) set_mode(Glide, place, look, 10, 50); else set_mode(Fixed, place, 0, 10, 50);
    } else {
        const s32 t = l32(SHOT_DONE) >> 10; auto between = [&](u32 a, u32 b) { return add(l32(a), times(difference(l32(b), l32(a)) >> 10, t)); };
        auto shot = [&](u32 i) { return Vector{between(SHOT_FROM + i, SHOT_TO + i), between(SHOT_FROM + i + 4, SHOT_TO + i + 4), between(SHOT_FROM + i + 8, SHOT_TO + i + 8)}; };
        store_vector(look, r32(SHOT_THING) ? chest(r32(r32(SHOT_THING) + BODY)) : shot(12)); store_vector(place, shot(0));
        if (fresh) { set_mode(Snap, place, look, 0, 50); snap_current(); }
        set_mode(Glide, place, look, 0, 50); jump_to(place, look);
        w32(SHOT_DONE, u32(std::min(add(l32(SHOT_DONE), l32(SHOT_STEP)), 0x100000)));
    }
    if (h16(body + 0x68) > 0) { w16(body + 0x68, r16(body + 0x68) - 1u); if (h16(body + 0x68) > 0) return; }
    if (h16(setup + 0x1a) == -1) return;
    const s32 more = h16(body + 0x6e); w16(body + 0x6e, u32(more - 1)); if (more > 0) return;
    set_bits(setup + 0x38, 0x80); guest(apply_state, trigger); borders(0);      // over: everything back as it was
    move(settings, KEPT_PLAYER_SETTINGS, 172); move(eye, KEPT_CAMERA_BODY, 180); set_bits(r32(PLAYER), 0xa0);
    const bool kept = h16(setup + 0x28) == 1; if (kept) copy_state(r32(SETTINGS) + GOAL_EYE, KEPT_STATE);
    set_mode(Normal, kept ? KEPT_STATE : 0, 0, 0, 50);
    set_bits(trigger, Fresh, Active); w8(milo + 0x79, 0); w8(milo + 0x7a, 0); guest(find_sections); guest(despawn_check);
}
void cancel_triggers() {
    for (u32 list = 0; list < 2; ++list) for (u32 t = r32(TRIGGERS + list * 4), next; t; t = next) {
        next = r32(t + 0x80 + list * 8);
        if (r8(t + KIND) == 5 && r8(t + SORT) - 3u < 2) { set_bits(r32(t + SETUP) + 0x38, 0x80); guest(apply_state, t); }
    }
}

// ---- The game's functions
template <void (*F)()> u32 plain() { F(); return 0; }
u32 path_project_position() {
    const u32 at_ = arg(2), heading = arg(3), more = cpu->gpr[29] + 16, first = r32(more), second = r32(more + 4);
    const PathPlace p = on_path(arg(0), arg(1), r32(more + 8)); store_vector(at_, p.at); w32(first, u32(p.first)); w32(second, u32(p.second)); w32(heading, u32(p.heading)); return 0;
}
u32 camera_set_mode() { const u32 more = cpu->gpr[29] + 16; set_mode(s32(arg(0)), arg(1), arg(3), l32(more), r32(more + 4)); return 0; }
}

void jump_to(u32 eye, u32 look) {
    const u32 c = r32(r32(PLAYER) + 0x14), body = r32(r32(CAMERA) + BODY);
    store_vector(c + GOAL_EYE, load_vector(eye)); store_vector(c + LOOK, load_vector(look)); store_vector(c + GOAL_LOOK, load_vector(look)); store_vector(c + FIXED_PLACE, load_vector(eye));
    store_vector(body + SPEED, {0, 0, 0});
}
void snap_current() { w32(FOLLOW_SETTINGS, r32(r32(PLAYER) + 0x14)); w32(FOLLOWER, r32(r32(CAMERA) + BODY)); snap(); }

void set_mode(s32 mode, u32 eye, u32 look, s32 steps, u32 view_angle) {
    const u32 body = r32(r32(CAMERA) + BODY), milo = player_body(), c = r32(r32(PLAYER) + 0x14);
    w32(CAMERA_BODY, body); w32(PLAYER_BODY, milo); w32(SETTINGS, c);
    if (!body || !milo || !c) return;
    if (mode == Normal) { w16(HOLD, 15); if (b8(c + MODE) == FirstPerson) find_free_spot(); }
    else if (mode == FirstPerson) {                     // only when Milo stands on something, not too soon after the last change, and not everywhere
        const u32 zones = r16(zone_of(r32(FOLLOWED))) | r16(zone_of(r32(FOLLOWER)));
        if (h16(HOLD) >= 0) return;
        const u32 ground = r32(r32(PLAYER_BODY) + STANDING_ON); if (!ground || l32(ground + 4) >= 0) return;
        if (b8(GHOST) == 1 || (zones & NoFirstPerson)) return;
        view_angle = 50; const u32 s = r32(SETTINGS); w16(s + VIEW_HEADING, r16(milo + FACING)); w16(s + VIEW_PITCH, 1024);
    }
    const u32 s = r32(SETTINGS); w8(s + MODE, u32(mode)); w8(s + VIEW_ANGLE, view_angle);
    const bool given = mode == Glide || mode == Snap;
    if (look && given) store_vector(s + GOAL_LOOK, load_vector(look));
    if (eye) {
        if (mode == Fixed) store_vector(s + FIXED_PLACE, load_vector(eye));
        else if (mode == Normal) {
            const u32 m = r32(PLAYER_BODY); const s32 up = l32(HEIGHT);
            for (u32 to : {LOOK, GOAL_LOOK}) { w32(s + to, r32(m)); w32(s + to + 4, r32(m + 4)); w32(s + to + 8, u32(add(l32(m + 8), up))); }
            store_vector(r32(CAMERA_BODY), load_vector(eye)); store_vector(s + GOAL_EYE, load_vector(eye));
        } else if (given) store_vector(s + GOAL_EYE, load_vector(eye));
        if (steps) w32(r32(SETTINGS) + GLIDE_STEPS, u32(steps)); else store_vector(r32(CAMERA_BODY), load_vector(eye));
    }
    find_section(r32(CAMERA_BODY), h16(r32(CAMERA_BODY) + CENTRE));
}

Exact exact{};
void build_view() {
    constexpr s32 across = 0x4000 / 60, down = 0x4000 / s32(at(60, 68));   // Europe's picture has more lines
    const u32 view = r32(VIEW); const Matrix flat = projection(r8(r32(SETTINGS) + VIEW_ANGLE) << 16, mul(shl(h16(view + 4), 16), across), mul(shl(h16(view + 6), 16), down), 48, 4096);
    store_matrix(SCREEN_MATRIX, transpose(flat)); store_inverse(SCREEN_MATRIX, SCREEN_INVERSE);
    store_matrix(SCREEN_MATRIX, transpose(multiply(look_along({0, 0x1f4000, 0}), flat)));      // for the light: seen straight ahead
    const u32 eye = r32(CAMERA_BODY); store_vector(SECTION_ORIGIN, load_vector(guest(section_data, u32(h16(eye + SECTION))) + 0x30)); store_vector(EYE, load_vector(r32(CAMERA_BODY)));
    const u32 c = r32(SETTINGS); const s32 mode = b8(c + MODE);
    if (mode == FirstPerson && distance(load_vector(r32(PLAYER_BODY)), load_vector(r32(CAMERA_BODY))) < 160) set_bits(r32(PLAYER), 0, 0x80);     // Milo is not drawn
    const Vector to = minus(mode >= 0 && mode < 6 ? load_vector(c + LOOK) : Vector{0, 0, 0}, load_vector(EYE)); Matrix screen = flat;
    if (const s32 roll = h16(c + ROLL)) screen = multiply(rotation_game(0, 0, -roll), screen);
    const Matrix turn = look_along(to); store_matrix(TURN_MATRIX, transpose(turn));
    const Matrix all = transpose(multiply(turn, screen)); store_matrix(VIEW_MATRIX, all); store_inverse(VIEW_MATRIX, VIEW_INVERSE);
    store_matrix(SKY_TURN, transpose(look_along({to.x, to.y, add(to.z, -300 * 1024)})));       // the sky's middle is lower
    double turned[9]; look_along_exactly(to.x, to.y, to.z, turned);
    for (int i = 0; i < 9; ++i) { double v = 0; for (int k = 0; k < 3; ++k) v += turned[i % 3 * 3 + k] * screen.m[k * 3 + i / 3] / 4096.0; exact.view[i] = v; }
    look_along_exactly(to.x, to.y, to.z - 300 * 1024.0, turned); for (int i = 0; i < 9; ++i) exact.sky[i] = turned[i % 3 * 3 + i / 3];
    set_rotation(all); const Vector o = load_vector(SECTION_ORIGIN), e = load_vector(EYE);
    store_vector(VIEW_OFFSET, transform(all, Angles{s16(difference(o.x, e.x >> 10)), s16(difference(o.y, e.y >> 10)), s16(difference(o.z, e.z >> 10))}));
}
}

namespace atl {
void camera_nearness(s32 to) { using namespace camera; nearness(to); }
void add_camera() {
    using namespace camera;
    const auto on = [](const char* name, u32 usa, u32 eu, Fn fn) { add("camera", name, at(usa, eu), fn); };
    on("path_project_position", 0x80027eb4, 0x80027fd8, path_project_position);
    on("camera_jump_to", 0x8002b554, 0x8002b748, [] { jump_to(arg(0), arg(1)); return 0u; });
    on("camera_reset_behind_player", 0x8002b63c, 0x8002b830, [] { reset_behind_player(arg(0)); return 0u; });
    on("camera_trigger_update", 0x8002f274, 0x8002f488, [] { update_trigger(arg(0)); return 0u; });
    on("camera_triggers_cancel", 0x8002fe08, 0x8003001c, plain<cancel_triggers>);
    // build_view_matrices: hooked in motion.cpp
    on("world_to_screen", 0x800501e0, 0x800503a0, world_to_screen);
    on("camera_shake", 0x80052444, 0x8005263c, [] { return u32(shake()); });
    on("camera_button_tap_check", 0x80052524, 0x8005271c, plain<check_tap>);
    on("camera_update_follow_speed", 0x80052584, 0x8005277c, plain<update_reach>);
    on("camera_collide_point", 0x8005279c, 0x80052994, [] { return collide(arg(0), arg(1), arg(2) != 0) ? ~0u : 0u; });
    on("camera_mode_behind", 0x800528d0, 0x80052ac8, plain<mode_behind>);
    on("camera_ease_target", 0x8005298c, 0x80052b84, plain<ease_look>);
    on("camera_spring_to_goal", 0x80052a44, 0x80052c3c, plain<spring_to_goal>);
    on("camera_mode_first_person", 0x80052b84, 0x80052d7c, plain<mode_first_person>);
    on("camera_find_free_spot", 0x80052da4, 0x80052f9c, plain<find_free_spot>);
    on("camera_mode_glide", 0x80052fb4, 0x800531ac, plain<glide>);
    on("camera_snap_current", 0x800530e0, 0x800532d8, plain<snap_current>);
    on("camera_mode_snap", 0x80053120, 0x80053318, plain<snap>);
    on("camera_mode_fixed_point", 0x80053168, 0x80053360, plain<mode_fixed>);
    on("camera_mode_normal", 0x80053da8, 0x80053fa0, plain<mode_normal>);
    on("camera_orbit_update", 0x80053fd0, 0x800541c8, [] { orbit(arg(0)); return 0u; });
    on("camera_apply_goal", 0x80054dfc, 0x80054ff4, [] { apply_goal(load_vector(arg(0))); return 0u; });
    on("camera_update", 0x8005538c, 0x80055584, plain<update>);
    on("camera_water_check", 0x80055728, 0x80055920, plain<check_water>);
    on("camera_shift_origin", 0x800557f4, 0x800559ec, [] { shift_origin(s32(arg(0))); return 0u; });
    on("camera_reset_settings", 0x800558b8, 0x80055ab0, plain<reset>);
    on("camera_init_level", 0x800559f0, 0x80055be8, plain<init_level>);
    on("camera_set_mode", 0x80055ad0, 0x80055cc8, camera_set_mode);
    on("cutscene_camera_end", 0x80055e34, 0x8005602c, plain<end_scene>);
    on("cutscene_camera_update", 0x80055efc, 0x800560f4, plain<update_scene>);
    on("camera_copy_state", 0x80056278, 0x80056470, [] { copy_state(arg(0), arg(1)); return 0u; });
    on("build_look_matrix", 0x8006abe0, 0x8006aedc, build_look_matrix);
    on("build_projection_matrix", 0x8006ad20, 0x8006b01c, build_projection_matrix);
}
}
