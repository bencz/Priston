#include "platform/ServerConsole.h"

#include <cerrno>
#include <cstdio>
#include <cstring>

namespace Priston::Platform
{
void ReportServerReady(const char* serverName,
                       int port,
                       int userCapacity)
{
#ifndef _WIN32
    std::printf("[SERVER] Ready for connections\n"
                "[SERVER] Name: %s\n"
                "[SERVER] Listen: 0.0.0.0:%d\n"
                "[SERVER] Users: 0/%d\n",
                serverName && serverName[0] ? serverName : "Priston",
                port,
                userCapacity);
    std::fflush(stdout);
#else
    (void)serverName;
    (void)port;
    (void)userCapacity;
#endif
}

void ReportServerListenFailure(const char* operation, int port, int error)
{
#ifndef _WIN32
    std::fprintf(stderr,
                 "[SERVER] Cannot %s on 0.0.0.0:%d (error %d: %s)\n",
                 operation ? operation : "listen",
                 port,
                 error,
                 std::strerror(error));
    std::fflush(stderr);
#else
    (void)operation;
    (void)port;
    (void)error;
#endif
}

void ReportServerContentLoaded(int monsterDefinitions, int itemDefinitions)
{
#ifndef _WIN32
    std::printf("[SERVER] Content: monster_definitions=%d item_definitions=%d\n",
                monsterDefinitions,
                itemDefinitions);
    std::fflush(stdout);
#else
    (void)monsterDefinitions;
    (void)itemDefinitions;
#endif
}

void ReportServerContentLoadFailure(const char* content)
{
#ifndef _WIN32
    std::fprintf(stderr,
                 "[SERVER] Startup stopped: no valid %s were loaded\n",
                 content ? content : "content files");
    std::fflush(stderr);
#else
    (void)content;
#endif
}

void ReportServerWorldLoaded(int configuredFields,
                             int loadedStages,
                             int monsterFiles,
                             int monsterEntries,
                             int unresolvedReferences,
                             int missingMonsterFiles,
                             int monsterFieldsWithoutStartPoints)
{
#ifndef _WIN32
    std::printf("[SERVER] World: fields=%d stages=%d monster_files=%d "
                "monster_entries=%d unresolved_monsters=%d "
                "missing_monster_files=%d monster_fields_without_start_points=%d\n",
                configuredFields,
                loadedStages,
                monsterFiles,
                monsterEntries,
                unresolvedReferences,
                missingMonsterFiles,
                monsterFieldsWithoutStartPoints);
    std::fflush(stdout);
#else
    (void)configuredFields;
    (void)loadedStages;
    (void)monsterFiles;
    (void)monsterEntries;
    (void)unresolvedReferences;
    (void)missingMonsterFiles;
    (void)monsterFieldsWithoutStartPoints;
#endif
}

void ReportServerStatus(int users,
                        int activeMonsters,
                        int receivedMessages,
                        int sendThreads,
                        int receiveThreads)
{
#ifndef _WIN32
    std::printf("[SERVER] Status: users=%d active_monsters=%d recv=%d threads=%d/%d\n",
                users,
                activeMonsters,
                receivedMessages,
                sendThreads,
                receiveThreads);
    std::fflush(stdout);
#else
    (void)users;
    (void)activeMonsters;
    (void)receivedMessages;
    (void)sendThreads;
    (void)receiveThreads;
#endif
}

void ReportServerStopping()
{
#ifndef _WIN32
    std::fputs("[SERVER] Shutdown requested; saving state and closing sockets...\n",
               stdout);
    std::fflush(stdout);
#endif
}
}
