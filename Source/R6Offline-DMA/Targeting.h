// R6Offline-DMA/Targeting.h
#pragma once
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include "Config.h"
#include "Game.h"
#include "Makcu.h"
#include "Memory.h"
#include "Vector.h"

namespace Targeting
{
    inline float g_remX = 0.f;
    inline float g_remY = 0.f;
    inline bool  g_silentResetPending = false;
    inline bool  g_triggerClickDown   = false;
    inline std::chrono::steady_clock::time_point g_triggerReleaseAt{};
    inline std::chrono::steady_clock::time_point g_triggerCooldownAt{};

    inline Vector4 CalculateQuaternion(const Vector3& euler)
    {
        Vector4 result{};
        float yaw  = (euler.z * 0.01745329251f) * 0.5f;
        float sy   = std::sinf(yaw);
        float cy   = std::cosf(yaw);

        float roll = (euler.x * 0.01745329251f) * 0.5f;
        float sr   = std::sinf(roll);
        float cr   = std::cosf(roll);

        constexpr float sp = 0.f;
        constexpr float cp = 1.f;

        result.x = cy * sr * cp - sy * cr * sp;
        result.y = cy * cr * sp + sy * sr * cp;
        result.z = sy * cr * cp - cy * sr * sp;
        result.w = cy * cr * cp + sy * sr * sp;
        return result;
    }

    inline Vector3 CalcAngle(const Vector3& targetPos, const Vector3& cameraPos)
    {
        Vector3 dir = targetPos - cameraPos;
        float len = dir.Length();
        if (len < 1e-4f) return { 0.f, 0.f, 0.f };

        float x = std::asinf(std::clamp(dir.z / len, -1.f, 1.f)) * 57.2957795131f;
        float z = std::atan2f(dir.y, dir.x) * 57.2957795131f;

        z += 180.f;
        if (x > 179.99f) x -= 360.f;
        else if (x < -179.99f) x += 360.f;

        Vector3 out(x, 0.f, z + 90.f);
        out.Clamp();
        return out;
    }

    inline Vector3 SelectBoneWorld(const EntityRecord& ent, const CameraData& cam,
                                   const Vector2& center, float screenW, float screenH)
    {
        const Vector3 fallbackChest(
            (ent.headPos.x + ent.feetPos.x) * 0.5f,
            (ent.headPos.y + ent.feetPos.y) * 0.5f,
            ent.feetPos.z + (ent.headPos.z - ent.feetPos.z) * 0.65f);

        switch (Config::TargetBone)
        {
        case 0: // Head
            return ent.headPos;
        case 1: // Neck
            return ent.hasBones ? ent.neckPos : ent.headPos;
        case 2: // Chest
            return ent.hasBones ? ent.chestPos : fallbackChest;
        case 3: // Pelvis
            return ent.hasBones ? ent.pelvisPos : fallbackChest;
        case 4: // Nearest bone to crosshair
        {
            if (!ent.hasBones) return ent.headPos;
            const Vector3 candidates[4] = { ent.headPos, ent.neckPos, ent.chestPos, ent.pelvisPos };
            Vector3 best = ent.headPos;
            float bestD = FLT_MAX;
            for (const auto& pt : candidates)
            {
                Vector2 sp{};
                if (CGame::WorldToScreen(pt, sp, cam, screenW, screenH))
                {
                    float d = DistanceVec2(center, sp);
                    if (d < bestD)
                    {
                        bestD = d;
                        best = pt;
                    }
                }
            }
            return best;
        }
        default:
            return ent.headPos;
        }
    }

    inline void ApplyMemoryAngles(const FrameSnapshot& snap, const Vector3& targetPos, bool enable, bool silent)
    {
        if (!Config::EnableMemoryWrites || !IsValidPtr(snap.localPlayer))
            return;

        if (enable)
        {
            if (silent)
            {
                uint64_t weaponInfo = Game.DecryptWeaponInfo(snap.localPlayer);
                if (!IsValidPtr(weaponInfo)) return;

                uint32_t reset = __ROR4__(0x0u, 0x1D) + 0x68u;
                DmaMem.Write<uint32_t>(weaponInfo + 0xC8, reset);

                Vector3 dir = targetPos - snap.camera.translation;
                dir.NormalizeVec();
                Vector3 camFwd = -snap.camera.forward;
                camFwd.NormalizeVec();

                float yaw   = std::atan2f(-dir.x, dir.y) - std::atan2f(-camFwd.x, camFwd.y);
                float pitch = std::atan2f(dir.z, std::sqrtf(dir.x * dir.x + dir.y * dir.y)) -
                              std::atan2f(camFwd.z, std::sqrtf(camFwd.x * camFwd.x + camFwd.y * camFwd.y));
                DmaMem.Write<Vector3>(weaponInfo + 0x148, Vector3(yaw, pitch, 0.f));
                g_silentResetPending = true;
            }
            else
            {
                uint64_t holder = Game.DecryptEntityInfo(snap.localPlayer);
                if (!IsValidPtr(holder)) return;
                uint64_t skeleton = DmaMem.Read<uint64_t>(holder + 0x1270);
                if (!IsValidPtr(skeleton)) return;

                Vector3 angles = CalcAngle(targetPos, snap.camera.translation);
                Vector4 quat   = CalculateQuaternion(angles);
                DmaMem.Write<Vector4>(skeleton + 0xC0, quat);
            }
        }
        else if (g_silentResetPending)
        {
            uint64_t weaponInfo = Game.DecryptWeaponInfo(snap.localPlayer);
            if (IsValidPtr(weaponInfo))
                DmaMem.Write<Vector3>(weaponInfo + 0x148, Vector3(0.f, 0.f, 0.f));
            g_silentResetPending = false;
        }
    }

    inline void TickTrigger(const FrameSnapshot& snap, float screenW, float screenH)
    {
        auto now = std::chrono::steady_clock::now();

        if (g_triggerClickDown && now >= g_triggerReleaseAt)
        {
            Makcu.ClickLeft(false);
            g_triggerClickDown = false;
        }

        if (!Config::TriggerEnabled || !Makcu.IsConnected()) return;
        if (!snap.camera.valid || (snap.gameState != 2 && snap.gameState != 3)) return;
        if (g_triggerClickDown || now < g_triggerCooldownAt) return;

        const int trigVk = Config::GetTriggerVK();
        if (!(Makcu.IsMouseButtonDown(trigVk) || DmaMem.IsKeyDown(trigVk)))
            return;

        const float cx = screenW * 0.5f;
        const float cy = screenH * 0.5f;

        for (const auto& ent : snap.entities)
        {
            if (!ent.valid || ent.isLocal) continue;
            if (Config::HideDead && ent.hasHealth && ent.health <= 0) continue;
            if (Config::TeamCheck && snap.localTeam != 0 && ent.team != 0 && ent.team == snap.localTeam)
                continue;

            Vector3 top3D = ent.headPos;
            top3D.z += 0.16f;
            Vector2 top2D{}, feet2D{};
            if (!CGame::WorldToScreen(top3D, top2D, snap.camera, screenW, screenH)) continue;
            if (!CGame::WorldToScreen(ent.feetPos, feet2D, snap.camera, screenW, screenH)) continue;

            float boxH = feet2D.y - top2D.y;
            if (boxH < 6.f || boxH > screenH * 1.4f) continue;

            float boxW = boxH / 2.6f;
            float x0 = top2D.x - boxW * 0.5f;
            float x1 = top2D.x + boxW * 0.5f;
            float y0 = top2D.y;
            float y1 = feet2D.y;

            if (cx >= x0 && cx <= x1 && cy >= y0 && cy <= y1)
            {
                Makcu.ClickLeft(true);
                g_triggerClickDown  = true;
                g_triggerReleaseAt  = now + std::chrono::milliseconds(25);
                int delayMs = (std::max)(15, static_cast<int>(Config::TriggerDelayMs));
                g_triggerCooldownAt = now + std::chrono::milliseconds(25 + delayMs);
                return;
            }
        }
    }

    inline void Tick(float screenW, float screenH)
    {
        Makcu.PollButtons();
        if (screenW < 64.f || screenH < 64.f)
            return;

        DmaMem.UpdateTargetKeys();
        FrameSnapshot snap = Game.GetSnapshot();

        TickTrigger(snap, screenW, screenH);

        if (!Config::TargetEnabled)
            return;

        if (!snap.camera.valid || (snap.gameState != 2 && snap.gameState != 3))
        {
            g_remX = 0.f;
            g_remY = 0.f;
            if (g_silentResetPending)
                ApplyMemoryAngles(snap, {}, false, true);
            return;
        }

        const int targetVk = Config::GetTargetVK();
        bool keyHeld = Makcu.IsMouseButtonDown(targetVk) || DmaMem.IsKeyDown(targetVk);
        if (!keyHeld)
        {
            g_remX = 0.f;
            g_remY = 0.f;
            if (g_silentResetPending)
                ApplyMemoryAngles(snap, {}, false, true);
            return;
        }

        Vector2 center(screenW * 0.5f, screenH * 0.5f);
        float bestDist = FLT_MAX;
        Vector2 bestScreen{};
        Vector3 bestWorld{};
        bool found = false;

        for (const auto& ent : snap.entities)
        {
            if (!ent.valid || ent.isLocal) continue;
            if (Config::HideDead && ent.hasHealth && ent.health <= 0) continue;
            if (Config::TeamCheck && snap.localTeam != 0 && ent.team != 0 && ent.team == snap.localTeam)
                continue;

            Vector3 aimWorld = SelectBoneWorld(ent, snap.camera, center, screenW, screenH);

            Vector2 sp{};
            if (!CGame::WorldToScreen(aimWorld, sp, snap.camera, screenW, screenH))
                continue;

            float d = DistanceVec2(center, sp);
            if (d <= Config::TargetFov && d < bestDist)
            {
                bestDist   = d;
                bestScreen = sp;
                bestWorld  = aimWorld;
                found      = true;
            }
        }

        if (!found)
        {
            if (g_silentResetPending)
                ApplyMemoryAngles(snap, {}, false, true);
            return;
        }

        if (Config::TargetMode == 0)
        {
            // Mode 0: MAKCU hardware relative mouse move (zero memory writes)
            float dx = bestScreen.x - center.x;
            float dy = bestScreen.y - center.y;
            float dist = std::sqrtf(dx * dx + dy * dy);
            if (dist < 1.5f) return;

            float smooth = (std::max)(Config::TargetSmooth, 1.0f);
            float scale  = (std::max)(Config::TargetSensScale, 0.05f);

            float moveX = (dx * scale / smooth) + g_remX;
            float moveY = (dy * scale / smooth) + g_remY;

            int ix = static_cast<int>(moveX);
            int iy = static_cast<int>(moveY);
            g_remX = moveX - static_cast<float>(ix);
            g_remY = moveY - static_cast<float>(iy);

            if ((ix != 0 || iy != 0) && Makcu.IsConnected())
            {
                Makcu.Move(ix, iy);
            }
        }
        else if (Config::TargetMode == 1)
        {
            if (snap.localHealth >= 1)
                ApplyMemoryAngles(snap, bestWorld, true, false);
        }
        else if (Config::TargetMode == 2)
        {
            if (snap.localHealth >= 1)
                ApplyMemoryAngles(snap, bestWorld, true, true);
        }
    }
}
