#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

using namespace geode::prelude;

// Allow placing more than 3 User Coins.
class $modify(MoreCoinsEditorUI, EditorUI) {
    bool onCreate() {
        if (!Mod::get()->getSettingValue<bool>("allow-more-coins")) {
            return EditorUI::onCreate();
        }

        if (m_selectedObjectIndex != 1329 || !m_editorLayer) {
            return EditorUI::onCreate();
        }

        auto& coinCount = m_editorLayer->m_coinCount;
        int oldCount = coinCount.value();

        coinCount = 0;

        bool result = EditorUI::onCreate();

        int addedCount = coinCount.value();

        coinCount = oldCount + addedCount;

        return result;
    }
};

// Allow loading more than 3 User Coins when opening a saved level.
class $modify(MoreCoinsLevelEditorLayer, LevelEditorLayer) {
    GameObject* addObjectFromVector(
        std::vector<std::string>& values,
        std::vector<void*>& exists
    ) {
        if (!Mod::get()->getSettingValue<bool>("allow-more-coins")) {
            return LevelEditorLayer::addObjectFromVector(values, exists);
        }

        auto& coinCount = m_coinCount;
        int oldCount = coinCount.value();

        // Temporarily bypass the loading restriction.
        coinCount = 0;

        auto object = LevelEditorLayer::addObjectFromVector(
            values,
            exists
        );

        // Preserve the actual number of loaded coins.
        coinCount = oldCount;

        if (object && object->m_objectID == 1329) {
            coinCount = oldCount + 1;
        }

        return object;
    }
};
