#pragma once

namespace Priston::Items
{
// Called by the shared application entry point before any item/asset consumer.
// Copies category data once. Repeated calls preserve all mutable item state.
// Returns false without copying if the complete catalogue exceeds MAX_ITEM.
bool InitializeItemTable();
}
