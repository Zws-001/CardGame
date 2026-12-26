#pragma once

namespace frontend::ui {

constexpr bool expandWidth(float width, float height, float designWidth, float designHeight) {
    return width * designHeight >= height * designWidth;
}

struct TouchPress {
    static constexpr float threshold = 18.f;
    static constexpr float holdDelay = .35f;
    bool moved = false;
    bool shown = false;

    bool beginMove(float distance) {
        if (moved || distance <= threshold) return false;
        moved = true;
        return true;
    }

    bool canRelease(float distance, bool draggable) const {
        return moved ? draggable : !shown && distance <= threshold;
    }
};

constexpr bool returnToHand(float localY, float cardHeight) {
    return localY <= cardHeight * .5f + 45.f;
}

}  // namespace frontend::ui
