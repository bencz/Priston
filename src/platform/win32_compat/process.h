#pragma once

#include <cstdint>

using _beginthread_proc_type = void (*)(void*);
std::uintptr_t _beginthread(_beginthread_proc_type function, unsigned stackSize, void* argument);
void _endthread();
