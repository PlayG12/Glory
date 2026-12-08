#pragma once

#include "glory/characters/character.h"
#include "glory/shared/stats.h"

namespace glory::characters::meilun {

// 梅伦的角色元数据（名称、主副属性文案、四类技能）
const CharacterMetadata& metadata();

// 梅伦的基础数值定义（基础面板、主副属性）
const stats::CharacterDefinition& definition();

// 梅伦的服务器行为实现
const Character& character();

} // namespace glory::characters::meilun
