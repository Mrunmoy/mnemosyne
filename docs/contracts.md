# Native contracts

C++20 core APIs are noexcept, allocate no metadata from the system heap, and use caller-owned storage. Allocators are noncopyable and nonmovable. Storage and allocator instances must outlive allocations and injected resource views. Native zero-size allocation is rejected; null release succeeds. Alignment must be a nonzero power of two. Allocation reports an explicit error and leaves existing allocations intact on failure. No native allocator is implicitly synchronized or advertised ISR-safe. An application must serialize all operations including diagnostics.

`core.hpp` defines the shared result, allocation, error, statistics, checked arithmetic and non-owning resource contract. Allocation.size is the requested size. Each allocator documents metadata and fragmentation accounting. Reset/rollback only manage raw storage; callers must finish object lifetimes first. Typed ownership components must destroy constructed objects before recycling storage. Raw pointers cannot distinguish stale pointers after address reuse; generation handles can, subject to nonwrapping generations.

Physical and device addresses are integers, not CPU pointers. Portable allocation does not install MMU/MPU mappings or enforce isolation. DMA completion means injected hardware quiescence, not merely software cancellation.

Runtime adapters are opt-in. Throwing C++ allocation adapters belong outside the exception-free core. Global replacement must not be linked into ordinary host tests.
