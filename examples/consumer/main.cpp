#include <array>
#include <mnemosyne/heap.hpp>
int main()
{
    std::array<std::byte, 4096> memory;
    mnemosyne::first_fit_heap<32> heap(memory);
    auto block = heap.allocate(100, 32);
    return !block || heap.release(block.value.data) != mnemosyne::error::none;
}
