#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <string>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <cstdlib>

using namespace geode::prelude;

// ------------------------------------------------------------
// Editor preview key forwarding
// ------------------------------------------------------------

class $modify(TriggerFinderEditorUI, EditorUI) {
    static inline bool s_allowPassThrough = false;

    static void onModify(auto& self) {
        // Match the key interception priority used by CustomKeybinds.
        (void)self.setHookPriority("EditorUI::keyDown", Priority::Replace);
    }

    void sendPreviewKey(enumKeyCodes key) {
        s_allowPassThrough = true;
        this->keyDown(key, 0.0);
    }

    void keyDown(enumKeyCodes key, double timestamp) {
        if (key == KEY_Escape) {
            EditorUI::keyDown(key, timestamp);
        }
        else if (s_allowPassThrough) {
            s_allowPassThrough = false;
            EditorUI::keyDown(key, timestamp);
        }
    }
};

// ------------------------------------------------------------
// Trigger finder
// ------------------------------------------------------------

namespace {
    enum class ScanMode {
        HighDetail,
        EmptyGroups
    };

    struct GroupInfo {
        int objectCount = 0;
        bool allHighDetail = true;
    };

    struct ObjectInfo {
        GameObject* object = nullptr;
        int objectID = 0;
        int targetGroup = 0;
        int centerGroup = 0;
        bool highDetail = false;
        bool pulseTargetsGroup = false;
        std::vector<int> groups;
    };

    const std::vector<int> SUPPORTED_TRIGGERS = {
        901,  // Move
        1007, // Alpha
        1049, // Toggle
        1346, // Rotate
        1585, // Animate
        1595, // Touch
        1006  // Pulse
    };

    bool isSupportedTrigger(int id) {
        for (int trigger : SUPPORTED_TRIGGERS) {
            if (trigger == id)
                return true;
        }
        return false;
    }

    bool parseInt(const std::string& value, int& result) {
        if (value.empty())
            return false;

        char* end = nullptr;
        long parsed = std::strtol(value.c_str(), &end, 10);

        if (end == value.c_str() || *end != '\0')
            return false;

        result = static_cast<int>(parsed);
        return true;
    }

    std::unordered_map<int, std::string> parseObjectProperties(
        const std::string& saveString
    ) {
        std::unordered_map<int, std::string> properties;
        std::stringstream stream(saveString);
        std::string key;
        std::string value;

        while (std::getline(stream, key, ',')) {
            if (!std::getline(stream, value, ','))
                break;

            int propertyID = 0;

            if (parseInt(key, propertyID))
                properties[propertyID] = value;
        }

        return properties;
    }

    int getIntProperty(
        const std::unordered_map<int, std::string>& properties,
        int propertyID
    ) {
        auto it = properties.find(propertyID);

        if (it == properties.end())
            return 0;

        int result = 0;

        if (!parseInt(it->second, result))
            return 0;

        return result;
    }

    std::vector<int> parseGroupIDs(const std::string& value) {
        std::vector<int> result;
        std::stringstream stream(value);
        std::string part;

        while (std::getline(stream, part, '.')) {
            int groupID = 0;

            if (parseInt(part, groupID) && groupID > 0)
                result.push_back(groupID);
        }

        return result;
    }

    std::vector<int> getGroupIDs(
        const std::unordered_map<int, std::string>& properties
    ) {
        auto it = properties.find(57);

        if (it == properties.end())
            return {};

        return parseGroupIDs(it->second);
    }

    bool groupIsHighDetail(
        int groupID,
        const std::unordered_map<int, GroupInfo>& groups
    ) {
        auto it = groups.find(groupID);

        return it != groups.end() &&
               it->second.objectCount > 0 &&
               it->second.allHighDetail;
    }

    bool groupIsEmpty(
        int groupID,
        const std::unordered_map<int, GroupInfo>& groups
    ) {
        return groupID == 0 || groups.find(groupID) == groups.end();
    }

    void runScan(LevelEditorLayer* editor, ScanMode mode) {
        if (!editor || !editor->m_editorUI || !editor->m_objects) {
            log::warn("Trigger Finder: editor is not ready.");
            return;
        }

        std::vector<ObjectInfo> objects;
        std::unordered_map<int, GroupInfo> groups;

        // Serialize and parse every object only once.
        for (auto* object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!object)
                continue;

            ObjectInfo info;
            info.object = object;

            auto saveString = object->getSaveString(editor);
            auto properties = parseObjectProperties(saveString);

            info.objectID = getIntProperty(properties, 1);
            info.targetGroup = getIntProperty(properties, 51);
            info.centerGroup = getIntProperty(properties, 71);
            info.highDetail = getIntProperty(properties, 103) != 0;
            info.pulseTargetsGroup = getIntProperty(properties, 52) == 1;
            info.groups = getGroupIDs(properties);

            for (int groupID : info.groups) {
                auto& group = groups[groupID];
                group.objectCount++;

                if (!info.highDetail)
                    group.allHighDetail = false;
            }

            objects.push_back(std::move(info));
        }

        CCArray* selection = CCArray::create();

        int checkedTriggers = 0;
        int selectedTriggers = 0;

        for (const auto& info : objects) {
            if (!isSupportedTrigger(info.objectID))
                continue;

            // Ignore Pulse triggers targeting channels.
            if (info.objectID == 1006 && !info.pulseTargetsGroup)
                continue;

            checkedTriggers++;

            bool matches = false;

            if (mode == ScanMode::HighDetail) {
                // Already-HD triggers are not useful results.
                if (info.highDetail || info.targetGroup <= 0)
                    continue;

                matches = groupIsHighDetail(info.targetGroup, groups);

                // Rotate center group must also be HD if assigned.
                if (matches &&
                    info.objectID == 1346 &&
                    info.centerGroup > 0) {
                    matches = groupIsHighDetail(info.centerGroup, groups);
                }
            }
            else {
                // Group 0 is also considered empty.
                matches = groupIsEmpty(info.targetGroup, groups);

                // A nonzero Rotate center group must also be empty.
                if (matches &&
                    info.objectID == 1346 &&
                    info.centerGroup > 0) {
                    matches = groupIsEmpty(info.centerGroup, groups);
                }
            }

            if (matches) {
                selection->addObject(info.object);
                selectedTriggers++;
            }
        }

        // Replace current selection.
        editor->m_editorUI->deselectAll();

        if (selectedTriggers > 0) {
            editor->m_editorUI->selectObjects(selection, true);
        }

        // Refresh editor selection and object information.
        editor->m_editorUI->updateButtons();
        editor->m_editorUI->updateSpecialUIElements();

        if (mode == ScanMode::HighDetail) {
            log::info(
                "HD Trigger Finder: checked {}, selected {}.",
                checkedTriggers, selectedTriggers
            );
        }
        else {
            log::info(
                "Empty Group Finder: checked {}, selected {}.",
                checkedTriggers, selectedTriggers
            );
        }
    }
}

// ------------------------------------------------------------
// Pause menu buttons
// ------------------------------------------------------------

class $modify(TriggerFinderPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor))
            return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();

        // Left side, with enough room for the two-line labels.
        menu->setPosition({
            125.f,
            winSize.height * 0.5f
        });

        menu->setID("trigger-finder-menu");

        auto makeButton = [this](const char* label, SEL_MenuHandler callback) {
            auto sprite = ButtonSprite::create(
                label,
                "bigFont.fnt",
                "GJ_button_04.png",
                0.5f
            );

            return CCMenuItemSpriteExtra::create(
                sprite,
                this,
                callback
            );
        };

        auto hdButton = makeButton(
            "Find HD\nTriggers",
            menu_selector(TriggerFinderPauseLayer::onFindHD)
        );

        auto emptyButton = makeButton(
            "Empty\nGroups",
            menu_selector(TriggerFinderPauseLayer::onFindEmptyGroups)
        );

        auto lockButton = makeButton(
            "Lock\nPreview",
            menu_selector(TriggerFinderPauseLayer::onLockPreview)
        );

        auto unlockButton = makeButton(
            "Unlock\nPreview",
            menu_selector(TriggerFinderPauseLayer::onUnlockPreview)
        );

        hdButton->setPosition({0.f, 78.f});
        emptyButton->setPosition({0.f, 26.f});
        lockButton->setPosition({0.f, -26.f});
        unlockButton->setPosition({0.f, -78.f});

        menu->addChild(hdButton);
        menu->addChild(emptyButton);
        menu->addChild(lockButton);
        menu->addChild(unlockButton);

        this->addChild(menu, 100);

        return true;
    }

    void onFindHD(CCObject*) {
        runScan(m_editorLayer, ScanMode::HighDetail);
    }

    void onFindEmptyGroups(CCObject*) {
        runScan(m_editorLayer, ScanMode::EmptyGroups);
    }

    void onLockPreview(CCObject*) {
        if (!m_editorLayer || !m_editorLayer->m_editorUI)
            return;

        static_cast<TriggerFinderEditorUI*>(
            m_editorLayer->m_editorUI
        )->sendPreviewKey(KEY_F1);
    }

    void onUnlockPreview(CCObject*) {
        if (!m_editorLayer || !m_editorLayer->m_editorUI)
            return;

        static_cast<TriggerFinderEditorUI*>(
            m_editorLayer->m_editorUI
        )->sendPreviewKey(KEY_F2);
    }
};
