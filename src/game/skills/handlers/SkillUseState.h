#pragma once

// Storage remains in Tempskron.cpp; class handlers share the same state.
extern int CheckMana;
extern int CheckStamina;
extern int CheckMastery;
int RequireStateCheck(int Mana);
struct sSKILL;
int CheckContinueSkillUse(sSKILL* pSkill);
