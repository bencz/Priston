#pragma once

#include <mutex>

class smPAT3D;

namespace Priston
{
	// One owner for legacy parser scratch state. Recursive acquisition supports
	// field -> actor -> bone/mesh loading. Spawners can try-lock and defer work.
	std::recursive_mutex &LegacyLoadMutex();

	// Hold this across the whole select-skeleton/read-body/read-head sequence.
	// Nested loads restore the caller's physique binding on every exit path.
	// Do not join a loading worker while holding the scope: it may need this lock.
	class LegacyLoadScope
	{
	public:
		explicit LegacyLoadScope(smPAT3D *physique = nullptr);
		~LegacyLoadScope();

		LegacyLoadScope(const LegacyLoadScope &) = delete;
		LegacyLoadScope &operator=(const LegacyLoadScope &) = delete;

	private:
		std::unique_lock<std::recursive_mutex> lock_;
		smPAT3D *previousPhysique_;
	};
}
