#pragma once

#include "glory/shared/math.h"

namespace glory::characters::panyue {

// 普通攻击盾击：目标是否落在身前矩形范围内，命中返回盾击到目标的时刻（秒）
float compute_shield_bash_hit_delay(Vec2 caster, float aim_angle, Vec2 target, float range,
                                    float half_width, float hit_delay);

} // namespace glory::characters::panyue
