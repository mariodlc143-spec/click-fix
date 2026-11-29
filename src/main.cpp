#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <cmath>

using namespace geode::prelude;

namespace {
    constexpr int kJumpButton = 1;
    constexpr double kFrameTime = 1.0 / 60.0;

    struct Slot {
        bool armed = false;
        bool held = false;
        double pressTime = 0.0;
        bool onGround = false;
        bool upsideDown = false;
        bool ringJumped = false;
        double yVel = 0.0;
    };

    bool isGroundMode(PlayerObject* p) {
        return !p->m_isShip && !p->m_isBird && !p->m_isDart && !p->m_isSwing;
    }

    double windowSeconds() {
        return static_cast<double>(Mod::get()->getSettingValue<int64_t>("frames")) * kFrameTime;
    }
}

class $modify(ClickFixLayer, GJBaseGameLayer) {
public:
    struct Fields {
        Slot slots[2];
        double clock = 0.0;
        bool internal = false;
    };

    PlayerObject* cf_player(int i) {
        return i == 0 ? m_player1 : m_player2;
    }

    void cf_release(int i) {
        auto f = m_fields.self();
        f->slots[i].held = false;
        f->slots[i].armed = false;
        f->internal = true;
        GJBaseGameLayer::handleButton(false, kJumpButton, i == 0);
        f->internal = false;
    }

    void cf_reset() {
        auto f = m_fields.self();
        for (int i = 0; i < 2; i++) {
            if (f->slots[i].held) cf_release(i);
            f->slots[i] = Slot{};
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto f = m_fields.self();
        if (f->internal || button != kJumpButton || !Mod::get()->getSettingValue<bool>("enabled")) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        int i = isPlayer1 ? 0 : 1;
        auto& s = f->slots[i];
        auto p = cf_player(i);

        if (down) {
            if (s.held) cf_release(i);
            GJBaseGameLayer::handleButton(true, button, isPlayer1);
            s.armed = p && !p->m_isDead && isGroundMode(p) && !p->m_isOnGround;
            s.pressTime = f->clock;
            return;
        }

        if (s.armed && !s.held && p && !p->m_isDead && f->clock - s.pressTime < windowSeconds()) {
            s.held = true;
            return;
        }
        s.armed = false;
        GJBaseGameLayer::handleButton(false, button, isPlayer1);
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);
        auto f = m_fields.self();
        f->clock += dt;

        for (int i = 0; i < 2; i++) {
            auto& s = f->slots[i];
            auto p = cf_player(i);
            if (!p) continue;

            bool onGround = p->m_isOnGround;
            double yVel = p->m_yVelocity;
            bool acted =
                (p->m_ringJumpedSincePress && !s.ringJumped)
                || p->m_isUpsideDown != s.upsideDown
                || (s.onGround && !onGround)
                || (std::abs(yVel) > 2.0 && std::abs(yVel - s.yVel) > 3.0);

            if (acted) s.armed = false;

            if (s.held) {
                bool justLanded = onGround && !s.onGround;
                bool timeUp = f->clock - s.pressTime > windowSeconds();
                if (acted || p->m_isDead || (timeUp && !justLanded)) cf_release(i);
            }

            s.onGround = onGround;
            s.upsideDown = p->m_isUpsideDown;
            s.ringJumped = p->m_ringJumpedSincePress;
            s.yVel = yVel;
        }
    }
};

class $modify(ClickFixPlayLayer, PlayLayer) {
    void resetLevel() {
        static_cast<ClickFixLayer*>(static_cast<GJBaseGameLayer*>(this))->cf_reset();
        PlayLayer::resetLevel();
    }
};
