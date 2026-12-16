#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>

#include "bot.hpp"
#include "ui.hpp"

using namespace geode::prelude;

class $modify(BotBaseGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (bot::inLevel(this)) {
            if (!bot::g.injecting) {
                // Durante macro o auto jugador se ignoran tus toques en la partida.
                if (bot::g.mode == bot::Mode::Playing) return;
                if (bot::g.engaged) return;
            }
            if (bot::g.mode == bot::Mode::Recording) {
                bot::g.macro.push_back({m_gameState.m_currentProgress, button, down, isPlayer1});
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (bot::inLevel(this) && bot::g.mode == bot::Mode::Playing) {
            auto step = m_gameState.m_currentProgress;
            while (bot::g.idx < bot::g.macro.size() && bot::g.macro[bot::g.idx].frame <= step) {
                auto const& in = bot::g.macro[bot::g.idx++];
                bot::g.injecting = true;
                this->handleButton(in.down, in.button, in.p1);
                bot::g.injecting = false;
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};

class $modify(BotPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        bot::g.mode = bot::Mode::Idle;
        bot::g.engaged = false;
        bot::g.hasPlan = false;
        bot::g.haveLast = false;
        bot::g.floorLearned = false;
        bot::g.ceilLearned = false;
        bot::g.floorB = 105.f;
        bot::g.ceilT = 1e9f;
        bot::g.note.clear();
        bot::clearHold();
        bot::g.idx = 0;
        bot::g.macro.clear();
        bot::buildLevel(bot::g.level, m_objects);

        if (bot::cfg.autoLoad) bot::loadMacro(this);

        auto win = CCDirector::get()->getWinSize();
        auto label = CCLabelBMFont::create("", "bigFont.fnt");
        label->setAnchorPoint({0.f, 1.f});
        label->setScale(0.4f);
        label->setOpacity(170);
        label->setPosition({10.f, win.height - 10.f});
        this->addChild(label, 1000);
        bot::g.label = label;

        auto draw = CCDrawNode::create();
        m_objectLayer->addChild(draw, 2000);
        bot::g.draw = draw;

        bot::applySpeed(bot::cfg.speed);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        bot::g.idx = 0;
        bot::g.haveLast = false;
        bot::g.hasPlan = false;
        bot::clearHold();
        if (bot::g.mode == bot::Mode::Recording) bot::g.macro.clear();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        bot::autoplayTick(this, dt);
        bot::updateDraw();
        bot::updateLabel();
    }

    void levelComplete() {
        if (bot::g.mode == bot::Mode::Recording) {
            bot::saveMacro(this);
            bot::g.mode = bot::Mode::Idle;
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (bot::g.mode == bot::Mode::Recording) bot::saveMacro(this);
        bot::g.mode = bot::Mode::Idle;
        bot::g.engaged = false;
        bot::clearHold();
        bot::g.level.cols.clear();
        bot::g.label = nullptr;
        bot::g.draw = nullptr;
        bot::applySpeed(1.f);
        PlayLayer::onQuit();
    }
};

class $modify(BotPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto win = CCDirector::get()->getWinSize();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Auto", 0.8f), this, menu_selector(BotPauseLayer::onBotMenu)
        );
        btn->setPosition({60.f, win.height / 2.f});
        menu->addChild(btn);
        this->addChild(menu, 10);
    }

    void onBotMenu(CCObject*) { openAutoPopup(this); }
};

class $modify(BotMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Auto", 0.8f), this, menu_selector(BotMenuLayer::onBotMenu)
        );
        btn->setPosition({70.f, 50.f});
        menu->addChild(btn);
        this->addChild(menu, 100);
        return true;
    }

    void onBotMenu(CCObject*) { openAutoPopup(nullptr); }
};

// Atajos de PC: F6 grabar, F7 reproducir, F8 auto jugador, F9 parar.
class $modify(BotKeyboard, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if (down && !repeat) {
            auto pl = PlayLayer::get();
            if (pl && !pl->m_isPaused) {
                switch (key) {
                    case KEY_F6: bot::startRecording(pl); break;
                    case KEY_F7: bot::startPlayback(pl); break;
                    case KEY_F8:
                        bot::cfg.autoplay = !bot::cfg.autoplay;
                        bot::saveCfg();
                        bot::notify(bot::cfg.autoplay ? "Auto jugador: ON" : "Auto jugador: OFF", NotificationIcon::Info);
                        break;
                    case KEY_F9:
                        bot::stopAll(pl);
                        bot::notify("Bot detenido", NotificationIcon::Info);
                        break;
                    default: break;
                }
            }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};

$on_mod(Loaded) {
    bot::loadCfg();
}
