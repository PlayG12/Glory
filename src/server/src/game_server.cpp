#include "game_server.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "glory/characters/registry.h"
#include "glory/engine/log.h"
#include "glory/shared/config.h"
#include "glory/shared/stats.h"

namespace glory {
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

// 引导技能按阶段返回当前每秒耗蓝
float channel_mana_per_second(const characters::SkillMetadata& skill, float elapsed) {
    float accumulated = 0.0f;
    for (int i = 0; i < skill.mana_phase_count; ++i) {
        accumulated += skill.mana_phase_seconds[i];
        if (elapsed < accumulated) {
            return skill.mana_phase_per_second[i];
        }
    }
    return skill.mana_phase_count > 0
               ? skill.mana_phase_per_second[skill.mana_phase_count - 1]
               : 0.0f;
}

bool beam_hits(Vec2 origin, float aim_angle, float length, float width, Vec2 target) {
    const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    return point_segment_distance(target, origin, origin + direction * length) <=
           width * 0.5f + target_judge_radius();
}

bool wall_hits(Vec2 center, float aim_angle, float width, Vec2 target) {
    const Vec2 direction{std::cos(aim_angle), std::sin(aim_angle)};
    const Vec2 perpendicular{-direction.y, direction.x};
    return point_segment_distance(target, center - perpendicular * (width * 0.5f),
                                  center + perpendicular * (width * 0.5f)) <=
           target_judge_radius() + 8.0f;
}

// 一段移动轨迹是否扫过目标（用于回旋水刃等高速投射物）
bool segment_hits(Vec2 start, Vec2 end, float width, Vec2 target) {
    return point_segment_distance(target, start, end) <=
           width * 0.5f + target_judge_radius();
}

} // namespace

bool GameServer::start(uint16_t port, int max_clients) {
    if (!net_.start_server(port, max_clients)) {
        return false;
    }
    port_ = port;
    return true;
}

void GameServer::stop() {
    net_.stop();
}

bool GameServer::kick_player(uint32_t player_id) {
    if (players_.find(player_id) == players_.end()) {
        return false;
    }
    net_.disconnect(player_id);
    return true;
}

void GameServer::log_player_list() const {
    if (players_.empty()) {
        log_info("当前没有玩家在线");
        return;
    }

    log_info("在线玩家（%zu 人）：", players_.size());
    for (const auto& [id, player] : players_) {
        log_info("  #%u  位置 (%.1f, %.1f)  朝向 %.1f°", static_cast<unsigned>(id),
                 static_cast<double>(player.position.x),
                 static_cast<double>(player.position.y),
                 static_cast<double>(player.aim_angle * 180.0f / 3.14159265359f));
    }
}

void GameServer::set_surroundings(net::SurroundingsType type) {
    surroundings_ = type;
    broadcast_surroundings();
}

void GameServer::broadcast_surroundings() {
    const std::vector<uint8_t> packet =
        net::encode_surroundings(net::Surroundings{surroundings_});
    for (const auto& entry : players_) {
        net_.send(entry.first, packet.data(), packet.size(), true, config::kChannelControl);
    }
}

float GameServer::effective_attack(const Player& player) const {
    // 当前攻击力 = 基础攻击力 ×（1 + 自身攻击增益）
    float attack = player.base_attack_power * (1.0f + player.buff_attack_ratio);
    // 天赋「熔火之躯」：生命低于 50% 时攻击力额外 +15%
    if (has_talent(player, "gloryn", 2) && player.max_health > 0.0f &&
        player.health < player.max_health * 0.5f) {
        attack *= 1.15f;
    }
    return attack;
}

float GameServer::compute_damage_from_attack(float attack_power, float damage_ratio,
                                             float extra_multiplier) const {
    const float attack = attack_power * damage_ratio * extra_multiplier;
    const float base = stats::compute_base_damage(attack, config::kTargetDefense, 0.0f);
    return stats::compute_final_damage(base, 0.0f, false, 1.0f);
}

float GameServer::compute_skill_damage(const Player& player, float damage_ratio) const {
    return compute_damage_from_attack(effective_attack(player), damage_ratio);
}

void GameServer::apply_damage_from_attack(float attack_power, float damage_ratio,
                                          float extra_multiplier) {
    const float damage = compute_damage_from_attack(attack_power, damage_ratio, extra_multiplier);
    target_health_ -= damage;
    if (target_health_ <= 0.0f) {
        // 靶子血量归零后重置，保持可无限练习
        target_health_ = config::kTargetMaxHealth;
    }
}

void GameServer::apply_target_damage(const Player& player, float damage_ratio,
                                     float extra_multiplier) {
    // 技能只对敌方目标结算伤害，永远不伤及施法者自己与友军。
    // 当前场景中唯一敌方目标为中央靶子，因此这里只会扣靶子血量。
    apply_damage_from_attack(effective_attack(player), damage_ratio, extra_multiplier);
}

float GameServer::electro_multiplier() const {
    return 1.0f + target_electro_per_stack_ * static_cast<float>(target_electro_stacks_);
}

void GameServer::apply_electro(int stacks, float duration, int max_stacks, float per_stack) {
    if (stacks <= 0 || duration <= 0.0f) {
        return;
    }
    target_electro_per_stack_ = per_stack;
    target_electro_stacks_ =
        (std::min)((std::max)(1, max_stacks), target_electro_stacks_ + stacks);
    target_electro_remaining_ = duration;
}

void GameServer::apply_slow(float ratio, float duration) {
    if (duration <= 0.0f) {
        return;
    }
    target_slow_ratio_ = ratio;
    target_slow_remaining_ = duration;
}

void GameServer::apply_flat_damage(float amount) {
    if (amount <= 0.0f) {
        return;
    }
    target_health_ -= amount;
    if (target_health_ <= 0.0f) {
        target_health_ = config::kTargetMaxHealth;
    }
}

bool GameServer::has_talent(const Player& player, const char* character_id,
                            int talent_index) const {
    if (player.talent_id != talent_index) {
        return false;
    }
    const auto& id =
        characters::character_at(static_cast<int>(player.character_id)).metadata().id;
    return std::strcmp(id, character_id) == 0;
}

float GameServer::skill_damage_multiplier(const Player& player) const {
    // 天赋「焚心」：技能伤害 +12%
    return has_talent(player, "gloryn", 0) ? 1.12f : 1.0f;
}

float GameServer::talent_q_cooldown_multiplier(const Player& player) const {
    // 天赋「疾风步」：Q 冷却 -15%
    return has_talent(player, "raine", 1) ? 0.85f : 1.0f;
}

int GameServer::talent_electro_max_stacks(const Player& player) const {
    // 天赋「蓄雷」：感电上限提升至 4 层
    return has_talent(player, "raine", 0) ? 4 : config::kElectroMaxStacks;
}

float GameServer::talent_electro_per_stack(const Player& player) const {
    // 天赋「蓄雷」：每层增伤提升至 6%
    return has_talent(player, "raine", 0) ? 0.06f : config::kElectroDamagePerStack;
}

void GameServer::on_skill_hit(const Player& player) {
    // 天赋「潮汐共鸣」：技能命中使目标减速 20%
    if (has_talent(player, "meilun", 0)) {
        apply_slow(0.20f, 1.5f);
    }
}

bool GameServer::is_character(const Player& player, const char* character_id) const {
    const auto& id =
        characters::character_at(static_cast<int>(player.character_id)).metadata().id;
    return std::strcmp(id, character_id) == 0;
}

int GameServer::rock_max_stacks(const Player& player) const {
    // 天赋「山岳之魂」：岩甲上限提升至 4 层
    return has_talent(player, "panyue", 0) ? 4 : 3;
}

void GameServer::gain_rock_stack(Player& player) {
    if (!is_character(player, "panyue")) {
        return;
    }
    player.rock_stacks = (std::min)(rock_max_stacks(player), player.rock_stacks + 1);
    player.rock_remaining = 8.0f;
}

void GameServer::end_channel(Player& player) {
    if (!player.channeling) {
        return;
    }
    player.channeling = false;
    const auto& skills = characters::character_at(player.character_id).metadata().skills;
    const float cooldown = skills[player.channel_slot].cooldown;
    if (player.channel_slot == static_cast<int>(characters::SkillSlot::SkillQ)) {
        player.skill_q_cooldown = cooldown;
    } else if (player.channel_slot == static_cast<int>(characters::SkillSlot::SkillE)) {
        player.skill_e_cooldown = cooldown;
    } else if (player.channel_slot == static_cast<int>(characters::SkillSlot::SkillR)) {
        player.skill_r_cooldown = cooldown;
    }
}

void GameServer::apply_character_to_player(Player& player) {
    const auto& character = characters::character_at(static_cast<int>(player.character_id));
    // 天赋带来的固定面板加成
    stats::BonusStats bonus;
    if (has_talent(player, "gloryn", 2)) {
        bonus.health_flat += 200.0f;
        bonus.defense_flat += 20.0f;
    }
    if (has_talent(player, "meilun", 1)) {
        bonus.mana_flat += 60.0f;
        bonus.mana_regen_ratio += 0.20f;
    }
    const auto character_stats = stats::compute_character_stats(character.definition(), bonus);
    player.max_mana = character_stats.max_mana;
    player.mana = character_stats.max_mana;
    player.max_health = character_stats.max_health;
    player.health = character_stats.max_health;
    player.mana_regen_per_second = character_stats.mana_regen / 60.0f;
    // 缓存基础面板，供持续增益计算使用
    player.base_attack_power = character_stats.attack_power;
    player.base_defense_power = character_stats.defense_power;
    player.base_move_speed = character_stats.move_speed;
    if (has_talent(player, "raine", 1)) {
        player.base_move_speed *= 1.08f; // 天赋「疾风步」
    }

    // 切换角色时清空旧角色的持续法阵与增益
    player.zone_remaining = 0.0f;
    player.zone_target_inside = false;
    player.buff_remaining = 0.0f;
    player.buff_attack_ratio = 0.0f;
    player.buff_defense_ratio = 0.0f;
    player.buff_move_speed_ratio = 0.0f;
    player.channeling = false;
    player.channel_elapsed = 0.0f;
    player.channel_tick_timer = 0.0f;
    // 切换角色后重置冷却与普攻状态，避免继承旧角色的计时
    player.attack_cooldown = 0.0f;
    player.skill_q_cooldown = 0.0f;
    player.skill_e_cooldown = 0.0f;
    player.skill_r_cooldown = 0.0f;
    player.attack_active = false;
    player.attack_elapsed = 0.0f;
    player.attack_hit_delay = -1.0f;
    player.attack_hit_done = false;
    // 切换角色时清空岩甲与光环
    player.rock_stacks = 0;
    player.rock_remaining = 0.0f;
    player.aura_remaining = 0.0f;
    player.aura_tick_timer = 0.0f;
    player.aura_tick_interval = 0.0f;
    player.aura_radius = 0.0f;
    player.aura_damage_ratio = 0.0f;
    player.aura_slow_ratio = 0.0f;
    player.aura_slow_duration = 0.0f;
}

void GameServer::update(float dt) {
    NetEvent event;
    while (net_.poll(event, 0)) {
        handle_event(event);
    }

    // 推进玩家移动，move 已由客户端输入归一化到单位圆内
    for (auto& [id, player] : players_) {
        const float move_speed = player.base_move_speed * (1.0f + player.buff_move_speed_ratio);
        const Vec2 velocity = player.move * (move_speed * dt);
        player.position = clamp_to_world(player.position + velocity, config::kPlayerRadius,
                                         config::kWorldWidth, config::kWorldHeight);
        player.attack_cooldown =
            player.attack_cooldown > dt ? player.attack_cooldown - dt : 0.0f;
        player.skill_q_cooldown =
            player.skill_q_cooldown > dt ? player.skill_q_cooldown - dt : 0.0f;
        player.skill_e_cooldown =
            player.skill_e_cooldown > dt ? player.skill_e_cooldown - dt : 0.0f;
        player.skill_r_cooldown =
            player.skill_r_cooldown > dt ? player.skill_r_cooldown - dt : 0.0f;

        // 法力按每分钟恢复速度持续回复，上限为最大法力
        if (player.mana < player.max_mana) {
            player.mana = (std::min)(player.max_mana,
                                     player.mana + player.mana_regen_per_second * dt);
        }

        // R 自身增益倒计时，结束后清空加成
        if (player.buff_remaining > 0.0f) {
            player.buff_remaining -= dt;
            if (player.buff_remaining <= 0.0f) {
                player.buff_remaining = 0.0f;
                player.buff_attack_ratio = 0.0f;
                player.buff_defense_ratio = 0.0f;
                player.buff_move_speed_ratio = 0.0f;
            }
        }

        // 磐岳：岩甲持续时间
        if (player.rock_remaining > 0.0f) {
            player.rock_remaining -= dt;
            if (player.rock_remaining <= 0.0f) {
                player.rock_remaining = 0.0f;
                player.rock_stacks = 0;
            }
        }

        // 磐岳：磐石壁垒光环（跟随施法者）
        if (player.aura_remaining > 0.0f) {
            player.aura_remaining -= dt;
            player.aura_tick_timer += dt;
            const float aura_judge =
                config::kTargetRadius * (1.0f - config::kTargetHitDepthRatio);
            while (player.aura_tick_interval > 0.0f &&
                   player.aura_tick_timer >= player.aura_tick_interval) {
                player.aura_tick_timer -= player.aura_tick_interval;
                if ((target_position_ - player.position).length() <=
                    player.aura_radius + aura_judge) {
                    target_hit_flash_ = config::kTargetHitFlash;
                    apply_target_damage(player, player.aura_damage_ratio,
                                        skill_damage_multiplier(player));
                    if (player.aura_slow_duration > 0.0f) {
                        apply_slow(player.aura_slow_ratio, player.aura_slow_duration);
                    }
                    // 天赋「地脉涌动」：岩刺命中减少裂地波冷却并回复法力
                    if (has_talent(player, "panyue", 1)) {
                        player.skill_q_cooldown =
                            (std::max)(0.0f, player.skill_q_cooldown - 0.5f);
                        player.mana = (std::min)(player.max_mana, player.mana + 5.0f);
                    }
                }
            }
            if (player.aura_remaining <= 0.0f) {
                player.aura_remaining = 0.0f;
                player.aura_tick_timer = 0.0f;
                player.aura_tick_interval = 0.0f;
                player.aura_radius = 0.0f;
                player.aura_damage_ratio = 0.0f;
                player.aura_slow_ratio = 0.0f;
                player.aura_slow_duration = 0.0f;
            }
        }

        // Q 持续法阵：目标进入或离开法阵时结算二次伤害
        if (player.zone_remaining > 0.0f) {
            player.zone_remaining = (std::max)(0.0f, player.zone_remaining - dt);
            const float judge_radius =
                config::kTargetRadius * (1.0f - config::kTargetHitDepthRatio);
            const bool inside = (target_position_ - player.zone_center).length() <=
                                player.zone_radius + judge_radius;
            if (inside != player.zone_target_inside) {
                player.zone_target_inside = inside;
                target_hit_flash_ = config::kTargetHitFlash;
                apply_target_damage(player, player.zone_secondary_ratio,
                                    skill_damage_multiplier(player));
            }
        }

        // 引导技能：按阶段耗蓝并按间隔结算光束伤害
        if (player.channeling) {
            const auto& skills = characters::character_at(player.character_id).metadata().skills;
            const auto& skill = skills[player.channel_slot];
            player.channel_elapsed += dt;
            const float per_second = channel_mana_per_second(skill, player.channel_elapsed);
            const float cost = per_second * dt;
            if (player.channel_elapsed >= skill.duration || player.mana < cost) {
                end_channel(player);
            } else {
                player.mana -= cost;
                if (skill.effect == characters::SkillEffectKind::ChannelBeam &&
                    skill.tick_interval > 0.0f) {
                    player.channel_tick_timer += dt;
                    if (player.channel_tick_timer >= skill.tick_interval) {
                        player.channel_tick_timer -= skill.tick_interval;
                        if (beam_hits(player.position, player.aim_angle, skill.range, skill.width,
                                      target_position_)) {
                            target_hit_flash_ = config::kTargetHitFlash;
                            apply_target_damage(player, skill.damage_ratio,
                                                skill_damage_multiplier(player));
                        }
                    }
                }
            }
        }

        // 横扫推进：刀锋扫到目标位置时才结算受击
        if (!player.attack_active) {
            continue;
        }
        player.attack_elapsed += dt;
        if (!player.attack_hit_done && player.attack_hit_delay >= 0.0f &&
            player.attack_elapsed >= player.attack_hit_delay) {
            player.attack_hit_done = true;
            target_hit_flash_ = config::kTargetHitFlash;
            const auto& character = characters::character_at(player.character_id);
            const auto& normal_skill =
                character.metadata()
                    .skills[static_cast<int>(characters::SkillSlot::NormalAttack)];
            float ratio = normal_skill.damage_ratio;
            // 感电增伤按命中前的层数结算
            const float extra = electro_multiplier();
            // 普攻消耗一层感电，并追加雷电伤害
            if (normal_skill.consume_stack_bonus > 0.0f && target_electro_stacks_ > 0) {
                target_electro_stacks_ -= 1;
                ratio += normal_skill.consume_stack_bonus;
                if (target_electro_stacks_ <= 0) {
                    target_electro_remaining_ = 0.0f;
                }
            }
            // 磐岳：盾击消耗全部岩甲，每层追加震荡伤害
            int consumed_rock = 0;
            if (is_character(player, "panyue") && player.rock_stacks > 0) {
                consumed_rock = player.rock_stacks;
                player.rock_stacks = 0;
                player.rock_remaining = 0.0f;
                // 天赋「山岳之魂」：每层追加伤害提升至 25%
                const float per_stack = has_talent(player, "panyue", 0) ? 0.25f : 0.20f;
                ratio += per_stack * static_cast<float>(consumed_rock);
            }
            apply_target_damage(player, ratio, extra);
            if (consumed_rock > 0) {
                apply_slow(0.20f, 1.5f);
                // 天赋「余震」：每层追加最大生命伤害并减少裂地波冷却
                if (has_talent(player, "panyue", 2)) {
                    apply_flat_damage(config::kTargetMaxHealth * 0.01f *
                                      static_cast<float>(consumed_rock));
                    player.skill_q_cooldown = (std::max)(
                        0.0f, player.skill_q_cooldown - static_cast<float>(consumed_rock));
                }
            }
            // 天赋「余烬」：普攻命中额外造成目标最大生命 2% 的火焰伤害
            if (has_talent(player, "gloryn", 1)) {
                apply_flat_damage(config::kTargetMaxHealth * 0.02f);
            }
        }
        // 投射物类普攻需要等飞行时间，不能用固定横扫时长截断
        const float attack_duration =
            (std::max)(config::kNormalAttackSweepSeconds,
                       player.attack_hit_delay >= 0.0f ? player.attack_hit_delay : 0.0f);
        if (player.attack_elapsed >= attack_duration) {
            player.attack_active = false;
        }
    }

    // 推进技能效果：移动波浪墙与持续法阵
    for (auto it = effects_.begin(); it != effects_.end();) {
        if (it->kind == ActiveEffect::Kind::Wave) {
            const Vec2 direction{std::cos(it->aim_angle), std::sin(it->aim_angle)};
            const float step = it->speed * dt;
            it->position += direction * step;
            it->traveled += step;
            if (!it->hit_done && wall_hits(it->position, it->aim_angle, it->width,
                                           target_position_)) {
                it->hit_done = true;
                target_hit_flash_ = config::kTargetHitFlash;
                apply_damage_from_attack(it->attack_power, it->damage_ratio);
                if (it->tidal_slow_on_hit) {
                    apply_slow(0.20f, 1.5f);
                }
                if (it->stun_duration > 0.0f) {
                    target_stun_remaining_ =
                        (std::max)(target_stun_remaining_, it->stun_duration);
                }
                if (it->slow_duration > 0.0f) {
                    apply_slow(it->slow_ratio, it->slow_duration);
                }
                if (it->debuff_duration > 0.0f) {
                    target_mana_regen_debuff_remaining_ = it->debuff_duration;
                    target_mana_regen_multiplier_ = 1.0f - it->mana_regen_debuff_ratio;
                }
            }
            if (it->traveled >= it->length) {
                it = effects_.erase(it);
                continue;
            }
        } else if (it->kind == ActiveEffect::Kind::Boomerang) {
            // 回旋水刃：去程与回程各结算一次，回程命中附加减速
            const Vec2 previous = it->position;
            if (!it->returning) {
                const Vec2 direction{std::cos(it->aim_angle), std::sin(it->aim_angle)};
                const float step = it->speed * dt;
                it->position += direction * step;
                it->traveled += step;
                if (!it->outbound_hit_done &&
                    segment_hits(previous, it->position, it->width, target_position_)) {
                    it->outbound_hit_done = true;
                    target_hit_flash_ = config::kTargetHitFlash;
                    apply_damage_from_attack(it->attack_power, it->damage_ratio);
                    if (it->tidal_slow_on_hit) {
                        apply_slow(0.20f, 1.5f);
                    }
                }
                if (it->traveled >= it->length) {
                    it->returning = true;
                }
            } else {
                const Vec2 to_origin = it->origin - it->position;
                const float distance = to_origin.length();
                const float step = it->speed * dt;
                if (distance <= step || distance <= 0.001f) {
                    it->position = it->origin;
                    if (!it->return_hit_done &&
                        segment_hits(previous, it->position, it->width, target_position_)) {
                        it->return_hit_done = true;
                        target_hit_flash_ = config::kTargetHitFlash;
                        apply_damage_from_attack(it->attack_power, it->damage_ratio);
                        if (it->tidal_slow_on_hit) {
                            apply_slow(0.20f, 1.5f);
                        }
                        apply_slow(it->slow_ratio, it->slow_duration);
                        // 天赋「回流」：回程命中回复法力并减少潮涌新星冷却
                        if (it->owner_id != 0) {
                            auto owner = players_.find(it->owner_id);
                            if (owner != players_.end() &&
                                has_talent(owner->second, "meilun", 2)) {
                                owner->second.mana =
                                    (std::min)(owner->second.max_mana,
                                               owner->second.mana + 20.0f);
                                owner->second.skill_e_cooldown =
                                    (std::max)(0.0f, owner->second.skill_e_cooldown - 1.0f);
                            }
                        }
                    }
                    it = effects_.erase(it);
                    continue;
                }
                it->position += to_origin * (step / distance);
                if (!it->return_hit_done &&
                    segment_hits(previous, it->position, it->width, target_position_)) {
                    it->return_hit_done = true;
                    target_hit_flash_ = config::kTargetHitFlash;
                    apply_damage_from_attack(it->attack_power, it->damage_ratio);
                    apply_slow(it->slow_ratio, it->slow_duration);
                }
            }
        } else {
            it->remaining -= dt;
            it->tick_timer += dt;
            if (it->tick_interval > 0.0f && it->tick_timer >= it->tick_interval) {
                it->tick_timer -= it->tick_interval;
                if ((target_position_ - it->position).length() <=
                    it->radius + target_judge_radius()) {
                    target_hit_flash_ = config::kTargetHitFlash;
                    apply_damage_from_attack(it->attack_power, it->damage_ratio,
                                             electro_multiplier());
                    if (it->tidal_slow_on_hit) {
                        apply_slow(0.20f, 1.5f);
                    }
                    if (it->stun_duration > 0.0f) {
                        target_stun_remaining_ =
                            (std::max)(target_stun_remaining_, it->stun_duration);
                    }
                    if (it->electro_stacks > 0) {
                        apply_electro(it->electro_stacks, it->electro_duration,
                                      it->electro_max_stacks, it->electro_per_stack);
                    }
                    if (it->slow_duration > 0.0f) {
                        apply_slow(it->slow_ratio, it->slow_duration);
                    }
                }
            }
            if (it->remaining <= 0.0f) {
                it = effects_.erase(it);
                continue;
            }
        }
        ++it;
    }
    ++tick_;

    target_hit_flash_ = target_hit_flash_ > dt ? target_hit_flash_ - dt : 0.0f;
    target_stun_remaining_ =
        target_stun_remaining_ > dt ? target_stun_remaining_ - dt : 0.0f;

    // 靶子的法力恢复减益倒计时（靶子本身没有法力，保留以符合技能语义）
    if (target_mana_regen_debuff_remaining_ > 0.0f) {
        target_mana_regen_debuff_remaining_ -= dt;
        if (target_mana_regen_debuff_remaining_ <= 0.0f) {
            target_mana_regen_debuff_remaining_ = 0.0f;
            target_mana_regen_multiplier_ = 1.0f;
        }
    }

    // 感电与减速倒计时
    if (target_electro_remaining_ > 0.0f) {
        target_electro_remaining_ -= dt;
        if (target_electro_remaining_ <= 0.0f) {
            target_electro_remaining_ = 0.0f;
            target_electro_stacks_ = 0;
            target_electro_per_stack_ = config::kElectroDamagePerStack;
            target_electro_stacks_ = 0;
        }
    }
    if (target_slow_remaining_ > 0.0f) {
        target_slow_remaining_ -= dt;
        if (target_slow_remaining_ <= 0.0f) {
            target_slow_remaining_ = 0.0f;
            target_slow_ratio_ = 0.0f;
        }
    }

    snapshot_accumulator_ += dt;
    constexpr float kSnapshotInterval = 1.0f / static_cast<float>(config::kSnapshotRate);
    if (snapshot_accumulator_ >= kSnapshotInterval) {
        snapshot_accumulator_ -= kSnapshotInterval;
        broadcast_snapshot();
    }
}

void GameServer::handle_event(const NetEvent& event) {
    switch (event.type) {
    case NetEvent::Type::Connected: {
        Player player;
        player.position = spawn_position(event.peer_id);
        apply_character_to_player(player);
        players_[event.peer_id] = player;

        net::Welcome welcome;
        welcome.player_id = event.peer_id;
        welcome.tick_rate = static_cast<uint16_t>(config::kTickRate);
        welcome.world_width = config::kWorldWidth;
        welcome.world_height = config::kWorldHeight;
        welcome.character_id = player.character_id;
        welcome.talent_id = player.talent_id;

        const std::vector<uint8_t> packet = net::encode_welcome(welcome);
        net_.send(event.peer_id, packet.data(), packet.size(), true, config::kChannelControl);

        const std::vector<uint8_t> surroundings_packet =
            net::encode_surroundings(net::Surroundings{surroundings_});
        net_.send(event.peer_id, surroundings_packet.data(), surroundings_packet.size(), true,
                  config::kChannelControl);

        log_info("玩家 %u 已连接（在线 %zu 人），出生点 (%.0f, %.0f)",
                 static_cast<unsigned>(event.peer_id), players_.size(),
                 static_cast<double>(player.position.x), static_cast<double>(player.position.y));
        break;
    }
    case NetEvent::Type::Disconnected: {
        if (players_.erase(event.peer_id) > 0) {
            log_info("玩家 %u 已断开（在线 %zu 人）", static_cast<unsigned>(event.peer_id),
                     players_.size());
        }
        break;
    }
    case NetEvent::Type::Received: {
        handle_packet(event.peer_id, event.payload.data(), event.payload.size());
        break;
    }
    case NetEvent::Type::None:
        break;
    }
}

void GameServer::handle_packet(uint32_t peer_id, const uint8_t* data, size_t size) {
    if (data == nullptr || size == 0) {
        return;
    }

    net::Reader reader(data, size);
    const auto type = static_cast<net::MsgType>(reader.u8());

    if (type == net::MsgType::Hello) {
        net::Hello hello;
        if (!net::decode_hello(reader, hello)) {
            log_warn("玩家 %u 发送了无效的握手包", static_cast<unsigned>(peer_id));
            return;
        }
        if (hello.version != config::kProtocolVersion) {
            log_warn("玩家 %u 协议版本不匹配：客户端 %u，服务器 %u",
                     static_cast<unsigned>(peer_id), static_cast<unsigned>(hello.version),
                     static_cast<unsigned>(config::kProtocolVersion));
            net_.disconnect(peer_id);
            return;
        }

        // 客户端在进入靶场时可重新握手切换角色
        if (const auto it = players_.find(peer_id); it != players_.end()) {
            const int count = characters::character_count();
            int index = static_cast<int>(hello.character_id);
            if (index >= count) {
                index = 0;
            }
            it->second.character_id = static_cast<uint8_t>(index);
            int talent = static_cast<int>(hello.talent_id);
            if (talent < 0 || talent >= characters::kTalentCount) {
                talent = 0;
            }
            it->second.talent_id = static_cast<uint8_t>(talent);
            apply_character_to_player(it->second);
            log_info("玩家 %u 选择角色索引 %d", static_cast<unsigned>(peer_id), index);
        }
        return;
    }

    if (type == net::MsgType::Action) {
        handle_action(peer_id, reader);
        return;
    }

    if (type != net::MsgType::Input) {
        return;
    }

    net::Input input;
    if (!net::decode_input(reader, input)) {
        log_warn("玩家 %u 发送了无效输入包", static_cast<unsigned>(peer_id));
        return;
    }

    const auto it = players_.find(peer_id);
    if (it == players_.end()) {
        return;
    }

    // 丢弃过期的乱序输入
    if (input.seq < it->second.last_input_seq) {
        return;
    }
    it->second.last_input_seq = input.seq;

    Vec2 move{input.move_x, input.move_y};
    if (!std::isfinite(move.x) || !std::isfinite(move.y)) {
        move = Vec2{};
    } else if (move.length_squared() > 1.0f) {
        move = move.normalized();
    }
    it->second.move = move;

    if (std::isfinite(input.aim_angle)) {
        // 归一化到 [-pi, pi]，便于客户端插值
        it->second.aim_angle =
            std::atan2(std::sin(input.aim_angle), std::cos(input.aim_angle));
    }
}

void GameServer::handle_action(uint32_t peer_id, net::Reader& reader) {
    net::Action action;
    if (!net::decode_action(reader, action)) {
        log_warn("玩家 %u 发送了无效动作包", static_cast<unsigned>(peer_id));
        return;
    }

    const auto it = players_.find(peer_id);
    if (it == players_.end()) {
        return;
    }

    float aim_angle = it->second.aim_angle;
    if (std::isfinite(action.aim_angle)) {
        aim_angle = std::atan2(std::sin(action.aim_angle), std::cos(action.aim_angle));
    }

    const auto& character = characters::character_at(it->second.character_id);
    const auto& skills = character.metadata().skills;
    characters::SkillContext context{it->second.position, action.cast_position, aim_angle};

    switch (action.action) {
    case net::ActionType::NormalAttack: {
        // 冷却由服务器权威判定，客户端无法绕过
        if (it->second.attack_cooldown > 0.0f) {
            return;
        }
        const auto& skill = skills[static_cast<int>(characters::SkillSlot::NormalAttack)];
        if (it->second.mana < skill.mana_cost) {
            return;
        }
        it->second.mana -= skill.mana_cost;
        it->second.attack_cooldown = skill.cooldown;

        // 计算刀锋扫到目标判定圆的时刻，受击在横扫过程中结算
        it->second.attack_active = true;
        it->second.attack_elapsed = 0.0f;
        it->second.attack_hit_done = false;
        it->second.attack_hit_delay =
            character.normal_attack_hit_delay(context, target_position_);

        net::AttackEvent event{peer_id, aim_angle, it->second.character_id};
        const std::vector<uint8_t> packet = net::encode_attack_event(event);
        for (const auto& [id, player] : players_) {
            net_.send(id, packet.data(), packet.size(), true, config::kChannelControl);
        }
        break;
    }
    case net::ActionType::SkillQ: {
        if (it->second.skill_q_cooldown > 0.0f) {
            return;
        }
        const auto& skill = skills[static_cast<int>(characters::SkillSlot::SkillQ)];
        if (it->second.mana < skill.mana_cost) {
            return;
        }
        it->second.mana -= skill.mana_cost;
        // 持续型技能：持续时间结束后才开始冷却倒计时
        it->second.skill_q_cooldown =
            (skill.cooldown + skill.duration) * talent_q_cooldown_multiplier(it->second);

        const characters::SkillCast cast =
            character.cast_skill(characters::SkillSlot::SkillQ, context, target_position_);
        gain_rock_stack(it->second);

        if (skill.effect == characters::SkillEffectKind::MovingWave) {
            // 移动波浪墙：由服务器效果系统逐帧推进并在扫过时结算
            ActiveEffect effect;
            effect.kind = ActiveEffect::Kind::Wave;
            effect.position = cast.position;
            effect.aim_angle = aim_angle;
            effect.width = skill.width;
            effect.length = skill.range;
            effect.speed = skill.speed;
            effect.attack_power =
                effective_attack(it->second) * skill_damage_multiplier(it->second);
            effect.damage_ratio = skill.damage_ratio;
            effect.tidal_slow_on_hit = has_talent(it->second, "meilun", 0);
            effect.stun_duration = skill.stun_duration;
            effect.slow_ratio = skill.slow_ratio;
            effect.slow_duration = skill.slow_duration;
            effect.mana_regen_debuff_ratio = skill.mana_regen_debuff_ratio;
            effect.debuff_duration = skill.debuff_duration;
            effects_.push_back(effect);
        } else if (skill.effect == characters::SkillEffectKind::Boomerang) {
            // 回旋水刃：去程 → 回程两段判定，回程附加减速
            ActiveEffect effect;
            effect.kind = ActiveEffect::Kind::Boomerang;
            effect.position = cast.position;
            effect.origin = cast.position;
            effect.aim_angle = aim_angle;
            effect.width = skill.width;
            effect.length = skill.range;
            effect.speed = skill.speed;
            effect.attack_power =
                effective_attack(it->second) * skill_damage_multiplier(it->second);
            effect.damage_ratio = skill.damage_ratio;
            effect.slow_ratio = skill.slow_ratio;
            effect.slow_duration = skill.slow_duration;
            effect.owner_id = peer_id;
            effect.tidal_slow_on_hit = has_talent(it->second, "meilun", 0);
            effects_.push_back(effect);
        } else if (skill.effect == characters::SkillEffectKind::DashStrike) {
            // 冲刺：位移到终点，路径覆盖目标时结算一次伤害并叠加感电
            if (cast.moves_caster) {
                it->second.position = cast.end_position;
            }
            if (cast.hits_target) {
                target_hit_flash_ = config::kTargetHitFlash;
                apply_target_damage(it->second, skill.damage_ratio,
                                    electro_multiplier() * skill_damage_multiplier(it->second));
                apply_electro(skill.electro_stacks, skill.electro_duration,
                              talent_electro_max_stacks(it->second),
                              talent_electro_per_stack(it->second));
                on_skill_hit(it->second);
            }
        } else {
            // 持续法阵：持续期间目标进入或离开都会受到二次伤害
            it->second.zone_center = cast.position;
            it->second.zone_radius = skill.radius;
            it->second.zone_remaining = skill.duration;
            it->second.zone_secondary_ratio = skill.secondary_damage_ratio;
            it->second.zone_target_inside = false;

            if (cast.hits_target) {
                target_hit_flash_ = config::kTargetHitFlash;
                apply_target_damage(it->second, skill.damage_ratio,
                                    skill_damage_multiplier(it->second));
                it->second.zone_target_inside = true;
                on_skill_hit(it->second);
                target_stun_remaining_ = skill.stun_duration;
            }
        }

        net::SkillEvent event{peer_id, net::ActionType::SkillQ, cast.position, cast.end_position,
                              aim_angle, it->second.character_id};
        broadcast_skill_event(event);
        break;
    }
    case net::ActionType::SkillE: {
        if (it->second.skill_e_cooldown > 0.0f || it->second.channeling) {
            return;
        }
        const auto& skill = skills[static_cast<int>(characters::SkillSlot::SkillE)];
        if (skill.effect == characters::SkillEffectKind::ChannelBeam) {
            // 引导技能：不立即扣蓝，由 update 按阶段每秒扣除
            if (it->second.mana <= 0.0f) {
                return;
            }
            it->second.channeling = true;
            it->second.channel_slot = static_cast<int>(characters::SkillSlot::SkillE);
            it->second.channel_elapsed = 0.0f;
            it->second.channel_tick_timer = skill.tick_interval; // 首次立即结算
            // 引导状态通过快照同步给客户端，不单独广播技能事件
            break;
        }
        if (it->second.mana < skill.mana_cost) {
            return;
        }
        it->second.mana -= skill.mana_cost;
        it->second.skill_e_cooldown = skill.cooldown;

        const characters::SkillCast cast =
            character.cast_skill(characters::SkillSlot::SkillE, context, target_position_);
        // 磐岳：磐石壁垒光环，持续期间跟随自身
        if (is_character(it->second, "panyue") && skill.buff_duration > 0.0f &&
            skill.tick_interval > 0.0f) {
            it->second.aura_remaining = skill.buff_duration;
            it->second.aura_tick_timer = skill.tick_interval;
            it->second.aura_tick_interval = skill.tick_interval;
            it->second.aura_radius = skill.radius;
            it->second.aura_damage_ratio = skill.damage_ratio;
            it->second.aura_slow_ratio = skill.slow_ratio;
            it->second.aura_slow_duration = skill.slow_duration;
        }
        gain_rock_stack(it->second);
        if (skill.effect == characters::SkillEffectKind::DelayedBurst) {
            // 延迟引爆：先在地面生成一个到期只结算一次的爆发区域
            ActiveEffect effect;
            effect.kind = ActiveEffect::Kind::Zone;
            effect.position = cast.position;
            effect.radius = skill.radius;
            effect.remaining = skill.delay;
            effect.tick_interval = skill.delay;
            effect.tick_timer = 0.0f;
            effect.attack_power =
                effective_attack(it->second) * skill_damage_multiplier(it->second);
            effect.damage_ratio = skill.damage_ratio;
            effect.electro_stacks = skill.electro_stacks;
            effect.electro_duration = skill.electro_duration;
            effect.electro_max_stacks = talent_electro_max_stacks(it->second);
            effect.electro_per_stack = talent_electro_per_stack(it->second);
            effect.slow_ratio = skill.slow_ratio;
            effect.slow_duration = skill.slow_duration;
            effect.tidal_slow_on_hit = has_talent(it->second, "meilun", 0);
            effects_.push_back(effect);
        } else {
            if (cast.moves_caster) {
                it->second.position = cast.end_position;
            }
            if (cast.hits_target) {
                target_hit_flash_ = config::kTargetHitFlash;
                apply_target_damage(it->second, skill.damage_ratio,
                                    electro_multiplier() * skill_damage_multiplier(it->second));
                apply_electro(skill.electro_stacks, skill.electro_duration,
                              talent_electro_max_stacks(it->second),
                              talent_electro_per_stack(it->second));
                on_skill_hit(it->second);
                if (skill.slow_duration > 0.0f) {
                    apply_slow(skill.slow_ratio, skill.slow_duration);
                }
                // 瞬时技能附带自身增益（如潮涌新星提速）
                if (skill.buff_duration > 0.0f) {
                    it->second.buff_remaining = skill.buff_duration;
                    it->second.buff_move_speed_ratio = skill.buff_move_speed_ratio;
                }
            }
        }

        net::SkillEvent event{peer_id, net::ActionType::SkillE, cast.position, cast.end_position,
                              aim_angle, it->second.character_id};
        broadcast_skill_event(event);
        break;
    }
    case net::ActionType::SkillR: {
        if (it->second.skill_r_cooldown > 0.0f) {
            return;
        }
        const auto& skill = skills[static_cast<int>(characters::SkillSlot::SkillR)];
        if (it->second.mana < skill.mana_cost) {
            return;
        }
        it->second.mana -= skill.mana_cost;
        // 持续型技能：持续时间结束后才开始冷却倒计时
        it->second.skill_r_cooldown = skill.cooldown + skill.duration;

        const characters::SkillCast cast =
            character.cast_skill(characters::SkillSlot::SkillR, context, target_position_);
        gain_rock_stack(it->second);

        if (skill.effect == characters::SkillEffectKind::PersistentZone) {
            // 固定法阵：周期性对范围内目标结算
            ActiveEffect effect;
            effect.kind = ActiveEffect::Kind::Zone;
            effect.position = cast.position;
            effect.radius = skill.radius;
            effect.remaining = skill.duration;
            effect.tick_interval = skill.tick_interval;
            effect.tick_timer = skill.tick_interval; // 首次立即结算
            effect.attack_power =
                effective_attack(it->second) * skill_damage_multiplier(it->second);
            effect.damage_ratio = skill.damage_ratio;
            effect.tidal_slow_on_hit = has_talent(it->second, "meilun", 0);
            effects_.push_back(effect);
        } else if (skill.effect == characters::SkillEffectKind::PulseBurst) {
            // 大地震怒：以自身为中心生成三次延迟爆发，倍率 90% / 110% / 130%
            constexpr float kPulseMultipliers[3] = {1.0f, 1.222f, 1.444f};
            for (int i = 0; i < 3; ++i) {
                ActiveEffect effect;
                effect.kind = ActiveEffect::Kind::Zone;
                effect.position = it->second.position;
                effect.radius = skill.radius;
                const float delay =
                    0.05f + static_cast<float>(i) * (skill.tick_interval > 0.0f
                                                        ? skill.tick_interval
                                                        : 0.7f);
                effect.remaining = delay;
                effect.tick_interval = delay;
                effect.tick_timer = 0.0f;
                effect.attack_power =
                    effective_attack(it->second) * skill_damage_multiplier(it->second);
                effect.damage_ratio = skill.damage_ratio * kPulseMultipliers[i];
                effect.slow_ratio = skill.slow_ratio;
                effect.slow_duration = skill.slow_duration;
                effect.stun_duration = i == 2 ? skill.stun_duration : 0.0f;
                effects_.push_back(effect);
            }
        } else if (skill.effect == characters::SkillEffectKind::BlinkBurst) {
            // 瞬移爆发：移动到落点，对范围内目标结算一次带感电与斩杀加成的伤害
            if (cast.moves_caster) {
                it->second.position = cast.end_position;
            }
            if ((target_position_ - cast.position).length() <=
                skill.radius + target_judge_radius()) {
                target_hit_flash_ = config::kTargetHitFlash;
                float multiplier = electro_multiplier() * skill_damage_multiplier(it->second);
                if (skill.stack_damage_bonus > 0.0f) {
                    multiplier *= 1.0f + skill.stack_damage_bonus *
                                               static_cast<float>(target_electro_stacks_);
                }
                const float execute_threshold =
                    has_talent(it->second, "raine", 2) ? 0.45f : skill.execute_threshold;
                if (execute_threshold > 0.0f &&
                    target_health_ <= config::kTargetMaxHealth * execute_threshold) {
                    multiplier *= 1.0f + skill.execute_bonus;
                }
                apply_target_damage(it->second, skill.damage_ratio, multiplier);
                apply_electro(skill.electro_stacks, skill.electro_duration,
                              talent_electro_max_stacks(it->second),
                              talent_electro_per_stack(it->second));
                on_skill_hit(it->second);
                if (has_talent(it->second, "raine", 2)) {
                    it->second.mana =
                        (std::min)(it->second.max_mana, it->second.mana + 20.0f);
                }
            }
        } else {

            // 自身增益：持续期间提升攻击力、防御力与移动速度
            it->second.buff_remaining = skill.duration;
            it->second.buff_attack_ratio = skill.buff_attack_ratio;
            it->second.buff_defense_ratio = skill.buff_defense_ratio;
            it->second.buff_move_speed_ratio = skill.buff_move_speed_ratio;
        }

        net::SkillEvent event{peer_id, net::ActionType::SkillR, cast.position, cast.end_position,
                              aim_angle, it->second.character_id};
        broadcast_skill_event(event);
        break;
    }
    case net::ActionType::SkillStop: {
        end_channel(it->second);
        break;
    }
    }
}

void GameServer::broadcast_snapshot() {    if (players_.empty()) {
        return;
    }

    net::Snapshot snapshot;
    snapshot.tick = tick_;
    snapshot.players.reserve(players_.size());
    for (const auto& [id, player] : players_) {
        net::PlayerState state;
        state.id = id;
        state.position = player.position;
        state.aim_angle = player.aim_angle;
        state.character_id = player.character_id;
        state.mana = player.mana;
        state.max_mana = player.max_mana;
        state.health = player.health;
        state.max_health = player.max_health;
        state.channeling = player.channeling;
        state.attack_power = effective_attack(player);
        state.defense_power = player.base_defense_power;
        state.move_speed = player.base_move_speed * (1.0f + player.buff_move_speed_ratio);
        state.health_regen = 0.0f;
        state.mana_regen = player.mana_regen_per_second * 60.0f;
        snapshot.players.push_back(state);
    }
    snapshot.has_target = true;
    snapshot.target_position = target_position_;
    snapshot.target_flash = target_hit_flash_;
    snapshot.target_health = target_health_;
    snapshot.target_max_health = config::kTargetMaxHealth;
    snapshot.target_electro_stacks = static_cast<uint8_t>(target_electro_stacks_);
    snapshot.target_slowed = target_slow_remaining_ > 0.0f;

    const std::vector<uint8_t> packet = net::encode_snapshot(snapshot);
    for (const auto& [id, player] : players_) {
        net_.send(id, packet.data(), packet.size(), false, config::kChannelState);
    }
}

void GameServer::broadcast_skill_event(const net::SkillEvent& event) {
    const std::vector<uint8_t> packet = net::encode_skill_event(event);
    for (const auto& [id, player] : players_) {
        net_.send(id, packet.data(), packet.size(), true, config::kChannelControl);
    }
}

Vec2 GameServer::spawn_position(uint32_t player_id) const {
    constexpr int kColumns = 4;
    const uint32_t index = player_id > 0 ? player_id - 1 : 0;
    const float cell_width = config::kWorldWidth / static_cast<float>(kColumns);
    const float column = static_cast<float>(index % kColumns);
    const float row = static_cast<float>((index / kColumns) % 3);

    const Vec2 position{cell_width * (column + 0.5f), config::kWorldHeight * (0.3f + row * 0.2f)};
    return clamp_to_world(position, config::kPlayerRadius, config::kWorldWidth,
                          config::kWorldHeight);
}

} // namespace glory
