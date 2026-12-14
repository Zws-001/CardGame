#pragma once
#include <new>

// MSVC checked iterators can allocate inside noexcept library operations.
// Only the dedicated Debug test library injects faults at recoverable boundaries.
namespace transaction_probe {
#if defined(CARDGAME_TEST_FAULTS) && defined(_MSC_VER) && _ITERATOR_DEBUG_LEVEL != 0
inline thread_local int allocationCountdown = -1;
inline void checkpoint() {
    if (allocationCountdown >= 0 && allocationCountdown-- == 0) throw std::bad_alloc{};
}
#else
inline void checkpoint() noexcept {}
#endif
}
