#pragma once

#include <string>

#include "ui/demo/DemoData.h"

namespace frontend::ui::demo {

class AdventureSession {
public:
    static AdventureSession& instance();

    void reset();
    void selectCharacter(const std::string& characterId);
    const std::string& characterId() const;
    const CharacterData& character() const;

private:
    AdventureSession() = default;
    std::string characterId_ = "ironclad";
};

}  // namespace frontend::ui::demo
