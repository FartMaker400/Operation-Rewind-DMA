// R6Offline-DMA/Features.h
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include "Config.h"
#include "Defs.h"
#include "Game.h"
#include "Memory.h"
#include "Offsets.h"
#include "Vector.h"

namespace Features
{
    inline Vector3 RainbowGlowColor()
    {
        static uint32_t cnt = 0;
        constexpr float freq = 0.03f;
        cnt++;
        return {
            std::sinf(freq * cnt + 0.f) * 0.5f + 0.5f,
            std::sinf(freq * cnt + 2.f) * 0.5f + 0.5f,
            std::sinf(freq * cnt + 4.f) * 0.5f + 0.5f
        };
    }

    inline void UnlockAll()
    {
        if (!Config::EnableMemoryWrites || !DmaMem.base) return;
        uint64_t cm = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::CONTENT_MANAGER);
        if (!IsValidPtr(cm)) return;
        cm = DmaMem.Read<uint64_t>(cm + 0x218);
        if (!IsValidPtr(cm)) return;
        cm = DmaMem.Read<uint64_t>(cm);
        if (!IsValidPtr(cm)) return;
        cm += 0x30C;

        for (int i = 0; i < 57; ++i)
        {
            DmaMem.Write<uint32_t>(cm + static_cast<uint64_t>(i) * 0x10ULL, 1u);
        }
    }

    inline void ApplyRunAndGun(bool wantEnable)
    {
        static bool     s_modified   = false;
        static uint64_t s_origRcx    = 0;
        static uint64_t s_origRcx40  = 0;

        if (!wantEnable && !s_modified) return;
        if (!DmaMem.base) return;

        uint64_t p = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::RUN_AND_GUN);
        if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p + 0x18);  if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p);         if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p + 0x30);  if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p + 0x30);  if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p + 0x50);  if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p + 0x8);   if (!IsValidPtr(p)) return;
        p = DmaMem.Read<uint64_t>(p + 0x148); if (!IsValidPtr(p)) return;
        uint64_t rcxW = DmaMem.Read<uint64_t>(p + 0x30);
        if (!IsValidPtr(rcxW)) return;

        if (wantEnable)
        {
            uint64_t rcx = DmaMem.Read<uint64_t>(rcxW + 0x178);
            if (IsValidPtr(rcx))
            {
                if (!s_modified)
                {
                    s_origRcx   = rcx;
                    s_origRcx40 = DmaMem.Read<uint64_t>(rcx + 0x40);
                }
                DmaMem.Write<uint64_t>(rcx + 0x40, 0ULL);
                DmaMem.Write<uint8_t>(rcx + 0x80, 1);
                DmaMem.Write<uint64_t>(rcxW + 0x178, 0ULL);
                s_modified = true;
            }
        }
        else if (s_modified)
        {
            if (IsValidPtr(s_origRcx))
            {
                DmaMem.Write<uint64_t>(rcxW + 0x178, s_origRcx);
                DmaMem.Write<uint64_t>(s_origRcx + 0x40, s_origRcx40);
                DmaMem.Write<uint8_t>(s_origRcx + 0x80, 0);
            }
            s_origRcx   = 0;
            s_origRcx40 = 0;
            s_modified  = false;
        }
    }

    inline void ApplyGlow(bool wantEnable, bool dull)
    {
        static bool     s_modified = false;
        static Vector3  s_origColor{ 0.149f, 0.149f, 0.149f };
        static uint32_t s_origDist = 0, s_origStart = 0, s_origAlpha = 0, s_origOpacity = 0;

        if (!wantEnable && !s_modified) return;
        if (!DmaMem.base) return;

        uint64_t gm = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::GLOW_MANAGER);
        if (!IsValidPtr(gm)) return;
        uint64_t glow = DmaMem.Read<uint64_t>(gm + 0xB8);
        if (!IsValidPtr(glow)) return;

        if (wantEnable)
        {
            if (!s_modified)
            {
                DmaMem.ReadRaw(glow + 0xD0, &s_origColor, sizeof(s_origColor));
                s_origDist    = DmaMem.Read<uint32_t>(glow + 0x110);
                s_origStart   = DmaMem.Read<uint32_t>(glow + 0x114);
                s_origAlpha   = DmaMem.Read<uint32_t>(glow + 0x118);
                s_origOpacity = DmaMem.Read<uint32_t>(glow + 0x11C);
            }

            Vector3 col = RainbowGlowColor();
            float scale = dull ? 2.55f : 255.f;
            col *= scale;

            float d = 100.f;
            float s = 2.f;
            float a = 4.0f;
            float o = dull ? 0.001f : 5.f;

            DmaMem.Write<Vector3>(glow + 0xD0, col);

            uint32_t distance = FloatToHex(d) + 0x35u;
            DmaMem.Write<uint32_t>(glow + 0x110, distance);

            uint32_t start = ((FloatToHex(s) - 0x30u) ^ 0x2E85EB10u) - 0x69C11B36u;
            DmaMem.Write<uint32_t>(glow + 0x114, start);

            uint32_t alpha = ((FloatToHex(a) - 0x8C6CCD9u) ^ 0x4Eu) + 0x1Bu;
            DmaMem.Write<uint32_t>(glow + 0x118, alpha);

            uint32_t opacity = __ROR4__((__ROR4__(FloatToHex(o), 0x5) ^ 0xE0FB87Au), 0x19);
            DmaMem.Write<uint32_t>(glow + 0x11C, opacity);
            s_modified = true;
        }
        else if (s_modified)
        {
            DmaMem.Write<Vector3>(glow + 0xD0, s_origColor);
            DmaMem.Write<uint32_t>(glow + 0x110, s_origDist);
            DmaMem.Write<uint32_t>(glow + 0x114, s_origStart);
            DmaMem.Write<uint32_t>(glow + 0x118, s_origAlpha);
            DmaMem.Write<uint32_t>(glow + 0x11C, s_origOpacity);
            s_modified = false;
        }
    }

    inline void ApplyCavMarkers(const FrameSnapshot& snap, bool wantEnable)
    {
        static bool s_modified = false;
        if (!wantEnable && !s_modified) return;
        if (!DmaMem.base) return;

        const uint64_t expectedVtable = DmaMem.base + Offsets::CAVEIRA_VTABLE;
        const uint8_t  writeVal = wantEnable ? 0x85 : 0x84;

        for (const auto& ent : snap.entities)
        {
            if (!IsValidPtr(ent.info) || ent.isLocal) continue;

            uint64_t posBase = DmaMem.Read<uint64_t>(ent.info + 0x18);
            if (!IsValidPtr(posBase)) continue;
            uint64_t compList = DmaMem.Read<uint64_t>(posBase + 0xD8);
            if (!IsValidPtr(compList)) continue;

            uint8_t buf[0x78]{};
            if (!DmaMem.ReadRaw(compList + 0x80, buf, sizeof(buf))) continue;

            for (uint32_t off = 0; off < 0x70; off += 4)
            {
                uint64_t marker = 0;
                std::memcpy(&marker, buf + off, sizeof(marker));
                if (!IsValidPtr(marker)) continue;

                uint64_t vt = DmaMem.Read<uint64_t>(marker);
                if (vt != expectedVtable) continue;

                DmaMem.Write<uint8_t>(marker + 0x220, writeVal);
            }
        }

        s_modified = wantEnable;
    }

    inline void ApplySpoofSpectate(bool wantEnable)
    {
        static bool s_modified = false;
        if (!wantEnable && !s_modified) return;
        if (!DmaMem.base) return;

        uint64_t sp = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::SPOOF_SPECTATE);
        if (!IsValidPtr(sp)) return;

        DmaMem.Write<uint8_t>(sp + 0x5D, wantEnable ? 1 : 0);
        s_modified = wantEnable;
    }

    inline void ApplyNoRecoil(const FrameSnapshot& snap, bool wantEnable)
    {
        static bool s_modified = false;
        if (!wantEnable && !s_modified) return;
        if (!IsValidPtr(snap.localPlayer)) return;

        uint64_t wInfo = Game.DecryptWeaponInfo(snap.localPlayer);
        if (IsValidPtr(wInfo))
        {
            DmaMem.Write<uint8_t>(wInfo + 0x198, wantEnable ? 0 : 1);
            DmaMem.Write<float>(wInfo + 0x17C, wantEnable ? 0.f : 0.625f);
            DmaMem.Write<float>(wInfo + 0x18C, wantEnable ? 0.f : 0.700f);
        }

        uint64_t w1 = DmaMem.Read<uint64_t>(snap.localPlayer + 0x90);
        if (IsValidPtr(w1))
        {
            uint64_t w2 = DmaMem.Read<uint64_t>(w1 + 0x70);
            if (IsValidPtr(w2))
            {
                uint64_t arr = DmaMem.Read<uint64_t>(w2 + 0x258);
                if (IsValidPtr(arr))
                {
                    arr = DmaMem.Read<uint64_t>(arr);
                    if (IsValidPtr(arr))
                    {
                        uint64_t preset = DmaMem.Read<uint64_t>(arr + 0x140);
                        if (IsValidPtr(preset))
                        {
                            preset = DmaMem.Read<uint64_t>(preset);
                            if (IsValidPtr(preset))
                            {
                                DmaMem.Write<float>(preset + 0x70, wantEnable ? 0.f : -0.2f);
                                DmaMem.Write<float>(preset + 0x74, wantEnable ? 0.f : 0.325f);
                            }
                        }
                    }
                }
            }
        }

        s_modified = wantEnable;
    }

    inline void ApplyNoSpread(const FrameSnapshot& snap, bool wantEnable)
    {
        static bool s_modified = false;
        if (!wantEnable && !s_modified) return;
        if (!IsValidPtr(snap.localPlayer)) return;

        uint64_t wInfo = Game.DecryptWeaponInfo(snap.localPlayer);
        if (!IsValidPtr(wInfo)) return;

        DmaMem.Write<float>(wInfo + 0x88, wantEnable ? 0.f : 1.f);
        s_modified = wantEnable;
    }

    inline void ApplySpeed(const FrameSnapshot& snap, bool wantEnable, int speedVal)
    {
        static bool s_modified = false;
        if (!wantEnable && !s_modified) return;
        if (!IsValidPtr(snap.localPlayer)) return;

        uint64_t em = Game.DecryptEventManager(snap.localPlayer);
        if (!IsValidPtr(em)) return;
        uint64_t p1 = DmaMem.Read<uint64_t>(em + 0x30);
        if (!IsValidPtr(p1)) return;
        uint64_t p2 = DmaMem.Read<uint64_t>(p1 + 0x38);
        if (!IsValidPtr(p2)) return;

        int anim = Game.GetAnimation();
        int target = 105;
        if (wantEnable)
        {
            if (anim == 1 || anim == 2)
                target = 10000;
            else
                target = std::clamp(speedVal, 80, 300);
        }

        DmaMem.Write<int>(p2 + 0x58, target);
        s_modified = wantEnable;
    }

    inline void ApplyFarKnife(const FrameSnapshot& snap, bool wantEnable)
    {
        static bool s_modified = false;
        if (!wantEnable && !s_modified) return;
        if (!IsValidPtr(snap.localPlayer)) return;

        uint64_t em = Game.DecryptEventManager(snap.localPlayer);
        if (!IsValidPtr(em)) return;
        uint64_t k1 = DmaMem.Read<uint64_t>(em + 0x80);
        if (!IsValidPtr(k1)) return;
        uint64_t k2 = DmaMem.Read<uint64_t>(k1 + 0x30);
        if (!IsValidPtr(k2)) return;

        float range = wantEnable ? 750.f : 1.3f;
        DmaMem.Write<float>(k2 + 0x60, range);
        DmaMem.Write<float>(k2 + 0x64, range);
        s_modified = wantEnable;
    }

    inline void ApplyFovChanger(bool wantEnable, float playerDeg, float viewmodelDeg)
    {
        static bool  s_modified = false;
        static float s_origPlayerFov = 1.0471976f; // 60 deg
        static float s_origViewFov   = 0.8726646f; // 50 deg

        if (!wantEnable && !s_modified) return;
        if (!DmaMem.base) return;

        uint64_t ctx = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::SL_SERVICE_CTX);
        if (!IsValidPtr(ctx)) return;

        uint64_t encSlot = DmaMem.Read<uint64_t>(ctx + Offsets::SL_FOV_SLOT_OFF);
        uint64_t slotAddr = 0x534F1C20B04A0F56ULL + (((encSlot - 0x70ULL) ^ 0x0DEEA2F0B0508584ULL));
        if (!IsValidPtr(slotAddr)) return;

        uint64_t fovMgr = DmaMem.Read<uint64_t>(slotAddr);
        if (!IsValidPtr(fovMgr)) return;

        constexpr float kDegToRad = 3.14159265f / 180.0f;

        if (wantEnable)
        {
            if (!s_modified)
            {
                float curP = DmaMem.Read<float>(fovMgr + Offsets::SL_FOV_PLAYER_OFF);
                float curW = DmaMem.Read<float>(fovMgr + Offsets::SL_FOV_WEAPON_OFF);
                if (curP > 0.3f && curP < 2.5f) s_origPlayerFov = curP;
                if (curW > 0.3f && curW < 2.5f) s_origViewFov   = curW;
            }

            float targetP = std::clamp(playerDeg, 60.f, 130.f) * kDegToRad;
            float targetW = std::clamp(viewmodelDeg, 40.f, 110.f) * kDegToRad;
            DmaMem.Write<float>(fovMgr + Offsets::SL_FOV_PLAYER_OFF, targetP);
            DmaMem.Write<float>(fovMgr + Offsets::SL_FOV_WEAPON_OFF, targetW);
            s_modified = true;
        }
        else if (s_modified)
        {
            DmaMem.Write<float>(fovMgr + Offsets::SL_FOV_PLAYER_OFF, s_origPlayerFov);
            DmaMem.Write<float>(fovMgr + Offsets::SL_FOV_WEAPON_OFF, s_origViewFov);
            s_modified = false;
        }
    }

    inline void Tick(const FrameSnapshot& snap)
    {
        static auto s_lastTick = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - s_lastTick).count() < 50)
            return;
        s_lastTick = now;

        const bool allowed = Config::EnableMemoryWrites;
        const bool inRound = (snap.gameState == 2 || snap.gameState == 3);

        ApplyFovChanger(allowed && Config::FovChanger, Config::PlayerFovDeg, Config::WeaponFovDeg);
        ApplySpoofSpectate(allowed && inRound && Config::SpoofSpectate);
        ApplyRunAndGun(allowed && inRound && Config::RunAndGun);
        ApplyGlow(allowed && inRound && Config::Glow, Config::GlowDull);
        ApplyCavMarkers(snap, allowed && inRound && Config::CavMarkers);
        ApplyNoRecoil(snap, allowed && inRound && Config::NoRecoil);
        ApplyNoSpread(snap, allowed && inRound && Config::NoSpread);
        ApplySpeed(snap, allowed && inRound && Config::Speed, Config::SpeedVal);
        ApplyFarKnife(snap, allowed && inRound && Config::FarKnife);
    }

    inline void RestoreAll(const FrameSnapshot& snap)
    {
        ApplyFovChanger(false, Config::PlayerFovDeg, Config::WeaponFovDeg);
        ApplySpoofSpectate(false);
        ApplyRunAndGun(false);
        ApplyGlow(false, Config::GlowDull);
        ApplyCavMarkers(snap, false);
        ApplyNoRecoil(snap, false);
        ApplyNoSpread(snap, false);
        ApplySpeed(snap, false, 105);
        ApplyFarKnife(snap, false);
    }
}
