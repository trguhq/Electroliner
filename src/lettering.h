// Stroke lettering for car sides: each character is a few polylines on a half-unit grid (two
// letters a point, a to m), drawn as thin flat strips standing just proud of the side.
#pragma once
#include "gfx.h"
static inline const char* glyph(char c, double& w) {
    w = 4;
    switch (c) {
        case 'A': return "aaaiemiiia agig";
        case 'C': return "ikgmcmakaccagaic";
        case 'D': return "aaamgmikicgaaa";
        case 'E': return "imamaaia aggg";
        case 'G': return "ikgmcmakaccagaicigeg";
        case 'H': return "aaam iaim agig";
        case 'I': w = 0; return "aaam";
        case 'K': return "aaam agim agia";
        case 'L': return "amaaia";
        case 'M': return "aaamegimia";
        case 'N': return "aaamiaim";
        case 'O': case '0': return "cagaicikgmcmakacca";
        case 'P': return "aaamgmikiiggag";
        case 'R': return "aaamgmikiiggag egia";
        case 'S': return "ikgmcmakaicgggieicgacaac";
        case 'T': return "amim emea";
        case 'U': return "amaccagaicim";
        case 'W': return "amcaeggaim";
        case 'B': return "aaamgmikiiggag ggieicgaaa";
        case 'F': return "imamaa agfg";
        case 'J': return "imicgacaac";
        case 'Q': return "cagaicikgmcmakacca fdia";
        case 'V': return "ameaim";
        case 'X': return "aaim amia";
        case 'Y': return "amegim egea";
        case 'Z': return "amimaaia";
        case '.': w = 0; return "aaab";
        case ',': w = 0.5; return "bcaa";
        case '\'': w = 0; return "amak";
        case '-': w = 2.5; return "agfg";
        case '/': w = 3; return "aagm";
        case '(': w = 1; return "cmakacca";
        case ')': w = 1; return "amckccaa";
        case ':': w = 0; return "agah acad";
        case '&': return "iacickemgkgiaeaccaeaie";
        case '1': w = 2; return "ckemea";
        case '2': return "akcmgmikiiaaia";
        case '3': return "akcmgmikiiggeg ggieicgacaac";
        case '4': return "gagmaeie";
        case '5': return "imamagggieicgacaac";
        case '6': return "ikgmcmakaccagaicieggag";
        case '7': return "amimca";
        case '8': return "cgaiakcmgmikiiggcgaeaccagaiciegg";
        case '9': return "accagaicikgmcmakaicgig";
    }
    w = 3; return "";
}
// a line of lettering on the car's side (sd +1 right, -1 left), centred on zc, reading the right way from outside
static inline void lettering(MeshBuilder& mb, int sd, double x, const char* text, double zc, double y0, double height, double gap, double th, Col c) {
    double u = height / 6, W = -gap * u, w;
    for (const char* p = text; *p; p++) { glyph(*p, w); W += (w + gap) * u; }
    double pen = -W / 2;
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, w);
        bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu = pen + (g[0] - 'a') / 2.0 * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto P = [&](double a, double b) { return V3{x, y0 + b, zc - sd * a}; };
                    V3 A = P(pu - eu - hu, pv - ev - hv), B = P(gu + eu - hu, gv + ev - hv), C = P(gu + eu + hu, gv + ev + hv), D = P(pu - eu + hu, pv - ev + hv);
                    if (sd > 0) mb.quad(A, B, C, D, c); else mb.quad(D, C, B, A, c);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * u;
    }
}
