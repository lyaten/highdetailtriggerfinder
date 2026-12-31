#include <Geode/Geode.hpp>
#include <Geode/modify/EmoteSprite.hpp>
#include <Geode/modify/ShareCommentLayer.hpp>

using namespace geode::prelude;

class $modify(EmoteSprite) {
    static int maxEmotesComment() {
        int originalLimit = EmoteSprite::maxEmotesComment();

        if (Mod::get()->getSettingValue<bool>("increase-comment-emote-limit")) {
            return 100;
        }

        return originalLimit;
    }
};

class $modify(ShareCommentLayer) {
    void updateCharCountLabel() {
        // Keep the game's normal counter behavior.
        ShareCommentLayer::updateCharCountLabel();

        if (!Mod::get()->getSettingValue<bool>("increase-comment-emote-limit"))
            return;

        if (!m_allowEmotes || !m_charCountLabel)
            return;

        // Count only the first 5 emojis as single characters.
        int length = EmoteSprite::effectiveLength(m_descText, 5);

        int remaining = m_charLimit - length;

        m_charCountLabel->setString(
            CCString::createWithFormat("%i", remaining)->getCString()
        );
    }
};
