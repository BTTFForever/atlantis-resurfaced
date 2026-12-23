// The game's mathematics, bit for bit: square roots, angles, distances, fixed-point numbers, 3x3 matrices, random numbers.
// These take and return plain values, read their tables from game memory, and leave the PS1's vector unit (GTE) alone.
// The hooks in maths.cpp also leave that unit's registers as the original did.
// Units: 4096 = one full turn; 4096 = 1.0 in a matrix; positions count 1024 steps to one unit of distance.
#pragma once
#include "native.h"

namespace atl {
void add_math();                                        // family "math"

namespace math {
struct Vector { s32 x, y, z; };
struct Angles { s16 x, y, z; };                         // y is the pitch and z the heading, where the game uses them so
struct Matrix { s16 m[9]; };                            // rows first
struct Polar { s16 pitch, heading; };
inline u32 plus(u32 a, u32 b) { return a + b; }         // the PS1 wraps around instead of overflowing
inline s32 difference(s32 a, s32 b) { return s32(u32(a) - u32(b)); }
inline s32 times(s32 a, s32 b) { return s32(u32(a) * u32(b)); }
inline s32 magnitude(s32 a) { return a < 0 ? s32(0u - u32(a)) : a; }
inline Vector minus(Vector a, Vector b) { return {difference(a.x, b.x), difference(a.y, b.y), difference(a.z, b.z)}; }

// Game memory
Vector load_vector(u32 a);
void store_vector(u32 a, Vector v);
Angles load_angles(u32 a);
Matrix load_matrix(u32 a);
void store_matrix(u32 a, const Matrix& m);

// Fixed point. The symmetric ones round towards zero, the others down.
inline s32 multiply_16_16(s32 a, s32 b) { return s32(s64(a) * b >> 16); }
inline s32 multiply_20_12(s32 a, s32 b) { return s32(s64(a) * b >> 12); }
s32 multiply_16_16_symmetric(s32 a, s32 b);
s32 multiply_20_12_symmetric(s32 a, s32 b);
s32 square_root(s32 v);                                 // whole numbers
s32 square_root_12(s32 v);                              // 20.12
s32 square_root_16_16(s32 v);
s32 lerp_1024(s32 a, s32 b, s32 weight);
s32 step_towards(s32 value, s32 target, s32 step);
u32 blend_colours(u32 a, u32 b, s32 amount);            // amount 0 to 255

// Angles
s32 sine(s32 angle);
s32 cosine(s32 angle);
s32 angle_of(s32 x, s32 y);                             // 0 along y, a quarter turn along x
s32 heading_between(Vector from, Vector to);
Angles look_at(Vector from, Vector to);
Polar angles_to(Vector from, Vector to, Angles now);    // the turn still needed
void rotate_2d(s32 angle, s32 x, s32 y, s32& out_x, s32& out_y);
Vector rotate_by_pitch_yaw(Angles a, Vector v);

// Lengths, in whole units
s32 length(Vector v);
s32 length_flat(Vector v);
s32 distance(Vector a, Vector b);                       // 100000 when too far to measure
s32 distance_flat(Vector a, Vector b);
s32 largest_axis(Vector a, Vector b);                   // not scaled down
s32 approximate_length(s32 x, s32 y, s32 z);            // any scale; 65536 when an axis is over 32767
Vector normalise(Vector v);                             // divides by the length: a unit vector is 1024 long
Vector normalise_16_16(Vector v);

// Matrices
Matrix multiply(const Matrix& a, const Matrix& b);
Matrix transpose(const Matrix& m);
Vector transform(const Matrix& m, Angles v);            // a short vector
Vector transform(const Matrix& m, Vector v);            // a long one, in two halves
Matrix rotation_xyz(Angles a);                          // RotMatrix
Matrix rotation_xyz_fast(Angles a);                     // RotMatrix_gte: rounds differently
Matrix rotation_zxy(Angles a);
Matrix rotation_yzx(Angles a);
Matrix rotation_game(s32 x, s32 y, s32 z);              // the game's own order and rounding
bool invert(const s16* m, s16* out, s32 smallest);      // false if the determinant is not above smallest
void scale(Matrix& m, s16 x, s16 y, s16 z);             // one factor for each row; saturates

// Random numbers; their state is in game memory
extern const u32 gameplay, visual;                      // the two generators
u32 random(u32 generator);                              // 0 to 65535
u32 gameplay_random();                                  // the frame number while the demo plays
s32 below(u32 number, s32 limit);                       // brings it below the limit
void seed();
}
}
