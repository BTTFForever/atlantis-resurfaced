#version 450
// Positions are in the console's screen units (512 x 512 holds both screen buffers; a wide picture has "side" more left and right, a high one "above" more above and below); "to_clip" turns them into the target's.
layout(push_constant) uniform Push { vec2 to_clip; vec2 nudge; float side, above; };
layout(location = 0) in vec3 pos;                              // times the distance, and the distance: textures stay straight
layout(location = 1) in vec4 colour;
layout(location = 2) in uvec2 uv;
layout(location = 3) in uint tex;
layout(location = 4) in uint flags;
layout(location = 5) in vec4 fog;
layout(location = 6) in float amount;                          // of fog: 0 none, 1 all
layout(location = 7) in uint limits;
layout(location = 8) in float depth;                           // for the depth buffer: 1 / distance, times the distance
layout(location = 9) in uint slide;
layout(location = 0) out vec3 o_colour;
layout(location = 1) out vec2 o_uv;
layout(location = 2) flat out uint o_tex;
layout(location = 3) flat out uint o_flags;
layout(location = 4) out vec4 o_fog;
layout(location = 5) flat out uint o_limits;
layout(location = 6) flat out uint o_slide;
void main() {
    gl_Position = vec4((pos.xy + (nudge + vec2(side, above)) * pos.z) * to_clip - pos.z, depth, pos.z);
    o_colour = colour.rgb; o_uv = vec2(uv); o_tex = tex; o_flags = flags; o_fog = vec4(fog.rgb, amount); o_limits = limits; o_slide = slide;
}
