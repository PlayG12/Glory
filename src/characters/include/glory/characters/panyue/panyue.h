#pragma once

#include "glory/characters/character.h"
#include "glory/shared/stats.h"

namespace glory::characters::panyue {

// 磐岳的角色元数据（名称、主副属性文案、四类技能与天赋）
const CharacterMetadata& metadata();

// 磐岳的基础数值定义（基础面板、主副属性）
const stats::CharacterDefinition& definition();

// 磐岳的服务器行为实现
const Character& character();

} // namespace glory::characters::panyue
