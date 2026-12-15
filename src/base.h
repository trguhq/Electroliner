// Basic types, maths and containers. No standard library: the same sources build
// freestanding for wasm32 and hosted for native tools and tests.
#pragma once
typedef unsigned char u8;
typedef unsigned int u32;
typedef __SIZE_TYPE__ usize;

extern "C" {
void* memcpy(void*, const void*, usize) noexcept;
void* memset(void*, int, usize) noexcept;
void* el_alloc(usize);
void el_free(void*);
double m_sin(double);
double m_cos(double);
double m_tan(double);
double m_exp(double);
double m_log(double);
}
inline double m_sqrt(double x) { return __builtin_sqrt(x); }
inline double m_abs(double x) { return __builtin_fabs(x); }
inline double m_floor(double x) { return __builtin_floor(x); }
inline double m_pow(double a, double b) { return a <= 0 ? 0 : m_exp(b * m_log(a)); }
inline double m_min(double a, double b) { return a < b ? a : b; }
inline double m_max(double a, double b) { return a > b ? a : b; }
inline double m_clamp(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
const double PI = 3.14159265358979323846;

// World positions are double precision: the full route is 143 km long.
struct V3 { double x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double length(V3 a) { return m_sqrt(dot(a, a)); }
inline V3 normalize(V3 a) { double l = length(a); return l > 1e-12 ? a * (1.0 / l) : V3{0, 1, 0}; }
inline V3 mix(V3 a, V3 b, double t) { return a + (b - a) * t; }

struct Col { u8 r, g, b, a; };
inline Col rgb(double r, double g, double b, double a = 1) {
    return {(u8)(m_clamp(r, 0, 1) * 255 + 0.5), (u8)(m_clamp(g, 0, 1) * 255 + 0.5),
            (u8)(m_clamp(b, 0, 1) * 255 + 0.5), (u8)(m_clamp(a, 0, 1) * 255 + 0.5)};
}
// In opaque geometry alpha is a lamp's threshold: it glows once night (0..1) passes it, so alpha 0
// lights at dusk. Alpha 1/255 is kept for a lamp that burns day and night, as a train's do.
const u8 LAMP_ALWAYS = 1;
inline Col lamp_always(Col c) { c.a = LAMP_ALWAYS; return c; }
inline Col scale(Col c, double k) {
    return {(u8)m_clamp(c.r * k, 0, 255), (u8)m_clamp(c.g * k, 0, 255), (u8)m_clamp(c.b * k, 0, 255), c.a};
}

// Deterministic 0..1 noise from two integers.
inline double hash2(int a, int b) {
    u32 h = (u32)a * 374761393u + (u32)b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffffff) / 16777215.0;
}

// Growable array of plain data.
template <class T> struct Vec {
    T* d = nullptr;
    int n = 0, cap = 0;
    void reserve(int c) {
        if (c <= cap) return;
        T* nd = (T*)el_alloc(sizeof(T) * (usize)c);
        if (n) memcpy(nd, d, sizeof(T) * (usize)n);
        if (d) el_free(d);
        d = nd; cap = c;
    }
    void push(const T& v) { if (n == cap) reserve(cap ? cap * 2 : 64); d[n++] = v; }
    T& operator[](int i) { return d[i]; }
    const T& operator[](int i) const { return d[i]; }
    void release() { if (d) el_free(d); d = nullptr; n = cap = 0; }
};
