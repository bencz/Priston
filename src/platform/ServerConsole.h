#pragma once

namespace Priston::Platform
{
void ReportServerReady(const char* serverName,
                       int port,
                       int userCapacity);
void ReportServerListenFailure(const char* operation, int port, int error);
void ReportServerContentLoaded(int monsterDefinitions, int itemDefinitions);
void ReportServerContentLoadFailure(const char* content);
void ReportServerWorldLoaded(int configuredFields,
                             int loadedStages,
                             int monsterFiles,
                             int monsterEntries,
                             int unresolvedReferences,
                             int missingMonsterFiles,
                             int monsterFieldsWithoutStartPoints);
void ReportServerStatus(int users,
                        int activeMonsters,
                        int receivedMessages,
                        int sendThreads,
                        int receiveThreads);
void ReportServerStopping();
}
