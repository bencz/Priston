#pragma once

#include <memory>

namespace Priston::Render { class ActorFrameMesh; }
namespace Priston::Render { class EffectMaterialGroup; }

class	smBACKGROUND {
public:

	std::shared_ptr<const Priston::Render::ActorFrameMesh> Mesh;
	Priston::Render::EffectMaterialGroup	*lpMaterialGroup;

	int	BackGroundNum;
	int	FadeShowCount;

	int BGMatNum;
	int	Color_A;
	int	Color_R;
	int	Color_G;
	int	Color_B;

	smBACKGROUND();

	int	Init( int BgNum );
	int Main();
	int Draw( int x, int y, int z, int ax, int ay, int az );
	int	Close();

};
