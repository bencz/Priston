#include "smLib3d/LegacyLoadContext.h"

#include "smLib3d/smd3d.h"

namespace Priston
{
	std::recursive_mutex &LegacyLoadMutex()
	{
		static std::recursive_mutex mutex;
		return mutex;
	}

	LegacyLoadScope::LegacyLoadScope(smPAT3D *physique) :
		lock_(LegacyLoadMutex()),
		previousPhysique_(smASE_GetPhysique())
	{
		smASE_SetPhysique(physique);
	}

	LegacyLoadScope::~LegacyLoadScope()
	{
		smASE_SetPhysique(previousPhysique_);
	}
}
