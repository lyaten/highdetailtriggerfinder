#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/loader/SettingV3.hpp>

#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace {
    // Strict v1 allow-list: these are trigger IDs whose property-51 field is
    // the direct target Group ID for the supported action. Triggers with a
    // second group operand (e.g. Follow) and conditional/item/area systems are
    // intentionally omitted to avoid interpreting a different group field.
    constexpr int kMoveTrigger = 901;
    constexpr int kPulseTrigger = 1006;
    constexpr int kAlphaTrigger = 1007;
    constexpr int kToggleTrigger = 1049;
    constexpr int kRotateTrigger = 1346;
    constexpr int kPulseTargetGroup = 1; // property 52: Channel=0, Group=1
    constexpr int kAnimateTrigger = 1585;
    constexpr int kTouchTrigger = 1595;

    bool hasSupportedDirectTarget(EffectGameObject* trigger) {
        if (!trigger) return false;
        switch (trigger->m_objectID) {
            case kMoveTrigger:
            case kPulseTrigger:
            case kAlphaTrigger:
            case kToggleTrigger:
            case kRotateTrigger:
            case kAnimateTrigger:
            case kTouchTrigger:
                return true;
            default:
                return false;
        }
    }

    // The 2.2091 bindings expose these fields on GameObject / EffectGameObject:
    // GameObject::m_groups, m_groupCount, m_isHighDetail, m_isTrigger
    // EffectGameObject::m_targetGroupID
    //
    struct GroupState {
        int members = 0;
        bool allHD = true;
    };

    std::vector<EffectGameObject*> findHDOnlyGroupTriggers(LevelEditorLayer* layer) {
        std::unordered_map<int, GroupState> groups;

        if (!layer || !layer->m_objects)
            return {};

        // Build a map of group ID -> member count + whether every member is HD.
        auto* objects = layer->m_objects;
        for (unsigned int i = 0; i < objects->count(); ++i) {
            auto* obj = typeinfo_cast<GameObject*>(objects->objectAtIndex(i));
            if (!obj || obj->m_isTrigger || !obj->m_groups)
                continue;

            for (int j = 0; j < obj->m_groupCount; ++j) {
                int groupID = (*obj->m_groups)[j];
                if (groupID <= 0)
                    continue;

                auto& state = groups[groupID];
                ++state.members;
                if (!obj->m_isHighDetail)
                    state.allHD = false;
            }
        }

        std::vector<EffectGameObject*> matches;

        for (unsigned int i = 0; i < objects->count(); ++i) {
            auto* trigger = typeinfo_cast<EffectGameObject*>(objects->objectAtIndex(i));
            if (!trigger || !trigger->m_isTrigger)
                continue;

            // Require a known trigger type for which property 51 is the direct
            // target group. This deliberately excludes Follow (two group IDs),
            // Count / Instant Count (conditional item logic), Spawn, Color,
            // area, camera, and other specialised trigger families.
            if (!hasSupportedDirectTarget(trigger))
                continue;

            // Pulse property 51 is only a Group ID when Target Type (property 52)
            // is Group. Channel-target pulses must never be treated as group refs.
            if (trigger->m_objectID == kPulseTrigger &&
                trigger->m_pulseTargetType != kPulseTargetGroup)
                continue;

            const int target = trigger->m_targetGroupID;
            if (target <= 0)
                continue;

            auto it = groups.find(target);
            if (it == groups.end() || it->second.members == 0 || !it->second.allHD)
                continue;

            matches.push_back(trigger);
        }

        return matches;
    }

    void selectMatches(EditorUI* ui, std::vector<EffectGameObject*> const& matches) {
        if (!ui)
            return;

        auto* array = cocos2d::CCArray::create();
        for (auto* object : matches)
            array->addObject(object);

        ui->deselectAll();
        if (array->count() > 0)
            ui->selectObjects(array, true);
    }
}

// A configurable Geode keybind is more reliable on Android than adding a
// hard-coded toolbar control whose position depends on editor layout/device.
void runScan() {
    auto* ui = EditorUI::get();
    if (!ui || !ui->m_editorLayer) {
        FLAlertLayer::create("HD Trigger Finder", "Open a level in the editor first.", "OK")->show();
        return;
    }

    auto matches = findHDOnlyGroupTriggers(ui->m_editorLayer);
    selectMatches(ui, matches);
    FLAlertLayer::create(
        "HD Trigger Finder",
        fmt::format("Selected <cj>{}</c> matching trigger(s) in the editor. They should now be highlighted; close this message to inspect or edit the selection.", matches.size()),
        "OK"
    )->show();
}

$on_game(Loaded) {
    listenForKeybindSettingPresses("scan-keybind", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat)
            runScan();
    });
}

$on_mod(Loaded) {
    // Intentionally no automatic edits or scans on level load.
    log::info("HD Trigger Finder loaded (GD 2.2091 / Geode 6.1.0 target).");
}
