#include "glory/characters/raine/raine.h"

#include "glory/shared/config.h"

namespace glory::characters::raine {
namespace {

// 1 米 = 80 像素，技能距离与宽度统一用像素表示
constexpr float kMeter = 80.0f;

CharacterMetadata make_metadata() {
    CharacterMetadata meta;
    meta.id = "raine";
    meta.name = "雷恩";
    meta.subtitle = "敏捷 · 力量";
    meta.role_text = "主属性 敏捷 · 副属性 力量";

    // 普通攻击：前方雷刃横扫
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::NormalAttack)];
        skill.name = "雷刃";
        skill.description = "朝面朝方向挥出雷刃，对前方扇形范围内的目标造成伤害。";
        skill.cooldown = 0.7f;
        skill.range = 1.6f * kMeter;
        skill.damage_ratio = 0.8f;
        skill.mana_cost = 0.0f;
        skill.consume_stack_bonus = 0.3f; // 消耗感电时追加 30% 攻击力雷电伤害
        skill.effect = SkillEffectKind::Instant;
        skill.icon = SkillIcon::Sword;
        skill.accent_r = 190;
        skill.accent_g = 160;
        skill.accent_b = 255;
        skill.stat_lines[0] = "攻击距离：1.6米";
        skill.stat_lines[1] = "雷刃伤害：80%攻击力";
        skill.stat_lines[2] = "附着感电时消耗1层";
        skill.stat_lines[3] = "雷电附加：30%攻击力";
        skill.stat_lines[4] = "冷却时间：0.7秒";
        skill.stat_lines[5] = "法力消耗：0";
        skill.stat_count = 6;
    }

    // 主要技能 Q：冲刺突袭
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillQ)];
        skill.name = "疾影突袭";
        skill.description = "向目标方向疾速冲刺，对路径上的目标造成伤害并叠加感电。";
        skill.cooldown = 5.0f;
        skill.range = 5.0f * kMeter;
        skill.width = 1.2f * kMeter;
        skill.damage_ratio = 0.9f;
        skill.mana_cost = 25.0f;
        skill.duration = 0.0f;
        skill.effect = SkillEffectKind::DashStrike;
        skill.electro_stacks = 1;
        skill.electro_duration = 6.0f;
        skill.fx_duration = 0.45f;
        skill.icon = SkillIcon::Dash;
        skill.accent_r = 150;
        skill.accent_g = 130;
        skill.accent_b = 255;
        skill.stat_lines[0] = "冲刺距离：5米";
        skill.stat_lines[1] = "路径伤害：90%攻击力";
        skill.stat_lines[2] = "感电叠加：1层";
        skill.stat_lines[3] = "感电持续：6秒";
        skill.stat_lines[4] = "冷却时间：5秒";
        skill.stat_lines[5] = "法力消耗：25";
        skill.stat_count = 6;
    }

    // 次要技能 E：延迟引爆的雷牢
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillE)];
        skill.name = "雷牢";
        skill.description =
            "在指定位置降下雷牢，短暂延迟后引爆，对范围内目标造成伤害并减速，同时叠加感电。";
        skill.cooldown = 9.0f;
        skill.range = 5.0f * kMeter; // 最大施放距离
        skill.radius = 1.8f * kMeter;
        skill.damage_ratio = 1.0f;
        skill.mana_cost = 50.0f;
        skill.delay = 0.6f;
        skill.duration = 0.0f;
        skill.effect = SkillEffectKind::DelayedBurst;
        skill.slow_ratio = 0.4f;
        skill.slow_duration = 2.0f;
        skill.electro_stacks = 1;
        skill.electro_duration = 6.0f;
        skill.fx_duration = 0.95f;
        skill.icon = SkillIcon::Burst;
        skill.accent_r = 120;
        skill.accent_g = 215;
        skill.accent_b = 255;
        skill.stat_lines[0] = "最大施放：5米";
        skill.stat_lines[1] = "雷牢半径：1.8米";
        skill.stat_lines[2] = "引爆延迟：0.6秒";
        skill.stat_lines[3] = "雷牢伤害：100%攻击力";
        skill.stat_lines[4] = "减速：40%";
        skill.stat_lines[5] = "减速持续：2秒";
        skill.stat_lines[6] = "感电叠加：1层";
        skill.stat_lines[7] = "冷却时间：9秒";
        skill.stat_lines[8] = "法力消耗：50";
        skill.stat_count = 9;
    }

    // 核心技能 R：瞬移雷霆斩杀
    {
        auto& skill = meta.skills[static_cast<int>(SkillSlot::SkillR)];
        skill.name = "瞬狱雷杀";
        skill.description =
            "瞬移到目标位置并引爆雷霆，对范围内目标造成伤害；目标感电层数越高伤害越高，"
            "对低生命目标额外斩杀。";
        skill.cooldown = 50.0f;
        skill.range = 6.0f * kMeter; // 最大瞬移距离
        skill.radius = 2.0f * kMeter;
        skill.damage_ratio = 1.7f;
        skill.mana_cost = 110.0f;
        skill.duration = 0.0f;
        skill.effect = SkillEffectKind::BlinkBurst;
        skill.stack_damage_bonus = 0.12f;
        skill.execute_threshold = 0.35f;
        skill.execute_bonus = 0.35f;
        skill.electro_stacks = 1;
        skill.electro_duration = 6.0f;
        skill.fx_duration = 0.8f;
        skill.icon = SkillIcon::Sigil;
        skill.accent_r = 205;
        skill.accent_g = 160;
        skill.accent_b = 255;
        skill.stat_lines[0] = "瞬移距离：6米";
        skill.stat_lines[1] = "爆发半径：2米";
        skill.stat_lines[2] = "爆发伤害：170%攻击力";
        skill.stat_lines[3] = "每层感电：+12%伤害";
        skill.stat_lines[4] = "斩杀：生命<35%时+35%";
        skill.stat_lines[5] = "感电叠加：1层";
        skill.stat_lines[6] = "冷却时间：50秒";
        skill.stat_lines[7] = "法力消耗：110";
        skill.stat_count = 8;
    }
    // 天赋
    meta.talents[0].name = "蓄雷";
    meta.talents[0].description = "感电最大层数提升至 4 层，每层增伤提升至 6%。";
    meta.talents[0].icon = TalentIcon::Bolt;
    meta.talents[0].accent_r = 190;
    meta.talents[0].accent_g = 150;
    meta.talents[0].accent_b = 255;

    meta.talents[1].name = "疾风步";
    meta.talents[1].description = "移动速度 +8%，「疾影突袭」冷却 -15%。";
    meta.talents[1].icon = TalentIcon::Swift;
    meta.talents[1].accent_r = 150;
    meta.talents[1].accent_g = 220;
    meta.talents[1].accent_b = 255;

    meta.talents[2].name = "绝影";
    meta.talents[2].description = "「瞬狱雷杀」斩杀阈值提升至 45%，命中后返还 20 点法力。";
    meta.talents[2].icon = TalentIcon::Blade;
    meta.talents[2].accent_r = 210;
    meta.talents[2].accent_g = 170;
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
        result.name = "雷恩";
        result.base.health = 1700.0f;
        result.base.attack = 190.0f;
        result.base.defense = 70.0f;
        result.base.mana = 240.0f;
        result.base.mana_regen = 70.0f;
        result.base.move_speed = config::kPlayerSpeed;
        result.role.primary = glory::stats::Attribute::Agility;
        result.role.secondary = glory::stats::Attribute::Strength;
        return result;
    }();
    return kDefinition;
}

} // namespace glory::characters::raine
