#include "glory/characters/raine/raine_server.h"

#include <cmath>

#include "glory/shared/config.h"

namespace glory::characters::raine {
namespace {

float target_judge_radius() {
    return config::kTargetRadius * (1.0f - config::kTargetHitDepthRatio);
}

float point_segment_distance(Vec2 point, Vec2 start, Vec2 end) {
    const Vec2 segment = end - start;
    const float length_sq = segment.length_squared();
    float t = 0.0f;
    if (length_sq > 1e-6f) {
        t = ((point.x - start.x) * segment.x + (point.y - start.y) * segment.y) / length_sq;
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    }
    const Vec2 closest = start + segment * t;
    return (point - closest).length();
}

} // namespace

float compute_melee_arc_hit_delay(Vec2 caster, float aim_angle, Vec2 target, float range,
                                  float half_angle_radians, float hit_delay) {
    const Vec2 to_target = target - caster;
    const float distance = to_target.length();
    if (distance > range + target_judge_radius()) {
        return -1.0f;
    }
    if (distance <= 0.001f) {
        return hit_delay;
    }
    const float target_angle = std::atan2(to_target.y, to_target.x);
    float delta = target_angle - aim_angle;
    delta = std::atan2(std::sin(delta), std::cos(delta));
    if (std::abs(delta) > half_angle_radians) {
        return -1.0f;
    }
    return hit_delay;
}

bool dash_hits_target(Vec2 start, Vec2 end, float width, Vec2 target) {
    return point_segment_distance(target, start, end) <=
           width * 0.5f + target_judge_radius();
}

} // namespace glory::characters::raine
