#pragma once

#include "glory/shared/math.h"

namespace glory::characters::raine {

// 普通攻击雷刃：目标是否落在朝向的扇形范围内，命中返回扫到目标的时刻（秒）
float compute_melee_arc_hit_delay(Vec2 caster, float aim_angle, Vec2 target, float range,
                                  float half_angle_radians, float hit_delay);

// 冲刺路径是否扫过目标
bool dash_hits_target(Vec2 start, Vec2 end, float width, Vec2 target);

} // namespace glory::characters::raine
