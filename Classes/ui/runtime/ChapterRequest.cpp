#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/ChapterRequest.h"
#include <utility>

namespace frontend::ui::runtime {

void ChapterRequest::bind(bool multiplayer) {
    clear();
    solo_ = multiplayer ? nullptr : &AdventureRuntime::instance();
    network_ = multiplayer ? &CoopNetworkRuntime::instance() : nullptr;
}

bool ChapterRequest::selectNode(int nodeId) {
    if (solo_) return solo_->selectNode(nodeId);
    if (!network_ || pending()) return false;
    elapsed_ = 0;
    finishOnReceipt_ = false;
    id_ = network_->selectChapterNode(nodeId);
    return pending();
}

bool ChapterRequest::submit(const RoomAction& action) {
    if (pending()) return false;
    if (solo_) {
        error_ = solo_->act(action);
        return error_ == "OK";
    }
    if (!network_) return false;
    elapsed_ = 0;
    // Shop commands finish on receipt. The chapter snapshot refreshes inventory separately.
    finishOnReceipt_ = action.isShop();
    if (action.isShop()) network_->clearError();
    id_ = network_->chapterAction(action);
    return pending();
}

void ChapterRequest::clear() {
    if (pending()) network_->takeChapterActionResult(id_);
    id_.clear();
}

std::optional<CommandResponse> ChapterRequest::poll(float dt) {
    if (!pending()) return {};
    auto reply = network_->takeChapterActionResult(id_);
    if (reply && (!reply->success || finishOnReceipt_)) {
        id_.clear();
        if (!reply->success) network_->requestChapterSnapshot();
        return reply;
    }
    const float before = elapsed_;
    elapsed_ += dt;
    if (elapsed_ >= 6.f) {
        network_->requestChapterSnapshot();
        return CommandResponse{std::exchange(id_, {}), false, "REQUEST_TIMEOUT", "等待房主确认超时，请重试。", 0};
    }
    if (before < 2.f && elapsed_ >= 2.f) network_->requestChapterSnapshot();
    return {};
}

}  // namespace frontend::ui::runtime
