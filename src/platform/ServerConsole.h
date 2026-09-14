#pragma once

namespace Priston::Platform
{
void ReportServerReady(const char* serverName,
                       int port,
                       int userCapacity);
void ReportServerListenFailure(const char* operation, int port, int error);
void ReportServerStatus(int users,
                        int activeMonsters,
                        int receivedMessages,
                        int sendThreads,
                        int receiveThreads);
void ReportServerStopping();
}
