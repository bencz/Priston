#pragma once

#include <SDL.h>

namespace Priston::Platform
{
// Each consumer holds its own SDL reference, even when another consumer has
// already initialized the subsystem. Acquire/Reset run on the owning thread;
// close devices and stop their workers before Reset. SDL_Quit belongs only to
// final application teardown, after every lease has been released.
class SdlSubsystemLease
{
public:
    explicit SdlSubsystemLease(Uint32 flags) : flags_(flags) {}
    ~SdlSubsystemLease() { Reset(); }
    SdlSubsystemLease(const SdlSubsystemLease&) = delete;
    SdlSubsystemLease& operator=(const SdlSubsystemLease&) = delete;

    bool Acquire()
    {
        if(!acquired_)
            acquired_ = SDL_InitSubSystem(flags_) == 0;
        return acquired_;
    }

    void Reset()
    {
        if(acquired_)
        {
            SDL_QuitSubSystem(flags_);
            acquired_ = false;
        }
    }

private:
    Uint32 flags_;
    bool acquired_ = false;
};
}
