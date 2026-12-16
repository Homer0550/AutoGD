#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include "bot.hpp"
#include "ui.hpp"

using namespace geode::prelude;

namespace {

struct Row {
    char const* name;
    float* v;
    float step, mn, mx;
    int dec;
};

class AutoPopup : public geode::Popup {
protected:
    Ref<PauseLayer> m_pause;
    std::vector<std::vector<CCNode*>> m_pages;
    std::vector<CCMenuItemSpriteExtra*> m_tabs;
    std::vector<Row> m_rows;
    std::vector<CCLabelBMFont*> m_vals;
    int m_page = 0;

    CCLabelBMFont* addLabel(int page, std::string const& text, float x, float y, float scale, char const* font = "bigFont.fnt") {
        auto l = CCLabelBMFont::create(text.c_str(), font);
        l->setScale(scale);
        m_mainLayer->addChildAtPosition(l, Anchor::BottomLeft, ccp(x, y));
        m_pages[page].push_back(l);
        return l;
    }

    CCMenuItemSpriteExtra* addBtn(int page, CCNode* spr, SEL_MenuHandler sel, float x, float y, int tag) {
        auto b = CCMenuItemSpriteExtra::create(spr, this, sel);
        b->setTag(tag);
        m_buttonMenu->addChildAtPosition(b, Anchor::BottomLeft, ccp(x, y));
        if (page >= 0) m_pages[page].push_back(b);
        return b;
    }

    void addToggle(int page, std::string const& text, bool value, int tag, float x, float y) {
        auto t = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(AutoPopup::onToggle), 0.7f);
        t->setTag(tag);
        t->toggle(value);
        m_buttonMenu->addChildAtPosition(t, Anchor::BottomLeft, ccp(x, y));
        m_pages[page].push_back(t);
        auto l = addLabel(page, text, x + 24.f, y, 0.4f);
        l->setAnchorPoint({0.f, 0.5f});
    }

    void addRow(int page, Row row, float y) {
        int id = static_cast<int>(m_rows.size());
        m_rows.push_back(row);
        auto name = addLabel(page, row.name, 20.f, y, 0.4f);
        name->setAnchorPoint({0.f, 0.5f});
        addBtn(page, ButtonSprite::create("-", 0.6f), menu_selector(AutoPopup::onStep), 280.f, y, id * 2);
        auto val = addLabel(page, "", 340.f, y, 0.45f);
        m_vals.push_back(val);
        addBtn(page, ButtonSprite::create("+", 0.6f), menu_selector(AutoPopup::onStep), 400.f, y, id * 2 + 1);
        refreshRow(id);
    }

    void refreshRow(int id) {
        auto const& r = m_rows[id];
        m_vals[id]->setString(fmt::format("{:.{}f}", *r.v, r.dec).c_str());
    }

    bool init(PauseLayer* pause) {
        if (!Popup::init(440.f, 280.f)) return false;
        m_pause = pause;
        this->setTitle("AutoPlay Bot");
        m_pages.resize(4);

        // Pestanas
        char const* names[4] = {"Auto", "Macro", "Calibrar", "Info"};
        for (int i = 0; i < 4; ++i) {
            auto b = addBtn(-1, ButtonSprite::create(names[i], 0.55f), menu_selector(AutoPopup::onTab), 70.f + i * 100.f, 232.f, i);
            m_tabs.push_back(b);
        }

        // Pagina 0: Auto jugador
        addToggle(0, "Auto jugador (juega por ti)", bot::cfg.autoplay, 0, 30.f, 190.f);
        addToggle(0, "Mostrar trayectoria prevista", bot::cfg.showTraj, 1, 30.f, 158.f);
        addToggle(0, "Mostrar estado en pantalla", bot::cfg.showStatus, 2, 30.f, 126.f);
        addRow(0, {"Horizonte (s)", &bot::cfg.horizon, 0.1f, 0.4f, 2.5f, 1}, 88.f);
        addRow(0, {"Margen de peligros", &bot::cfg.margin, 1.f, 0.f, 20.f, 0}, 58.f);
        addLabel(0, "Activalo y entra a un nivel. Solo cubo.", 20.f, 24.f, 0.35f, "chatFont.fnt")->setAnchorPoint({0.f, 0.5f});

        // Pagina 1: Macro
        if (m_pause) {
            addBtn(1, ButtonSprite::create("Grabar", 0.8f), menu_selector(AutoPopup::onMacro), 110.f, 160.f, 0);
            addBtn(1, ButtonSprite::create("Reproducir", 0.8f), menu_selector(AutoPopup::onMacro), 260.f, 160.f, 1);
            addBtn(1, ButtonSprite::create("Parar", 0.8f), menu_selector(AutoPopup::onMacro), 380.f, 160.f, 2);
            addLabel(1, "Graba tu partida o la del auto jugador.\nSe guarda una macro por nivel.", 220.f, 100.f, 0.45f, "chatFont.fnt");
        } else {
            addLabel(1, "Abre esta ventana desde el menu de pausa\ndentro de un nivel para grabar o reproducir.", 220.f, 150.f, 0.5f, "chatFont.fnt");
        }
        addToggle(1, "Cargar macro al entrar al nivel", bot::cfg.autoLoad, 3, 30.f, 50.f);

        // Pagina 2: Calibrar
        addRow(2, {"Gravedad (x)", &bot::cfg.gravMul, 0.02f, 0.5f, 1.5f, 2}, 196.f);
        addRow(2, {"Salto (x)", &bot::cfg.jumpMul, 0.02f, 0.5f, 1.5f, 2}, 168.f);
        addRow(2, {"Orbes (x)", &bot::cfg.orbMul, 0.05f, 0.5f, 1.5f, 2}, 140.f);
        addRow(2, {"Pads (x)", &bot::cfg.padMul, 0.05f, 0.5f, 1.5f, 2}, 112.f);
        addRow(2, {"Hitbox vs peligros", &bot::cfg.hazHalf, 0.5f, 3.f, 15.f, 1}, 84.f);
        addRow(2, {"Presupuesto calculo", &bot::cfg.budget, 2500.f, 2500.f, 40000.f, 0}, 56.f);
        addRow(2, {"Velocidad del juego", &bot::cfg.speed, 0.1f, 0.1f, 2.f, 1}, 28.f);

        // Pagina 3: Info
        addLabel(3,
            "Predice ~1 s del futuro del cubo con su propia fisica\n"
            "(suelo, bloques, picos, orbes, pads, gravedad) y\n"
            "busca cuando pulsar para sobrevivir. Verde = ruta\n"
            "segura, rojo = no hay. Punto amarillo = pulsacion.\n\n"
            "Limites: solo cubo, sin rampas ni triggers.\n"
            "Si falla en orbes o pads, ajusta Calibrar.",
            220.f, 135.f, 0.42f, "chatFont.fnt");

        showPage(0);
        return true;
    }

    void showPage(int p) {
        m_page = p;
        for (size_t i = 0; i < m_pages.size(); ++i) {
            for (auto n : m_pages[i]) n->setVisible(static_cast<int>(i) == p);
        }
        for (size_t i = 0; i < m_tabs.size(); ++i) {
            m_tabs[i]->setScale(static_cast<int>(i) == p ? 1.0f : 0.8f);
        }
    }

    void onTab(CCObject* s) { showPage(static_cast<CCNode*>(s)->getTag()); }

    void onToggle(CCObject* s) {
        auto t = static_cast<CCMenuItemToggler*>(s);
        bool nv = !t->isToggled(); // el callback corre antes de cambiar el estado
        switch (t->getTag()) {
            case 0: bot::cfg.autoplay = nv; break;
            case 1: bot::cfg.showTraj = nv; break;
            case 2: bot::cfg.showStatus = nv; break;
            case 3: bot::cfg.autoLoad = nv; break;
            default: break;
        }
        bot::saveCfg();
    }

    void onStep(CCObject* s) {
        int tag = static_cast<CCNode*>(s)->getTag();
        int id = tag / 2;
        bool plus = (tag % 2) == 1;
        auto const& r = m_rows[id];
        float nv = *r.v + (plus ? r.step : -r.step);
        *r.v = std::min(r.mx, std::max(r.mn, nv));
        refreshRow(id);
        bot::saveCfg();
        if (r.v == &bot::cfg.speed && PlayLayer::get()) bot::applySpeed(bot::cfg.speed);
    }

    void onMacro(CCObject* s) {
        auto pl = PlayLayer::get();
        if (!pl || !m_pause) return;
        int tag = static_cast<CCNode*>(s)->getTag();
        auto pause = m_pause;
        this->onClose(nullptr);
        if (tag == 2) {
            bot::stopAll(pl);
            bot::notify("Bot detenido", NotificationIcon::Info);
            return;
        }
        pause->onResume(nullptr);
        if (tag == 0) bot::startRecording(pl);
        else bot::startPlayback(pl);
    }

public:
    static AutoPopup* create(PauseLayer* pause) {
        auto ret = new AutoPopup();
        if (ret->init(pause)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

} // namespace

void openAutoPopup(PauseLayer* pause) {
    if (auto p = AutoPopup::create(pause)) p->show();
}
