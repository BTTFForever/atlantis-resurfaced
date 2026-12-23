#version 450
// Alpha says how much of the picture behind stays, so solid, half, additive and quarter drawing share one pipeline.
layout(set = 0, binding = 0) uniform usampler2D store;          // the game's textures and palettes, 1024 x 512, 16 bit
layout(location = 0) in vec3 colour;
layout(location = 1) in vec2 uv;
layout(location = 2) flat in uint tex;                          // texture page | palette << 16
layout(location = 3) flat in uint flags;                        // see Flag and Filter in reader.h
layout(location = 4) in vec4 fog;
layout(location = 5) flat in uint limits;                       // the texels that belong to this texture: smoothing stays inside
layout(location = 6) flat in uint slide;                        // a scrolling texture on its way: see Vertex in reader.h
layout(location = 0) out vec4 result;
vec2 place;                                                     // uv, slid
vec3 rgb(uint t) { return vec3(t & 31u, t >> 5 & 31u, t >> 10 & 31u) / 31.0; }
uint texel(ivec2 t) {                                           // 15-bit colour, top bit: see-through; 0: nothing there
    ivec2 page = ivec2((tex & 15u) * 64u, (tex >> 4 & 1u) * 256u); uint depth = tex >> 7 & 3u;
    if (depth >= 2u) return texelFetch(store, ivec2(page.x + t.x & 1023, page.y + t.y), 0).r;
    int per = depth == 0u ? 2 : 1;                              // 4 or 2 texels in each 16 bits
    uint w = texelFetch(store, ivec2(page.x + (t.x >> per) & 1023, page.y + t.y), 0).r;
    uint i = depth == 0u ? w >> ((t.x & 3) * 4) & 15u : w >> ((t.x & 1) * 8) & 255u;
    return texelFetch(store, ivec2(int((tex >> 16 & 63u) * 16u + i) & 1023, int(tex >> 22 & 511u)), 0).r;
}
struct Texture { vec3 c; float cover, clear; };                 // colour times cover; how much of it is there; how much is see-through
void add(inout Texture s, ivec2 t, float weight) {
    if (slide != 0u) { int top = int(slide & 255u), high = int(slide >> 8 & 511u); t.y = top + int(uint(t.y - top + 4 * high) % uint(high)); t.x = clamp(t.x, int(limits & 255u), int(limits >> 16 & 255u)); }
    else t = clamp(t, ivec2(limits & 255u, limits >> 8 & 255u), ivec2(limits >> 16 & 255u, limits >> 24));
    uint v = texel(t);
    if (v != 0u) { s.c += rgb(v) * weight; s.cover += weight; if ((v & 0x8000u) != 0u) s.clear += weight; }
}
void four(inout Texture s, vec2 at, vec2 sharp, float weight) { // the four texels around a point; sharp: 1 plain smoothing, more: only at their edges
    vec2 p = at - 0.5, f = clamp((fract(p) - 0.5) * sharp + 0.5, 0.0, 1.0); ivec2 t = ivec2(floor(p));
    add(s, t, (1.0 - f.x) * (1.0 - f.y) * weight); add(s, t + ivec2(1, 0), f.x * (1.0 - f.y) * weight); add(s, t + ivec2(0, 1), (1.0 - f.x) * f.y * weight); add(s, t + ivec2(1, 1), f.x * f.y * weight);
}
Texture look(uint how, vec2 dx, vec2 dy) {
    Texture s = Texture(vec3(0.0), 0.0, 0.0);
    if (how == 0u) add(s, ivec2(floor(place + 1.0 / 512.0)) & 255, 1.0);
    else if (how == 1u) four(s, place, vec2(1.0), 1.0);
    else if (how == 2u) four(s, place, 1.0 / clamp(abs(dx) + abs(dy), vec2(1.0 / 64.0), vec2(1.0)), 1.0);
    else if (how == 7u) { for (int i = 0; i < 4; ++i) four(s, place + vec2(i & 1, i >> 1) - 0.5, vec2(1.0), 0.25); }     // two texels wide: the speckles drawn into smoke and fire even out
    else {                                                      // 2 to 16 looks along the longer side of the pixel's shape in the texture
        bool x = dot(dx, dx) > dot(dy, dy); vec2 along = x ? dx : dy, across = x ? dy : dx;
        int n = int(clamp(ceil(length(along)), 1.0, float(2 << (how - 3u)))), m = length(across) > 1.0 ? 2 : 1;
        for (int j = 0; j < m; ++j) for (int i = 0; i < n; ++i) four(s, place + along * ((float(i) + 0.5) / float(n) - 0.5) + across * ((float(j) + 0.5) / float(m) - 0.5), vec2(1.0), 1.0 / float(n * m));
    }
    return s;
}
void main() {
    place = uv + vec2(0.0, float(int(slide) >> 17) / 64.0);
    vec2 dx = dFdx(uv), dy = dFdy(uv); vec3 c = colour; bool see_through = (flags & 4u) != 0u; float cover = 1.0;
    if ((flags & 1u) != 0u) {
        Texture s = look(flags >> 8 & 15u, dx, dy);
        if (s.cover < 0.002) discard;
        see_through = see_through && s.clear >= 0.5 * s.cover;
        if (see_through) { c = s.c; cover = s.cover; } else { if (s.cover < 0.5) discard; c = s.c / s.cover; }
        if ((flags & 2u) == 0u) c = min(c * colour * (255.0 / 128.0), 1.0);
        if ((flags & 32u) != 0u && see_through) discard;        // subtractive textures are drawn in two goes: the solid part,
        if ((flags & 64u) != 0u && !see_through) discard;       // then the part that darkens
        if ((flags & 32u) != 0u) see_through = false;
    }
    c = mix(c, fog.rgb * cover, clamp(fog.a, 0.0, 1.0));
    if ((flags & 16384u) != 0u) { result = vec4(vec3(1.0 - clamp(log(1.0 / gl_FragCoord.w / 100.0) / log(80.0), 0.0, 1.0)), 0.0); return; }      // 100 units away or nearer: white; 8000: black
    uint mode = flags >> 3 & 3u;
    result = !see_through ? vec4(c, 0.0) : mode == 0u ? vec4(c * 0.5, 1.0 - 0.5 * cover) : mode == 3u ? vec4(c * 0.25, 1.0) : vec4(c, 1.0);
}
