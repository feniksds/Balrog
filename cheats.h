#pragma once

#include <vector>
#include "player.h"

// Core features
void DrawESP(const std::vector<Player>& players);
void DrawFOV();
void Aimbot(const std::vector<Player>& players, const Player& localPlayer);
void UpdateNoRecoilPatch();
void SendMouseInput(long dx, long dy, int clickState = 0, bool useRawInput = false);

// Game logic
Player GetLocalPlayer();
std::vector<Player> BuildPlayerList(const Player& localPlayer);
