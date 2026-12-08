#include "glory/characters/meilun/meilun.h"

#include "glory/shared/config.h"

namespace glory::characters::meilun {
namespace {

// 1 米 = 80 像素，技能距离与宽度统一用像素表示
constexpr float kMeter = 80.0f;

CharacterMetadata make_metadata() {
    CharacterMetadata meta;
    meta.id = "meilun";
    meta.name = "梅伦";
    meta.subtitle = "智识 · 意志";
    meta.role_text = "主属性 智识 · 副属性 意志";

    // 普通攻击：向前发射水魔法结晶
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::NormalAttack)];
        skill.name = "水之结晶";
        skill.description = "向前方发射水魔法结晶，命中造成伤害。";
        skill.cooldown = config::kNormalAttackCooldown;
        skill.range = 5.5f * kMeter;
        skill.width = 0.5f * kMeter;
        skill.speed = 12.0f * kMeter;
        skill.damage_ratio = 0.8f;
        skill.mana_cost = 5.0f;
        skill.effect = SkillEffectKind::Instant;
        skill.icon = SkillIcon::Crystal;
        skill.accent_r = 120;
        skill.accent_g = 210;
        skill.accent_b = 255;
        skill.stat_lines[0] = "攻击距离：5.5米";
        skill.stat_lines[1] = "结晶伤害：80%攻击力";
        skill.stat_lines[2] = "冷却时间：0.8秒";
        skill.stat_lines[3] = "法力消耗：5";
        skill.stat_count = 4;
    }

    // 主要技能 Q：向前推进的波浪墙
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillQ)];
        skill.name = "潮汐之墙";
        skill.description =
            "向前方发射一道波浪墙，命中造成伤害并大幅降低目标的法力恢复速率。";
        skill.cooldown = 6.0f;
        skill.range = 4.0f * kMeter;
        skill.width = 2.0f * kMeter;
        skill.speed = 4.0f * kMeter;
        skill.damage_ratio = 1.2f;
        skill.mana_cost = 45.0f;
        skill.duration = 1.0f; // 4 米 / 4 米每秒
        skill.effect = SkillEffectKind::MovingWave;
        skill.mana_regen_debuff_ratio = 0.75f;
        skill.debuff_duration = 5.0f;
        skill.icon = SkillIcon::Wave;
        skill.accent_r = 90;
        skill.accent_g = 190;
        skill.accent_b = 255;
        skill.stat_lines[0] = "攻击宽度：2米";
        skill.stat_lines[1] = "攻击距离：4米";
        skill.stat_lines[2] = "波浪移速：4米/秒";
        skill.stat_lines[3] = "波浪伤害：120%攻击力";
        skill.stat_lines[4] = "法力恢复降低：75%";
        skill.stat_lines[5] = "减益持续时间：5秒";
        skill.stat_lines[6] = "冷却时间：6秒";
        skill.stat_lines[7] = "法力消耗：45";
        skill.stat_count = 8;
    }

    // 次要技能 E：长按左键引导的水魔力波
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillE)];
        skill.name = "水灵波";
        skill.description =
            "向前方持续引导水灵波，对水灵波内所有目标周期性造成伤害。";
        skill.cooldown = 10.0f;
        skill.range = 5.0f * kMeter;
        skill.width = 0.4f * kMeter;
        skill.damage_ratio = 0.5f;
        skill.tick_interval = 0.5f;
        skill.duration = 10.0f;
        skill.mana_cost = 0.0f; // 引导期间按秒扣除
        skill.effect = SkillEffectKind::ChannelBeam;
        skill.icon = SkillIcon::Stream;
        skill.accent_r = 120;
        skill.accent_g = 225;
        skill.accent_b = 255;
        // 0-3 秒 20/秒，3-7 秒 25/秒，7-10 秒 35/秒
        skill.mana_phase_count = 3;
        skill.mana_phase_seconds[0] = 3.0f;
        skill.mana_phase_per_second[0] = 20.0f;
        skill.mana_phase_seconds[1] = 4.0f;
        skill.mana_phase_per_second[1] = 25.0f;
        skill.mana_phase_seconds[2] = 3.0f;
        skill.mana_phase_per_second[2] = 35.0f;
        skill.stat_lines[0] = "攻击宽度：0.4米";
        skill.stat_lines[1] = "攻击距离：5米";
        skill.stat_lines[2] = "魔力波伤害：50%攻击力";
        skill.stat_lines[3] = "伤害间隔：0.5秒";
        skill.stat_lines[4] = "最大持续时间：10秒";
        skill.stat_lines[5] = "冷却时间：10秒";
        skill.stat_lines[6] = "耗蓝：0-3秒20/秒，3-7秒25/秒，7-10秒35/秒";
        skill.stat_count = 7;
    }

    // 核心技能 R：持续伤害的魔力法阵
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillR)];
        skill.name = "深潮法阵";
        skill.description = "在指定位置召唤大范围魔力阵法，对阵法内所有目标周期性造成伤害。";
        skill.cooldown = 18.0f;
        skill.range = 7.0f * kMeter;
        skill.radius = 2.4f * kMeter;
        skill.damage_ratio = 0.9f;
        skill.tick_interval = 0.8f;
        skill.duration = 10.0f;
        skill.mana_cost = 150.0f;
        skill.effect = SkillEffectKind::PersistentZone;
        skill.icon = SkillIcon::Field;
        skill.accent_r = 70;
        skill.accent_g = 170;
        skill.accent_b = 255;
        skill.stat_lines[0] = "攻击范围：距离最大7米";
        skill.stat_lines[1] = "阵法半径：2.4米";
        skill.stat_lines[2] = "阵法伤害：90%攻击力";
        skill.stat_lines[3] = "伤害间隔：0.8秒";
        skill.stat_lines[4] = "最大持续时间：10秒";
        skill.stat_lines[5] = "冷却时间：18秒";
        skill.stat_lines[6] = "法力消耗：150";
        skill.stat_count = 7;
    }
    return meta;
}

} // namespace

const CharacterMetadata& metadata() {
    static const CharacterMetadata kMetadata = make_metadata();
    return kMetadata;
}

const glory::stats::CharacterDefinition& definition() {
    static const glory::stats::CharacterDefinition kDefinition = [] {
        glory::stats::CharacterDefinition result;
        result.name = "梅伦";
        result.base.health = 1800.0f;
        result.base.attack = 180.0f;
        result.base.defense = 80.0f;
        result.base.mana = 300.0f;
        result.base.mana_regen = 70.0f;
        result.base.move_speed = config::kPlayerSpeed;
        result.role.primary = glory::stats::Attribute::Intellect;
        result.role.secondary = glory::stats::Attribute::Will;
        return result;
    }();
    return kDefinition;
}

} // namespace glory::characters::meilun
