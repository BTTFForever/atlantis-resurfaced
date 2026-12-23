#version 450
// The finished picture, or a movie picture, which is 24-bit colour packed into the 16-bit store.
layout(set = 0, binding = 0) uniform usampler2D store;
layout(set = 0, binding = 1) uniform sampler2D screen;
layout(set = 0, binding = 2) uniform sampler2D aside;
layout(set = 0, binding = 3) uniform sampler2D soft;             // the picture with its sides, small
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
// The sides of a menu page: strip is how much of the width each of them has, shape width : height. The further from the page, the softer and darker.
vec3 side_of_page() {
    float away = max(strip - at.x, at.x - 1.0 + strip) * shape; if (away <= 0.0) discard;           // in heights of the picture
    float wide = as * min(0.004 + away * 0.16, 0.05); vec3 sum = vec3(0.0); float all = 0.0;
    for (int y = -4; y <= 4; ++y) for (int x = -4; x <= 4; ++x) { float w = exp(-0.13 * float(x * x + y * y)); sum += texture(soft, at + vec2(x, y) * wide * 0.5 / vec2(shape, 1.0)).rgb * w; all += w; }
    return mix(average(), sum / all, as * smoothstep(0.0, 0.07, away)) * mix(1.0, 0.45, as * smoothstep(0.0, 0.45, away));
}
vec3 small() {                                                  // one pixel of "soft", with some of its neighbours: no grid shows when it is made large again; each look takes in four pixels
    vec2 size = area.zw / vec2(192.0, 64.0) * 2.5, from = area.xy + at * area.zw - size * 0.5; ivec2 n = clamp(ivec2(ceil(size * 0.5)), ivec2(1), ivec2(40)); vec3 sum = vec3(0.0);
    for (int y = 0; y < n.y; ++y) for (int x = 0; x < n.x; ++x) sum += around(from + size * (vec2(x, y) + 0.5) / vec2(n));
    return sum / float(n.x * n.y);
}
void main() {
    if (kind == 5) { result = vec4(side_of_page(), 1.0); return; }
    if (kind == 6) { result = vec4(small(), 1.0); return; }
    if (kind == 0) { result = vec4(average(), 1.0); return; }
    if (kind == 4) { result = vec4(smoothed(area.xy + at * area.zw), 1.0); return; }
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
