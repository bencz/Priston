#include <stdexcept>
#include <cstdint>
#include <limits>

#include "render/resources/BufferBounds.h"

namespace
{
	constexpr std::size_t kMaximumD3D11ByteWidth =
		static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max());

	static_assert(Priston::Render::FitsD3D11ByteWidth(1, 1),
		"A one-byte D3D11 allocation must fit");
	static_assert(Priston::Render::FitsD3D11ByteWidth(kMaximumD3D11ByteWidth / 4, 4),
		"The largest four-byte-aligned D3D11 allocation must fit");
	static_assert(!Priston::Render::FitsD3D11ByteWidth(kMaximumD3D11ByteWidth / 4 + 1, 4),
		"A four-byte allocation beyond UINT_MAX must be rejected");
}

void Require(bool result)
{
	if(!result) throw std::runtime_error("D3D byte-width boundary check failed");
}

int main()
{
	std::uint32_t byteWidth = 0;
	Require(Priston::Render::TryD3D11ByteWidth(3, 4, &byteWidth));
	Require(byteWidth == 12);

	byteWidth = 99;
	Require(!Priston::Render::TryD3D11ByteWidth(kMaximumD3D11ByteWidth / 4 + 1, 4, &byteWidth));
	Require(byteWidth == 99);
	Require(!Priston::Render::TryD3D11ByteWidth(1, 4, nullptr));
	Require(!Priston::Render::FitsD3D11ByteWidth(0, 4));
	Require(!Priston::Render::FitsD3D11ByteWidth(1, 0));
	Require(!Priston::Render::FitsD3D11ByteWidth(std::numeric_limits<std::size_t>::max(), 4));
	return 0;
}
