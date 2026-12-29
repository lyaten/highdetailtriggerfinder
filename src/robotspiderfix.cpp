
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayerObject.hpp>

using namespace geode::prelude;

namespace {
    bool isAnimationFixEnabled() {
        return Mod::get()->getSettingValue<bool>(
            "robot-spider-animation-fix"
        );
    }
}

class $modify(DashAnimationFix, PlayerObject) {

    // Prevent native movement logic from replacing fall_loop
    // with robot/spider walking or standing animations.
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

    // Preserve the dash animation after robot speed changes.
    void updateRobotAnimationSpeed() {
        PlayerObject::updateRobotAnimationSpeed();

        if (isAnimationFixEnabled() && m_isDashing && m_isRobot) {
            updateDashArt();
        }
    }

    // Preserve the dash animation after size changes.
    void togglePlayerScale(bool enable, bool noEffects) {
        PlayerObject::togglePlayerScale(enable, noEffects);

        if (isAnimationFixEnabled() && m_isDashing && m_isRobot) {
            updateDashArt();
        }
    }

    void updatePlayerScale() {
        PlayerObject::updatePlayerScale();

        if (isAnimationFixEnabled() && m_isDashing && m_isRobot) {
            updateDashArt();
        }
    }
};
