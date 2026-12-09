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

    // 主要技能 Q：去程 + 回程的回旋水刃
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillQ)];
        skill.name = "回澜水刃";
        skill.description = "掷出一把回旋水刃，去程与回程各造成一次伤害，回程命中会减速目标。";
        skill.cooldown = 6.5f;
        skill.range = 6.0f * kMeter;
        skill.width = 0.9f * kMeter;
        skill.speed = 10.0f * kMeter;
        skill.damage_ratio = 0.7f;
        skill.mana_cost = 45.0f;
        skill.effect = SkillEffectKind::Boomerang;
        skill.slow_ratio = 0.3f;
        skill.slow_duration = 1.5f;
        skill.fx_duration = 1.2f;
        skill.icon = SkillIcon::Boomerang;
        skill.accent_r = 120;
        skill.accent_g = 210;
        skill.accent_b = 255;
        skill.stat_lines[0] = "攻击距离：6米";
        skill.stat_lines[1] = "水刃宽度：0.9米";
        skill.stat_lines[2] = "去程伤害：70%攻击力";
        skill.stat_lines[3] = "回程伤害：70%攻击力";
        skill.stat_lines[4] = "回程减速：30%";
        skill.stat_lines[5] = "减速持续：1.5秒";
        skill.stat_lines[6] = "冷却时间：6.5秒";
        skill.stat_lines[7] = "法力消耗：45";
        skill.stat_count = 8;
    }

    // 次要技能 E：以自身为中心的潮涌新星
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillE)];
        skill.name = "潮涌新星";
        skill.description =
            "以自身为中心爆发一圈潮汐水浪，对范围内目标造成伤害并减速，命中后短暂提升自身移速。";
        skill.cooldown = 9.0f;
        skill.range = 0.0f;
        skill.radius = 2.6f * kMeter;
        skill.damage_ratio = 1.0f;
        skill.mana_cost = 55.0f;
        skill.effect = SkillEffectKind::Instant;
        skill.slow_ratio = 0.35f;
        skill.slow_duration = 2.0f;
        skill.buff_move_speed_ratio = 0.25f;
        skill.buff_duration = 2.0f;
        skill.fx_duration = 0.6f;
        skill.icon = SkillIcon::Burst;
        skill.accent_r = 120;
        skill.accent_g = 215;
        skill.accent_b = 255;
        skill.stat_lines[0] = "作用半径：2.6米";
        skill.stat_lines[1] = "水环伤害：100%攻击力";
        skill.stat_lines[2] = "减速：35%";
        skill.stat_lines[3] = "减速持续：2秒";
        skill.stat_lines[4] = "自身移速提升：25%";
        skill.stat_lines[5] = "移速提升持续：2秒";
        skill.stat_lines[6] = "冷却时间：9秒";
        skill.stat_lines[7] = "法力消耗：55";
        skill.stat_count = 8;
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
    // 天赋
    meta.talents[0].name = "潮汐共鸣";
    meta.talents[0].description = "技能命中使目标减速 20%，持续 1.5 秒。";
    meta.talents[0].icon = TalentIcon::Flow;
    meta.talents[0].accent_r = 100;
    meta.talents[0].accent_g = 200;
    meta.talents[0].accent_b = 255;

    meta.talents[1].name = "深蓝之息";
    meta.talents[1].description = "法力上限 +60，法力回复速度 +20%。";
    meta.talents[1].icon = TalentIcon::Focus;
    meta.talents[1].accent_r = 70;
    meta.talents[1].accent_g = 150;
    meta.talents[1].accent_b = 255;

    meta.talents[2].name = "回流";
    meta.talents[2].description = "「回澜水刃」回程命中时回复 20 点法力，并减少「潮涌新星」1 秒冷却。";
    meta.talents[2].icon = TalentIcon::Swift;
    meta.talents[2].accent_r = 120;
    meta.talents[2].accent_g = 225;
    meta.talents[2].accent_b = 255;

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
