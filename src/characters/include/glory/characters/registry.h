#pragma once

#include "glory/characters/character.h"

namespace glory::characters {

// 角色注册表：集中列出当前所有角色。
// 新增角色时只需在 registry.cpp 登记，客户端与服务器都通过这里取角色。
int character_count();
const Character& character_at(int index);
const Character* find_character(const char* id);

} // namespace glory::characters
