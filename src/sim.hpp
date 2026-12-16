#pragma once
// Simulador propio del cubo + planificador por busqueda en profundidad.
// Todo en segundos y unidades de nivel. Solo lectura sobre los objetos del juego.

#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace geode::prelude;

namespace bot {

enum class Kind : uint8_t {
    Solid, Hazard,
    YellowOrb, PinkOrb, RedOrb, BlueOrb, GreenOrb,
    YellowPad, PinkPad, RedPad, BluePad,
    GravUp, GravDown,
    Stop // portal a un modo que el simulador no entiende
};

struct Col { float l, b, r, t; Kind kind; };

inline bool isOrb(Kind k) { return k >= Kind::YellowOrb && k <= Kind::GreenOrb; }
inline bool isPad(Kind k) { return k >= Kind::YellowPad && k <= Kind::BluePad; }

struct Level {
    std::vector<Col> cols; // ordenado por l
    float maxW = 30.f;
    float endX = 0.f;

    void finalize() {
        std::sort(cols.begin(), cols.end(), [](Col const& a, Col const& b) { return a.l < b.l; });
        maxW = 30.f;
        endX = 0.f;
        for (auto const& c : cols) {
            maxW = std::max(maxW, std::min(c.r - c.l, 600.f));
            endX = std::max(endX, c.r);
        }
    }
};

inline bool classify(GameObjectType t, Kind& k) {
    switch (t) {
        case GameObjectType::Solid: k = Kind::Solid; return true;
        case GameObjectType::Hazard:
        case GameObjectType::AnimatedHazard: k = Kind::Hazard; return true;
        case GameObjectType::YellowJumpRing: k = Kind::YellowOrb; return true;
        case GameObjectType::PinkJumpRing: k = Kind::PinkOrb; return true;
        case GameObjectType::RedJumpRing: k = Kind::RedOrb; return true;
        case GameObjectType::GravityRing: k = Kind::BlueOrb; return true;
        case GameObjectType::GreenRing: k = Kind::GreenOrb; return true;
        case GameObjectType::YellowJumpPad: k = Kind::YellowPad; return true;
        case GameObjectType::PinkJumpPad: k = Kind::PinkPad; return true;
        case GameObjectType::RedJumpPad: k = Kind::RedPad; return true;
        case GameObjectType::GravityPad: k = Kind::BluePad; return true;
        case GameObjectType::InverseGravityPortal: k = Kind::GravUp; return true;
        case GameObjectType::NormalGravityPortal: k = Kind::GravDown; return true;
        case GameObjectType::ShipPortal:
        case GameObjectType::BallPortal:
        case GameObjectType::UfoPortal:
        case GameObjectType::WavePortal:
        case GameObjectType::RobotPortal:
        case GameObjectType::SpiderPortal:
        case GameObjectType::SwingPortal:
        case GameObjectType::DualPortal:
        case GameObjectType::TeleportPortal:
        case GameObjectType::InverseMirrorPortal:
        case GameObjectType::NormalMirrorPortal:
        case GameObjectType::GravityTogglePortal: k = Kind::Stop; return true;
        default: return false;
    }
}

inline void buildLevel(Level& L, CCArray* objs) {
    L.cols.clear();
    if (!objs) { L.finalize(); return; }
    for (auto obj : CCArrayExt<GameObject*>(objs)) {
        if (!obj) continue;
        Kind k;
        if (!classify(obj->m_objectType, k)) continue;
        CCRect r = obj->getObjectRect();
        if (r.size.width <= 0.f || r.size.height <= 0.f) continue;
        L.cols.push_back({r.getMinX(), r.getMinY(), r.getMaxX(), r.getMaxY(), k});
    }
    L.finalize();
}

// ---------------------------------------------------------------------------

struct Params {
    float vx = 311.58f;     // u/s
    float half = 15.f;      // medio lado del cubo
    float hazHalf = 7.f;    // medio lado de la hitbox contra peligros
    float margin = 6.f;     // colchon extra alrededor de peligros
    float G = 3449.5f;      // gravedad u/s^2 (0.958199 * 60^2)
    float Jv = 670.8f;      // velocidad de salto u/s (11.18 * 60)
    float orbMul = 1.f;
    float padMul = 1.f;
    float floorB = 105.f;   // parte alta del suelo
    float ceilT = 1e9f;     // techo (si existe)
    float holdDur = 0.10f;  // cuanto tiempo se mantiene cada pulsacion
    float h = 1.f / 120.f;  // paso de simulacion
};

struct S {
    float x = 0, y = 0, vy = 0;
    int dir = 1; // +1 gravedad normal, -1 invertida
    bool onGround = false;
    bool holding = false, holdUsed = false;
    float holdT = 0;
    int lastOrb = -1, lastPad = -1;
};

enum class St { Alive, Dead, Stop };

inline bool ovl(float pl, float pb, float pr, float pt, Col const& c, float m = 0.f) {
    return pl < c.r + m && pr > c.l - m && pb < c.t + m && pt > c.b - m;
}

inline void applyOrb(S& s, Kind k, Params const& P) {
    switch (k) {
        case Kind::YellowOrb: s.vy = s.dir * P.Jv * P.orbMul; break;
        case Kind::PinkOrb: s.vy = s.dir * P.Jv * 0.65f * P.orbMul; break;
        case Kind::RedOrb: s.vy = s.dir * P.Jv * 1.38f * P.orbMul; break;
        case Kind::BlueOrb: s.dir = -s.dir; s.vy *= 0.5f; break;
        case Kind::GreenOrb: s.dir = -s.dir; s.vy = s.dir * P.Jv * 0.9f * P.orbMul; break;
        default: break;
    }
    s.onGround = false;
}

inline void applyPad(S& s, Kind k, Params const& P) {
    switch (k) {
        case Kind::YellowPad: s.vy = s.dir * P.Jv * 1.43f * P.padMul; break;
        case Kind::PinkPad: s.vy = s.dir * P.Jv * 0.93f * P.padMul; break;
        case Kind::RedPad: s.vy = s.dir * P.Jv * 1.8f * P.padMul; break;
        case Kind::BluePad: s.dir = -s.dir; s.vy = 0.f; break;
        default: break;
    }
    s.onGround = false;
}

inline St stepSim(S& s, Level const& L, Params const& P) {
    const float h = P.h;
    const float half = P.half;
    const float eps = 0.01f;

    if (s.holding) {
        s.holdT += h;
        if (s.holdT >= P.holdDur) s.holding = false;
    }
    if (s.holding && !s.holdUsed && s.onGround) {
        s.vy = s.dir * P.Jv;
        s.onGround = false;
        s.holdUsed = true;
    }

    s.x += P.vx * h;
    float ay = -s.dir * P.G;
    float prevY = s.y;
    s.y += s.vy * h + 0.5f * ay * h * h;
    s.vy += ay * h;
    s.onGround = false;

    if (s.y - half < P.floorB) {
        s.y = P.floorB + half;
        if (s.vy < 0) s.vy = 0;
        if (s.dir > 0) s.onGround = true;
    }
    if (s.y + half > P.ceilT) {
        s.y = P.ceilT - half;
        if (s.vy > 0) s.vy = 0;
        if (s.dir < 0) s.onGround = true;
    }

    if (s.x > L.endX + 100.f) return St::Stop;

    float xa = s.x - half - 1.f, xb = s.x + half + 1.f;
    auto it = std::lower_bound(L.cols.begin(), L.cols.end(), xa - L.maxW,
        [](Col const& c, float v) { return c.l < v; });

    for (; it != L.cols.end() && it->l <= xb; ++it) {
        Col const& c = *it;
        if (c.r < xa) continue;
        int idx = static_cast<int>(it - L.cols.begin());
        float pl = s.x - half + eps, pr = s.x + half - eps;
        float pb = s.y - half + eps, pt = s.y + half - eps;

        switch (c.kind) {
            case Kind::Solid: {
                if (!ovl(pl, pb, pr, pt, c)) break;
                if (prevY - half >= c.t - 1.f) {
                    s.y = c.t + half;
                    if (s.vy < 0) s.vy = 0;
                    if (s.dir > 0) s.onGround = true;
                } else if (prevY + half <= c.b + 1.f) {
                    s.y = c.b - half;
                    if (s.vy > 0) s.vy = 0;
                    if (s.dir < 0) s.onGround = true;
                } else {
                    float rise = c.t - (s.y - half);
                    float drop = (s.y + half) - c.b;
                    if (s.dir > 0 && rise > 0 && rise <= 4.f) {
                        s.y = c.t + half;
                        if (s.vy < 0) s.vy = 0;
                        s.onGround = true;
                    } else if (s.dir < 0 && drop > 0 && drop <= 4.f) {
                        s.y = c.b - half;
                        if (s.vy > 0) s.vy = 0;
                        s.onGround = true;
                    } else {
                        return St::Dead;
                    }
                }
                break;
            }
            case Kind::Hazard: {
                if (ovl(s.x - P.hazHalf, s.y - P.hazHalf, s.x + P.hazHalf, s.y + P.hazHalf, c, P.margin))
                    return St::Dead;
                break;
            }
            case Kind::GravUp:
                if (ovl(pl, pb, pr, pt, c) && s.dir > 0) { s.dir = -1; s.onGround = false; }
                break;
            case Kind::GravDown:
                if (ovl(pl, pb, pr, pt, c) && s.dir < 0) { s.dir = 1; s.onGround = false; }
                break;
            case Kind::Stop:
                if (s.x >= c.l) return St::Stop;
                break;
            default:
                if (isOrb(c.kind)) {
                    if (ovl(pl, pb, pr, pt, c) && idx != s.lastOrb && s.holding && !s.holdUsed) {
                        applyOrb(s, c.kind, P);
                        s.holdUsed = true;
                        s.lastOrb = idx;
                    }
                } else if (isPad(c.kind)) {
                    if (ovl(pl, pb, pr, pt, c) && idx != s.lastPad) {
                        applyPad(s, c.kind, P);
                        s.lastPad = idx;
                    }
                }
                break;
        }
    }

    float pl = s.x - half, pr = s.x + half, pb = s.y - half, pt = s.y + half;
    if (s.lastOrb >= 0 && !ovl(pl, pb, pr, pt, L.cols[s.lastOrb])) s.lastOrb = -1;
    if (s.lastPad >= 0 && !ovl(pl, pb, pr, pt, L.cols[s.lastPad])) s.lastPad = -1;
    return St::Alive;
}

inline bool canAct(S const& s, Level const& L, Params const& P) {
    if (s.holding) return false;
    if (s.onGround) return true;
    float xa = s.x - P.half;
    float xb = s.x + P.vx * P.holdDur + P.half + 20.f;
    auto it = std::lower_bound(L.cols.begin(), L.cols.end(), xa - L.maxW,
        [](Col const& c, float v) { return c.l < v; });
    for (; it != L.cols.end() && it->l <= xb; ++it) {
        if (!isOrb(it->kind) || it->r < xa) continue;
        if (static_cast<int>(it - L.cols.begin()) == s.lastOrb) continue;
        if (std::fabs((it->b + it->t) * 0.5f - s.y) < 90.f) return true;
    }
    return false;
}

inline void pressS(S& s) {
    s.holding = true;
    s.holdUsed = false;
    s.holdT = 0.f;
}

// ---------------------------------------------------------------------------

struct PathPt { float x, y; bool press; };

struct Plan {
    bool press = false;
    bool ok = false;
    int nodes = 0;
    std::vector<PathPt> path;
};

class Planner {
public:
    Level const* L = nullptr;
    Params P;
    int H = 144;
    int budget = 15000;
    bool record = true;

    Plan plan(S const& seed) {
        Plan out;
        int total = budget;
        resetRec();
        if (record) cur.push_back({seed.x, seed.y, false});

        if (!canAct(seed, *L, P)) {
            int a = run(seed, 0, -1);
            out.press = false;
            out.ok = a >= H;
            out.path = a >= H ? bestOk : bestFail;
        } else {
            int a = run(seed, 0, 0);
            if (a >= H) {
                out.press = false;
                out.ok = true;
                out.path = bestOk;
            } else {
                auto failA = bestFail;
                resetRec();
                if (record) cur.push_back({seed.x, seed.y, false});
                int b = run(seed, 0, 1);
                if (b >= H) {
                    out.press = true;
                    out.ok = true;
                    out.path = bestOk;
                } else if (b > a) {
                    out.press = true;
                    out.ok = false;
                    out.path = bestFail;
                } else {
                    out.press = false;
                    out.ok = false;
                    out.path = failA;
                }
            }
        }
        out.nodes = total - budget;
        return out;
    }

private:
    std::vector<PathPt> cur, bestOk, bestFail;
    bool foundOk = false;
    int bestFailSteps = -1;

    void resetRec() {
        cur.clear();
        bestOk.clear();
        bestFail.clear();
        foundOk = false;
        bestFailSteps = -1;
    }

    void onSuccess() {
        if (!record || foundOk) return;
        foundOk = true;
        bestOk = cur;
    }

    void onFail(int step) {
        if (!record || step <= bestFailSteps) return;
        bestFailSteps = step;
        bestFail = cur;
    }

    int run(S s, int step, int forced) {
        size_t mark = cur.size();
        int result = step;
        for (;;) {
            if (step >= H) { onSuccess(); result = H; break; }
            if (budget <= 0) { onFail(step); result = step; break; }

            if ((step & 1) == 0 && canAct(s, *L, P)) {
                if (forced == 1) {
                    pressS(s);
                    if (record) cur.push_back({s.x, s.y, true});
                    forced = -1;
                } else if (forced == 0) {
                    forced = -1;
                } else {
                    int a = run(s, step, 0);
                    if (a >= H) { result = a; break; }
                    int b = run(s, step, 1);
                    result = std::max(a, b);
                    break;
                }
            }

            --budget;
            St st = stepSim(s, *L, P);
            ++step;
            if (record && (step & 1) == 0) cur.push_back({s.x, s.y, false});
            if (st == St::Dead) { onFail(step); result = step; break; }
            if (st == St::Stop) { onSuccess(); result = H; break; }
        }
        if (record) cur.resize(mark);
        return result;
    }
};

} // namespace bot
