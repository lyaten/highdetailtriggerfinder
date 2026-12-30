#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <cstring>
#include <cstdint>

using namespace geode::prelude;

namespace {
    template <typename T>
    T readOffset(const void* object, size_t offset) {
        T value{};
        std::memcpy(
            &value,
            reinterpret_cast<const uint8_t*>(object) + offset,
            sizeof(T)
        );
        return value;
    }

    template <typename T>
    void writeOffset(void* object, size_t offset, T value) {
        std::memcpy(
            reinterpret_cast<uint8_t*>(object) + offset,
            &value,
            sizeof(T)
        );
    }

    struct ShakeState {
        bool active = false;
        float duration = 0.f;
        float strength = 0.f;
        float interval = 0.f;
    };
}

class $modify(PracticeShakeFix, PlayLayer) {
    void resetLevel() {
        if (
            !Mod::get()->getSettingValue<bool>(
                "fix-practice-shake-animate"
            ) ||
            !m_isPracticeMode
        ) {
            PlayLayer::resetLevel();
            return;
        }

        // Save the current camera shake state.
        ShakeState shake;

        shake.active = readOffset<uint8_t>(this, 1221) != 0;
        shake.duration = readOffset<float>(this, 1224);
        shake.strength = readOffset<float>(this, 1228);
        shake.interval = readOffset<float>(this, 1232);

        PlayLayer::resetLevel();

        // Restore the remaining camera shake.
        if (
            shake.active &&
            shake.duration > 0.f &&
            shake.strength > 0.f
        ) {
            this->shakeCamera(
                shake.duration,
                shake.strength,
                shake.interval
            );

            writeOffset<uint8_t>(this, 1221, 1);
        }
    }
};
