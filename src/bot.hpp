#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>

#include "sim.hpp"

using namespace geode::prelude;

namespace bot {

// ---------------------------------------------------------------------------
// Configuracion (se guarda sola)
// ---------------------------------------------------------------------------

struct Cfg {
    bool autoplay = false;
    bool showTraj = true;
    bool showStatus = true;
    bool autoLoad = true;
    float horizon = 1.2f;   // segundos que predice
    float margin = 6.f;     // colchon alrededor de peligros
    float gravMul = 1.f;
    float jumpMul = 1.f;
    float orbMul = 1.f;
    float padMul = 1.f;
    float hazHalf = 7.f;
    float budget = 15000.f; // pasos de simulacion por fotograma
    float speed = 1.f;
};

inline Cfg cfg;

inline void loadCfg() {
    auto m = Mod::get();
    auto f = [&](char const* k, float d) { return static_cast<float>(m->getSavedValue<double>(k, d)); };
    cfg.autoplay = m->getSavedValue<bool>("autoplay", false);
    cfg.showTraj = m->getSavedValue<bool>("showTraj", true);
    cfg.showStatus = m->getSavedValue<bool>("showStatus", true);
    cfg.autoLoad = m->getSavedValue<bool>("autoLoad", true);
    cfg.horizon = f("horizon", 1.2);
    cfg.margin = f("margin", 6.0);
    cfg.gravMul = f("gravMul", 1.0);
    cfg.jumpMul = f("jumpMul", 1.0);
    cfg.orbMul = f("orbMul", 1.0);
    cfg.padMul = f("padMul", 1.0);
    cfg.hazHalf = f("hazHalf", 7.0);
    cfg.budget = f("budget", 15000.0);
    cfg.speed = f("speed", 1.0);
}

inline void saveCfg() {
    auto m = Mod::get();
    m->setSavedValue<bool>("autoplay", cfg.autoplay);
    m->setSavedValue<bool>("showTraj", cfg.showTraj);
    m->setSavedValue<bool>("showStatus", cfg.showStatus);
    m->setSavedValue<bool>("autoLoad", cfg.autoLoad);
    m->setSavedValue<double>("horizon", cfg.horizon);
    m->setSavedValue<double>("margin", cfg.margin);
    m->setSavedValue<double>("gravMul", cfg.gravMul);
    m->setSavedValue<double>("jumpMul", cfg.jumpMul);
    m->setSavedValue<double>("orbMul", cfg.orbMul);
    m->setSavedValue<double>("padMul", cfg.padMul);
    m->setSavedValue<double>("hazHalf", cfg.hazHalf);
    m->setSavedValue<double>("budget", cfg.budget);
    m->setSavedValue<double>("speed", cfg.speed);
}

// ---------------------------------------------------------------------------
// Estado
// ---------------------------------------------------------------------------

struct Input { uint32_t frame; int button; bool down; bool p1; };
enum class Mode { Idle, Recording, Playing };

struct State {
    Mode mode = Mode::Idle;
    std::vector<Input> macro;
    size_t idx = 0;
    bool injecting = false;

    // auto jugador
    bool engaged = false;      // el bot esta controlando (modo soportado)
    bool holding = false;
    bool holdUsed = false;
    float holdT = 0.f;
    bool haveLast = false;
    float lastX = 0, lastY = 0;
    bool lastGround = false;
    bool floorLearned = false, ceilLearned = false;
    float floorB = 105.f, ceilT = 1e9f;
    Level level;
    Plan plan;
    bool hasPlan = false;
    std::string note;

    CCLabelBMFont* label = nullptr;
    CCDrawNode* draw = nullptr;
};

inline State g;

inline bool inLevel(GJBaseGameLayer* layer) {
    auto pl = PlayLayer::get();
    return pl && static_cast<GJBaseGameLayer*>(pl) == layer;
}

inline void notify(std::string const& text, NotificationIcon icon = NotificationIcon::Success) {
    Notification::create(text, icon, 1.5f)->show();
}

inline void applySpeed(float speed) {
    CCDirector::get()->getScheduler()->setTimeScale(speed);
}

// ---------------------------------------------------------------------------
// Macros
// ---------------------------------------------------------------------------

inline std::string levelKey(GJGameLevel* lvl) {
    auto id = lvl->m_levelID.value();
    if (id > 0) return std::to_string(id);
    std::string name = lvl->m_levelName;
    for (auto& c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    }
    return "local_" + name;
}

inline std::filesystem::path macroPath(GJGameLevel* lvl) {
    std::filesystem::path dir = std::filesystem::path(Mod::get()->getSaveDir().string()) / "macros";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir / (levelKey(lvl) + ".macro");
}

inline void saveMacro(PlayLayer* pl) {
    if (g.macro.empty()) return;
    std::ofstream out(macroPath(pl->m_level));
    if (!out) { notify("No se pudo guardar la macro", NotificationIcon::Error); return; }
    for (auto const& i : g.macro) {
        out << i.frame << ' ' << i.button << ' ' << (i.down ? 1 : 0) << ' ' << (i.p1 ? 1 : 0) << '\n';
    }
    notify("Macro guardada (" + std::to_string(g.macro.size()) + " inputs)");
}

inline bool loadMacro(PlayLayer* pl) {
    std::ifstream in(macroPath(pl->m_level));
    if (!in) return false;
    std::vector<Input> loaded;
    uint32_t frame;
    int button, down, p1;
    while (in >> frame >> button >> down >> p1) loaded.push_back({frame, button, down != 0, p1 != 0});
    if (loaded.empty()) return false;
    g.macro = std::move(loaded);
    return true;
}

// ---------------------------------------------------------------------------
// Control de pulsaciones del bot
// ---------------------------------------------------------------------------

inline void clearHold() {
    g.holding = false;
    g.holdUsed = false;
    g.holdT = 0.f;
}

inline void sendButton(GJBaseGameLayer* layer, bool down) {
    g.injecting = true;
    layer->handleButton(down, 1, true);
    g.injecting = false;
}

inline void releaseHeld(GJBaseGameLayer* layer) {
    if (g.holding) sendButton(layer, false);
    clearHold();
}

inline void pressBot(GJBaseGameLayer* layer) {
    sendButton(layer, true);
    g.holding = true;
    g.holdUsed = false;
    g.holdT = 0.f;
}

inline void stopAll(PlayLayer* pl) {
    if (g.mode == Mode::Recording) saveMacro(pl);
    g.mode = Mode::Idle;
    releaseHeld(pl);
}

inline void startRecording(PlayLayer* pl) {
    stopAll(pl);
    if (pl->m_isPracticeMode) notify("Graba en modo normal: el modo practica rompe la macro", NotificationIcon::Warning);
    g.macro.clear();
    g.mode = Mode::Recording;
    notify("Grabando...", NotificationIcon::Info);
    pl->resetLevel();
}

inline void startPlayback(PlayLayer* pl) {
    stopAll(pl);
    if (g.macro.empty() && !loadMacro(pl)) {
        notify("No hay macro para este nivel", NotificationIcon::Error);
        return;
    }
    g.mode = Mode::Playing;
    g.idx = 0;
    notify("Reproduciendo macro", NotificationIcon::Info);
    pl->resetLevel();
}

// ---------------------------------------------------------------------------
// Auto jugador
// ---------------------------------------------------------------------------

inline bool unsupportedMode(PlayLayer* pl, PlayerObject* p) {
    return p->m_isShip || p->m_isBall || p->m_isBird || p->m_isDart || p->m_isRobot ||
           p->m_isSpider || p->m_isSwing || pl->m_gameState.m_isDualMode;
}

inline void updateDraw() {
    if (!g.draw) return;
    g.draw->clear();
    if (!cfg.autoplay || !cfg.showTraj || !g.hasPlan) return;
    auto const& path = g.plan.path;
    ccColor4F col = g.plan.ok ? ccColor4F{0.2f, 1.f, 0.3f, 0.9f} : ccColor4F{1.f, 0.25f, 0.2f, 0.9f};
    for (size_t i = 1; i < path.size(); ++i) {
        g.draw->drawSegment({path[i - 1].x, path[i - 1].y}, {path[i].x, path[i].y}, 1.4f, col);
    }
    for (auto const& pt : path) {
        if (pt.press) g.draw->drawDot({pt.x, pt.y}, 4.f, ccColor4F{1.f, 0.9f, 0.1f, 1.f});
    }
}

inline void autoplayTick(PlayLayer* pl, float dt) {
    g.engaged = false;
    auto p = pl->m_player1;
    if (!p || p->m_isDead || dt < 1e-4f || dt > 0.1f) {
        g.haveLast = false;
        return;
    }

    float x = p->getPositionX(), y = p->getPositionY();
    bool wasGround = g.lastGround;
    bool had = g.haveLast;
    float lx = g.lastX, ly = g.lastY;
    g.lastX = x; g.lastY = y; g.lastGround = p->m_isOnGround; g.haveLast = true;

    if (g.holding) {
        g.holdT += dt;
        if (!g.holdUsed && wasGround && !p->m_isOnGround) g.holdUsed = true;
        if (g.holdT >= 0.10f) releaseHeld(pl);
    }

    if (!cfg.autoplay || g.mode == Mode::Playing) { g.hasPlan = false; return; }
    if (unsupportedMode(pl, p)) {
        releaseHeld(pl);
        g.hasPlan = false;
        g.note = "modo no soportado";
        return;
    }
    g.engaged = true;

    const float half = p->m_vehicleSize < 1.f ? 9.f : 15.f;
    bool up = p->m_isUpsideDown;

    if (p->m_isOnGround) {
        if (!up) {
            g.floorB = g.floorLearned ? std::min(g.floorB, y - half) : (y - half);
            g.floorLearned = true;
        } else {
            g.ceilT = g.ceilLearned ? std::max(g.ceilT, y + half) : (y + half);
            g.ceilLearned = true;
        }
    }

    if (!had) return;

    Planner pln;
    pln.L = &g.level;
    pln.record = cfg.showTraj;
    pln.budget = static_cast<int>(cfg.budget);
    pln.P.half = half;
    pln.P.hazHalf = cfg.hazHalf;
    pln.P.margin = cfg.margin;
    pln.P.G = 3449.5f * cfg.gravMul;
    pln.P.Jv = 670.8f * cfg.jumpMul;
    pln.P.orbMul = cfg.orbMul;
    pln.P.padMul = cfg.padMul;
    pln.P.floorB = g.floorB;
    pln.P.ceilT = g.ceilLearned ? g.ceilT : 1e9f;
    float mvx = (x - lx) / dt;
    pln.P.vx = (mvx > 100.f && mvx < 1500.f) ? mvx : 311.58f * (p->m_playerSpeed / 0.9f);
    pln.H = std::max(20, static_cast<int>(cfg.horizon / pln.P.h));

    S s;
    s.x = x; s.y = y;
    s.dir = up ? -1 : 1;
    s.onGround = p->m_isOnGround;
    float vyMean = (y - ly) / dt;
    s.vy = s.onGround ? 0.f : vyMean - s.dir * pln.P.G * dt * 0.5f;
    s.holding = g.holding;
    s.holdT = g.holdT;
    s.holdUsed = g.holdUsed;

    g.plan = pln.plan(s);
    g.hasPlan = true;
    g.note = g.plan.ok ? "ruta ok" : "sin ruta segura";

    if (g.plan.press && !g.holding) pressBot(pl);
}

inline void updateLabel() {
    if (!g.label) return;
    std::string text;
    if (cfg.showStatus) {
        if (g.mode == Mode::Recording) text = "REC " + std::to_string(g.macro.size());
        else if (g.mode == Mode::Playing) text = "PLAY " + std::to_string(g.idx) + "/" + std::to_string(g.macro.size());
        else if (cfg.autoplay) text = "AUTO: " + (g.note.empty() ? std::string("...") : g.note);
    }
    g.label->setString(text.c_str());
}

} // namespace bot
