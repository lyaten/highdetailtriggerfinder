
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

#include <string>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <cstdlib>

using namespace geode::prelude;

namespace {
    // ---------------------------------------------------------
    // Layer visibility
    // ---------------------------------------------------------

    bool s_hideOtherLayers = false;

    bool isOnCurrentLayer(GameObject* object, int currentLayer) {
        if (!object)
            return false;

        // "All" layer.
        if (currentLayer == -1)
            return true;

        // Primary editor layer.
        if (object->m_editorLayer == currentLayer)
            return true;

        // Secondary editor layer.
        if (object->m_editorLayer2 != 0 &&
            object->m_editorLayer2 == currentLayer) {
            return true;
        }

        return false;
    }

    // ---------------------------------------------------------
    // Trigger Finder
    // ---------------------------------------------------------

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
        901,
        1007,
        1049,
        1346,
        1585,
        1595,
        1006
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

            // Pulse triggers targeting channels are excluded.
            if (info.objectID == 1006 && !info.pulseTargetsGroup)
                continue;

            checkedTriggers++;

            bool matches = false;

            if (mode == ScanMode::HighDetail) {
                if (info.highDetail || info.targetGroup <= 0)
                    continue;

                matches = groupIsHighDetail(
                    info.targetGroup,
                    groups
                );

                if (matches &&
                    info.objectID == 1346 &&
                    info.centerGroup > 0) {
                    matches = groupIsHighDetail(
                        info.centerGroup,
                        groups
                    );
                }
            }
            else {
                matches = groupIsEmpty(
                    info.targetGroup,
                    groups
                );

                if (matches &&
                    info.objectID == 1346 &&
                    info.centerGroup > 0) {
                    matches = groupIsEmpty(
                        info.centerGroup,
                        groups
                    );
                }
            }

            if (matches) {
                selection->addObject(info.object);
                selectedTriggers++;
            }
        }

        editor->m_editorUI->deselectAll();

        if (selectedTriggers > 0) {
            editor->m_editorUI->selectObjects(selection, true);
        }

        editor->m_editorUI->updateButtons();
        editor->m_editorUI->updateSpecialUIElements();

        if (mode == ScanMode::HighDetail) {
            log::info(
                "HD Trigger Finder: checked {}, selected {}.",
                checkedTriggers,
                selectedTriggers
            );
        }
        else {
            log::info(
                "Empty Group Finder: checked {}, selected {}.",
                checkedTriggers,
                selectedTriggers
            );
        }
    }
}

// -------------------------------------------------------------
// LevelEditorLayer visibility hook
// -------------------------------------------------------------

class $modify(LayerVisibilityEditorLayer, LevelEditorLayer) {
    void updateVisibility(float dt) {
        // Always run the original game visibility logic first.
        LevelEditorLayer::updateVisibility(dt);

        if (!s_hideOtherLayers)
            return;

        int currentLayer = m_currentLayer;

        if (!m_objects)
            return;

        // Force objects on other layers completely invisible.
        // This is independent of Preview Mode and object opacity.
        for (auto* object : CCArrayExt<GameObject*>(m_objects)) {
            if (!object)
                continue;

            object->setVisible(
                isOnCurrentLayer(object, currentLayer)
            );
        }
    }
};

// -------------------------------------------------------------
// EditorUI checkbox
// -------------------------------------------------------------

class $modify(LayerVisibilityEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor))
            return false;

        s_hideOtherLayers = false;

        if (!m_currentLayerLabel)
            return true;

        auto offSprite = CCSprite::createWithSpriteFrameName(
            "GJ_checkOff_001.png"
        );

        auto onSprite = CCSprite::createWithSpriteFrameName(
            "GJ_checkOn_001.png"
        );

        if (!offSprite || !onSprite)
            return true;

        auto toggle = CCMenuItemToggler::create(
            offSprite,
            onSprite,
            this,
            menu_selector(LayerVisibilityEditorUI::onToggleHideLayers)
        );

        if (!toggle)
            return true;

        // Keep the checkbox compact.
        toggle->setScale(0.65f);

        auto menu = CCMenu::create();

        if (!menu)
            return true;

        menu->setPosition({0.f, 0.f});
        menu->setID("hide-other-layers-menu");

        // Position relative to the existing current-layer label.
        auto label = m_currentLayerLabel;

        CCPoint worldPosition =
            label->getParent()->convertToWorldSpace(
                label->getPosition()
            );

        CCPoint localPosition =
            this->convertToNodeSpace(worldPosition);

        // Place the checkbox just to the left of the layer label.
        float labelHalfWidth =
            label->getContentSize().width *
            label->getScaleX() * 0.5f;

        toggle->setPosition({
            localPosition.x - labelHalfWidth - 11.f,
            localPosition.y
        });

        menu->addChild(toggle);
        this->addChild(menu, 1000);

        return true;
    }

    void onToggleHideLayers(CCObject* sender) {
        auto toggle = typeinfo_cast<CCMenuItemToggler*>(sender);

        if (!toggle)
            return;

        s_hideOtherLayers = toggle->isToggled();

        // Immediately refresh visibility when checkbox changes.
        if (m_editorLayer) {
            m_editorLayer->updateVisibility(0.f);
        }

        log::info(
            "Hide Other Layers: {}",
            s_hideOtherLayers ? "ON" : "OFF"
        );
    }
};

// -------------------------------------------------------------
// Existing Trigger Finder pause menu
// -------------------------------------------------------------

class $modify(TriggerFinderPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor))
            return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();

        menu->setPosition({
            110.f,
            winSize.height * 0.5f
        });

        menu->setID("trigger-finder-menu");

        auto makeButton = [this](const char* label, SEL_MenuHandler callback) {
            auto sprite = ButtonSprite::create(
                label,
                "bigFont.fnt",
                "GJ_button_04.png",
                0.25f
            );

            return CCMenuItemSpriteExtra::create(
                sprite,
                this,
                callback
            );
        };

        auto hdButton = makeButton(
            "HD Triggers",
            menu_selector(TriggerFinderPauseLayer::onFindHD)
        );

        auto emptyButton = makeButton(
            "Empty Triggers",
            menu_selector(TriggerFinderPauseLayer::onFindEmptyGroups)
        );

        hdButton->setPosition({0.f, 19.f});
        emptyButton->setPosition({0.f, -19.f});

        menu->addChild(hdButton);
        menu->addChild(emptyButton);

        this->addChild(menu, 100);

        return true;
    }

    void onFindHD(CCObject*) {
        runScan(m_editorLayer, ScanMode::HighDetail);
    }

    void onFindEmptyGroups(CCObject*) {
        runScan(m_editorLayer, ScanMode::EmptyGroups);
    }
};
