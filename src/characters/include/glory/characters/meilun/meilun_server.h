#pragma once

#include "glory/shared/math.h"

namespace glory::characters::meilun {

// 普通攻击水结晶：沿朝向的投射物命中延迟（秒），返回 <0 表示不命中
float compute_projectile_hit_delay(Vec2 caster, float aim_angle, Vec2 target, float range,
                                   float width, float speed);

// 引导光束是否覆盖目标
bool beam_hits_target(Vec2 origin, float aim_angle, float length, float width, Vec2 target);

// 推进到指定位置的波浪墙是否扫过目标
bool wall_hits_target(Vec2 center, float aim_angle, float width, Vec2 target);

} // namespace glory::characters::meilun
