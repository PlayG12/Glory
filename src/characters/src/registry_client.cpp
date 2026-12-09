#include "glory/characters/client.h"

#include <cstring>

#include "glory/characters/gloryn/gloryn_client_character.h"
#include "glory/characters/meilun/meilun_client_character.h"
#include "glory/characters/panyue/panyue_client_character.h"
#include "glory/characters/raine/raine_client_character.h"

namespace glory::characters {
namespace {

const CharacterClient* const kCharacterClients[] = {&gloryn::character_client(),
                                                    &meilun::character_client(),
                                                    &raine::character_client(),
                                                    &panyue::character_client()};
constexpr int kCharacterClientCount =
    static_cast<int>(sizeof(kCharacterClients) / sizeof(kCharacterClients[0]));

} // namespace

int character_client_count() { return kCharacterClientCount; }

const CharacterClient& character_client_at(int index) {
    if (index < 0) {
        index = 0;
    } else if (index >= kCharacterClientCount) {
        index = kCharacterClientCount - 1;
    }
    return *kCharacterClients[index];
}

const CharacterClient* find_character_client(const char* id) {
    if (id == nullptr) {
        return nullptr;
    }
    for (const CharacterClient* client : kCharacterClients) {
        if (std::strcmp(client->metadata().id, id) == 0) {
            return client;
        }
    }
    return nullptr;
}

} // namespace glory::characters
