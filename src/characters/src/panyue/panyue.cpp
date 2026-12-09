#include "glory/characters/panyue/panyue.h"

#include "glory/shared/config.h"

namespace glory::characters::panyue {
namespace {

// 1 米 = 80 像素
constexpr float kMeter = 80.0f;

CharacterMetadata make_metadata() {
    CharacterMetadata meta;
    meta.id = "panyue";
    meta.name = "磐岳";
    meta.subtitle = "力量 · 意志";
    meta.role_text = "主属性 力量 · 副属性 意志";

    // 普通攻击：重岩横扫
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::NormalAttack)];
        skill.name = "重岩击";
        skill.description = "向前方猛推重岩盾，对身前的目标造成伤害；消耗岩甲可追加范围震荡伤害。";
        skill.cooldown = 0.9f;
        skill.range = 1.4f * kMeter;
        skill.damage_ratio = 0.75f;
        skill.mana_cost = 0.0f;
        skill.effect = SkillEffectKind::Instant;
        skill.icon = SkillIcon::Sword;
        skill.accent_r = 210;
        skill.accent_g = 180;
        skill.accent_b = 100;
        skill.stat_lines[0] = "攻击距离：1.4米";
        skill.stat_lines[1] = "盾击伤害：75%攻击力";
        skill.stat_lines[2] = "每层岩甲追加：20%攻击力震荡";
        skill.stat_lines[3] = "冷却时间：0.9秒";
        skill.stat_lines[4] = "法力消耗：0";
        skill.stat_count = 5;
    }

    // 主要技能 Q：地裂波
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillQ)];
        skill.name = "裂地波";
        skill.description =
            "向前砸出一道地裂波，对直线上的目标造成伤害并眩晕，命中后地面碎裂并减速目标。";
        skill.cooldown = 7.0f;
        skill.range = 5.0f * kMeter;
        skill.width = 1.2f * kMeter;
        skill.speed = 8.0f * kMeter;
        skill.damage_ratio = 1.0f;
        skill.mana_cost = 40.0f;
        skill.duration = 0.0f;
        skill.effect = SkillEffectKind::MovingWave;
        skill.stun_duration = 0.4f;
        skill.slow_ratio = 0.25f;
        skill.slow_duration = 2.5f;
        skill.fx_duration = 0.65f;
        skill.icon = SkillIcon::Quake;
        skill.accent_r = 205;
        skill.accent_g = 170;
        skill.accent_b = 90;
        skill.stat_lines[0] = "攻击距离：5米";
        skill.stat_lines[1] = "地裂波宽度：1.2米";
        skill.stat_lines[2] = "地裂波伤害：100%攻击力";
        skill.stat_lines[3] = "眩晕：0.4秒";
        skill.stat_lines[4] = "减速：25%";
        skill.stat_lines[5] = "减速持续：2.5秒";
        skill.stat_lines[6] = "冷却时间：7秒";
        skill.stat_lines[7] = "法力消耗：40";
        skill.stat_count = 8;
    }

    // 次要技能 E：磐石壁垒
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillE)];
        skill.name = "磐石壁垒";
        skill.description =
            "展开岩壁守护自身，持续 3 秒，期间周期性向周围释放岩刺，造成伤害并减速。";
        skill.cooldown = 10.0f;
        skill.range = 0.0f;
        skill.radius = 2.2f * kMeter;
        skill.damage_ratio = 0.5f;
        skill.mana_cost = 55.0f;
        skill.duration = 0.0f;
        skill.effect = SkillEffectKind::Instant;
        skill.tick_interval = 0.6f;
        skill.buff_duration = 3.0f;
        skill.slow_ratio = 0.2f;
        skill.slow_duration = 1.0f;
        skill.fx_duration = 3.0f;
        skill.icon = SkillIcon::Shield;
        skill.accent_r = 195;
        skill.accent_g = 160;
        skill.accent_b = 90;
        skill.stat_lines[0] = "作用半径：2.2米";
        skill.stat_lines[1] = "岩刺伤害：50%攻击力";
        skill.stat_lines[2] = "结算间隔：0.6秒";
        skill.stat_lines[3] = "持续时间：3秒";
        skill.stat_lines[4] = "减速：20%";
        skill.stat_lines[5] = "减速持续：1秒";
        skill.stat_lines[6] = "自身减伤：25%";
        skill.stat_lines[7] = "冷却时间：10秒";
        skill.stat_lines[8] = "法力消耗：55";
        skill.stat_count = 9;
    }

    // 核心技能 R：大地震怒
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillR)];
        skill.name = "大地震怒";
        skill.description =
            "以自身为中心引发三次地震，对范围内目标造成伤害并减速，最后一次将目标眩晕。";
        skill.cooldown = 55.0f;
        skill.range = 0.0f;
        skill.radius = 3.0f * kMeter;
        skill.damage_ratio = 0.9f;
        skill.mana_cost = 120.0f;
        skill.duration = 0.0f;
        skill.effect = SkillEffectKind::PulseBurst;
        skill.tick_interval = 0.7f;
        skill.slow_ratio = 0.25f;
        skill.slow_duration = 1.5f;
        skill.stun_duration = 0.8f;
        skill.fx_duration = 2.4f;
        skill.icon = SkillIcon::Sigil;
        skill.accent_r = 220;
        skill.accent_g = 175;
        skill.accent_b = 80;
        skill.stat_lines[0] = "作用半径：3米";
        skill.stat_lines[1] = "第一段伤害：90%攻击力";
        skill.stat_lines[2] = "第二段伤害：110%攻击力";
        skill.stat_lines[3] = "第三段伤害：130%攻击力";
        skill.stat_lines[4] = "减速：25%";
        skill.stat_lines[5] = "减速持续：1.5秒";
        skill.stat_lines[6] = "最终眩晕：0.8秒";
        skill.stat_lines[7] = "冷却时间：55秒";
        skill.stat_lines[8] = "法力消耗：120";
        skill.stat_count = 9;
    }

    // 天赋
    meta.talents[0].name = "山岳之魂";
    meta.talents[0].description = "岩甲上限提升至 4 层，每层使盾击追加伤害提升至 25%。";
    meta.talents[0].icon = TalentIcon::Shield;
    meta.talents[0].accent_r = 200;
    meta.talents[0].accent_g = 170;
    meta.talents[0].accent_b = 90;

    meta.talents[1].name = "地脉涌动";
    meta.talents[1].description =
        "磐石壁垒的岩刺命中目标时，减少裂地波 0.5 秒冷却并回复 5 点法力。";
    meta.talents[1].icon = TalentIcon::Flow;
    meta.talents[1].accent_r = 150;
    meta.talents[1].accent_g = 200;
    meta.talents[1].accent_b = 120;

    meta.talents[2].name = "余震";
    meta.talents[2].description =
        "盾击消耗岩甲时，每层额外造成目标最大生命 1% 的伤害，并减少裂地波 1 秒冷却。";
    meta.talents[2].icon = TalentIcon::Burst;
    meta.talents[2].accent_r = 220;
    meta.talents[2].accent_g = 180;
    meta.talents[2].accent_b = 100;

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
        result.name = "磐岳";
        result.base.health = 2400.0f;
        result.base.attack = 165.0f;
        result.base.defense = 110.0f;
        result.base.mana = 220.0f;
        result.base.mana_regen = 55.0f;
        result.base.move_speed = 175.0f;
        result.role.primary = glory::stats::Attribute::Strength;
        result.role.secondary = glory::stats::Attribute::Will;
        return result;
    }();
    return kDefinition;
}

} // namespace glory::characters::panyue
