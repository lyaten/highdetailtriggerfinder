#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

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

    // Calls callback for every group ID in the object's group list.
    // Group IDs in the serialized object string are separated by dots.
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
}

class $modify(HDTriggerFinderEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        // Wait until the editor has populated its object array.
        this->scheduleOnce(
            schedule_selector(
                HDTriggerFinderEditorUI::scanForHDTriggers
            ),
            0.1f
        );

        return true;
    }

    void scanForHDTriggers(float) {
        auto editor = m_editorLayer;

        if (!editor || !editor->m_objects) {
            return;
        }

        // Cache parsed objects so each object is serialized only once.
        std::vector<ObjectInfo> objects;
        objects.reserve(editor->m_objects->count());

        // Maps each group ID to information about its members.
        std::unordered_map<int, GroupInfo> groups;

        // First pass:
        // - Parse each object.
        // - Build group information.
        // - Identify supported trigger objects.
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

            // Record this object's group memberships.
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

        // Second pass:
        // Check each supported trigger against the cached group data.
        for (auto const& candidate : objects) {
            const int objectID = candidate.objectID;

            if (!isSupportedTrigger(objectID)) {
                continue;
            }

            ++supportedTriggerCount;

            // Do not select triggers that already have High Detail enabled.
            if (candidate.highDetail) {
                ++skippedHighDetailCount;
                continue;
            }

            // Pulse triggers are only supported when Target Type is Group.
            if (objectID == kPulseTrigger) {
                int targetType = -1;

                if (!getIntProperty(
                    candidate.properties,
                    kPulseTargetTypeKey,
                    targetType
                ) || targetType != kPulseTargetGroup) {
                    continue;
                }
            }

            ++checkedTriggerCount;

            // Check the main Target Group ID.
            int targetGroup = 0;

            if (!getIntProperty(
                candidate.properties,
                kTargetGroupKey,
                targetGroup
            ) || targetGroup <= 0) {
                continue;
            }

            auto targetIt = groups.find(targetGroup);

            // The target group must exist and all its objects must be HD.
            if (targetIt == groups.end() ||
                !targetIt->second.found ||
                !targetIt->second.allHighDetail) {
                continue;
            }

            // Rotate triggers also use a Center Group ID.
            // If one is specified, that group must also contain only HD objects.
            if (objectID == kRotateTrigger) {
                int centerGroup = 0;

                if (getIntProperty(
                    candidate.properties,
                    kRotateCenterGroupKey,
                    centerGroup
                ) && centerGroup > 0) {
                    auto centerIt = groups.find(centerGroup);

                    if (centerIt == groups.end() ||
                        !centerIt->second.found ||
                        !centerIt->second.allHighDetail) {
                        continue;
                    }
                }
            }

            matches.push_back(candidate.object);
        }

        // Select all matches together and update the editor selection UI.
        if (!matches.empty()) {
            auto selection = CCArray::create();

            for (auto trigger : matches) {
                selection->addObject(trigger);
            }

            this->changeSelectedObjects(selection, true);
        }

        log::info(
            "HD Trigger Finder report:"
        );

        log::info(
            "  Supported triggers found: {}",
            supportedTriggerCount
        );

        log::info(
            "  Already High Detail (skipped): {}",
            skippedHighDetailCount
        );

        log::info(
            "  Triggers checked: {}",
            checkedTriggerCount
        );

        log::info(
            "  Qualifying triggers selected: {}",
            matches.size()
        );
    }
};
