#include "glory/characters/gloryn/gloryn_server.h"

#include <cmath>

#include "glory/shared/config.h"

namespace glory::characters::gloryn {
namespace {

// 有效判定半径：攻击至少覆盖目标半径的 1/3 才判定命中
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

float compute_target_hit_delay(Vec2 player_position, float aim_angle, Vec2 target_position) {
    constexpr float kPi = 3.14159265359f;
    constexpr int kSteps = 300; // 150° / 0.5°
    const float half_span = config::kNormalAttackArcDegrees * kPi / 360.0f;
    const float effective_radius = target_judge_radius();
    const float effective_sq = effective_radius * effective_radius;
    const Vec2 to_target = target_position - player_position;

    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float angle = aim_angle - half_span + 2.0f * half_span * t;
        const Vec2 direction{std::cos(angle), std::sin(angle)};

        float along = to_target.x * direction.x + to_target.y * direction.y;
        along = along < 0.0f
                    ? 0.0f
                    : (along > config::kNormalAttackRange ? config::kNormalAttackRange : along);

        const Vec2 closest = player_position + direction * along;
        const Vec2 offset = target_position - closest;
        if (offset.length_squared() <= effective_sq) {
            return t * config::kNormalAttackSweepSeconds;
        }
    }
    return -1.0f;
}

bool circle_hits_target(Vec2 center, float radius, Vec2 target) {
    return (target - center).length() <= radius + target_judge_radius();
}

bool path_hits_target(Vec2 start, Vec2 end, Vec2 target) {
    // 冲刺路径判定：与普通攻击一致，需覆盖目标半径的 1/3 才算命中
    return point_segment_distance(target, start, end) <=
           config::kPlayerRadius + target_judge_radius();
}

Vec2 compute_zone_center(Vec2 caster_position, Vec2 cast_position) {
    Vec2 center = cast_position;
    if (!std::isfinite(center.x) || !std::isfinite(center.y)) {
        center = caster_position;
    }
    // 超过最远释放距离时，落在朝鼠标方向的最大距离处
    const Vec2 offset = center - caster_position;
    const float cast_distance = offset.length();
    if (cast_distance > config::kSkillZoneMaxCastDistance) {
        center = caster_position + offset * (config::kSkillZoneMaxCastDistance / cast_distance);
    }
    center.x = clampf(center.x, 0.0f, config::kWorldWidth);
    center.y = clampf(center.y, 0.0f, config::kWorldHeight);
    return center;
}

Vec2 compute_dash_end(Vec2 start, float aim_angle) {
    const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    return clamp_to_world(start + direction * config::kSkillDashDistance, config::kPlayerRadius,
                          config::kWorldWidth, config::kWorldHeight);
}

} // namespace glory::characters::gloryn
