#pragma once

namespace Priston::Items
{
// Called by the shared application entry point before any item/asset consumer.
// Copies category data once. Repeated calls preserve all mutable item state.
// Returns false without copying if the complete catalogue exceeds MAX_ITEM.
bool InitializeItemTable();

// The name an item shows. Items created before the server read English
// names keep the Korean name they were signed with (the name is part of the
// item checksum, so it is never rewritten); they show the catalogue's
// English name for their code instead.
char *ItemDisplayName(unsigned int code, char *name);

// sItem index of the first entry with this CODE, or of the first whose
// LastCategory equals category ignoring ASCII case; -1 when none. Indexed when
// InitializeItemTable installs the catalogue (identity fields never change
// afterwards); a table filled otherwise is scanned.
int ItemIndexFromCode(unsigned int code);
int ItemIndexFromCategory(const char *category);
}
