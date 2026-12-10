#include "ui/demo/AdventureSession.h"

namespace frontend::ui::demo {

AdventureSession& AdventureSession::instance() {
    static AdventureSession session;
    return session;
}

void AdventureSession::reset() {
    characterId_ = "ironclad";
}

void AdventureSession::selectCharacter(const std::string& characterId) {
    for (const auto& character : characters()) {
        if (character.id == characterId) {
            characterId_ = characterId;
            return;
        }
    }
}

const std::string& AdventureSession::characterId() const {
    return characterId_;
}

const CharacterData& AdventureSession::character() const {
    return characterById(characterId_);
}

}  // namespace frontend::ui::demo
