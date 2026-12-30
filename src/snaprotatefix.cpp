#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <cmath>

using namespace geode::prelude;

class $modify(SnapRotateFix, LevelEditorLayer) {
    float rotationForSlopeNearObject(GameObject* object) {
        float rotation =
            LevelEditorLayer::rotationForSlopeNearObject(object);

        if (!Mod::get()->getSettingValue<bool>("fix-wide-slope-snap-rotate"))
            return rotation;

        // Replace the inaccurate 26-degree wide slope angle.
        if (std::abs(std::abs(rotation) - 26.0f) < 0.01f) {
            return std::copysign(26.565f, rotation);
        }

        return rotation;
    }
};
