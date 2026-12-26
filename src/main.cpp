
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

#include <string>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <cstdlib>
#include <utility>

using namespace geode::prelude;

namespace {
    // =========================================================
    // Hide Other Layers
    // =========================================================

    bool s_hideOtherLayers = false;
    int s_lastAppliedLayer = -999;
    bool s_visibilityNeedsUpdate = true;

    // Original visibility of objects hidden by this feature.
    std::unordered_map<GameObject*, bool> s_originalVisibility;

    bool isOnCurrentLayer(GameObject* object, int currentLayer) {
        if (!object)
            return false;

        if (currentLayer == -1)
            return true;

        if (object->m_editorLayer == currentLayer)
            return true;

        if (object->m_editorLayer2 != 0 &&
            object->m_editorLayer2 == currentLayer) {
            return true;
        }

        return false;
    }

    void restoreHiddenObjects() {
        for (const auto& entry : s_originalVisibility) {
            if (entry.first)
                entry.first->setVisible(entry.second);
        }

        s_originalVisibility.clear();
    }

    void applyLayerVisibility(LevelEditorLayer* editor) {
        if (!editor || !editor->m_objects)
            return;

        int currentLayer = editor->m_currentLayer;

        // Nothing changed: don't iterate through the entire level again.
        if (!s_visibilityNeedsUpdate &&
            s_lastAppliedLayer == currentLayer) {
            return;
        }

        // Restore the previous layer's objects first.
        restoreHiddenObjects();

        s_lastAppliedLayer = currentLayer;
        s_visibilityNeedsUpdate = false;

        if (!s_hideOtherLayers || currentLayer == -1)
            return;

        // Hide objects outside the selected layer.
        for (auto* object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!object || isOnCurrentLayer(object, currentLayer))
                continue;

            s_originalVisibility[object] = object->isVisible();
            object->setVisible(false);
        }
    }

    // =========================================================
    // Trigger Finder
    // =========================================================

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

            if (info.objectID == 1006 && !info.pulseTargetsGroup)
                continue;

            checkedTriggers++;

            bool matches = false;

            if (mode == ScanMode::HighDetail) {
                if (info.highDetail || info.targetGroup <= 0)
                    continue;

                matches = groupIsHighDetail(info.targetGroup, groups);

                if (matches &&
                    info.objectID == 1346 &&
                    info.centerGroup > 0) {
                    matches = groupIsHighDetail(info.centerGroup, groups);
                }
            }
            else {
                matches = groupIsEmpty(info.targetGroup, groups);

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

        editor->m_editorUI->deselectAll();

        if (selectedTriggers > 0)
            editor->m_editorUI->selectObjects(selection, true);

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

// =============================================================
// Visibility hook
// =============================================================

class $modify(LayerVisibilityEditorLayer, LevelEditorLayer) {
    void updateVisibility(float dt) {
        LevelEditorLayer::updateVisibility(dt);

        // Only reapply our visibility changes when necessary.
        applyLayerVisibility(this);
    }
};

// =============================================================
// EditorUI checkbox
// =============================================================

class $modify(LayerVisibilityEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor))
            return false;

        s_hideOtherLayers = false;
        s_lastAppliedLayer = -999;
        s_visibilityNeedsUpdate = true;
        s_originalVisibility.clear();

        auto layerLabel = m_currentLayerLabel;

        if (!layerLabel || !layerLabel->getParent()) {
            log::warn("Hide Other Layers: layer label not found.");
            return true;
        }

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

        toggle->setScale(0.55f);

        auto menu = CCMenu::create();

        if (!menu)
            return true;

        menu->setID("hide-other-layers-menu");
        menu->setPosition({0.f, 0.f});

        CCPoint labelWorld = layerLabel->getParent()->convertToWorldSpace(
            layerLabel->getPosition()
        );

        CCPoint labelLocal = this->convertToNodeSpace(labelWorld);

        float labelHalfWidth =
            layerLabel->getContentSize().width *
            layerLabel->getScaleX() * 0.5f;

        float toggleHalfWidth =
            toggle->getContentSize().width *
            toggle->getScaleX() * 0.5f;

        float spacing = 6.f;

        toggle->setPosition({
            labelLocal.x - labelHalfWidth - toggleHalfWidth - spacing,
            labelLocal.y
        });

        menu->addChild(toggle);
        this->addChild(menu, 1000);

        if (m_uiItems)
            m_uiItems->addObject(menu);

        return true;
    }

    void onToggleHideLayers(CCObject* sender) {
        auto toggle = typeinfo_cast<CCMenuItemToggler*>(sender);

        if (!toggle)
            return;

        s_hideOtherLayers = !toggle->isToggled();
        s_visibilityNeedsUpdate = true;

        if (m_editorLayer)
            applyLayerVisibility(m_editorLayer);

        log::info(
            "Hide Other Layers: {}",
            s_hideOtherLayers ? "ON" : "OFF"
        );
    }
};

// =============================================================
// Trigger Finder pause menu
// =============================================================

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
