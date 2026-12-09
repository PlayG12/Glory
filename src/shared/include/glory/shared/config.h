#pragma once

#include <cstdint>

namespace glory::config {

constexpr uint16_t kProtocolVersion = 14;
constexpr uint16_t kDefaultPort = 7777;

constexpr int kMaxClients = 32;
constexpr int kMaxPlayers = 64;
constexpr int kChannelCount = 2;

constexpr int kTickRate = 60;
constexpr int kSnapshotRate = 30;

constexpr float kWorldWidth = 1280.0f;
constexpr float kWorldHeight = 720.0f;
constexpr float kPlayerRadius = 18.0f;
// 网格边长 80px = 1m，2.5m/s 即 200px/s
constexpr float kPlayerSpeed = 200.0f;

constexpr float kNormalAttackArcDegrees = 150.0f;
constexpr float kNormalAttackCooldown = 0.8f;
constexpr float kNormalAttackRange = 88.0f; // 1.1m（80px = 1m）
// 横扫扫完整个 150° 的时间，服务器判定受击时刻与客户端表现共用
constexpr float kNormalAttackSweepSeconds = 0.09f;

constexpr float kTargetRadius = 24.0f;
constexpr float kTargetHitFlash = 0.15f;
// 攻击至少覆盖目标半径的 1/3 才判定命中
constexpr float kTargetHitDepthRatio = 1.0f / 3.0f;
// 靶子基础血量与防御（受击归零后重置）
constexpr float kTargetMaxHealth = 2000.0f;
constexpr float kTargetDefense = 0.0f;
// 对局中基础法力恢复（每分钟）
constexpr float kBaseManaRegenPerMinute = 50.0f;

// 感电：每层提升对该目标的伤害，并限制最大层数
constexpr float kElectroDamagePerStack = 0.05f;
constexpr int kElectroMaxStacks = 3;

// 次要技能 E：向朝向冲刺 4m，路径碰撞造成伤害
constexpr float kSkillDashDistance = 320.0f;
constexpr float kSkillDashCooldown = 4.0f;

// 主要技能 Q：鼠标位置召唤半径 1.4m 法阵，最远释放距离 5m
constexpr float kSkillZoneRadius = 112.0f;
constexpr float kSkillZoneMaxCastDistance = 400.0f;
constexpr float kSkillZoneCooldown = 8.0f;

// 核心技能 R：自身半径 1.2m 范围伤害
constexpr float kUltimateRadius = 96.0f;
constexpr float kUltimateCooldown = 15.0f;

constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 720;

constexpr uint8_t kChannelControl = 0;
constexpr uint8_t kChannelState = 1;

} // namespace glory::config
