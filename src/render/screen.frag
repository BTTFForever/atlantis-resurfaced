#version 450
// The finished picture, or a movie picture, which is 24-bit colour packed into the 16-bit store.
layout(set = 0, binding = 0) uniform usampler2D store;
layout(set = 0, binding = 1) uniform sampler2D screen;
layout(set = 0, binding = 2) uniform sampler2D aside;
layout(set = 0, binding = 3) uniform sampler2D stone;            // the menu's stone doors, shut
layout(set = 0, binding = 4) uniform sampler2D carved;           // carvings.h
layout(push_constant) uniform Push { vec4 area; int kind; uint tint; float strip, shape, as; };    // kind 0 drawn, 4 drawn, with FXAA (area in pixels of "screen"); the others in console units: 1 packed 24 bit, 2 raw 16 bit, 3 put aside: grey, tinted
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 result;
uint byte_at(ivec2 p) { uint w = texelFetch(store, ivec2(p.x >> 1 & 1023, p.y & 511), 0).r; return (p.x & 1) != 0 ? w >> 8 : w & 255u; }
vec3 pixel(ivec2 p) { return texelFetch(screen, clamp(p, ivec2(area.xy + 0.5), ivec2(area.xy + area.zw + 0.5) - 1), 0).rgb; }
vec3 average() {                                                // of the drawn pixels under this one; plain smoothing where they are larger
    vec2 size = max(fwidth(at) * area.zw, vec2(1.0)); size = mix(size, round(size), lessThan(abs(size - round(size)), vec2(0.002)));
    vec2 from = area.xy + at * area.zw - size * 0.5; from = mix(from, round(from), lessThan(abs(from - round(from)), vec2(0.01)));
    vec3 sum = vec3(0.0); ivec2 first = ivec2(floor(from)), n = min(ivec2(ceil(from + size)) - first, ivec2(40));
    for (int y = 0; y < n.y; ++y) for (int x = 0; x < n.x; ++x) {
        ivec2 p = first + ivec2(x, y); vec2 part = clamp(min(from + size, vec2(p) + 1.0) - max(from, vec2(p)), 0.0, 1.0); float w = part.x * part.y; if (w > 0.0) sum += pixel(p) * w;
    }
    return sum / (size.x * size.y);
}
// Fast approximate anti-aliasing (after Timothy Lottes' method): finds the edge a pixel lies on, how far that edge runs either way, and mixes in the other side to match.
vec3 around(vec2 p) { return texture(screen, clamp(p, area.xy + 0.5, area.xy + area.zw - 0.5) / vec2(textureSize(screen, 0))).rgb; }
float light(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
vec3 smoothed(vec2 p) {
    vec3 c = around(p); float m = light(c), n = light(around(p + vec2(0, -1))), s = light(around(p + vec2(0, 1))), w = light(around(p + vec2(-1, 0))), e = light(around(p + vec2(1, 0)));
    float high = max(m, max(max(n, s), max(w, e))), low = min(m, min(min(n, s), min(w, e))), range = high - low; if (range < max(0.04, high * 0.125)) return c;
    float nw = light(around(p - 1.0)), se = light(around(p + 1.0)), ne = light(around(p + vec2(1, -1))), sw = light(around(p + vec2(-1, 1)));
    bool flat_edge = abs(nw + sw - 2.0 * w) + 2.0 * abs(n + s - 2.0 * m) + abs(ne + se - 2.0 * e) >= abs(nw + ne - 2.0 * n) + 2.0 * abs(w + e - 2.0 * m) + abs(sw + se - 2.0 * s);
    float a = flat_edge ? n : w, b = flat_edge ? s : e; bool to_a = abs(a - m) >= abs(b - m); vec2 across = flat_edge ? vec2(0, 1) : vec2(1, 0), along = across.yx; if (to_a) across = -across;
    float middle = 0.5 * (m + (to_a ? a : b)), enough = 0.25 * max(abs(a - m), abs(b - m)); vec2 q = p + across * 0.5; float far[2], end[2];
    for (int side = 0; side < 2; ++side) {
        float d = 0.0, v = 0.0; for (int i = 0; i < 10; ++i) { d += i < 4 ? 1.0 : i < 8 ? 2.0 : 4.0; v = light(around(q + along * (side == 0 ? -d : d))) - middle; if (abs(v) >= enough) break; }
        far[side] = d; end[side] = v;
    }
    int near = far[0] < far[1] ? 0 : 1; float shift = (end[near] < 0.0) != (m < middle) ? 0.5 - far[near] / (far[0] + far[1]) : 0.0;
    float point = clamp(abs((2.0 * (n + s + w + e) + nw + ne + sw + se) / 12.0 - m) / range, 0.0, 1.0); point = point * point * (3.0 - 2.0 * point);     // a lone bright or dark pixel
    return around(p + across * max(shift, point * point * 0.5));
}
// ---- The wall round a menu page, with a doorway for the 4:3 picture. Lengths are in heights of the picture; its upper left corner is 0, 0; "area" is where it is in the window, "as" how bright all is.
const float Point = 1.0 / 320.0;                                 // the size of a point of the stone pictures: a letter is a fifteenth of the doorway's height, so whole ones fit on every side
const float Row = 32.0, Tile = 128.0;                            // in such points: the frame's width; the bricks repeat after so many
float shadow() {                                                 // the frame's, on the picture: it lies further back. strip, shape: there is wall at the sides, above and below
    if (as <= 0.0) return 1.0; vec2 a = at * vec2(4.0 / 3.0, 1.0), b = vec2(4.0 / 3.0, 1.0) - a;
    vec2 near = smoothstep(vec2(0.0), vec2(0.045, 0.045), a) * smoothstep(vec2(0.0), vec2(0.02), b); return mix(1.0, 0.25 + 0.75 * near.x, strip) * mix(1.0, 0.25 + 0.75 * near.y, shape);
}
float chance(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
vec2 outside(vec2 p) { return max(-p, p - vec2(area.z / area.w, 1.0)) / Point; }      // of the doorway
vec3 letters(vec2 p) {                                           // smooth between points, but not past the picture's rows; the row goes round
    p -= 0.5; vec2 f = fract(p); ivec2 a = ivec2(floor(p)); vec3 c[4];
    for (int i = 0; i < 4; ++i) { ivec2 q = a + ivec2(i & 1, i >> 1); c[i] = texelFetch(carved, ivec2(q.x & 127, 256 + clamp(q.y, 0, 31)), 0).rgb; }
    return mix(mix(c[0], c[1], f.x), mix(c[2], c[3], f.x), f.y);
}
vec3 door(vec2 q, float id) {                                    // the stone of the doors, away from their A, with points as large as the rest: half of it is its plain colour, or the bricks could not be made out
    vec2 size = vec2(0.28, 0.5) / Point; q = abs(mod(q + chance(vec2(id, 3.0)) * size, size * 2.0) - size); vec3 plain = vec3(0.0); for (int i = 0; i < 8; ++i) plain += textureLod(stone, vec2(0.03 + 0.05 * float(i & 3), i < 4 ? 0.2 : 0.42), 0.0).rgb / 8.0;
    return mix(plain, textureLod(stone, vec2(0.004, 0.02) + q * Point * vec2(0.75, 1.0), 0.0).rgb, 0.4);
}
vec3 deeper(vec3 c) { c /= 0.53; return c * c * c; }             // the stone pictures are pale and even: 0.53 is what they have most of
vec3 brick(ivec2 p) {                                            // a point of the wall. Three rows of bricks; some are carved, and in the last row one sign covers two
    ivec2 q = p & 127, tile = p >> 7; int row = q.y < 33 ? 0 : q.y < 80 ? 1 : 2, i = row == 0 ? int(q.x > 60) : row == 1 ? 0 : int(q.x > 32) + int(q.x > 88);
    float id = float(tile.x * 7 + i), down = float(tile.y * 3 + row); bool sign_ = chance(vec2(row == 2 && i == 1 ? id - 1.0 : id, down) + 40.0) < (row == 1 ? 0.3 : 0.24);
    return deeper(texelFetch(carved, q + ivec2(0, sign_ ? 128 : 0), 0).rgb) * mix(0.8, 1.05, chance(vec2(id, down) + 7.0)) * door(vec2(p) + 0.5, 1.0);
}
vec3 wall(vec2 at_) {
    vec2 o = outside(at_), p = at_ / Point; float far = max(o.x, o.y); if (far < 0.0) discard; vec3 c;
    if (far < Row) {                                             // the frame: letters that stand on the doorway. It has no corners: the picture always reaches two edges of the window
        bool side = o.x > 0.0; float along = side ? p.x < 0.0 ? 320.0 - p.y : p.y : p.x;
        c = letters(vec2(along, side ? Row - o.x : p.y < 0.0 ? Row - o.y : o.y));
        c = deeper(c) * mix(dot(door(p, 5.0), vec3(0.4, 0.4, 0.2)) * vec3(1.25, 0.98, 0.66), door(p, 5.0), 0.35) * 1.15;
    } else {
        vec2 q = p - 0.5, f = fract(q); ivec2 a = ivec2(floor(q)); c = mix(mix(brick(a), brick(a + ivec2(1, 0)), f.x), mix(brick(a + ivec2(0, 1)), brick(a + ivec2(1, 1)), f.x), f.y) * 0.95;
        vec2 s = outside(at_ - vec2(0.022, 0.03)); c *= mix(0.35, 1.0, smoothstep(0.0, 18.0, max(s.x, s.y) - Row)) * mix(1.0, 0.5, smoothstep(48.0, 420.0, far));      // the frame's shadow; darker further away
    }
    return max(clamp(c, 0.0, 1.0) - (1.0 - as), 0.0);              // as the game fades
}
void main() {
    if (kind == 5) { result = vec4(wall((gl_FragCoord.xy - area.xy) / area.w), 1.0); return; }
    if (kind == 0) { result = vec4(average() * shadow(), 1.0); return; }
    if (kind == 4) { result = vec4(smoothed(area.xy + at * area.zw) * shadow(), 1.0); return; }
    if (kind == 3) {
        vec2 p = area.x < 4096.0 ? vec2(0.5, 0.46875) + (at - vec2(0.5, 0.46875)) * area.x / 4096.0 : at;     // 0.46875: the middle of the 240 lines seen of 256
        float grey = dot(texture(aside, p).rgb, vec3(3.0, 4.0, 2.0) / 9.0);       // the game's own weights
        result = vec4(min(grey * vec3(tint & 255u, tint >> 8 & 255u, tint >> 16 & 255u) / 128.0, 1.0), 1.0); return;
    }
    ivec2 p = ivec2(at * area.zw);
    if (kind == 1) { ivec2 b = ivec2(int(area.x) * 2 + p.x * 3, int(area.y) + p.y);
        result = vec4(vec3(byte_at(b), byte_at(b + ivec2(1, 0)), byte_at(b + ivec2(2, 0))) / 255.0, 1.0); return; }
    uint t = texelFetch(store, ivec2(area.xy) + p, 0).r;
    result = vec4(vec3(t & 31u, t >> 5 & 31u, t >> 10 & 31u) / 31.0, 1.0);
}
