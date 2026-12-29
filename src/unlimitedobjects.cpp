#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

using namespace geode::prelude;

namespace {
    void enableUnlimitedObjectLimit(LevelEditorLayer* editor) {
        if (!editor || !editor->m_level)
            return;

        if (!Mod::get()->getSettingValue<bool>("unlimited-object-limit"))
            return;

        editor->m_level->m_highObjectsEnabled = true;
        editor->m_level->m_unlimitedObjectsEnabled = true;
    }
}

class $modify(UnlimitedObjectLimitLevelEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI))
            return false;

        enableUnlimitedObjectLimit(this);
        return true;
    }

    void updateLevelSaveInfo() {
        LevelEditorLayer::updateLevelSaveInfo();
        enableUnlimitedObjectLimit(this);
    }
};
