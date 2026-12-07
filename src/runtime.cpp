#include <mnemosyne/runtime.hpp>
#include <array>
#include <cstring>
#include <cerrno>
#ifndef MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS
#define MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS 1024
#endif
static_assert(MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS > 0);
namespace mnemosyne::runtime {
namespace {
struct entry { void* pointer{}; std::size_t size{}; };
constinit resource backend{};
constinit std::array<entry,MNEMOSYNE_RUNTIME_MAX_ALLOCATIONS> entries{};
constinit std::size_t count{};
constinit synchronization sync{};
struct guard {
 guard() noexcept {if(sync.lock) sync.lock(sync.context);}
 ~guard() noexcept {if(sync.unlock) sync.unlock(sync.context);}
};
}
error configure_synchronization(synchronization value) noexcept {
 if(count) return error::busy;
 if(bool(value.lock)!=bool(value.unlock)) return error::invalid_argument;
 sync=value; return error::none;
}
error register_resource(resource r) noexcept {
 guard held;
 if(count) return error::busy;
 if(bool(r.allocate_fn)!=bool(r.release_fn)) return error::invalid_argument;
 backend=r; return error::none;
}
std::size_t live_allocations() noexcept { guard held; return count; }
static void* allocate_unlocked(std::size_t size, std::size_t alignment) noexcept {
 entry* slot=nullptr;
 for(auto& e:entries) if(!e.pointer) { slot=&e; break; }
 if(!slot) return nullptr;
 auto a=backend.allocate(size ? size : 1,alignment); if(!a) return nullptr;
 *slot={a.value.data,size}; ++count; return a.value.data;
}
static error release_unlocked(void* p) noexcept {
 if(!p) return error::none;
 for(auto& e:entries) if(e.pointer==p) {
  auto status=backend.release(p); if(status==error::none) {e={};--count;} return status;
 }
 return error::invalid_pointer;
}
void* allocate(std::size_t size, std::size_t alignment) noexcept {
 guard held; return allocate_unlocked(size,alignment);
}
error release(void* p) noexcept { guard held; return release_unlocked(p); }
void* callocate(std::size_t n,std::size_t s) noexcept {
 guard held;
 auto size=checked_mul(n,s); if(!size) return nullptr;
 auto* p=allocate_unlocked(size.value,alignof(std::max_align_t)); if(p) std::memset(p,0,size.value); return p;
}
void* reallocate(void* p,std::size_t size) noexcept {
 guard held;
 if(!p) return allocate_unlocked(size,alignof(std::max_align_t));
 for(auto& e:entries) if(e.pointer==p) {
  if(!size) {release_unlocked(p);return nullptr;}
  auto* q=allocate_unlocked(size,alignof(std::max_align_t)); if(!q) return nullptr;
  std::memcpy(q,p,e.size<size ? e.size:size);
  if(release_unlocked(p)!=error::none) { (void)release_unlocked(q); return nullptr; }
  return q;
 }
 return nullptr;
}
void* aligned_allocate(std::size_t alignment,std::size_t size) noexcept {
 if(!power_of_two(alignment) || size%alignment) return nullptr;
 return allocate(size,alignment);
}
int posix_allocate(void** output,std::size_t alignment,std::size_t size) noexcept {
 if(!output || !power_of_two(alignment) || alignment%sizeof(void*)) return EINVAL;
 auto* p=allocate(size,alignment); if(!p) return ENOMEM;
 *output=p; return 0;
}
}
