#include <Geode/Geode.hpp>
#include <Geode/modify/PlayerObject.hpp>

using namespace geode::prelude;

namespace {
    bool isAnimationFixEnabled() {
        return Mod::get()->getSettingValue<bool>(
            "robot-spider-animation-fix"
        );
    }

    void fixRobotFallingAnimation(PlayerObject* player) {
        if (!isAnimationFixEnabled())
            return;

        if (!player->m_isRobot || !player->m_robotSprite)
            return;

        if (player->m_isDashing)
            return;

        if (player->m_touchingGround)
            return;

        // Normal gravity: falling means negative Y velocity.
        // Upside-down gravity: falling means positive Y velocity.
        bool isFalling = player->m_isUpsideDown
            ? player->m_yVelocity > 0.f
            : player->m_yVelocity < 0.f;

        if (!isFalling)
            return;

        auto manager = player->m_robotSprite->m_animationManager;

        if (manager && manager->m_currentAnimation != "fall_loop") {
            player->m_robotSprite->runAnimation("fall_loop");
        }
    }
}

class $modify(RobotFallingPortalFix, PlayerObject) {

    // Preserve the existing dash animation fix.
    void updateMove(float dt) {
        if (!isAnimationFixEnabled() || !m_isDashing || !m_isPlatformer) {
            PlayerObject::updateMove(dt);
            return;
        }

        bool wasRobot = m_isRobot;
        bool wasSpider = m_isSpider;

        if (wasRobot)
            m_isRobot = false;

        if (wasSpider)
            m_isSpider = false;

        PlayerObject::updateMove(dt);

        m_isRobot = wasRobot;
        m_isSpider = wasSpider;
    }

    // Fix the animation after speed portals update robot animation speed.
    void updateRobotAnimationSpeed() {
        PlayerObject::updateRobotAnimationSpeed();

        if (!isAnimationFixEnabled())
            return;

        if (m_isDashing && m_isRobot) {
            updateDashArt();
            return;
        }

        fixRobotFallingAnimation(this);
    }

    // Fix the animation after size portals.
    void togglePlayerScale(bool enable, bool noEffects) {
        PlayerObject::togglePlayerScale(enable, noEffects);

        if (!isAnimationFixEnabled())
            return;

        if (m_isDashing && m_isRobot) {
            updateDashArt();
            return;
        }

        fixRobotFallingAnimation(this);
    }

    void updatePlayerScale() {
        PlayerObject::updatePlayerScale();

        if (!isAnimationFixEnabled())
            return;

        if (m_isDashing && m_isRobot) {
            updateDashArt();
            return;
        }

        fixRobotFallingAnimation(this);
    }
};
