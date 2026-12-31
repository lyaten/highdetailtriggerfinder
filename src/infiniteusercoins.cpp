#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

class $modify(MoreCoinsEditorUI, EditorUI) {
    bool onCreate() {
        if (!Mod::get()->getSettingValue<bool>("allow-more-coins")) {
            return EditorUI::onCreate();
        }

        if (m_selectedObjectIndex != 1329 || !m_editorLayer) {
            return EditorUI::onCreate();
        }

        auto& coinCount = m_editorLayer->m_coinCount;

        // Preserve the actual coin count.
        int oldCount = coinCount.value();

        // Temporarily bypass the game's maximum coin check.
        coinCount = 0;

        // Run the original placement function.
        bool result = EditorUI::onCreate();

        // Find how many coins the original function added.
        int addedCount = coinCount.value();

        // Restore the original count, keeping any new coins.
        coinCount = oldCount + addedCount;

        return result;
    }
};
