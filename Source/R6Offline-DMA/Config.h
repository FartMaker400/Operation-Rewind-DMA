// R6Offline-DMA/Config.h
#pragma once
#include <atomic>
#include <cstdint>

namespace Config
{
    // Global run state
    inline std::atomic<bool> Running{ true };

    // Overlay / Visuals (Read-Only DMA)
    inline bool VisualsEnabled   = true;
    inline bool DrawBox          = true;
    inline int  BoxStyle         = 0;     // 0 = Full, 1 = Corner
    inline bool DrawBoxFill      = false;
    inline bool DrawSkeleton     = true;
    inline bool DrawHeadCircle   = true;
    inline bool DrawOperator     = true;
    inline bool DrawPlayerName   = false;
    inline bool DrawSnaplines    = false;
    inline bool DrawHealthBar    = true;
    inline bool DrawDistance     = true;
    inline bool DrawLookDir      = false;
    inline bool DrawOutOfView    = true;
    inline bool DrawRadar        = false;
    inline float RadarRange      = 55.f;  // Meters
    inline bool DrawCrosshair    = true;
    inline bool DrawWatermark    = true;
    inline bool RainbowColors    = false;
    inline bool TeamCheck        = false; // Off by default so Training Grounds / bots always render
    inline bool HideDead         = true;
    inline bool FuserMode        = false; // Solid black background for HDMI fusers (toggle with F2)
    inline bool VSync            = false;
    inline float BoxColor[4]       = { 0.93f, 0.72f, 0.94f, 1.0f };
    inline float SkeletonColor[4]  = { 1.0f, 1.0f, 1.0f, 0.92f };
    inline float SnapColor[4]      = { 1.0f, 1.0f, 1.0f, 0.65f };
    inline float OovColor[4]       = { 0.93f, 0.72f, 0.94f, 0.90f };
    inline float FovCircleColor[4] = { 1.0f, 1.0f, 1.0f, 0.45f };

    // Targeting (MAKCU hardware default, plus memory/silent modes)
    inline bool TargetEnabled    = true;
    inline int  TargetMode       = 0;     // 0 = MAKCU Hardware, 1 = Memory Angles, 2 = Silent
    inline int  TargetBone       = 0;     // 0 = Head, 1 = Neck, 2 = Chest, 3 = Pelvis, 4 = Nearest
    inline int  TargetKeyIndex   = 0;     // 0=RMB, 1=XButton1, 2=XButton2, 3=LShift, 4=LAlt, 5=LMB
    inline float TargetFov       = 180.f; // Pixels
    inline float TargetSmooth    = 4.0f;  // Higher = smoother for MAKCU
    inline float TargetSensScale = 0.65f; // Pixel-to-mouse-count multiplier for MAKCU
    inline bool DrawFovCircle    = true;

    // Hardware Triggerbot (Read-Only DMA + MAKCU Left Click)
    inline bool TriggerEnabled   = false;
    inline int  TriggerKeyIndex  = 1;     // 0=RMB, 1=XButton1, 2=XButton2, 3=LShift, 4=LAlt, 5=LMB
    inline float TriggerDelayMs  = 25.f;  // Shot delay in ms

    // R6Offline Memory Features (DMA Write — guarded by master toggle for safety)
    inline bool EnableMemoryWrites = false;
    inline bool Glow             = false;
    inline bool GlowDull         = true;
    inline bool CavMarkers       = false;
    inline bool SpoofSpectate    = false;
    inline bool RunAndGun        = false;
    inline bool NoRecoil         = false;
    inline bool NoSpread         = false;
    inline bool Speed            = false;
    inline int  SpeedVal         = 140;
    inline bool FarKnife         = false;
    inline bool FovChanger       = false;
    inline float PlayerFovDeg    = 90.0f;
    inline float WeaponFovDeg    = 75.0f;

    // Hardware / MAKCU
    inline char MakcuPortOverride[16] = ""; // Empty = auto-detect CH343 (COM6 etc.)
    inline bool MakcuHighBaud    = true;    // MAKCU V4 defaults to 4,000,000 baud (auto-falls back to 115200)

    inline int GetVKFromIndex(int idx)
    {
        switch (idx)
        {
        case 0: return 0x02; // VK_RBUTTON
        case 1: return 0x05; // VK_XBUTTON1
        case 2: return 0x06; // VK_XBUTTON2
        case 3: return 0xA0; // VK_LSHIFT
        case 4: return 0xA4; // VK_LMENU
        case 5: return 0x01; // VK_LBUTTON
        default: return 0x02;
        }
    }

    inline int GetTargetVK()  { return GetVKFromIndex(TargetKeyIndex); }
    inline int GetTriggerVK() { return GetVKFromIndex(TriggerKeyIndex); }
}
