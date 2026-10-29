#pragma once

class smCHAR;

// Companion combat queries and requests belong to gameplay, not the renderer
// or packet dispatcher. The existing packet format and damage rules are retained.
smCHAR *FindNearMonster(smCHAR *owner);
int SendFalconDamage(smCHAR *owner);
int SendDancingSwordDamage(smCHAR *target);
int SendMegneticSphereDamage(smCHAR *target);
// The hit of an attacking companion (Summon Muspell, Summon Ramiel) on a monster.
int SendCompanionDamage(smCHAR *target, int play);

namespace Priston::Game
{
    // These are legacy simulation ticks, not rendered frames. Keep the thresholds
    // and check-before-increment order when advancing independent companions.
    struct FalconTiming
    {
        int gateTicks = 0;
        int hoverTicks = 0;
        int hoverOffset = 0;
        int returnTicks = 0;
        bool returningNearOwner = false;

        bool AdvanceGate()
        {
            const bool ready = gateTicks > 40;
            if (ready)
                gateTicks = 0;
            ++gateTicks;
            return ready;
        }

        void AdvanceHover()
        {
            hoverOffset += hoverTicks < 120 ? 30 : -30;
            if (++hoverTicks >= 240)
                hoverTicks = 0;
        }

        bool AdvanceReturn(bool nearOwner)
        {
            returningNearOwner = returningNearOwner || nearOwner;
            if (!returningNearOwner)
                return false;

            const bool ready = returnTicks > 8;
            if (ready)
            {
                returningNearOwner = false;
                returnTicks = 0;
            }
            ++returnTicks;
            return ready;
        }
    };

    // One combat event per attack cycle, independently of particle allocation.
    class CompanionHitEvent
    {
    public:
        bool Consume(float frame, float marker, bool hasTarget)
        {
            if (issued_ || frame < marker || !hasTarget)
                return false;
            issued_ = true;
            return true;
        }

        void Reset() { issued_ = false; }

    private:
        bool issued_ = false;
    };
}
