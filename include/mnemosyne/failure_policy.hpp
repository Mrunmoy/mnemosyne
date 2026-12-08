#pragma once
#include <cstddef>
namespace mnemosyne::runtime
{
enum class failure_reason
{
    allocation_failure,
    size_overflow,
    release_failure
};
struct failure_info
{
    failure_reason reason;
    std::size_t size;
    std::size_t alignment;
};
using failure_handler = void (*)(failure_info) noexcept;
// Configure before starting concurrent clients. A handler must not allocate or
// return. A returning handler is followed by abort; null selects abort directly.
failure_handler set_failure_handler(failure_handler) noexcept;
[[noreturn]] void allocation_fatal(failure_info) noexcept;
} // namespace mnemosyne::runtime
