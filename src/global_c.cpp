#include <mnemosyne/runtime.hpp>
#include <cerrno>
extern "C" {
void* malloc(std::size_t n) noexcept {auto* p=mnemosyne::runtime::allocate(n);if(!p) errno=ENOMEM;return p;}
void free(void* p) noexcept {(void)mnemosyne::runtime::release(p);}
void* calloc(std::size_t n,std::size_t s) noexcept {auto* p=mnemosyne::runtime::callocate(n,s);if(!p) errno=ENOMEM;return p;}
void* realloc(void* p,std::size_t n) noexcept {auto* q=mnemosyne::runtime::reallocate(p,n);if(!q && n) errno=ENOMEM;return q;}
void* aligned_alloc(std::size_t a,std::size_t n) noexcept {auto* p=mnemosyne::runtime::aligned_allocate(a,n);if(!p) errno=ENOMEM;return p;}
int posix_memalign(void** p,std::size_t a,std::size_t n) noexcept {return mnemosyne::runtime::posix_allocate(p,a,n);}
}
