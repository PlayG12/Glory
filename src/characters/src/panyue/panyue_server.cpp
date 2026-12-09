#include "glory/characters/panyue/panyue_server.h"

#include <cmath>

#include "glory/shared/config.h"

namespace glory::characters::panyue {
namespace {

float target_judge_radius() {
    return config::kTargetRadius * (1.0f - config::kTargetHitDepthRatio);
}

} // namespace

float compute_shield_bash_hit_delay(Vec2 caster, float aim_angle, Vec2 target, float range,
                                    float half_width, float hit_delay) {
    const float judge = target_judge_radius();
    const Vec2 forward{std::cos(aim_angle), std::sin(aim_angle)};
    const Vec2 side{-forward.y, forward.x};
    const Vec2 delta = target - caster;
    // 以施法者为起点、朝向前方的矩形判定
    const float along = delta.x * forward.x + delta.y * forward.y;
    const float lateral = std::abs(delta.x * side.x + delta.y * side.y);
    if (along < -judge || along > range + judge) {
        return -1.0f;
    }
    if (lateral > half_width + judge) {
        return -1.0f;
    }
    return hit_delay;
}

} // namespace glory::characters::panyue
