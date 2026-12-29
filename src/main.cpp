#include <Geode/Geode.hpp>
#include <Geode/binding/SpawnTriggerGameObject.hpp>
#include <Geode/binding/ChanceObject.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/utils/base64.hpp>

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <utility>

using namespace geode::prelude;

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
        int secondaryGroup = 0;
        bool highDetail = false;
        bool pulseTargetsGroup = false;
        bool useEID = false;
        bool useControlID = false;
        bool retargetUsesSpecialFollow = false;
        bool retargetUsesControlID = false;
        std::vector<int> groups;
        std::vector<int> randomGroups;
    };

    const std::vector<int> SUPPORTED_TRIGGERS = {
        901,  // Move
        1007, // Alpha
        1049, // Toggle
        1346, // Rotate
        1585, // Animate
        1595, // Touch
        1006, // Pulse
        1616, // Stop
        1814, // Follow Player Y
        3618, // Reset
        1812, // On Death
        1347, // Follow
        2067, // Scale
        1815, // Collision
        3604, // Event
        3613, // UI
        3615, // Time Event
        3662, // Link Visible
        3608, // Spawn Particle
        3609, // Instant Collision
        3661, // Re-Target Advanced Follow
        1912, // Random
        2068, // Advanced Random
        1611, // Count
        1811, // Instant Count
        1268, // Spawn (only without remaps)

        3011, // Edit Area Move
        3012, // Edit Area Fade
        3013, // Edit Area Rotate
        3014, // Edit Area Tint
        3015  // Edit Area Scale
    };

    constexpr int USE_EID_PROPERTY = 255;

    constexpr int STOP_USE_CONTROL_ID_PROPERTY = 535;

    // Re-Target Advanced Follow properties.
    constexpr int RETARGET_P1_PROPERTY = 138;
    constexpr int RETARGET_P2_PROPERTY = 200;
    constexpr int RETARGET_C_PROPERTY = 201;
    constexpr int RETARGET_CONTROL_ID_PROPERTY = 535;

    // Advanced Random group/chance list.
    constexpr int ADV_RANDOM_LIST_PROPERTY = 152;

    bool isEditAreaTrigger(int id) {
        return id >= 3011 && id <= 3015;
    }

    void enableUnlimitedObjectLimit(LevelEditorLayer* editor) {
        if (!editor || !editor->m_level)
            return;

        editor->m_level->m_highObjectsEnabled = true;
        editor->m_level->m_unlimitedObjectsEnabled = true;
    }

    bool isSupportedTrigger(int id) {
        return std::find(
            SUPPORTED_TRIGGERS.begin(),
            SUPPORTED_TRIGGERS.end(),
            id
        ) != SUPPORTED_TRIGGERS.end();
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

    // Advanced Random stores pairs of:
    // Group ID.Chance.Group ID.Chance...
    //
    // Only the group IDs are relevant to the finder.
    std::vector<int> parseAdvancedRandomGroupIDs(
        const std::string& value
    ) {
        std::vector<int> result;
        std::stringstream stream(value);
        std::string part;

        std::vector<int> values;

        while (std::getline(stream, part, '.')) {
            int parsed = 0;

            if (!parseInt(part, parsed))
                return {};

            values.push_back(parsed);
        }

        // Each entry consists of a group ID and its chance.
        for (size_t i = 0; i + 1 < values.size(); i += 2) {
            int groupID = values[i];

            if (groupID > 0)
                result.push_back(groupID);
        }

        return result;
    }

    std::vector<int> getAdvancedRandomGroupIDs(
        const std::unordered_map<int, std::string>& properties
    ) {
        auto it = properties.find(ADV_RANDOM_LIST_PROPERTY);

        if (it == properties.end())
            return {};

        return parseAdvancedRandomGroupIDs(it->second);
    }

    bool isRemappedGroup(
        int groupID,
        const std::unordered_set<int>& remappedGroups
    ) {
        return groupID > 0 &&
               remappedGroups.find(groupID) != remappedGroups.end();
    }

    bool groupIsHighDetail(
        int groupID,
        const std::unordered_map<int, GroupInfo>& groups,
        const std::unordered_set<int>& remappedGroups
    ) {
        if (isRemappedGroup(groupID, remappedGroups))
            return false;

        auto it = groups.find(groupID);

        return it != groups.end() &&
               it->second.objectCount > 0 &&
               it->second.allHighDetail;
    }

    bool groupIsEmpty(
        int groupID,
        const std::unordered_map<int, GroupInfo>& groups,
        const std::unordered_set<int>& remappedGroups
    ) {
        if (isRemappedGroup(groupID, remappedGroups))
            return false;

        return groupID == 0 || groups.find(groupID) == groups.end();
    }

    bool groupMatches(
        int groupID,
        ScanMode mode,
        const std::unordered_map<int, GroupInfo>& groups,
        const std::unordered_set<int>& remappedGroups
    ) {
        if (mode == ScanMode::HighDetail) {
            return groupID > 0 &&
                   groupIsHighDetail(groupID, groups, remappedGroups);
        }

        return groupIsEmpty(groupID, groups, remappedGroups);
    }

    // Checks whether ANY group in a list qualifies.
    bool anyGroupMatches(
        const std::vector<int>& groupIDs,
        ScanMode mode,
        const std::unordered_map<int, GroupInfo>& groups,
        const std::unordered_set<int>& remappedGroups
    ) {
        for (int groupID : groupIDs) {
            if (groupMatches(
                groupID,
                mode,
                groups,
                remappedGroups
            )) {
                return true;
            }
        }

        return false;
    }

    bool anyGroupIsRemapped(
        const std::vector<int>& groupIDs,
        const std::unordered_set<int>& remappedGroups
    ) {
        for (int groupID : groupIDs) {
            if (isRemappedGroup(groupID, remappedGroups))
                return true;
        }

        return false;
    }

    // Instant Collision evaluates both outcomes together.
    // Both IDs must be either HD or empty.
    // If either ID targets a normal group, ignore the trigger.
    bool instantCollisionMatches(
        int trueID,
        int falseID,
        ScanMode mode,
        const std::unordered_map<int, GroupInfo>& groups,
        const std::unordered_set<int>& remappedGroups
    ) {
        bool trueIsHD =
            trueID > 0 &&
            groupIsHighDetail(trueID, groups, remappedGroups);

        bool falseIsHD =
            falseID > 0 &&
            groupIsHighDetail(falseID, groups, remappedGroups);

        bool trueIsEmpty =
            groupIsEmpty(trueID, groups, remappedGroups);

        bool falseIsEmpty =
            groupIsEmpty(falseID, groups, remappedGroups);

        bool trueIsValid = trueIsHD || trueIsEmpty;
        bool falseIsValid = falseIsHD || falseIsEmpty;

        if (!trueIsValid || !falseIsValid)
            return false;

        if (mode == ScanMode::HighDetail)
            return trueIsHD || falseIsHD;

        return trueIsEmpty && falseIsEmpty;
    }

    bool hasStartPosName(StartPosObject* startPos) {
        if (!startPos || !startPos->m_startSettings)
            return false;

        const auto& raw = startPos->m_startSettings->m_startPosName;

        if (raw.empty())
            return false;

        auto decoded = utils::base64::decodeString(raw);
        std::string name = decoded.unwrapOr(raw);

        return !name.empty();
    }

    // Calculate the time-based percentage using the same timeline
    // and endpoint calculation used by Geometry Dash itself.
    float getTimeBasedStartPosPercent(
        LevelEditorLayer* editor,
        StartPosObject* startPos
    ) {
        if (!editor || !editor->m_level || !startPos)
            return 0.f;

        float progress = editor->timeForPos(
            startPos->getPosition(),
            0,
            0,
            false,
            0
        );

        float levelEndX = editor->getLastObjectX() + 340.f;

        float endProgress = editor->timeForPos(
            {levelEndX, 0.f},
            0,
            0,
            false,
            0
        );

        float timestampProgress =
            static_cast<float>(editor->m_level->m_timestamp) / 240.f;

        float totalProgress = std::max(
            timestampProgress,
            endProgress
        );

        if (!std::isfinite(progress) ||
            !std::isfinite(totalProgress) ||
            totalProgress <= 0.f) {
            log::warn(
                "Set Startpos: invalid time progress. "
                "Progress: {}, total: {}",
                progress,
                totalProgress
            );
            return 0.f;
        }

        float percent = (progress / totalProgress) * 100.f;

        return std::clamp(percent, 0.f, 100.f);
    }

    float getStartPosPercent(
        LevelEditorLayer* editor,
        StartPosObject* startPos
    ) {
        if (!editor || !editor->m_level || !startPos)
            return 0.f;

        if (editor->m_level->m_timestamp > 0) {
            return getTimeBasedStartPosPercent(editor, startPos);
        }

        auto director = CCDirector::sharedDirector();

        float levelEndX = std::max(
            director->getScreenRight() + 300.f,
            editor->getLastObjectX() + 340.f
        );

        if (levelEndX <= 0.f)
            return 0.f;

        float percent =
            (startPos->getPositionX() / levelEndX) * 100.f;

        return std::clamp(percent, 0.f, 100.f);
    }

    void runScan(LevelEditorLayer* editor, ScanMode mode) {
        if (!editor || !editor->m_editorUI || !editor->m_objects) {
            log::warn("Trigger Finder: editor is not ready.");
            return;
        }

        std::vector<ObjectInfo> objects;
        std::unordered_map<int, GroupInfo> groups;
        std::unordered_set<int> remappedGroups;

        // First pass: collect objects, group membership and Spawn remaps.
        for (auto* object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!object)
                continue;

            ObjectInfo info;
            info.object = object;

            auto saveString = object->getSaveString(editor);
            auto properties = parseObjectProperties(saveString);

            info.objectID = getIntProperty(properties, 1);
            info.targetGroup = getIntProperty(properties, 51);
            info.secondaryGroup = getIntProperty(properties, 71);
            info.highDetail = getIntProperty(properties, 103) != 0;
            info.pulseTargetsGroup = getIntProperty(properties, 52) == 1;
            info.useEID =
                getIntProperty(properties, USE_EID_PROPERTY) != 0;

            // Stop trigger: Use ControlID.
            info.useControlID =
                getIntProperty(
                    properties,
                    STOP_USE_CONTROL_ID_PROPERTY
                ) != 0;

            // Re-Target Advanced Follow special options.
            info.retargetUsesSpecialFollow =
                getIntProperty(properties, RETARGET_P1_PROPERTY) != 0 ||
                getIntProperty(properties, RETARGET_P2_PROPERTY) != 0 ||
                getIntProperty(properties, RETARGET_C_PROPERTY) != 0;

            info.retargetUsesControlID =
                getIntProperty(
                    properties,
                    RETARGET_CONTROL_ID_PROPERTY
                ) != 0;

            info.groups = getGroupIDs(properties);

            // Advanced Random's list of group IDs and chances.
            if (info.objectID == 2068) {
                info.randomGroups =
                    getAdvancedRandomGroupIDs(properties);
            }

            // Collect both IDs from every Spawn remap.
            if (info.objectID == 1268) {
                auto spawnTrigger =
                    static_cast<SpawnTriggerGameObject*>(object);

                for (const auto& remap : spawnTrigger->m_remapObjects) {
                    if (remap.m_groupID > 0)
                        remappedGroups.insert(remap.m_groupID);

                    if (remap.m_chance > 0)
                        remappedGroups.insert(remap.m_chance);
                }
            }

            // Build group membership.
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
        int skippedEIDTriggers = 0;
        int skippedStopControlID = 0;
        int skippedRetargetControlID = 0;
        int skippedRemappedSpawnTriggers = 0;
        int skippedAffectedTriggers = 0;

        // Second pass: evaluate triggers.
        for (const auto& info : objects) {
            if (!isSupportedTrigger(info.objectID))
                continue;

            // Spawn triggers with remap entries are not scanned themselves.
            if (info.objectID == 1268) {
                auto spawnTrigger =
                    static_cast<SpawnTriggerGameObject*>(info.object);

                if (!spawnTrigger->m_remapObjects.empty()) {
                    skippedRemappedSpawnTriggers++;
                    continue;
                }
            }

            // Completely ignore Edit Area triggers using EID.
            if (isEditAreaTrigger(info.objectID) && info.useEID) {
                skippedEIDTriggers++;
                continue;
            }

            // Completely ignore Stop triggers using ControlID.
            if (info.objectID == 1616 && info.useControlID) {
                skippedStopControlID++;
                continue;
            }

            // Completely ignore Re-Target Advanced Follow when
            // Target ControlID is enabled.
            if (
                info.objectID == 3661 &&
                info.retargetUsesControlID
            ) {
                skippedRetargetControlID++;
                continue;
            }

            // Pulse triggers targeting channels are excluded.
            if (info.objectID == 1006 && !info.pulseTargetsGroup)
                continue;

            checkedTriggers++;

            // Already-HD triggers are not useful HD results.
            if (mode == ScanMode::HighDetail && info.highDetail)
                continue;

            // Determine which IDs are relevant for remapping checks.
            //
            // Follow / Spawn Particle / Instant Collision / Random:
            // both IDs are relevant.
            //
            // Re-Target Advanced Follow:
            // if P1/P2/C is active, only Target GID is relevant.
            //
            // Advanced Random:
            // every group in its list is relevant.
            bool usesTwoGroups =
                info.objectID == 1347 ||
                info.objectID == 3608 ||
                info.objectID == 3609 ||
                info.objectID == 1912 ||
                (
                    info.objectID == 3661 &&
                    !info.retargetUsesSpecialFollow
                );

            if (info.objectID == 2068) {
                if (anyGroupIsRemapped(
                    info.randomGroups,
                    remappedGroups
                )) {
                    skippedAffectedTriggers++;
                    continue;
                }
            }
            else if (usesTwoGroups) {
                if (
                    isRemappedGroup(info.targetGroup, remappedGroups) ||
                    isRemappedGroup(info.secondaryGroup, remappedGroups)
                ) {
                    skippedAffectedTriggers++;
                    continue;
                }
            }
            else {
                if (isRemappedGroup(info.targetGroup, remappedGroups)) {
                    skippedAffectedTriggers++;
                    continue;
                }
            }

            bool matches = false;

            if (info.objectID == 3609) {
                // Instant Collision:
                // both outcomes must be either HD or empty.
                matches = instantCollisionMatches(
                    info.targetGroup,
                    info.secondaryGroup,
                    mode,
                    groups,
                    remappedGroups
                );
            }
            else if (info.objectID == 1912) {
                // Random:
                // either Group ID 1 or Group ID 2 can qualify.
                matches =
                    groupMatches(
                        info.targetGroup,
                        mode,
                        groups,
                        remappedGroups
                    ) ||
                    groupMatches(
                        info.secondaryGroup,
                        mode,
                        groups,
                        remappedGroups
                    );
            }
            else if (info.objectID == 2068) {
                // Advanced Random:
                // any one of its listed groups can qualify.
                matches = anyGroupMatches(
                    info.randomGroups,
                    mode,
                    groups,
                    remappedGroups
                );
            }
            else if (info.objectID == 3661) {
                if (info.retargetUsesSpecialFollow) {
                    // P1/P2/C supplies the Follow target.
                    // Only Target GID is relevant.
                    matches = groupMatches(
                        info.targetGroup,
                        mode,
                        groups,
                        remappedGroups
                    );
                }
                else {
                    // No special Follow target selected.
                    // Either Target GID or Follow GID can qualify.
                    matches =
                        groupMatches(
                            info.targetGroup,
                            mode,
                            groups,
                            remappedGroups
                        ) ||
                        groupMatches(
                            info.secondaryGroup,
                            mode,
                            groups,
                            remappedGroups
                        );
                }
            }
            else if (
                info.objectID == 1347 ||
                info.objectID == 3608
            ) {
                if (mode == ScanMode::EmptyGroups) {
                    matches =
                        groupIsEmpty(
                            info.targetGroup,
                            groups,
                            remappedGroups
                        ) ||
                        groupIsEmpty(
                            info.secondaryGroup,
                            groups,
                            remappedGroups
                        );
                }
                else {
                    matches =
                        groupIsHighDetail(
                            info.targetGroup,
                            groups,
                            remappedGroups
                        ) ||
                        groupIsHighDetail(
                            info.secondaryGroup,
                            groups,
                            remappedGroups
                        );
                }
            }
            else {
                matches = groupMatches(
                    info.targetGroup,
                    mode,
                    groups,
                    remappedGroups
                );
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

        log::info(
            "{}: checked {}, selected {}, skipped {} Edit Area EID triggers, "
            "{} Stop ControlID triggers, "
            "{} Re-Target AdvFollow Target ControlID triggers, "
            "{} remapped Spawn triggers, {} triggers affected by remapping. "
            "{} group IDs were marked unsafe.",
            mode == ScanMode::HighDetail
                ? "HD Trigger Finder"
                : "Empty Group Finder",
            checkedTriggers,
            selectedTriggers,
            skippedEIDTriggers,
            skippedStopControlID,
            skippedRetargetControlID,
            skippedRemappedSpawnTriggers,
            skippedAffectedTriggers,
            remappedGroups.size()
        );
    }

    void setStartPositions(LevelEditorLayer* editor) {
        if (!editor || !editor->m_editorUI || !editor->m_objects ||
            !editor->m_level || !editor->m_levelSettings) {
            log::warn("Set Startpos: editor is not ready.");
            return;
        }

        bool isPlatformer = editor->m_levelSettings->m_platformerMode;

        // Gather all Start Positions and calculate their percentages first.
        std::vector<std::pair<StartPosObject*, float>> startPositions;

        for (auto* object : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (!object || object->m_objectID != 31)
                continue;

            auto startPos = static_cast<StartPosObject*>(object);

            if (!startPos->m_startSettings)
                continue;

            float percent = 0.f;

            if (!isPlatformer)
                percent = getStartPosPercent(editor, startPos);

            startPositions.emplace_back(startPos, percent);
        }

        CCArray* selection = CCArray::create();

        int checked = 0;
        int changed = 0;
        int named = 0;
        int skippedNames = 0;

        for (const auto& entry : startPositions) {
            auto startPos = entry.first;
            float percentValue = entry.second;

            checked++;

            auto settings = startPos->m_startSettings;
            bool wasChanged = false;

            // Enable Inactive.
            if (!settings->m_disableStartPos) {
                settings->m_disableStartPos = true;
                wasChanged = true;
            }

            // Enable Online.
            if (!settings->m_online) {
                settings->m_online = true;
                wasChanged = true;
            }

            // Do not assign percentage names in Platformer levels.
            if (!isPlatformer && !hasStartPosName(startPos)) {
                if (!std::isfinite(percentValue)) {
                    skippedNames++;
                }
                else {
                    int percent = static_cast<int>(
                        std::floor(percentValue)
                    );

                    settings->m_startPosName =
                        utils::base64::encode(
                            fmt::format("{}%", percent)
                        );

                    wasChanged = true;
                    named++;
                }
            }

            if (wasChanged) {
                selection->addObject(startPos);
                changed++;
            }
        }

        if (changed > 0) {
            editor->m_editorUI->deselectAll();
            editor->m_editorUI->selectObjects(selection, true);

            editor->m_editorUI->updateButtons();
            editor->m_editorUI->updateSpecialUIElements();
        }

        log::info(
            "Set Startpos: checked {}, changed {}, named {}, skipped {} names.",
            checked,
            changed,
            named,
            skippedNames
        );
    }
}

class $modify(TriggerFinderLevelEditorLayer, LevelEditorLayer) {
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

        auto startPosButton = makeButton(
            "Set Startpos",
            menu_selector(TriggerFinderPauseLayer::onSetStartpos)
        );

        hdButton->setPosition({0.f, 19.f});
        emptyButton->setPosition({0.f, -19.f});
        startPosButton->setPosition({0.f, -57.f});

        menu->addChild(hdButton);
        menu->addChild(emptyButton);
        menu->addChild(startPosButton);

        this->addChild(menu, 100);

        return true;
    }

    void onFindHD(CCObject*) {
        runScan(m_editorLayer, ScanMode::HighDetail);
    }

    void onFindEmptyGroups(CCObject*) {
        runScan(m_editorLayer, ScanMode::EmptyGroups);
    }

    void onSetStartpos(CCObject*) {
        setStartPositions(m_editorLayer);
    }
};
