#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <charconv>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace {
    // Geometry Dash 2.2 object IDs.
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
    constexpr int kHighDetailKey = 103;

    // Pulse Target Type enum: 0 = Channel, 1 = Group.
    constexpr int kPulseTargetGroup = 1;

    using Properties = std::unordered_map<int, std::string>;

    bool parseInt(std::string_view value, int& out) {
        if (value.empty()) return false;
        auto first = value.data();
        auto last = first + value.size();
        auto result = std::from_chars(first, last, out);
        return result.ec == std::errc{} && result.ptr == last;
    }

    Properties parseObjectString(GameObject* object, GJBaseGameLayer* layer) {
        Properties properties;
        if (!object) return properties;

        // getSaveString() returns the same comma-separated key/value format
        // used by level object serialization (key,value,key,value,...).
        std::string serialized = object->getSaveString(layer);
        std::string_view data(serialized);
        size_t cursor = 0;

        while (cursor < data.size()) {
            size_t keyEnd = data.find(',', cursor);
            if (keyEnd == std::string_view::npos) break;
            size_t valueEnd = data.find(',', keyEnd + 1);
            if (valueEnd == std::string_view::npos) valueEnd = data.size();

            int key = 0;
            if (parseInt(data.substr(cursor, keyEnd - cursor), key)) {
                properties.insert_or_assign(
                    key,
                    std::string(data.substr(keyEnd + 1, valueEnd - keyEnd - 1))
                );
            }
            cursor = valueEnd + 1;
        }
        return properties;
    }

    bool getIntProperty(const Properties& properties, int key, int& value) {
        auto it = properties.find(key);
        return it != properties.end() && parseInt(it->second, value);
    }

    bool isHighDetail(const Properties& properties) {
        int value = 0;
        return getIntProperty(properties, kHighDetailKey, value) && value == 1;
    }

    bool hasGroupID(const Properties& properties, int wantedGroup) {
        auto it = properties.find(kGroupIDsKey);
        if (it == properties.end() || it->second.empty()) return false;

        std::string_view groups(it->second);
        size_t cursor = 0;
        while (cursor <= groups.size()) {
            size_t end = groups.find('.', cursor);
            if (end == std::string_view::npos) end = groups.size();

            int groupID = 0;
            if (parseInt(groups.substr(cursor, end - cursor), groupID) && groupID == wantedGroup) {
                return true;
            }
            if (end == groups.size()) break;
            cursor = end + 1;
        }
        return false;
    }

    bool isSupportedNonPulseTrigger(int objectID) {
        switch (objectID) {
            case kMoveTrigger:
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
}

class $modify(HDTriggerFinderEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // Run after the editor has finished populating its object array.
        this->scheduleOnce(
            schedule_selector(HDTriggerFinderEditorUI::scanForHDTriggers),
            0.1f
        );
        return true;
    }

    void scanForHDTriggers(float) {
        auto editor = m_editorLayer;
        if (!editor || !editor->m_objects) return;

        struct ObjectInfo {
            GameObject* object;
            Properties properties;
        };

        std::vector<ObjectInfo> objects;
        objects.reserve(editor->m_objects->count());

        for (auto object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (object) {
                objects.push_back({ object, parseObjectString(object, editor) });
            }
        }

        std::vector<GameObject*> matches;
        for (auto const& candidate : objects) {
            int objectID = 0;
            if (!getIntProperty(candidate.properties, kObjectIDKey, objectID)) continue;

            const bool pulse = objectID == kPulseTrigger;
            if (!pulse && !isSupportedNonPulseTrigger(objectID)) continue;

            // Pulse is only considered when Target Type is explicitly Group.
            if (pulse) {
                int targetType = -1;
                if (!getIntProperty(candidate.properties, kPulseTargetTypeKey, targetType) ||
                    targetType != kPulseTargetGroup) {
                    continue;
                }
            }

            int targetGroup = 0;
            if (!getIntProperty(candidate.properties, kTargetGroupKey, targetGroup) || targetGroup <= 0) {
                continue;
            }

            bool foundTarget = false;
            bool allTargetsHighDetail = true;

            for (auto const& possibleTarget : objects) {
                if (!hasGroupID(possibleTarget.properties, targetGroup)) continue;

                foundTarget = true;
                if (!isHighDetail(possibleTarget.properties)) {
                    allTargetsHighDetail = false;
                    break;
                }
            }

            // Empty groups are not considered a positive match.
            if (foundTarget && allTargetsHighDetail) {
                matches.push_back(candidate.object);
            }
        }

        if (!matches.empty()) {
            auto selection = CCArray::create();
            for (auto trigger : matches) {
                selection->addObject(trigger);
            }

            // Replace the current selection with all matches in one batch.
            // selectObject() individually would clear the selection each time.
            this->deselectAll();
            this->selectObjects(selection, true);
        }

        log::info("HD Trigger Finder: selected {} qualifying triggers", matches.size());
    }
};
