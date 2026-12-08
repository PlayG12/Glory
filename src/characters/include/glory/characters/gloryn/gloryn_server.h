#pragma once

#include "glory/shared/math.h"

namespace glory::characters::gloryn {

// 普通攻击：沿 150° 横扫逐步检测刀锋（从施法者到射程的线段）触碰目标判定圆的时刻，
// 返回首次触碰的时刻（秒）；返回 <0 表示本次横扫扫不到目标。
float compute_target_hit_delay(Vec2 player_position, float aim_angle, Vec2 target_position);

// 圆形范围（法阵 / 爆发）是否命中目标判定圆
bool circle_hits_target(Vec2 center, float radius, Vec2 target);

// 冲刺路径是否命中目标判定圆
bool path_hits_target(Vec2 start, Vec2 end, Vec2 target);

// Q 主要技能：把施法点截断到最远释放距离，并限制在世界范围内
Vec2 compute_zone_center(Vec2 caster_position, Vec2 cast_position);

// E 次要技能：从起点沿朝向冲刺后的落点
Vec2 compute_dash_end(Vec2 start, float aim_angle);

} // namespace glory::characters::gloryn
