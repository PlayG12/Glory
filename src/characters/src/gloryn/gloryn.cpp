#include "glory/characters/gloryn/gloryn.h"

#include "glory/shared/config.h"

namespace glory::characters::gloryn {
namespace {

CharacterMetadata make_metadata() {
    CharacterMetadata meta;
    meta.id = "gloryn";
    meta.name = "格洛里恩";
    meta.subtitle = "力量 · 智识";
    meta.role_text = "主属性 力量 · 副属性 智识";

    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::NormalAttack)];
        skill.name = "普通攻击";
        skill.description = "向面朝方向挥出火焰横扫";
        skill.cooldown = config::kNormalAttackCooldown;
        skill.range = config::kNormalAttackRange;
        skill.radius = 0.0f;
        skill.damage_ratio = 0.8f;
        skill.icon = SkillIcon::Sword;
        skill.accent_r = 220;
        skill.accent_g = 230;
        skill.accent_b = 245;
        skill.stat_lines[0] = "攻击范围：前方150度";
        skill.stat_lines[1] = "攻击距离：1.1米";
        skill.stat_lines[2] = "横扫伤害：80%攻击力";
        skill.stat_lines[3] = "冷却时间：0.8秒";
        skill.stat_count = 4;
    }
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillQ)];
        skill.name = "炽焰法阵";
        skill.description =
            "召唤火焰法阵，对法阵内的所有目标造成伤害并造成眩晕。然后法阵在原地持续一定时间。"
            "持续期间，对所有进入或者离开法阵的目标造成伤害。";
        skill.cooldown = config::kSkillZoneCooldown;
        skill.range = config::kSkillZoneMaxCastDistance;
        skill.radius = config::kSkillZoneRadius;
        skill.damage_ratio = 1.15f;
        skill.secondary_damage_ratio = 0.9f;
        skill.duration = 5.0f;
        skill.stun_duration = 0.8f;
        skill.mana_cost = 50.0f;
        skill.icon = SkillIcon::Sigil;
        skill.accent_r = 255;
        skill.accent_g = 150;
        skill.accent_b = 60;
        skill.stat_lines[0] = "攻击范围：距离最大5米";
        skill.stat_lines[1] = "法阵半径：1.4米";
        skill.stat_lines[2] = "法阵召唤伤害：115%攻击力";
        skill.stat_lines[3] = "眩晕时间：0.8秒";
        skill.stat_lines[4] = "持续时间：5秒";
        skill.stat_lines[5] = "法阵二次伤害：90%攻击力";
        skill.stat_lines[6] = "冷却时间：8秒";
        skill.stat_lines[7] = "法力消耗：50";
        skill.stat_count = 8;
    }
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillE)];
        skill.name = "流光冲袭";
        skill.description = "朝面朝方向冲刺，并对路径上的目标造成伤害";
        skill.cooldown = config::kSkillDashCooldown;
        skill.range = config::kSkillDashDistance;
        skill.radius = 0.0f;
        skill.damage_ratio = 1.0f;
        skill.icon = SkillIcon::Dash;
        skill.accent_r = 170;
        skill.accent_g = 225;
        skill.accent_b = 255;
        skill.stat_lines[0] = "冲刺距离：4米";
        skill.stat_lines[1] = "撞击伤害：100%攻击力";
        skill.stat_lines[2] = "冷却时间：4秒";
        skill.stat_count = 3;
    }
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillR)];
        skill.name = "怒焰潮涌";
        skill.description =
            "火焰自内向外如海浪般层层喷发，对范围内的所有目标造成伤害。"
            "然后持续一定时间内，大幅提高自己的战斗力。";
        skill.cooldown = config::kUltimateCooldown;
        skill.range = config::kUltimateRadius;
        skill.radius = config::kUltimateRadius;
        skill.damage_ratio = 1.3f;
        skill.duration = 12.0f;
        skill.buff_attack_ratio = 0.5f;
        skill.buff_defense_ratio = 0.3f;
        skill.buff_move_speed_ratio = 0.15f;
        skill.mana_cost = 125.0f;
        skill.icon = SkillIcon::Burst;
        skill.accent_r = 255;
        skill.accent_g = 95;
        skill.accent_b = 55;
        skill.stat_lines[0] = "爆发半径：1.2米";
        skill.stat_lines[1] = "爆发伤害：130%攻击力";
        skill.stat_lines[2] = "攻击力提升：50%";
        skill.stat_lines[3] = "防御力提升：30%";
        skill.stat_lines[4] = "移动速度提升：15%";
        skill.stat_lines[5] = "持续时间：12秒";
        skill.stat_lines[6] = "冷却时间：15秒";
        skill.stat_lines[7] = "法力消耗：125";
        skill.stat_count = 8;
    }
    // 天赋
    meta.talents[0].name = "焚心";
    meta.talents[0].description = "技能造成的伤害提高 12%。";
    meta.talents[0].icon = TalentIcon::Flame;
    meta.talents[0].accent_r = 255;
    meta.talents[0].accent_g = 150;
    meta.talents[0].accent_b = 60;

    meta.talents[1].name = "余烬";
    meta.talents[1].description = "普通攻击命中后额外灼烧目标，造成其最大生命 2% 的火焰伤害。";
    meta.talents[1].icon = TalentIcon::Burst;
    meta.talents[1].accent_r = 255;
    meta.talents[1].accent_g = 110;
    meta.talents[1].accent_b = 70;

    meta.talents[2].name = "熔火之躯";
    meta.talents[2].description = "生命上限 +200、防御力 +20；生命低于 50% 时攻击力额外 +15%。";
    meta.talents[2].icon = TalentIcon::Shield;
    meta.talents[2].accent_r = 255;
    meta.talents[2].accent_g = 200;
    meta.talents[2].accent_b = 110;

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
        result.name = "格洛里恩";
        result.base.attack = 200.0f;
        result.base.defense = 100.0f;
        result.base.health = 2000.0f;
        result.base.mana = 200.0f;
        result.base.mana_regen = config::kBaseManaRegenPerMinute;
        result.base.move_speed = config::kPlayerSpeed;
        result.role.primary = glory::stats::Attribute::Strength;
        result.role.secondary = glory::stats::Attribute::Intellect;
        return result;
    }();
    return kDefinition;
}

} // namespace glory::characters::gloryn
