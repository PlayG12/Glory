#include "glory/characters/registry.h"

#include <cstring>

#include "glory/characters/gloryn/gloryn.h"
#include "glory/characters/meilun/meilun.h"
#include "glory/characters/panyue/panyue.h"
#include "glory/characters/raine/raine.h"

namespace glory::characters {
namespace {

const Character* const kCharacters[] = {&gloryn::character(), &meilun::character(),
                                        &raine::character(), &panyue::character()};
constexpr int kCharacterCount = static_cast<int>(sizeof(kCharacters) / sizeof(kCharacters[0]));

} // namespace

int character_count() { return kCharacterCount; }

const Character& character_at(int index) {
    if (index < 0) {
        index = 0;
    } else if (index >= kCharacterCount) {
        index = kCharacterCount - 1;
    }
    return *kCharacters[index];
}

const Character* find_character(const char* id) {
    if (id == nullptr) {
        return nullptr;
    }
    for (const Character* character : kCharacters) {
        if (std::strcmp(character->metadata().id, id) == 0) {
            return character;
        }
    }
    return nullptr;
}

} // namespace glory::characters
