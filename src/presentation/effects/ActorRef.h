#pragma once

#include "platform/Types.h"

class smCHAR;

// The actor an effect belongs to. Effects started on the local player follow lpCurPlayer, which the game moves
// to another object about once a minute. Any other actor is valid while its slot still holds the actor the
// effect started on: closing it (leaving the field, out of range) or reusing the slot ends the reference.
struct ActorRef
{
    smCHAR *Actor = nullptr;
    DWORD Serial = 0;
    bool Local = false;

    static ActorRef Of(smCHAR *actor);

    // The actor while it is open and animated; nullptr once it is gone.
    smCHAR *Resolve() const;
    bool Is(const smCHAR *actor) const;
};
