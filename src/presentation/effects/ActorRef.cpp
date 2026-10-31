#include "presentation/effects/ActorRef.h"

#include "app/sinLinkHeader.h"
#include "app/playmain.h"

ActorRef ActorRef::Of(smCHAR *actor)
{
    if (!actor) return {};
    return {actor, actor->dwObjectSerial, actor == lpCurPlayer};
}

smCHAR *ActorRef::Resolve() const
{
    smCHAR *actor = Local ? lpCurPlayer : Actor;
    if (!actor || !actor->Flag || !actor->MotionInfo) return nullptr;
    if (!Local && actor->dwObjectSerial != Serial) return nullptr;
    return actor;
}

bool ActorRef::Is(const smCHAR *actor) const
{
    if (!actor) return false;
    if (Local) return actor == lpCurPlayer;
    return actor == Actor && actor->dwObjectSerial == Serial;
}
