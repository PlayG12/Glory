#include "glory/characters/meilun/meilun_server.h"

#include <cmath>

#include "glory/shared/config.h"

namespace glory::characters::meilun {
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

float compute_projectile_hit_delay(Vec2 caster, float aim_angle, Vec2 target, float range,
                                   float width, float speed) {
    const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const Vec2 to_target = target - caster;
    const float along = to_target.x * direction.x + to_target.y * direction.y;
    if (along < 0.0f || along > range || speed <= 0.0f) {
        return -1.0f;
    }
    const Vec2 closest = caster + direction * along;
    if ((target - closest).length() > width * 0.5f + target_judge_radius()) {
        return -1.0f;
    }
    return along / speed;
}

bool beam_hits_target(Vec2 origin, float aim_angle, float length, float width, Vec2 target) {
    const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const Vec2 end = origin + direction * length;
    return point_segment_distance(target, origin, end) <=
           width * 0.5f + target_judge_radius();
}

bool wall_hits_target(Vec2 center, float aim_angle, float width, Vec2 target) {
    const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const Vec2 perpendicular{-direction.y, direction.x};
    const Vec2 a = center - perpendicular * (width * 0.5f);
    const Vec2 b = center + perpendicular * (width * 0.5f);
    // 为高速移动的墙留出一点厚度，避免穿透
    return point_segment_distance(target, a, b) <= target_judge_radius() + 8.0f;
}

} // namespace glory::characters::meilun
