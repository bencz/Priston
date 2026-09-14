#include "server/game/PlayerSession.h"
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

namespace
{
void Require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
}
int main()
{
    try
    {
        auto player = std::make_unique<rsPLAYINFO>();
        Require(player->SetServerMoney(100) && player->AddServerMoney(20) && player->SubServerMoney(30) &&
                player->ServerMoney == 90, "ordinary money operations changed");
        player->ServerMoney = std::numeric_limits<int>::max() - 1;
        Require(!player->AddServerMoney(2) && player->ServerMoney == std::numeric_limits<int>::max(),
                "addition overflow wrapped the original 32-bit money field");
        player->ServerMoney = 0;
        Require(!player->SubServerMoney(std::numeric_limits<int>::min()) && player->ServerMoney == std::numeric_limits<int>::max(),
                "negative subtraction overflow wrapped the money field");
        player->ServerMoney = -149999999;
        Require(!player->SubServerMoney(2) && player->ServerMoney == -150000000, "original lower money bound lost");
        Require(!player->SetServerMoney(150000001) && player->ServerMoney == 0, "original invalid set reset changed");
        Require(!player->SetServerMoney(-150000001) && player->ServerMoney == -150000000, "original invalid set clamp changed");
        std::cout << "Original server money bounds and defined 32-bit overflow behavior passed\n";
    }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    return 0;
}
