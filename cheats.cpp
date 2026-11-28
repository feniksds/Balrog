#include "cheats.h"
#include "globals.h"
#include "memory.h"
#include "vec.h"
#include <chrono>
#include <iostream>

#include <setupapi.h>
#pragma comment(lib, "setupapi.lib")
#include <initguid.h> 
#include <hidsdi.h>
#include <hidpi.h>
#pragma comment(lib, "hid.lib") // Needed for HID

// ==========================================
// UMDF FAKERINPUT HID Report
// ==========================================
#define REPORTID_CONTROL 0x40          
#define REPORTID_RELATIVE_MOUSE 0x03    
#define CONTROL_REPORT_SIZE 0x41

//FakerInput HIDReport
#pragma pack(push, 1)
struct FakerInputRelativeMouseReport {
    BYTE ReportID;
    BYTE Buttons;
    SHORT X;
    SHORT Y;
    BYTE Wheel;
    BYTE HWheel;  
};
#pragma pack(pop)

HANDLE hFakerDevice = INVALID_HANDLE_VALUE;

bool InitFakerInput() {
    if (hFakerDevice != INVALID_HANDLE_VALUE) return true;

    // Retrieve the HID device interface class GUID.
    GUID hidGuid;
    HidD_GetHidGuid(&hidGuid);

    HDEVINFO deviceInfoSet = SetupDiGetClassDevs(&hidGuid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (deviceInfoSet == INVALID_HANDLE_VALUE) return false;

    SP_DEVICE_INTERFACE_DATA deviceInterfaceData;
    deviceInterfaceData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

    // Enumerate HID device interfaces to locate the FakerInput device.
    for (int i = 0; SetupDiEnumDeviceInterfaces(deviceInfoSet, NULL, &hidGuid, i, &deviceInterfaceData); ++i) {
        DWORD requiredSize = 0;
        SetupDiGetDeviceInterfaceDetail(deviceInfoSet, &deviceInterfaceData, NULL, 0, &requiredSize, NULL);

        PSP_DEVICE_INTERFACE_DETAIL_DATA detailData = (PSP_DEVICE_INTERFACE_DETAIL_DATA)malloc(requiredSize);
        detailData->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);

        if (SetupDiGetDeviceInterfaceDetail(deviceInfoSet, &deviceInterfaceData, detailData, requiredSize, NULL, NULL)) {
            HANDLE hDevice = CreateFileW(detailData->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);

            if (hDevice != INVALID_HANDLE_VALUE) {
                PHIDP_PREPARSED_DATA preparsedData;
                if (HidD_GetPreparsedData(hDevice, &preparsedData)) {
                    HIDP_CAPS caps;
                    NTSTATUS status = HidP_GetCaps(preparsedData, &caps);
                    HidD_FreePreparsedData(preparsedData);

                    if (status == HIDP_STATUS_SUCCESS) {
                        // Match the vendor-defined HID interface exposed by FakerInput.
                        // These identifiers must match the driver's HID report descriptor:
                        // Usage Page 0xFF00, Usage 0x01.
                        if (caps.UsagePage == 0xFF00 && caps.Usage == 0x01) {
                            std::wcout << L"[*] FakerInput interface found at: " << detailData->DevicePath << L"\n";

                            hFakerDevice = hDevice; 
                            free(detailData);
                            SetupDiDestroyDeviceInfoList(deviceInfoSet);
                            std::cout << "[+] Successfully opened the FakerInput device.\n";
                            return true;
                        }

                    }else{
                        std::cerr << "[!] HidP_GetCaps failed: 0x"<< std::hex << status << std::dec << "\n";
                    }
                    
                }
                // Release handles for devices that do not match the expected interface.
                CloseHandle(hDevice);
            }
        }
        free(detailData);
    }

    SetupDiDestroyDeviceInfoList(deviceInfoSet);
    std::cout << "[!] FakerInput HID interface not found. Is the driver running?\n";
    return false;
}


bool WorldToScreen(const Vec3& world, Vec2& screen, float* m, int width, int height) {
    // Interpret the view-projection matrix as column-major: element (row, col) is m[row + col * 4].
    float clipX = world.x * m[0] + world.y * m[4] + world.z * m[8] + m[12];
    float clipY = world.x * m[1] + world.y * m[5] + world.z * m[9] + m[13];
    float clipW = world.x * m[3] + world.y * m[7] + world.z * m[11] + m[15];

    if (clipW < 0.001f) return false;

    float ndcX = clipX / clipW;
    float ndcY = clipY / clipW;

    screen.x = (width / 2.0f) + (ndcX * width / 2.0f);
    screen.y = (height / 2.0f) - (ndcY * height / 2.0f);

    return true;
}

Player GetLocalPlayer() {
    Player localPlayer(OFFSET_LOCALPLAYER, true);
    if (!localPlayer.IsValid()) return Player();  

    if (settings.infiniteAmmo) {
        localPlayer.SetMag(999);
        localPlayer.SetAmmo(999);
    }
    if (settings.godmode) {
        localPlayer.SetHealth(100);
        localPlayer.SetShield(100);
    }
    return localPlayer;
}

std::vector<Player> BuildPlayerList(const Player& localPlayer) {
    float* viewMatrix = RPM<float*>(OFFSET_VIEWMATRIX_BASE);
    std::vector<Player> players;

    int outTotalPlayers = RPM<int>(OFFSET_NUMPLAYERS);
    uintptr_t playerListPtr = static_cast<uintptr_t>(RPM<uint32_t>(OFFSET_PLAYERLIST));
    if (playerListPtr == 0 || outTotalPlayers <= 0 || outTotalPlayers > MAX_PLAYERS)
        return players;

    int currentFrame = RPM<int>(OFFSET_CURRENT_FRAME);

    for (int i = 0; i < MAX_PLAYERS; ++i) {
        uintptr_t entryAddress = playerListPtr + i * sizeof(uint32_t);
        uintptr_t playerPtr = static_cast<uintptr_t>(RPM<uint32_t>(entryAddress));
        if (!playerPtr) continue;

        Player p(playerPtr);
        if (!p.IsValid() || !p.IsAlive()) continue;

        if (!WorldToScreen(p.HeadPos(), p.screenHead, viewMatrix, screenWidth, screenHeight)) { continue; }
        if (!WorldToScreen(p.FeetPos(), p.screenFeet, viewMatrix, screenWidth, screenHeight)) { continue; }

        p.isEnemy = p.IsEnemy(localPlayer);
        p.isVisible = p.IsVisible(currentFrame);
        p.distance = p.DistanceTo(localPlayer);
        p.ComputeBoxDimensions();
        p.distanceToAim = Vec2{ (float)screenWidth / 2, (float)screenHeight / 2 }.DistanceTo(p.screenHead);

        players.push_back(std::move(p));
        if ((int)players.size() >= outTotalPlayers - 1)
            break;
    }

    return players;
}

void DrawFOV() {
    if (!ImGui::GetCurrentContext()) return;
    auto* drawList = ImGui::GetBackgroundDrawList();
    if (!drawList) return;
    if (settings.showFovCircle) {
        ImVec2 center = ImVec2(screenWidth / 2.f, screenHeight / 2.f);
        drawList->AddCircle(center, settings.fovSize, IM_COL32(255, 255, 0, 255), 64, 2.0f);
    }
}

void DrawESP(const std::vector<Player>& players) {
    if (!ImGui::GetCurrentContext()) return;

    ImDrawList* drawList = ImGui::GetBackgroundDrawList(); // use BackgroundDrawList to avoid z-order issues
    if (!drawList) return;

    for (const auto& player : players) {
        if (settings.showEnemies && player.isEnemy) {
            player.DrawBox(drawList, 3.0f);
            player.DrawHealthBar(drawList);
            player.DrawNameAndDistance(drawList);
            if (settings.showSnaplines)
                player.DrawSnapline(drawList);
        }

        if (settings.showFriendlies && !player.isEnemy) {
            player.DrawBox(drawList, 3.0f);
            player.DrawHealthBar(drawList);
            player.DrawNameAndDistance(drawList);
            if (settings.showSnaplines)
                player.DrawSnapline(drawList);
        }
    }
}

void Aimbot(const std::vector<Player>& players, const Player& localPlayer) {
    if (!settings.enableAimbot) return;

    static bool isShooting = false;
    static float fractionalX = 0.0f;
    static float fractionalY = 0.0f;

	HWND fgWindow = GetForegroundWindow();
    if (fgWindow == hwndGame && hwndGame != NULL) {
        RECT clientRect;
        GetClientRect(hwndGame, &clientRect);
        MapWindowPoints(hwndGame, NULL, (LPPOINT)&clientRect, 2);

        // Restrict the cursor to the game window while it is in the foreground.
        ClipCursor(&clientRect); 

    }else {
        ClipCursor(NULL); // Release the cursor when the game loses focus.

        if (settings.virtualInput && isShooting) {
            SendMouseInput(0, 0, -1,settings.useRawInput);
            isShooting = false;

        }else if (!settings.virtualInput && settings.autoShoot) {
            WPM<bool>(localPlayer.address + 0x204, false);
        }
        return; // Block  aimbot if not ingame
    }

    if (!(GetAsyncKeyState(VK_RBUTTON) & 0x8000)) {
        if (settings.virtualInput && isShooting) {
            SendMouseInput(0, 0, -1, settings.useRawInput); // Release left mouse button.
            isShooting = false;

        }else if (!settings.virtualInput && settings.autoShoot) {
            WPM<bool>(localPlayer.address + 0x204, false); // Release the in-game firing state.
        }
        return;
    }
    
    const Player* closestPlayer = nullptr;

    for (const auto& player : players) {
        if (!player.isEnemy) continue;
        if (!player.isVisible) continue;
        if (player.distanceToAim > settings.fovSize) continue;
        if (!closestPlayer || player.distanceToAim < closestPlayer->distanceToAim)
            closestPlayer = &player;
    }

    if (closestPlayer) {
        std::chrono::high_resolution_clock::time_point start_time;
        if (settings.showTiming) {
            start_time = std::chrono::high_resolution_clock::now();
        }

        if (settings.virtualInput) {
            float centerX = screenWidth / 2.0f;
            float centerY = screenHeight / 2.0f;

            // Screen-space target coordinates
            float targetX = closestPlayer->screenHead.x;
            float targetY = closestPlayer->screenHead.y;

            // Offset from the screen center to the target
            float deltaX = targetX - centerX;
            float deltaY = targetY - centerY;

            float mouseSensitivityX = 0.4f;
            float mouseSensitivityY = 0.3f;

            float rawMoveX = deltaX * mouseSensitivityX;
            float rawMoveY = deltaY * mouseSensitivityY;

            // Calculate the pixel distance between the crosshair and the target
            float distanceInPixels = std::sqrt((deltaX * deltaX) + (deltaY * deltaY));

            // Adjust smoothing based on the distance to the target
            float dynamicSmooth = 1.0f;
            if (distanceInPixels > 100.0f) {
                dynamicSmooth = 1.2f; 

            }else if (distanceInPixels > 30.0f) {
                dynamicSmooth = 2.5f; 

            }else {
                dynamicSmooth = 4.0f; 
            }

            bool isMoving = (GetAsyncKeyState('Z') & 0x8000) || (GetAsyncKeyState('Q') & 0x8000) ||
                (GetAsyncKeyState('S') & 0x8000) || (GetAsyncKeyState('D') & 0x8000);

            if (isMoving) {
                dynamicSmooth = 1.5f; 
			}

            rawMoveX /= dynamicSmooth;
            rawMoveY /= dynamicSmooth;
            rawMoveX += fractionalX;
            rawMoveY += fractionalY;

            // Preserve fractional movement to avoid losing small mouse deltas
            long moveX = static_cast<long>(rawMoveX);
            long moveY = static_cast<long>(rawMoveY);

            fractionalX = rawMoveX - moveX;
            fractionalY = rawMoveY - moveY;

            // Clamp each movement step to limit abrupt cursor jumps 
            long maxJump = 25;
            if (moveX > maxJump) moveX = maxJump;
            if (moveX < -maxJump) moveX = -maxJump;
            if (moveY > maxJump) moveY = maxJump;
            if (moveY < -maxJump) moveY = -maxJump;

            bool shouldShoot = false;
            if (!isShooting) {
                // Start firing when the target is within the 15 pixel threshold
                if (settings.autoShoot && distanceInPixels < 15.0f) shouldShoot = true;
            }
            else {
                // Continue firing while the target remains within the 35 pixel threshold
                if (settings.autoShoot && distanceInPixels < 35.0f) shouldShoot = true;
            }
            int clickAction = 0; // 0 = do nothing, 1 = press, -1 = release

            if (shouldShoot && !isShooting) {
                clickAction = 1; // press left button
                isShooting = true;
            }
            else if (!shouldShoot && isShooting) {
                clickAction = -1; // release left button
                isShooting = false;
            }

            // Send mouse movement and button-state changes 
            if (moveX != 0 || moveY != 0 || clickAction != 0) {
                SendMouseInput(moveX, moveY, clickAction, settings.useRawInput);
            }

        }else{
            Vec2 aimAngles = CalcAimAngles(localPlayer.HeadPos(), closestPlayer->HeadPos());
            WPM<float>(localPlayer.address + 0x34, aimAngles.y);      // yaw
            WPM<float>(localPlayer.address + 0x38, aimAngles.x);      // pitch
            if (settings.autoShoot) {
                WPM<bool>(localPlayer.address + 0x204, true);
            }
        }

        if (settings.showTiming) {
            auto end_time = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();

            std::cout << (settings.virtualInput ? "[VIRTUAL INPUT]" : "[MEMORY WRITE]")
                << " Time: " << duration << " µsecs.\n";
        }

    }else {
        if (settings.virtualInput && isShooting) {
			SendMouseInput(0, 0, -1, settings.useRawInput); 
			isShooting = false;

        }else if (!settings.virtualInput && settings.autoShoot) {
            WPM<bool>(localPlayer.address + 0x204, false); 
		}
        fractionalX = 0.0f;
        fractionalY = 0.0f;
    }
}

void SendMouseInput(long dx, long dy, int clickState,bool useRawInput) {
    if (useRawInput) {
        if (!InitFakerInput()) return; // Abort if the FakerInput device cannot be initialized

        static BYTE currentButtons = 0;

        FakerInputRelativeMouseReport report = { 0 };
        report.ReportID = REPORTID_RELATIVE_MOUSE;
        report.X = static_cast<SHORT>(dx);
        report.Y = static_cast<SHORT>(dy);

        if (clickState == 1) {
            currentButtons |= 0x01; // Set the left mouse button state to pressed
        }else if (clickState == -1) {
            currentButtons &= ~0x01; // Clear the left mouse button state to release it
        }
        report.Buttons = currentButtons;

        BYTE data[CONTROL_REPORT_SIZE] = { 0 };
        data[0] = REPORTID_CONTROL;
        data[1] = sizeof(report);
        memcpy(data + 2, &report, sizeof(report));

        DWORD bytesWritten = 0;
        WriteFile(hFakerDevice, data, sizeof(data), &bytesWritten, NULL);
    }else {
        INPUT inputs[2] = { 0 };
        int inputCount = 0;

        // Add a relative mouse movement event if needed
        if (dx != 0 || dy != 0) {
            inputs[inputCount].type = INPUT_MOUSE;
            inputs[inputCount].mi.dwFlags = MOUSEEVENTF_MOVE;
            inputs[inputCount].mi.dx = dx;
            inputs[inputCount].mi.dy = dy;
            inputCount++;
        }

        // Add a mouse button event if requested
        if (clickState == 1) {
            inputs[inputCount].type = INPUT_MOUSE;
            inputs[inputCount].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
            inputCount++;

        }else if (clickState == -1) {
            inputs[inputCount].type = INPUT_MOUSE;
            inputs[inputCount].mi.dwFlags = MOUSEEVENTF_LEFTUP;
            inputCount++;
        }

        if (inputCount > 0) {
            SendInput(inputCount, inputs, sizeof(INPUT));
        }
    }
}

void UpdateNoRecoilPatch() {
    if (settings.noRecoil && !noRecoilCurrentlyPatched) {
        BYTE nopPatch[5] = { 0x90, 0x90, 0x90, 0x90, 0x90 };
        WPM(OFFSET_RECOIL, nopPatch, sizeof(nopPatch));
        noRecoilCurrentlyPatched = true;

    }else if (!settings.noRecoil && noRecoilCurrentlyPatched) {
        BYTE originalRecoilBytes[5] = { 0xF3, 0x0F, 0x11, 0x56, 0x38 };
        WPM(OFFSET_RECOIL, originalRecoilBytes, sizeof(originalRecoilBytes));
        noRecoilCurrentlyPatched = false;
    }
}
