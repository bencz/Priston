#pragma once

// Frozen 32-bit item identity layout, shared by saves, packets and content.
// MASK2 includes the top-level type byte: it is the complete family identity.
#define sinITEM_MASK1 0xFF000000
#define sinITEM_MASK2 0xFFFF0000
#define sinITEM_MASK3 0x0000FFFF
