#include <Geode/Geode.hpp>
#include <Geode/modify/RetryLevelLayer.hpp>
#include <algorithm>
#include <cfloat>

using namespace geode::prelude;

class $modify(EditorRetryLevelLayer, RetryLevelLayer) {

    void customSetup() {
        RetryLevelLayer::customSetup();

        if (!Mod::get()->getSettingValue<bool>("show-editor-button"))
            return;

        auto playLayer = PlayLayer::get();
        if (!playLayer || !playLayer->m_level)
            return;

        auto level = playLayer->m_level;

        if (level->m_levelType != GJLevelType::Editor)
            return;

        if (!m_mainMenu)
            return;

        auto children = m_mainMenu->getChildren();

        if (!children || children->count() < 2)
            return;

        float minX = FLT_MAX;
        float maxX = -FLT_MAX;
        float totalY = 0.f;
        float targetWidth = 0.f;
        float targetHeight = 0.f;
        int count = 0;

        for (unsigned int i = 0; i < children->count(); i++) {
            auto child = static_cast<CCNode*>(children->objectAtIndex(i));
            if (!child)
                continue;

            auto size = child->getContentSize();

            float width = size.width * child->getScaleX();
            float height = size.height * child->getScaleY();

            if (width <= 0.f || height <= 0.f)
                continue;

            auto pos = child->getPosition();

            minX = std::min(minX, pos.x);
            maxX = std::max(maxX, pos.x);
            totalY += pos.y;

            targetWidth += width;
            targetHeight += height;
            count++;
        }

        if (count == 0)
            return;

        targetWidth /= count;
        targetHeight /= count;

        auto sprite = CCSprite::createWithSpriteFrameName(
            "GJ_editBtn_001.png"
        );

        if (!sprite)
            return;

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(EditorRetryLevelLayer::onEditFromDeath)
        );

        if (!button)
            return;

        auto buttonSize = button->getContentSize();

        if (buttonSize.width <= 0.f || buttonSize.height <= 0.f)
            return;

        button->setScaleX(targetWidth / buttonSize.width);
        button->setScaleY(targetHeight / buttonSize.height);

        button->setPosition(
            (minX + maxX) / 2.f,
            totalY / count
        );

        m_mainMenu->addChild(button);
    }

    void onEditFromDeath(CCObject*) {
        auto playLayer = PlayLayer::get();

        if (!playLayer || !playLayer->m_level)
            return;

        auto level = playLayer->m_level;

        if (level->m_levelType != GJLevelType::Editor)
            return;

        // Stop gameplay activity before entering the editor.
        playLayer->stopAllActions();
        playLayer->unscheduleAllSelectors();
        playLayer->removeAllObjects();

        // Create the editor scene directly.
        auto scene = LevelEditorLayer::scene(level, false);

        if (!scene)
            return;

        // Transition into the editor.
        auto transition = CCTransitionFade::create(0.4f, scene);

        if (!transition)
            return;

        CCDirector::sharedDirector()->replaceScene(transition);
    }
};
