# Linker provisioning

The application owns MEMORY, stack reservation, section ordering and device accessibility. Include memory.ld within SECTIONS; reserve stacks explicitly and add assertions against every reserved range. NOLOAD does not initialize bytes. Construct allocator metadata before use and explicitly clear allocations when needed. Never assume retained metadata survives reboot consistently.

Use the integer values of start/end linker symbols to check ordering and compute the region length; construct a byte span only for genuinely mapped CPU-accessible RAM. Heap instances accept independent spans. DMA sections require platform validation and injected hooks; placement and alignment alone do not establish device accessibility.

This fragment has not been cross-linked or executed on ARM. It is an integration example, not firmware acceptance evidence.
