#include <Geode/Geode.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/modify/ShareCommentLayer.hpp>
#include <chrono>
#include <cstring>
#include <cmath>

using namespace geode::prelude;

namespace {
    constexpr int COOLDOWN_SECONDS = 15;

    using Clock = std::chrono::steady_clock;
    Clock::time_point cooldownEnd{};

    bool enabled() {
        return Mod::get()->getSettingValue<bool>(
            "comment-cooldown-ui"
        );
    }

    bool coolingDown() {
        return Clock::now() < cooldownEnd;
    }

    void startCooldown() {
        cooldownEnd = Clock::now() +
            std::chrono::seconds(COOLDOWN_SECONDS);
    }

    bool isCommentTimer(const char* key, float length) {
        if (!key || std::abs(length - 15.f) > 0.01f)
            return false;

        return std::strstr(key, "comment") ||
            std::strncmp(key, "c_", 2) == 0;
    }
}

// Bypass the vanilla cooldown so ShareCommentLayer can open.
class $modify(CommentCooldownGameLevelManager, GameLevelManager) {
    int getTimeLeft(const char* key, float length) {
        if (enabled() && isCommentTimer(key, length))
            return 0;

        return GameLevelManager::getTimeLeft(key, length);
    }
};

// Keep the actual submission blocked during our client-side cooldown.
class $modify(CommentCooldownShareCommentLayer, ShareCommentLayer) {
    void onShare(CCObject* sender) {
        if (enabled()) {
            if (coolingDown())
                return;

            startCooldown();
        }

        ShareCommentLayer::onShare(sender);
    }
};
