#pragma once

#include "common/BattleContracts.h"

struct CommandResponse {
    std::string requestId;
    bool success;
    std::string errorCode;
    std::string message;
    Revision revision;
};
