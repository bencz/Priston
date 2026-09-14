#pragma once

class rsPLAYINFO;

namespace Priston::Server
{
// Supplemental text and native addresses used only while formatting a local
// server audit entry. These values are never stored in the 32-bit wire packet.
struct AuditText
{
    const char* LParam = "";
    const char* SParam = "";
    const char* EParam = "";
    const char* LxParam = "";
    const void* expectedAddress = nullptr;
    const void* actualAddress = nullptr;
};
}

int RecordHackLogFile(rsPLAYINFO* player, void* command,
                      const Priston::Server::AuditText& text);

inline int RecordHackLogFile(rsPLAYINFO* player, void* command)
{
    return RecordHackLogFile(player, command, {});
}

// Compatibility for the original local call sites that supplied a material
// label or two record names as trailing arguments. The pointers remain native
// pointers and never pass through smTRANS_COMMAND's 32-bit integer fields.
inline int RecordHackLogFile(rsPLAYINFO* player, void* command,
                             const char* first, const char* second = nullptr,
                             const void* expectedAddress = nullptr,
                             const void* actualAddress = nullptr)
{
    Priston::Server::AuditText text;
    text.LParam = first ? first : "";
    text.SParam = second ? second : "";
    text.LxParam = text.LParam;
    text.expectedAddress = expectedAddress;
    text.actualAddress = actualAddress;
    return RecordHackLogFile(player, command, text);
}
