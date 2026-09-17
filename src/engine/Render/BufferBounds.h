#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace Priston
{
namespace Render
{
	// D3D11_BUFFER_DESC::ByteWidth and D3D11_SUBRESOURCE_DATA::SysMemPitch
	// are UINT. Keep the multiplication in size_t and narrow only after this
	// predicate succeeds.
	constexpr bool FitsD3D11ByteWidth(std::size_t count, std::size_t stride)
	{
		return count > 0 && stride > 0 &&
			count <= static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()) / stride;
	}

	// Call only after FitsD3D11ByteWidth() succeeds for the same values.
	constexpr std::uint32_t D3D11ByteWidth(std::size_t count, std::size_t stride)
	{
		return static_cast<std::uint32_t>(count * stride);
	}

	inline bool TryD3D11ByteWidth(std::size_t count, std::size_t stride,
		std::uint32_t *byteWidth)
	{
		if(!byteWidth || !FitsD3D11ByteWidth(count, stride))
			return false;

		*byteWidth = D3D11ByteWidth(count, stride);
		return true;
	}
}
}
