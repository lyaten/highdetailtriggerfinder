#include <Geode/Geode.hpp>
#include <Geode/modify/ShareLevelSettingsLayer.hpp>
#include <Geode/modify/ShareLevelLayer.hpp>
#include <Geode/modify/UploadPopup.hpp>
#include <Geode/modify/GameLevelManager.hpp>
#include <Geode/ui/TextInput.hpp>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <string>

using namespace geode::prelude;

namespace {
    enum class InputType {
        Stars,
        OriginalID,
        Length
    };

    GJGameLevel* activeShareLevel = nullptr;

    int shareOriginalLength = 0;
    bool shareUploadSucceeded = false;
    bool uploadPopupOpened = false;

    bool isModEnabled() {
        return Mod::get()->getSettingValue<bool>("moreleveloptions");
    }

    void resetShareTracking() {
        activeShareLevel = nullptr;
        shareOriginalLength = 0;
        shareUploadSucceeded = false;
        uploadPopupOpened = false;
    }

    void revertShareLength() {
        if (activeShareLevel)
            activeShareLevel->m_levelLength = shareOriginalLength;

        resetShareTracking();
    }

    void finishShareFlow(GJGameLevel* level) {
        if (!level || activeShareLevel != level)
            return;

        if (uploadPopupOpened)
            return;

        if (!shareUploadSucceeded)
            revertShareLength();
        else
            resetShareTracking();
    }

    bool parseInteger(
        const std::string& text,
        int minimum,
        int maximum,
        int& result
    ) {
        if (text.empty())
            return false;

        errno = 0;
        char* end = nullptr;
        long long value = std::strtoll(text.c_str(), &end, 10);

        if (errno == ERANGE || end == text.c_str() || *end != '\0' ||
            value < minimum || value > maximum)
            return false;

        result = static_cast<int>(value);
        return true;
    }

    void applyValue(GJGameLevel* level, InputType type, int value) {
        switch (type) {
            case InputType::Stars:
                level->m_starsRequested = value;
                break;

            case InputType::OriginalID:
                level->setOriginalLevel(value);
                break;

            case InputType::Length:
                level->m_levelLength = value;
                break;
        }
    }

    void hideBottomNotices(CCNode* node, float screenHeight) {
        if (!node)
            return;

        if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
            auto worldPosition = label->convertToWorldSpace({0.f, 0.f});

            if (worldPosition.y < screenHeight * 0.32f)
                label->setVisible(false);
        }

        for (CCNode* child : node->getChildrenExt())
            hideBottomNotices(child, screenHeight);
    }
}

// Detect when the upload popup is opened.
class $modify(CustomUploadPopup, UploadPopup) {
    bool init(GJGameLevel* level) {
        if (isModEnabled() && level && level == activeShareLevel)
            uploadPopupOpened = true;

        return UploadPopup::init(level);
    }
};

// Track the sharing session and restore the length if upload is canceled.
class $modify(CustomShareLevelLayer, ShareLevelLayer) {
    bool init(GJGameLevel* level) {
        if (!ShareLevelLayer::init(level))
            return false;

        if (isModEnabled()) {
            activeShareLevel = level;
            shareOriginalLength = level->m_levelLength;
            shareUploadSucceeded = false;
            uploadPopupOpened = false;
        }

        return true;
    }

    void onClose(CCObject* sender) {
        if (isModEnabled())
            finishShareFlow(m_level);

        ShareLevelLayer::onClose(sender);
    }

    void keyBackClicked() {
        if (isModEnabled())
            finishShareFlow(m_level);

        ShareLevelLayer::keyBackClicked();
    }
};

// Keep the changed length only after a successful server response.
class $modify(CustomGameLevelManager, GameLevelManager) {
    void onUploadLevelCompleted(std::string response, std::string tag) {
        if (isModEnabled() && activeShareLevel && uploadPopupOpened) {
            if (response != "-1") {
                shareUploadSucceeded = true;
                resetShareTracking();
            }
            else {
                revertShareLength();
            }
        }

        GameLevelManager::onUploadLevelCompleted(response, tag);
    }
};

class $modify(CustomVersionStars, ShareLevelSettingsLayer) {
    struct Fields {
        TextInput* starsInput = nullptr;
        TextInput* originalIDInput = nullptr;
        TextInput* lengthInput = nullptr;

        CCMenuItemToggler* twoPlayerToggle = nullptr;

        int originalLength = 0;
        bool originalTwoPlayerMode = false;
    };

    void addNumberInput(
        const std::string& label,
        int currentValue,
        float x,
        float y,
        float width,
        size_t maxCharacters,
        InputType type
    ) {
        auto input = TextInput::create(width, "", "bigFont.fnt");
        if (!input)
            return;

        input->setCommonFilter(CommonFilter::Uint);
        input->setNumericMode(true);
        input->setMaxCharCount(maxCharacters);
        input->setAlignment(Label::Alignment::Center);
        input->setFontScale(0.72f);
        input->setString(std::to_string(currentValue));
        input->setScale(0.7f);

        auto level = m_level;

        input->setCallback([level, type](std::string const& text) {
            if (!isModEnabled() || !level || text.empty())
                return;

            int value = 0;
            int minimum = 0;
            int maximum = INT_MAX;

            switch (type) {
                case InputType::Stars:
                    minimum = 1;
                    maximum = 128;
                    break;

                case InputType::OriginalID:
                    minimum = 0;
                    maximum = INT_MAX;
                    break;

                case InputType::Length:
                    minimum = 0;
                    maximum = 5;
                    break;
            }

            if (parseInteger(text, minimum, maximum, value))
                applyValue(level, type, value);
        });

        input->setPosition({x, y});
        m_mainLayer->addChild(input, 100);

        auto fields = m_fields.self();

        switch (type) {
            case InputType::Stars:
                fields->starsInput = input;
                break;

            case InputType::OriginalID:
                fields->originalIDInput = input;
                break;

            case InputType::Length:
                fields->lengthInput = input;
                break;
        }

        auto caption = CCLabelBMFont::create(label.c_str(), "bigFont.fnt");

        if (caption) {
            caption->setScale(0.25f);
            caption->setAnchorPoint({0.5f, 0.5f});
            caption->setPosition({x, y + 13.f});
            m_mainLayer->addChild(caption, 101);
        }
    }

    void onToggleTwoPlayer(CCObject*) {
        if (!isModEnabled() || !m_level)
            return;

        m_level->m_twoPlayerMode = !m_level->m_twoPlayerMode;
    }

    void onDeleteValues(CCObject*) {
        if (!isModEnabled() || !m_level)
            return;

        auto fields = m_fields.self();

        m_level->m_starsRequested = 0;
        m_level->setOriginalLevel(0);
        m_level->m_levelLength = fields->originalLength;

        // Restore the level's original 2-player setting.
        m_level->m_twoPlayerMode = fields->originalTwoPlayerMode;

        if (fields->starsInput)
            fields->starsInput->setString("0");

        if (fields->originalIDInput)
            fields->originalIDInput->setString("0");

        if (fields->lengthInput)
            fields->lengthInput->setString(
                std::to_string(fields->originalLength)
            );

        if (fields->twoPlayerToggle)
            fields->twoPlayerToggle->toggle(
                fields->originalTwoPlayerMode
            );
    }

    bool init(GJGameLevel* level, ShareLevelLayer* shareLayer) {
        if (!ShareLevelSettingsLayer::init(level, shareLayer))
            return false;

        if (!isModEnabled())
            return true;

        auto fields = m_fields.self();

        fields->originalLength = level->m_levelLength;
        fields->originalTwoPlayerMode = level->m_twoPlayerMode;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        float centerX = winSize.width / 2.f;
        float centerY = winSize.height / 2.f - 5.f;

        // Standard-sized 2-Player Mode checkbox.
        auto twoPlayerToggle =
            CCMenuItemToggler::createWithStandardSprites(
                this,
                menu_selector(CustomVersionStars::onToggleTwoPlayer),
                0.7f
            );

        if (twoPlayerToggle) {
            twoPlayerToggle->toggle(level->m_twoPlayerMode);

            twoPlayerToggle->setPosition(
                m_buttonMenu->convertToNodeSpace({
                    centerX - 140.f,
                    centerY + 10.f
                })
            );

            m_buttonMenu->addChild(twoPlayerToggle);
            fields->twoPlayerToggle = twoPlayerToggle;
        }

        // Match the vanilla checkbox label style.
        auto twoPlayerLabel =
            CCLabelBMFont::create("2-Player Mode", "bigFont.fnt");

        if (twoPlayerLabel) {
            twoPlayerLabel->setScale(0.4f);
            twoPlayerLabel->setAnchorPoint({0.f, 0.5f});
            twoPlayerLabel->setPosition({
                centerX - 120.f,
                centerY + 10.f
            });

            m_mainLayer->addChild(twoPlayerLabel, 101);
        }

        // Length Type now sits beside the 2-Player Mode option.
        addNumberInput(
            "Length Type",
            level->m_levelLength,
            centerX + 100.f,
            centerY + 5.f,
            70.f,
            1,
            InputType::Length
        );

        // Existing inputs remain on the row below.
        addNumberInput(
            "Request Stars",
            level->m_starsRequested,
            centerX - 65.f,
            centerY - 35.f,
            70.f,
            3,
            InputType::Stars
        );

        addNumberInput(
            "Original Level ID",
            static_cast<int>(level->m_originalLevel),
            centerX + 65.f,
            centerY - 35.f,
            106.f,
            10,
            InputType::OriginalID
        );

        // Restore the Delete button to its previous position.
        auto trashSprite =
            CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png");

        if (trashSprite) {
            auto deleteButton = CCMenuItemSpriteExtra::create(
                trashSprite,
                this,
                menu_selector(CustomVersionStars::onDeleteValues)
            );

            if (deleteButton) {
                auto menu = CCMenu::create();
                menu->setPosition({0.f, 0.f});

                deleteButton->setPosition({
                    centerX + 150.f,
                    centerY - 77.f
                });

                menu->addChild(deleteButton);
                m_mainLayer->addChild(menu, 200);
            }
        }

        hideBottomNotices(m_mainLayer, winSize.height);

        return true;
    }
};
