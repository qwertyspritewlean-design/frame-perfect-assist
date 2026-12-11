// Frame Perfect Assist
// Forgives clicks that are a few frames early or late:
//   - early clicks are buffered and fire as soon as they would work
//   - late clicks still activate the orb you just left
//   - late jumps off an edge still work for a few frames (coyote time)

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <array>
#include <unordered_set>

using namespace geode::prelude;

namespace {
    constexpr int JUMP_BUTTON = 1;

    bool settingOn(char const* key) {
        return Mod::get()->getSettingValue<bool>(key);
    }

    // Assist window in seconds. Intensity N = N frames at 60 FPS.
    double windowSeconds() {
        if (!settingOn("enabled")) return 0.0;
        auto frames = Mod::get()->getSettingValue<int64_t>("intensity");
        return static_cast<double>(std::clamp<int64_t>(frames, 0, 10)) / 60.0;
    }

    // Game modes that can only jump while on the ground.
    bool needsGround(PlayerObject* p) {
        return !(p->m_isShip || p->m_isBird || p->m_isDart || p->m_isSwing);
    }

    // True when the player is falling (moving away from the "ceiling").
    bool isFalling(PlayerObject* p) {
        return p->m_isUpsideDown ? p->m_yVelocity >= 0.0 : p->m_yVelocity <= 0.0;
    }

    struct AssistState {
        RingObject* lastRing = nullptr;     // last orb the player overlapped
        double lastRingTime = -1e9;         // when they last overlapped it
        double lastGroundTime = -1e9;       // when they were last on the ground
        double pendingPressTime = -1e9;     // when a buffered early click happened
        bool pending = false;               // is there a buffered early click?
        bool held = false;                  // is the jump button physically held?
        bool jumpedSinceGround = false;     // already used the coyote jump?
        std::unordered_set<RingObject*> usedRings;

        void reset() { *this = AssistState(); }
    };
}

class $modify(FPAssistLayer, GJBaseGameLayer) {
    struct Fields {
        double time = 0.0;
        std::array<AssistState, 2> state;
        bool injecting = false;
    };

    // Only run in real levels, not the editor.
    bool assistActive() {
        auto pl = PlayLayer::get();
        return pl && static_cast<GJBaseGameLayer*>(pl) == this;
    }

    PlayerObject* playerAt(int i) {
        return i == 0 ? m_player1 : m_player2;
    }

    bool playerActive(int i) {
        auto p = playerAt(i);
        if (!p || p->m_isDead) return false;
        if (i == 1 && !p->isVisible()) return false; // player 2 only exists in dual mode
        return true;
    }

    bool affectsPlayer(int i, bool isPlayer1) {
        bool twoPlayer = m_levelSettings && m_levelSettings->m_twoPlayerMode;
        if (!twoPlayer) return true;
        return (i == 0) == isPlayer1;
    }

    bool touchingAnyRing(int i) {
        auto arr = playerAt(i)->m_touchingRings;
        return arr && arr->count() > 0;
    }

    RingObject* firstUnusedTouchingRing(int i) {
        auto arr = playerAt(i)->m_touchingRings;
        if (!arr) return nullptr;
        auto& used = m_fields->state[i].usedRings;
        for (auto ring : CCArrayExt<RingObject*>(arr)) {
            if (ring && !used.contains(ring)) return ring;
        }
        return nullptr;
    }

    void markTouchingUsed(int i) {
        auto arr = playerAt(i)->m_touchingRings;
        if (!arr) return;
        auto& used = m_fields->state[i].usedRings;
        for (auto ring : CCArrayExt<RingObject*>(arr)) {
            if (ring) used.insert(ring);
        }
    }

    // Send a fresh click to the game (release + press, and release again if
    // the player has already let go of the button).
    void sendTap(int i, bool stillHeld) {
        bool isPlayer1 = (i == 0);
        m_fields->injecting = true;
        GJBaseGameLayer::handleButton(false, JUMP_BUTTON, isPlayer1);
        GJBaseGameLayer::handleButton(true, JUMP_BUTTON, isPlayer1);
        if (!stillHeld) GJBaseGameLayer::handleButton(false, JUMP_BUTTON, isPlayer1);
        m_fields->injecting = false;
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto f = m_fields.self();
        if (f->injecting || button != JUMP_BUTTON || !assistActive()) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        if (!down) {
            for (int i = 0; i < 2; i++) {
                if (affectsPlayer(i, isPlayer1)) f->state[i].held = false;
            }
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        double win = windowSeconds();
        std::array<RingObject*, 2> lateRing{};
        std::array<bool, 2> coyote{};

        for (int i = 0; i < 2; i++) {
            if (!playerActive(i) || !affectsPlayer(i, isPlayer1)) continue;
            auto p = playerAt(i);
            auto& s = f->state[i];
            s.held = true;

            // Normal, on-time orb click.
            if (touchingAnyRing(i)) {
                markTouchingUsed(i);
                s.pending = false;
                continue;
            }

            // Normal, on-time ground jump.
            if (p->m_isOnGround) {
                s.jumpedSinceGround = true;
                s.pending = false;
                continue;
            }

            if (win <= 0.0) continue;

            // Late orb click: activate the orb we just passed.
            if (settingOn("late-orbs") && s.lastRing && !s.usedRings.contains(s.lastRing)
                && f->time - s.lastRingTime <= win) {
                lateRing[i] = s.lastRing;
                s.usedRings.insert(s.lastRing);
                s.pending = false;
                continue;
            }

            // Late jump off an edge (coyote time).
            double sinceGround = f->time - s.lastGroundTime;
            if (settingOn("coyote-jump") && needsGround(p) && !s.jumpedSinceGround
                && sinceGround > 0.0 && sinceGround <= win && isFalling(p)) {
                coyote[i] = true;
                s.jumpedSinceGround = true;
                s.pending = false;
                continue;
            }

            // Early click: remember it and fire it when it would work.
            if (settingOn("early-buffer")) {
                s.pending = true;
                s.pendingPressTime = f->time;
            }
        }

        for (int i = 0; i < 2; i++) {
            if (coyote[i]) playerAt(i)->m_isOnGround = true;
        }

        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        for (int i = 0; i < 2; i++) {
            if (lateRing[i]) playerAt(i)->ringJump(lateRing[i], true);
        }
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);
        if (!assistActive()) return;

        auto f = m_fields.self();
        f->time += dt;
        double win = windowSeconds();

        for (int i = 0; i < 2; i++) {
            if (!playerActive(i)) continue;
            auto p = playerAt(i);
            auto& s = f->state[i];

            if (p->m_isOnGround) {
                s.lastGroundTime = f->time;
                s.jumpedSinceGround = false;
            }

            if (auto arr = p->m_touchingRings; arr && arr->count() > 0) {
                s.lastRing = static_cast<RingObject*>(arr->lastObject());
                s.lastRingTime = f->time;
            }

            if (!s.pending) continue;

            if (win <= 0.0 || f->time - s.pendingPressTime > win) {
                s.pending = false;
                continue;
            }

            // Buffered click reaches an orb: fire it now.
            if (firstUnusedTouchingRing(i)) {
                markTouchingUsed(i);
                s.pending = false;
                sendTap(i, s.held);
                continue;
            }

            // Buffered click and we just landed. If the button is still held
            // the game jumps by itself, so only tap when it was released.
            if (needsGround(p) && p->m_isOnGround) {
                s.pending = false;
                if (!s.held) {
                    s.jumpedSinceGround = true;
                    sendTap(i, false);
                }
            }
        }
    }
};

class $modify(FPAssistPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        auto base = static_cast<FPAssistLayer*>(static_cast<GJBaseGameLayer*>(this));
        auto f = base->m_fields.self();
        f->time = 0.0;
        f->injecting = false;
        for (auto& s : f->state) s.reset();
    }
};
