// R6Offline-DMA/main.cpp
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <timeapi.h>
#include <chrono>
#include <cstdio>
#include <thread>
#include "Config.h"
#include "Features.h"
#include "Game.h"
#include "Makcu.h"
#include "Memory.h"
#include "Overlay.h"
#include "Targeting.h"

#pragma comment(lib, "winmm.lib")

namespace
{
    void DmaWorkerThread()
    {
        auto lastAttachAttempt = std::chrono::steady_clock::now() - std::chrono::seconds(2);

        while (Config::Running.load())
        {
            if (!DmaMem.CheckAlive())
            {
                auto now = std::chrono::steady_clock::now();
                if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastAttachAttempt).count() >= 1000)
                {
                    lastAttachAttempt = now;
                    DmaMem.AttachGame();
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            Game.UpdateSnapshot();
            FrameSnapshot snap = Game.GetSnapshot();
            Features::Tick(snap);

            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }

        // Cleanly restore any modified memory before exit
        if (DmaMem.base)
        {
            FrameSnapshot snap = Game.GetSnapshot();
            Features::RestoreAll(snap);
        }
    }

    void TargetingWorkerThread()
    {
        while (Config::Running.load())
        {
            float w = static_cast<float>(Overlay::g_screenWidth.load());
            float h = static_cast<float>(Overlay::g_screenHeight.load());
            Targeting::Tick(w, h);
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    }
}

int main()
{
    timeBeginPeriod(1);
    SetConsoleTitleA("ballsackhack.win");

    std::printf("==================================================\n");
    std::printf("  ballsackhack.win\n");
    std::printf("  Hotkeys: [INS] Menu | [F2] Fuser | [END] Exit\n");
    std::printf("==================================================\n");

    if (!DmaMem.Initialize())
    {
        std::printf("[ERROR] DMA initialization failed. Ensure FPGA is connected and vmm.dll/leechcore.dll/FTD3XX.dll are next to this exe.\n");
        std::printf("Press Enter to exit...\n");
        std::getchar();
        timeEndPeriod(1);
        return 1;
    }

    Makcu.Connect(Config::MakcuPortOverride, Config::MakcuHighBaud);

    if (!Overlay::Initialize())
    {
        std::printf("[ERROR] Failed to initialize DirectX 11 overlay.\n");
        Makcu.Disconnect();
        timeEndPeriod(1);
        return 1;
    }

    std::thread dmaThread(DmaWorkerThread);
    std::thread targetThread(TargetingWorkerThread);

    Overlay::Run();

    Config::Running.store(false);
    if (targetThread.joinable()) targetThread.join();
    if (dmaThread.joinable())    dmaThread.join();

    Overlay::Shutdown();
    Makcu.Disconnect();
    timeEndPeriod(1);

    std::printf("[ballsackhack.win] Clean shutdown complete.\n");
    return 0;
}
