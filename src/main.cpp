#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>

#include <charconv>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace {
    // Geometry Dash 2.2 trigger object IDs.
    constexpr int kMoveTrigger = 901;
    constexpr int kPulseTrigger = 1006;
    constexpr int kAlphaTrigger = 1007;
    constexpr int kToggleTrigger = 1049;
    constexpr int kRotateTrigger = 1346;
    constexpr int kAnimateTrigger = 1585;
    constexpr int kTouchTrigger = 1595;

    // RobTop object-string property keys.
    constexpr int kObjectIDKey = 1;
    constexpr int kTargetGroupKey = 51;
    constexpr int kPulseTargetTypeKey = 52;
    constexpr int kGroupIDsKey = 57;
    constexpr int kRotateCenterGroupKey = 71;
    constexpr int kHighDetailKey = 103;

    // Pulse Target Type: 0 = Channel, 1 = Group.
    constexpr int kPulseTargetGroup = 1;

    using Properties = std::unordered_map<int, std::string>;

    enum class ScanMode {
        HighDetail,
        EmptyGroups
    };

    struct GroupInfo {
        bool found = false;
        bool allHighDetail = true;
    };

    struct ObjectInfo {
        GameObject* object = nullptr;
        Properties properties;
        int objectID = 0;
        bool highDetail = false;
    };

    bool parseInt(std::string_view value, int& out) {
        if (value.empty()) return false;

        auto result = std::from_chars(
            value.data(),
            value.data() + value.size(),
            out
        );

        return result.ec == std::errc{} &&
               result.ptr == value.data() + value.size();
    }

    Properties parseObjectString(
        GameObject* object,
        GJBaseGameLayer* layer
    ) {
        Properties properties;
        if (!object) return properties;

        std::string serialized = object->getSaveString(layer);
        std::string_view data(serialized);

        size_t cursor = 0;

        while (cursor < data.size()) {
            size_t keyEnd = data.find(',', cursor);
            if (keyEnd == std::string_view::npos) break;

            size_t valueEnd = data.find(',', keyEnd + 1);
            if (valueEnd == std::string_view::npos) {
                valueEnd = data.size();
            }

            int key = 0;

            if (parseInt(
                data.substr(cursor, keyEnd - cursor),
                key
            )) {
                properties.insert_or_assign(
                    key,
                    std::string(
                        data.substr(
                            keyEnd + 1,
                            valueEnd - keyEnd - 1
                        )
                    )
                );
            }

            cursor = valueEnd + 1;
        }

        return properties;
    }

    bool getIntProperty(
        const Properties& properties,
        int key,
        int& value
    ) {
        auto it = properties.find(key);

        return it != properties.end() &&
               parseInt(it->second, value);
    }

    bool isHighDetail(const Properties& properties) {
        int value = 0;

        return getIntProperty(
            properties,
            kHighDetailKey,
            value
        ) && value == 1;
    }

    bool isSupportedTrigger(int objectID) {
        switch (objectID) {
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

    template <typename Callback>
    void forEachGroupID(
        const Properties& properties,
        Callback callback
    ) {
        auto it = properties.find(kGroupIDsKey);

        if (it == properties.end() || it->second.empty()) {
            return;
        }

        std::string_view groups(it->second);
        size_t cursor = 0;

        while (cursor <= groups.size()) {
            size_t end = groups.find('.', cursor);

            if (end == std::string_view::npos) {
                end = groups.size();
            }

            int groupID = 0;

            if (parseInt(
                groups.substr(cursor, end - cursor),
                groupID
            ) && groupID > 0) {
                callback(groupID);
            }

            if (end == groups.size()) break;

            cursor = end + 1;
        }
    }

    bool isPulseGroupTrigger(const Properties& properties) {
        int targetType = -1;

        return getIntProperty(
            properties,
            kPulseTargetTypeKey,
            targetType
        ) && targetType == kPulseTargetGroup;
    }

    void runScan(
        LevelEditorLayer* editor,
        ScanMode mode
    ) {
        if (!editor || !editor->m_objects) {
            log::warn("HD Trigger Finder: editor or object list is unavailable");
            return;
        }

        // Cache parsed objects and build group information in one pass.
        std::vector<ObjectInfo> objects;
        objects.reserve(editor->m_objects->count());

        std::unordered_map<int, GroupInfo> groups;

        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!object) continue;

            ObjectInfo info;
            info.object = object;
            info.properties = parseObjectString(object, editor);
            info.highDetail = isHighDetail(info.properties);

            getIntProperty(
                info.properties,
                kObjectIDKey,
                info.objectID
            );

            // Record every group this object belongs to.
            forEachGroupID(
                info.properties,
                [&](int groupID) {
                    auto& group = groups[groupID];

                    group.found = true;

                    if (!info.highDetail) {
                        group.allHighDetail = false;
                    }
                }
            );

            objects.push_back(std::move(info));
        }

        std::vector<GameObject*> matches;

        size_t supportedTriggerCount = 0;
        size_t skippedHighDetailCount = 0;
        size_t checkedTriggerCount = 0;

        for (auto const& candidate : objects) {
            const int objectID = candidate.objectID;

            if (!isSupportedTrigger(objectID)) {
                continue;
            }

            // Pulse is only supported when Target Type is Group.
            if (objectID == kPulseTrigger &&
                !isPulseGroupTrigger(candidate.properties)) {
                continue;
            }

            ++supportedTriggerCount;

            // The HD scan doesn't need triggers that are already HD.
            if (mode == ScanMode::HighDetail &&
                candidate.highDetail) {
                ++skippedHighDetailCount;
                continue;
            }

            ++checkedTriggerCount;

            // Get the main Target Group ID.
            int targetGroup = 0;

            if (!getIntProperty(
                candidate.properties,
                kTargetGroupKey,
                targetGroup
            ) || targetGroup <= 0) {
                continue;
            }

            auto targetIt = groups.find(targetGroup);

            if (mode == ScanMode::HighDetail) {
                // The target group must exist and contain only HD objects.
                if (targetIt == groups.end() ||
                    !targetIt->second.found ||
                    !targetIt->second.allHighDetail) {
                    continue;
                }
            }
            else {
                // The target group must have absolutely no objects.
                if (targetIt != groups.end() &&
                    targetIt->second.found) {
                    continue;
                }
            }

            // Rotate triggers can also reference a Center Group ID.
            // If one is specified, apply the same check to that group.
            if (objectID == kRotateTrigger) {
                int centerGroup = 0;

                if (getIntProperty(
                    candidate.properties,
                    kRotateCenterGroupKey,
                    centerGroup
                ) && centerGroup > 0) {
                    auto centerIt = groups.find(centerGroup);

                    if (mode == ScanMode::HighDetail) {
                        if (centerIt == groups.end() ||
                            !centerIt->second.found ||
                            !centerIt->second.allHighDetail) {
                            continue;
                        }
                    }
                    else {
                        if (centerIt != groups.end() &&
                            centerIt->second.found) {
                            continue;
                        }
                    }
                }
            }

            matches.push_back(candidate.object);
        }

        // Replace the current selection and update the editor UI.
        if (!matches.empty() && editor->m_editorUI) {
            auto selection = CCArray::create();

            for (auto trigger : matches) {
                selection->addObject(trigger);
            }

            editor->m_editorUI->changeSelectedObjects(
                selection,
                true
            );
        }

        const char* scanName =
            mode == ScanMode::HighDetail
                ? "High Detail"
                : "Empty Groups";

        log::info("HD Trigger Finder — {} scan report:", scanName);
        log::info("  Supported triggers found: {}", supportedTriggerCount);
        log::info("  Already High Detail (skipped): {}", skippedHighDetailCount);
        log::info("  Triggers checked: {}", checkedTriggerCount);
        log::info("  Qualifying triggers selected: {}", matches.size());
    }
}

class $modify(HDTriggerFinderPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorPauseLayer::init(editorLayer)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        // Separate menu so the buttons don't interfere with vanilla controls.
        auto menu = CCMenu::create();
        menu->setPosition({
            winSize.width - 75.f,
            winSize.height * 0.5f
        });

        // Find High Detail triggers button.
        auto hdSprite = ButtonSprite::create(
            "Find HD",
            "goldFont.fnt",
            "GJ_button_01.png",
            0.7f
        );

        auto hdButton = CCMenuItemSpriteExtra::create(
            hdSprite,
            this,
            menu_selector(HDTriggerFinderPauseLayer::onFindHD)
        );

        hdButton->setPosition({ 0.f, 24.f });
        menu->addChild(hdButton);

        // Find triggers targeting empty groups button.
        auto emptySprite = ButtonSprite::create(
            "Empty Groups",
            "goldFont.fnt",
            "GJ_button_01.png",
            0.7f
        );

        auto emptyButton = CCMenuItemSpriteExtra::create(
            emptySprite,
            this,
            menu_selector(HDTriggerFinderPauseLayer::onFindEmptyGroups)
        );

        emptyButton->setPosition({ 0.f, -24.f });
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
