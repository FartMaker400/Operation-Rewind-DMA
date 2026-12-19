// R6Offline-DMA/Overlay.h
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <d3d11.h>
#include <atomic>

namespace Overlay
{
    inline std::atomic<int> g_screenWidth{ 1920 };
    inline std::atomic<int> g_screenHeight{ 1080 };
    inline bool g_menuOpen = true;

    bool Initialize();
    void Run();
    void Shutdown();
}
