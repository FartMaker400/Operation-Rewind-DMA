// R6Offline-DMA/Overlay.cpp
#include "Overlay.h"
#include <dwmapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include "Config.h"
#include "Features.h"
#include "Game.h"
#include "Makcu.h"
#include "Memory.h"
#include "MenuWidgets.h"
#include "Targeting.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace Overlay
{
    namespace
    {
        HWND                    g_hwnd          = nullptr;
        WNDCLASSEXA             g_wc{};
        ID3D11Device*           g_device        = nullptr;
        ID3D11DeviceContext*    g_context       = nullptr;
        IDXGISwapChain*         g_swapChain     = nullptr;
        ID3D11RenderTargetView* g_rtv           = nullptr;
        bool                    g_lastMenuOpen  = false;
        float                   g_crosshairRot  = 0.f;
        float                   g_rainbowPhase  = 0.f;
        int                     g_activeTab     = 0;

        constexpr float kLeftX  = 10.0f;
        constexpr float kRightX = 235.0f;
        constexpr float kColW   = 215.0f;
        constexpr float kTop    = 34.0f;
        constexpr float kBottom = 387.0f;

        inline ImVec2 W(const ImVec2& wp, float x, float y) { return ImVec2(wp.x + x, wp.y + y); }

        void CreateRenderTarget()
        {
            ID3D11Texture2D* backBuf = nullptr;
            if (SUCCEEDED(g_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuf))) && backBuf)
            {
                g_device->CreateRenderTargetView(backBuf, nullptr, &g_rtv);
                backBuf->Release();
            }
        }

        void CleanupRenderTarget()
        {
            if (g_rtv)
            {
                g_rtv->Release();
                g_rtv = nullptr;
            }
        }

        void ApplyClickThrough(bool interactive)
        {
            if (!g_hwnd) return;
            LONG_PTR ex = GetWindowLongPtrA(g_hwnd, GWL_EXSTYLE);
            if (interactive)
                ex &= ~WS_EX_TRANSPARENT;
            else
                ex |= WS_EX_TRANSPARENT;
            SetWindowLongPtrA(g_hwnd, GWL_EXSTYLE, ex);
            if (interactive)
                SetForegroundWindow(g_hwnd);
        }

        LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
        {
            if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
                return true;

            switch (msg)
            {
            case WM_SIZE:
                if (g_device && wParam != SIZE_MINIMIZED)
                {
                    CleanupRenderTarget();
                    g_swapChain->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
                    CreateRenderTarget();
                    g_screenWidth.store(LOWORD(lParam));
                    g_screenHeight.store(HIWORD(lParam));
                }
                return 0;
            case WM_SYSCOMMAND:
                if ((wParam & 0xfff0) == SC_KEYMENU)
                    return 0;
                break;
            case WM_DESTROY:
                Config::Running.store(false);
                PostQuitMessage(0);
                return 0;
            default:
                break;
            }
            return DefWindowProcA(hWnd, msg, wParam, lParam);
        }

        void LoadBankrollFont()
        {
            ImGuiIO& io = ImGui::GetIO();
            ImFontConfig cfg;
            cfg.RasterizerMultiply = 1.15f;

            char exePath[MAX_PATH]{};
            std::string exeDir;
            if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0)
            {
                std::string full(exePath);
                size_t slash = full.find_last_of("\\/");
                if (slash != std::string::npos)
                    exeDir = full.substr(0, slash + 1);
            }

            const std::string candidates[] = {
                exeDir + "DejaVuSans.ttf",
                "DejaVuSans.ttf",
                exeDir + "..\\..\\imgui menu learn\\bankroll\\assets\\fonts\\DejaVuSans.ttf",
                "C:\\Windows\\Fonts\\seguisb.ttf",
                "C:\\Windows\\Fonts\\segoeui.ttf"
            };

            for (const auto& path : candidates)
            {
                if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES)
                {
                    ImFont* f = io.Fonts->AddFontFromFileTTF(path.c_str(), 12.0f, &cfg);
                    if (f)
                    {
                        io.FontDefault = f;
                        return;
                    }
                }
            }
            io.Fonts->AddFontDefault();
        }

        ImU32 GetRainbowU32(float phase, int alpha = 255)
        {
            int r = static_cast<int>((std::sinf(phase + 0.f) * 0.5f + 0.5f) * 255.f);
            int g = static_cast<int>((std::sinf(phase + 2.094f) * 0.5f + 0.5f) * 255.f);
            int b = static_cast<int>((std::sinf(phase + 4.188f) * 0.5f + 0.5f) * 255.f);
            return IM_COL32(r, g, b, alpha);
        }

        ImU32 Float4ToU32(const float c[4])
        {
            return IM_COL32(
                static_cast<int>(std::clamp(c[0], 0.f, 1.f) * 255.f),
                static_cast<int>(std::clamp(c[1], 0.f, 1.f) * 255.f),
                static_cast<int>(std::clamp(c[2], 0.f, 1.f) * 255.f),
                static_cast<int>(std::clamp(c[3], 0.f, 1.f) * 255.f));
        }

        void DrawTextShadow(ImDrawList* dl, const ImVec2& pos, ImU32 col, const char* text)
        {
            dl->AddText({ pos.x + 1.f, pos.y + 1.f }, IM_COL32(0, 0, 0, 225), text);
            dl->AddText(pos, col, text);
        }

        void DrawCornerBox(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 col)
        {
            const float cw = (x1 - x0) * 0.28f;
            const float ch = (y1 - y0) * 0.22f;
            const ImU32 blk = IM_COL32(0, 0, 0, 220);

            auto seg = [&](float ax, float ay, float bx, float by) {
                dl->AddLine({ ax, ay }, { bx, by }, blk, 3.0f);
                dl->AddLine({ ax, ay }, { bx, by }, col, 1.3f);
            };
            // Top-left
            seg(x0, y0, x0 + cw, y0); seg(x0, y0, x0, y0 + ch);
            // Top-right
            seg(x1, y0, x1 - cw, y0); seg(x1, y0, x1, y0 + ch);
            // Bottom-left
            seg(x0, y1, x0 + cw, y1); seg(x0, y1, x0, y1 - ch);
            // Bottom-right
            seg(x1, y1, x1 - cw, y1); seg(x1, y1, x1, y1 - ch);
        }

        void DrawBoneSegment(ImDrawList* dl, const Vector3& a, const Vector3& b,
                             const CameraData& cam, float w, float h, ImU32 col)
        {
            Vector2 sa{}, sb{};
            if (!CGame::WorldToScreen(a, sa, cam, w, h)) return;
            if (!CGame::WorldToScreen(b, sb, cam, w, h)) return;
            dl->AddLine({ sa.x, sa.y }, { sb.x, sb.y }, IM_COL32(0, 0, 0, 175), 2.5f);
            dl->AddLine({ sa.x, sa.y }, { sb.x, sb.y }, col, 1.25f);
        }

        // Derives world right & forward axes from live root/chest quaternions verified on Shadow Legacy
        void GetEntityAxes(const EntityRecord& ent, Vector3& outRight, Vector3& outFwd)
        {
            if (CGame::IsQuatValid(ent.rootQuat))
            {
                const float qz = ent.rootQuat.z;
                const float qw = ent.rootQuat.w;
                outRight = { 1.f - 2.f * qz * qz, 2.f * qz * qw, 0.f };
                outFwd   = { -2.f * qz * qw, 1.f - 2.f * qz * qz, 0.f };
                outRight.NormalizeVec();
                outFwd.NormalizeVec();
            }
            else
            {
                outRight = { 1.f, 0.f, 0.f };
                outFwd   = { 0.f, 1.f, 0.f };
            }
        }

        void DrawEntitySkeleton(ImDrawList* dl, const EntityRecord& ent,
                                const CameraData& cam, float w, float h, ImU32 col)
        {
            if (!ent.hasBones) return;

            Vector3 right{}, fwd{};
            GetEntityAxes(ent, right, fwd);

            // Live core spine joints directly from decInfo + 0x1070..+0x1100
            DrawBoneSegment(dl, ent.headPos,    ent.neckPos,    cam, w, h, col);
            DrawBoneSegment(dl, ent.neckPos,    ent.chestPos,   cam, w, h, col);
            DrawBoneSegment(dl, ent.chestPos,   ent.stomachPos, cam, w, h, col);
            DrawBoneSegment(dl, ent.stomachPos, ent.pelvisPos,  cam, w, h, col);

            // 3D rotated shoulders, arms, hips, knees, and feet aligned to live entity orientation & stance
            const float bodyH = std::clamp(ent.headPos.z - ent.feetPos.z, 0.40f, 1.85f);
            const float shoulderW = 0.21f;
            const float hipW      = 0.13f;

            Vector3 lShoulder = ent.chestPos - right * shoulderW + Vector3(0.f, 0.f, 0.04f);
            Vector3 rShoulder = ent.chestPos + right * shoulderW + Vector3(0.f, 0.f, 0.04f);
            Vector3 lElbow    = lShoulder - right * 0.07f + fwd * 0.14f - Vector3(0.f, 0.f, 0.18f);
            Vector3 rElbow    = rShoulder + right * 0.07f + fwd * 0.14f - Vector3(0.f, 0.f, 0.18f);
            Vector3 lHand     = lElbow + right * 0.09f + fwd * 0.22f + Vector3(0.f, 0.f, 0.05f);
            Vector3 rHand     = rElbow - right * 0.06f + fwd * 0.22f + Vector3(0.f, 0.f, 0.05f);

            DrawBoneSegment(dl, ent.neckPos, lShoulder, cam, w, h, col);
            DrawBoneSegment(dl, ent.neckPos, rShoulder, cam, w, h, col);
            DrawBoneSegment(dl, lShoulder,   lElbow,    cam, w, h, col);
            DrawBoneSegment(dl, rShoulder,   rElbow,    cam, w, h, col);
            DrawBoneSegment(dl, lElbow,      lHand,     cam, w, h, col);
            DrawBoneSegment(dl, rElbow,      rHand,     cam, w, h, col);

            Vector3 lHip  = ent.pelvisPos - right * hipW;
            Vector3 rHip  = ent.pelvisPos + right * hipW;
            Vector3 lFoot = ent.feetPos   - right * (hipW * 1.15f);
            Vector3 rFoot = ent.feetPos   + right * (hipW * 1.15f);

            float kneeFwd = (bodyH < 1.20f) ? 0.22f : 0.05f;
            Vector3 lKnee = (lHip + lFoot) * 0.5f + fwd * kneeFwd;
            Vector3 rKnee = (rHip + rFoot) * 0.5f + fwd * kneeFwd;

            DrawBoneSegment(dl, ent.pelvisPos, lHip,  cam, w, h, col);
            DrawBoneSegment(dl, ent.pelvisPos, rHip,  cam, w, h, col);
            DrawBoneSegment(dl, lHip,          lKnee, cam, w, h, col);
            DrawBoneSegment(dl, rHip,          rKnee, cam, w, h, col);
            DrawBoneSegment(dl, lKnee,         lFoot, cam, w, h, col);
            DrawBoneSegment(dl, rKnee,         rFoot, cam, w, h, col);
        }

        void DrawLookDirection(ImDrawList* dl, const EntityRecord& ent,
                               const CameraData& cam, float w, float h, ImU32 col)
        {
            Vector3 lookDir{};
            if (CGame::IsQuatValid(ent.headQuat))
            {
                const float qx = ent.headQuat.x, qy = ent.headQuat.y, qz = ent.headQuat.z, qw = ent.headQuat.w;
                lookDir = {
                    2.f * (qx * qy - qw * qz),
                    1.f - 2.f * (qx * qx + qz * qz),
                    2.f * (qy * qz + qw * qx)
                };
                lookDir.NormalizeVec();
            }
            else
            {
                Vector3 r{};
                GetEntityAxes(ent, r, lookDir);
            }

            Vector3 tip = ent.headPos + lookDir * 1.35f;
            DrawBoneSegment(dl, ent.headPos, tip, cam, w, h, col);
        }

        void DrawOutOfViewArrow(ImDrawList* dl, const Vector3& worldPos, const CameraData& cam,
                                float w, float h, ImU32 col)
        {
            Vector3 delta = worldPos - cam.translation;
            float rx = delta.Dot(cam.right);
            float rz = delta.Dot(cam.forward * -1.f);
            float angle = std::atan2f(rx, rz); // 0 = straight ahead, +PI/2 = right

            const float cx = w * 0.5f;
            const float cy = h * 0.5f;
            const float radius = (std::min)(w, h) * 0.28f;

            float dirX = std::sinf(angle);
            float dirY = -std::cosf(angle);
            float px = cx + dirX * radius;
            float py = cy + dirY * radius;

            constexpr float kLen = 11.f;
            constexpr float kHalfW = 5.5f;
            ImVec2 tip(px + dirX * kLen, py + dirY * kLen);
            ImVec2 left(px - dirY * kHalfW, py + dirX * kHalfW);
            ImVec2 right(px + dirY * kHalfW, py - dirX * kHalfW);

            dl->AddTriangleFilled(tip, left, right, col);
            dl->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 220), 1.2f);
        }

        void DrawRadar(ImDrawList* dl, const FrameSnapshot& snap, float w, ImU32 accentCol)
        {
            constexpr float kSize = 154.f;
            const float x0 = w - kSize - 14.f;
            const float y0 = 14.f;
            const float x1 = x0 + kSize;
            const float y1 = y0 + kSize;
            const float cx = x0 + kSize * 0.5f;
            const float cy = y0 + kSize * 0.5f;
            const float half = kSize * 0.5f - 6.f;

            // Bankroll dark frame
            dl->AddRectFilled({ x0, y0 }, { x1, y1 }, IM_COL32(9, 9, 9, 225));
            dl->AddRect({ x0, y0 }, { x1, y1 }, IM_COL32(24, 24, 24, 255));
            dl->AddRect({ x0 - 1.f, y0 - 1.f }, { x1 + 1.f, y1 + 1.f }, IM_COL32(0, 0, 0, 255));
            dl->AddLine({ x0 + 1.f, y0 + 1.f }, { x1 - 1.f, y0 + 1.f }, ui::col::accent, 1.0f);

            // Crosshair grid & view cone
            dl->AddLine({ cx, y0 + 2.f }, { cx, y1 - 2.f }, IM_COL32(32, 32, 32, 180));
            dl->AddLine({ x0 + 2.f, cy }, { x1 - 2.f, cy }, IM_COL32(32, 32, 32, 180));
            dl->AddLine({ cx, cy }, { cx - half * 0.55f, y0 + 6.f }, IM_COL32(180, 140, 185, 95));
            dl->AddLine({ cx, cy }, { cx + half * 0.55f, y0 + 6.f }, IM_COL32(180, 140, 185, 95));
            dl->AddCircleFilled({ cx, cy }, 3.0f, IM_COL32(240, 240, 240, 255));

            // Flatten camera forward/right onto XY world plane
            Vector3 fwd = snap.camera.forward * -1.f;
            fwd.z = 0.f;
            fwd.NormalizeVec();
            Vector3 right = snap.camera.right;
            right.z = 0.f;
            right.NormalizeVec();

            const float range = (std::max)(Config::RadarRange, 15.f);

            for (const auto& ent : snap.entities)
            {
                if (!ent.valid || ent.isLocal) continue;
                if (Config::HideDead && ent.hasHealth && ent.health <= 0) continue;
                if (Config::TeamCheck && snap.localTeam != 0 && ent.team != 0 && ent.team == snap.localTeam)
                    continue;

                Vector3 d = ent.headPos - snap.camera.translation;
                float rx = d.Dot(right) / range;
                float ry = d.Dot(fwd)   / range;
                float mag = std::sqrtf(rx * rx + ry * ry);
                if (mag > 1.f) { rx /= mag; ry /= mag; }

                float px = cx + rx * half;
                float py = cy - ry * half;

                dl->AddCircleFilled({ px, py }, 3.8f, IM_COL32(0, 0, 0, 220));
                dl->AddCircleFilled({ px, py }, 2.8f, accentCol);

                // Vertical elevation indicator (> 2.2m above or below local camera)
                if (d.z > 2.2f)
                    dl->AddTriangleFilled({ px, py - 7.f }, { px - 3.f, py - 4.f }, { px + 3.f, py - 4.f }, IM_COL32(255, 255, 255, 220));
                else if (d.z < -2.2f)
                    dl->AddTriangleFilled({ px, py + 7.f }, { px - 3.f, py + 4.f }, { px + 3.f, py + 4.f }, IM_COL32(255, 255, 255, 220));
            }
        }

        void RenderVisuals(const FrameSnapshot& snap, float w, float h, float dt)
        {
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            if (!dl) return;

            g_rainbowPhase += dt * 2.2f;
            if (g_rainbowPhase > 628.318f) g_rainbowPhase = 0.f;

            g_crosshairRot += dt * 95.f;
            if (g_crosshairRot >= 90.f) g_crosshairRot -= 90.f;

            const ImU32 accentCol = Config::RainbowColors
                ? GetRainbowU32(g_rainbowPhase, 255)
                : Float4ToU32(Config::BoxColor);
            const ImU32 skelCol = Config::RainbowColors
                ? GetRainbowU32(g_rainbowPhase, 235)
                : Float4ToU32(Config::SkeletonColor);
            const ImU32 snapCol = Config::RainbowColors
                ? GetRainbowU32(g_rainbowPhase, 200)
                : Float4ToU32(Config::SnapColor);
            const ImU32 oovCol = Config::RainbowColors
                ? GetRainbowU32(g_rainbowPhase, 220)
                : Float4ToU32(Config::OovColor);
            const ImU32 fovCol = Float4ToU32(Config::FovCircleColor);

            const float cx = w * 0.5f;
            const float cy = h * 0.5f;

            if (Config::DrawWatermark)
            {
                std::string makcuStr = Makcu.IsConnected() ? Makcu.GetStatus() : "off";
                char hud[256];
                std::snprintf(hud, sizeof(hud),
                    "ballsackhack.win | %.0f fps | %s (%lu) | st:%u | ent:%d | makcu:%s | [INS] menu [F2] fuser [END] exit",
                    ImGui::GetIO().Framerate,
                    DmaMem.procName.c_str(),
                    DmaMem.pid,
                    static_cast<unsigned>(snap.gameState),
                    static_cast<int>(snap.entities.size()),
                    makcuStr.c_str());

                ImVec2 ts = ImGui::CalcTextSize(hud);
                dl->AddRectFilled({ 10.f, 10.f }, { 22.f + ts.x, 18.f + ts.y }, IM_COL32(9, 9, 9, 225));
                dl->AddRect({ 10.f, 10.f }, { 22.f + ts.x, 18.f + ts.y }, ui::col::accent, 0.f, 0, 1.f);
                DrawTextShadow(dl, { 16.f, 14.f }, IM_COL32(238, 242, 248, 255), hud);
            }

            if (Config::TargetEnabled && Config::DrawFovCircle)
            {
                dl->AddCircle({ cx, cy }, Config::TargetFov, fovCol, 64, 1.25f);
            }

            if (!Config::VisualsEnabled) return;
            if (!snap.camera.valid || (snap.gameState != 2 && snap.gameState != 3)) return;

            if (Config::DrawRadar)
            {
                DrawRadar(dl, snap, w, accentCol);
            }

            if (Config::DrawCrosshair)
            {
                constexpr float kSize = 14.f;
                constexpr float kDegToRad = 3.14159265f / 180.f;
                for (int i = 0; i < 4; ++i)
                {
                    float rad = (g_crosshairRot + static_cast<float>(i) * 90.f) * kDegToRad;
                    float dx = std::sinf(rad) * kSize;
                    float dy = std::cosf(rad) * kSize;
                    dl->AddLine({ cx, cy }, { cx + dx, cy - dy }, IM_COL32(0, 0, 0, 200), 3.f);
                    dl->AddLine({ cx, cy }, { cx + dx, cy - dy }, accentCol, 1.5f);
                }
            }

            for (const auto& ent : snap.entities)
            {
                if (!ent.valid || ent.isLocal) continue;
                if (Config::HideDead && ent.hasHealth && ent.health <= 0) continue;
                if (Config::TeamCheck && snap.localTeam != 0 && ent.team != 0 && ent.team == snap.localTeam)
                    continue;

                float dist = snap.camera.translation.Distance(ent.headPos);
                if (dist < 0.45f || dist > 300.f) continue;

                Vector2 feet2D{};
                Vector2 head2D{};
                Vector3 boxTop3D = ent.headPos;
                boxTop3D.z += 0.20f;
                Vector2 boxTop2D{};

                bool feetVis = CGame::WorldToScreen(ent.feetPos, feet2D, snap.camera, w, h);
                bool headVis = CGame::WorldToScreen(ent.headPos, head2D, snap.camera, w, h);
                bool topVis  = CGame::WorldToScreen(boxTop3D, boxTop2D, snap.camera, w, h);

                bool onScreen = headVis && head2D.x >= 0.f && head2D.x <= w && head2D.y >= 0.f && head2D.y <= h;
                if (!onScreen && Config::DrawOutOfView)
                {
                    DrawOutOfViewArrow(dl, ent.headPos, snap.camera, w, h, oovCol);
                }

                if (!feetVis && !headVis) continue;

                if (Config::DrawSkeleton && ent.hasBones)
                {
                    DrawEntitySkeleton(dl, ent, snap.camera, w, h, skelCol);
                }

                if (Config::DrawLookDir)
                {
                    DrawLookDirection(dl, ent, snap.camera, w, h, accentCol);
                }

                if (Config::DrawSnaplines && feetVis)
                {
                    dl->AddLine({ cx, h }, { feet2D.x, feet2D.y }, snapCol, 1.0f);
                }

                if (feetVis && topVis)
                {
                    float boxH = feet2D.y - boxTop2D.y;
                    if (boxH > 4.f && boxH < h * 1.5f)
                    {
                        float boxW = boxH / 2.4f;
                        float x0 = boxTop2D.x - boxW * 0.5f;
                        float y0 = boxTop2D.y;
                        float x1 = x0 + boxW;
                        float y1 = y0 + boxH;

                        if (Config::DrawBoxFill)
                        {
                            dl->AddRectFilled({ x0, y0 }, { x1, y1 }, IM_COL32(12, 10, 14, 75));
                        }

                        if (Config::DrawBox)
                        {
                            if (Config::BoxStyle == 1)
                            {
                                DrawCornerBox(dl, x0, y0, x1, y1, accentCol);
                            }
                            else
                            {
                                dl->AddRect({ x0 - 1.f, y0 - 1.f }, { x1 + 1.f, y1 + 1.f }, IM_COL32(0, 0, 0, 210), 0.f, 0, 2.5f);
                                dl->AddRect({ x0, y0 }, { x1, y1 }, accentCol, 0.f, 0, 1.3f);
                            }
                        }

                        // Operator / Player name above box
                        if (Config::DrawOperator || Config::DrawPlayerName)
                        {
                            std::string tag;
                            if (Config::DrawPlayerName && ent.playerName[0] != '\0')
                                tag = ent.playerName;
                            if (Config::DrawOperator && ent.opName[0] != '\0')
                            {
                                if (!tag.empty()) tag += " [";
                                tag += ent.opName;
                                if (Config::DrawPlayerName && ent.playerName[0] != '\0') tag += "]";
                            }
                            if (!tag.empty())
                            {
                                ImVec2 ts = ImGui::CalcTextSize(tag.c_str());
                                DrawTextShadow(dl, { (x0 + x1 - ts.x) * 0.5f, y0 - ts.y - 3.f }, IM_COL32(245, 245, 245, 255), tag.c_str());
                            }
                        }

                        if (Config::DrawHeadCircle && headVis)
                        {
                            float r = std::clamp(boxH * 0.08f, 2.5f, 12.f);
                            dl->AddCircle({ head2D.x, head2D.y }, r + 0.8f, IM_COL32(0, 0, 0, 200), 16, 1.5f);
                            dl->AddCircle({ head2D.x, head2D.y }, r, accentCol, 16, 1.2f);
                        }

                        if (Config::DrawHealthBar)
                        {
                            float ratio = std::clamp(static_cast<float>(ent.health) / 100.f, 0.f, 1.f);
                            float barX = x0 - 6.f;
                            float fillTop = y1 - boxH * ratio;

                            int hr = static_cast<int>((1.f - ratio) * 255.f);
                            int hg = static_cast<int>(ratio * 255.f);
                            ImU32 hpCol = IM_COL32(hr, hg, 35, 255);

                            dl->AddRectFilled({ barX - 1.f, y0 - 1.f }, { barX + 3.f, y1 + 1.f }, IM_COL32(0, 0, 0, 210));
                            dl->AddRectFilled({ barX, fillTop }, { barX + 2.f, y1 }, hpCol);
                        }

                        if (Config::DrawDistance)
                        {
                            char distTxt[32];
                            std::snprintf(distTxt, sizeof(distTxt), "%.0fm [%d]", dist, ent.health);
                            ImVec2 ts = ImGui::CalcTextSize(distTxt);
                            DrawTextShadow(dl, { (x0 + x1 - ts.x) * 0.5f, y1 + 2.f }, IM_COL32(240, 240, 240, 255), distTxt);
                        }
                    }
                }
                else if (Config::DrawHeadCircle && headVis)
                {
                    dl->AddCircle({ head2D.x, head2D.y }, 4.f, accentCol, 16, 1.2f);
                }
            }
        }

        void DrawTabTargeting(const ImVec2& wp)
        {
            static const char* const kModes[] = { "makcu hardware", "memory angles", "silent" };
            static const char* const kBones[] = { "head", "neck", "chest", "pelvis", "nearest" };
            static const char* const kKeys[]  = { "rmb", "mouse 4", "mouse 5", "lshift", "lalt", "lmb" };

            ui::BeginGroupBox("general", W(wp, kLeftX, kTop), ImVec2(kColW, kBottom - kTop));
            ui::Checkbox("enabled", &Config::TargetEnabled);
            ui::Checkbox("draw fov", &Config::DrawFovCircle);
            ui::ColorSwatch("##fov_col", Config::FovCircleColor);
            ui::Label("mode");
            ui::Combo("##target_mode", &Config::TargetMode, kModes, 3);
            ui::Label("target bone");
            ui::Combo("##target_bone", &Config::TargetBone, kBones, 5);
            ui::Label("hold key");
            ui::Combo("##target_key", &Config::TargetKeyIndex, kKeys, 6);
            ui::Checkbox("team check", &Config::TeamCheck);
            ui::Checkbox("hide dead", &Config::HideDead);
            ui::EndGroupBox();

            ui::BeginGroupBox("parameters", W(wp, kRightX, kTop), ImVec2(kColW, 185));
            ui::Slider("field of view", &Config::TargetFov, 20.f, 600.f, "%.0f px", 5.f);
            ui::Slider("smooth", &Config::TargetSmooth, 1.0f, 20.0f, "%.1f", 0.5f);
            ui::Slider("sens scale", &Config::TargetSensScale, 0.10f, 2.00f, "%.2f", 0.05f);
            if (Config::TargetMode != 0 && !Config::EnableMemoryWrites)
            {
                ui::RowLabel("enable writes in misc tab", ui::col::text_warning);
            }
            ui::EndGroupBox();

            ui::BeginGroupBox("trigger", W(wp, kRightX, 229), ImVec2(kColW, kBottom - 229));
            ui::Checkbox("enabled##trig", &Config::TriggerEnabled);
            ui::Label("trigger key");
            ui::Combo("##trig_key", &Config::TriggerKeyIndex, kKeys, 6);
            ui::Slider("delay", &Config::TriggerDelayMs, 0.f, 200.f, "%.0f ms", 5.f);
            ui::EndGroupBox();
        }

        void DrawTabVisuals(const ImVec2& wp)
        {
            static const char* const kBoxStyles[] = { "full box", "corner box" };

            ui::BeginGroupBox("player visuals", W(wp, kLeftX, kTop), ImVec2(kColW, kBottom - kTop));
            ui::Checkbox("enabled", &Config::VisualsEnabled);
            ui::Checkbox("2d box", &Config::DrawBox);
            ui::ColorSwatch("##box_col", Config::BoxColor);
            ui::Combo("##box_style", &Config::BoxStyle, kBoxStyles, 2);
            ui::Checkbox("box fill", &Config::DrawBoxFill);
            ui::Checkbox("skeleton", &Config::DrawSkeleton);
            ui::ColorSwatch("##skel_col", Config::SkeletonColor);
            ui::Checkbox("head circle", &Config::DrawHeadCircle);
            ui::Checkbox("operator label", &Config::DrawOperator);
            ui::Checkbox("player name", &Config::DrawPlayerName);
            ui::Checkbox("health bar", &Config::DrawHealthBar);
            ui::Checkbox("distance & hp", &Config::DrawDistance);
            ui::Checkbox("snaplines", &Config::DrawSnaplines);
            ui::ColorSwatch("##snap_col", Config::SnapColor);
            ui::Checkbox("look direction", &Config::DrawLookDir);
            ui::Checkbox("out of view arrows", &Config::DrawOutOfView);
            ui::ColorSwatch("##oov_col", Config::OovColor);
            ui::EndGroupBox();

            ui::BeginGroupBox("overlay & radar", W(wp, kRightX, kTop), ImVec2(kColW, kBottom - kTop));
            ui::Checkbox("2d radar", &Config::DrawRadar);
            ui::Slider("radar range", &Config::RadarRange, 20.f, 120.f, "%.0f m", 5.f);
            ui::Spacing(4.f);
            ui::Checkbox("rotating crosshair", &Config::DrawCrosshair);
            ui::Checkbox("hud watermark", &Config::DrawWatermark);
            ui::Checkbox("rainbow colors", &Config::RainbowColors);
            ui::Checkbox("team check", &Config::TeamCheck);
            ui::Checkbox("hide dead", &Config::HideDead);
            ui::Checkbox("hdmi fuser mode", &Config::FuserMode);
            ui::KeybindLabel("##fuser_key", "[F2]");
            ui::Checkbox("vsync", &Config::VSync);
            ui::EndGroupBox();
        }

        void DrawTabMisc(const ImVec2& wp)
        {
            ui::BeginGroupBox("memory writes", W(wp, kLeftX, kTop), ImVec2(kColW, kBottom - kTop));
            ui::Checkbox("enable memory writes", &Config::EnableMemoryWrites,
                Config::EnableMemoryWrites ? ui::col::text_ok : ui::col::text_warning);
            ui::Checkbox("rainbow glow", &Config::Glow);
            ui::Checkbox("dull glow", &Config::GlowDull);
            ui::Checkbox("caveira markers", &Config::CavMarkers);
            ui::Checkbox("spectate view", &Config::SpoofSpectate);
            ui::Checkbox("run and gun", &Config::RunAndGun);
            ui::Checkbox("no recoil", &Config::NoRecoil);
            ui::Checkbox("no spread", &Config::NoSpread);
            ui::Checkbox("far melee", &Config::FarKnife);
            ui::Spacing(8.f);
            if (ui::Button("unlock all"))
                Features::UnlockAll();
            ui::EndGroupBox();

            ui::BeginGroupBox("modifiers", W(wp, kRightX, kTop), ImVec2(kColW, kBottom - kTop));
            ui::Checkbox("speed", &Config::Speed);
            float spd = static_cast<float>(Config::SpeedVal);
            if (ui::Slider("speed value", &spd, 105.f, 250.f, "%.0f", 5.f))
                Config::SpeedVal = static_cast<int>(std::lround(spd));
            ui::Spacing(6.f);
            ui::Checkbox("fov changer", &Config::FovChanger);
            ui::Slider("player fov", &Config::PlayerFovDeg, 60.f, 125.f, "%.0f deg", 1.f);
            ui::Slider("viewmodel fov", &Config::WeaponFovDeg, 45.f, 105.f, "%.0f deg", 1.f);
            ui::EndGroupBox();
        }

        void DrawTabSystem(const ImVec2& wp, const FrameSnapshot& snap)
        {
            ui::BeginGroupBox("dma status", W(wp, kLeftX, kTop), ImVec2(kColW, kBottom - kTop));
            ui::InfoRow("fpga", DmaMem.dmaReady ? "connected" : "offline",
                DmaMem.dmaReady ? ui::col::text_ok : ui::col::text_warning);
            ui::InfoRow("process", DmaMem.procName.c_str());

            char pidBuf[48];
            std::snprintf(pidBuf, sizeof(pidBuf), "%lu / st:%u", DmaMem.pid, static_cast<unsigned>(snap.gameState));
            ui::InfoRow("pid / st", pidBuf);

            char entBuf[48];
            std::snprintf(entBuf, sizeof(entBuf), "%d (hp %d)", static_cast<int>(snap.entities.size()), snap.localHealth);
            ui::InfoRow("entities", entBuf);

            ui::InfoRow("camera", snap.camera.valid ? "valid" : "inactive",
                snap.camera.valid ? ui::col::text_ok : ui::col::text);
            ui::InfoRow("dma kb", DmaMem.kbReady ? "active" : "host fallback");

            ui::Spacing(8.f);
            if (ui::Button("re-attach game"))
                DmaMem.AttachGame();
            ui::RowLabel("toggle menu");
            ui::KeybindLabel("##menu_key", "[INS]");
            if (ui::Button("exit [END]"))
                Config::Running.store(false);
            ui::EndGroupBox();

            ui::BeginGroupBox("makcu", W(wp, kRightX, kTop), ImVec2(kColW, kBottom - kTop));
            std::string st = Makcu.GetStatus();
            std::string btn = Makcu.GetButtonSummary();
            ui::InfoRow("status", st.c_str(), Makcu.IsConnected() ? ui::col::text_ok : ui::col::text_warning);
            ui::InfoRow("buttons", btn.c_str(), Makcu.GetButtonMask() ? ui::col::text_accent : ui::col::text);
            ui::Label("com override");
            ui::TextField("##com_port", Config::MakcuPortOverride, sizeof(Config::MakcuPortOverride), "auto (ch343)");
            ui::Checkbox("prefer 4m baud", &Config::MakcuHighBaud);
            ui::Spacing(6.f);
            if (ui::Button("reconnect"))
                Makcu.Connect(Config::MakcuPortOverride, Config::MakcuHighBaud);
            if (ui::Button("disconnect"))
                Makcu.Disconnect();
            if (ui::Button("test move"))
                Makcu.TestMoveAsync();
            ui::EndGroupBox();
        }

        void RenderMenu(const FrameSnapshot& snap)
        {
            if (!g_menuOpen) return;

            static const char* const kTabs[] = { "aim", "visuals", "misc", "system" };

            ImGui::SetNextWindowPos(ImVec2(100.f, 100.f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(ui::kWindowW, ui::kWindowH));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

            const ImGuiWindowFlags flags =
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_NoBackground |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoScrollWithMouse;

            if (ImGui::Begin("##ballsackhack_win_menu", nullptr, flags))
            {
                const ImVec2 wp(std::floor(ImGui::GetWindowPos().x), std::floor(ImGui::GetWindowPos().y));
                ui::DrawWindowFrame(wp, "ballsackhack.win");

                switch (g_activeTab)
                {
                case 0: DrawTabTargeting(wp); break;
                case 1: DrawTabVisuals(wp);   break;
                case 2: DrawTabMisc(wp);      break;
                case 3: DrawTabSystem(wp, snap); break;
                }

                ui::BottomTabs(wp, kTabs, 4, &g_activeTab);
            }
            ImGui::End();
            ImGui::PopStyleVar(4);
        }
    }

    bool Initialize()
    {
        int w = GetSystemMetrics(SM_CXSCREEN);
        int h = GetSystemMetrics(SM_CYSCREEN);
        g_screenWidth.store(w);
        g_screenHeight.store(h);

        g_wc.cbSize        = sizeof(WNDCLASSEXA);
        g_wc.style         = CS_HREDRAW | CS_VREDRAW;
        g_wc.lpfnWndProc   = WndProc;
        g_wc.hInstance     = GetModuleHandleA(nullptr);
        g_wc.lpszClassName = "BallsackhackWinOverlayCls";
        RegisterClassExA(&g_wc);

        DWORD exStyle = WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW;
        if (!g_menuOpen) exStyle |= WS_EX_TRANSPARENT;

        g_hwnd = CreateWindowExA(
            exStyle,
            g_wc.lpszClassName,
            "ballsackhack.win",
            WS_POPUP,
            0, 0, w, h,
            nullptr, nullptr, g_wc.hInstance, nullptr);

        if (!g_hwnd)
            return false;

        SetLayeredWindowAttributes(g_hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);
        MARGINS margins = { -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(g_hwnd, &margins);

        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount                        = 2;
        sd.BufferDesc.Width                   = static_cast<UINT>(w);
        sd.BufferDesc.Height                  = static_cast<UINT>(h);
        sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator   = 0;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.Flags                              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow                       = g_hwnd;
        sd.SampleDesc.Count                   = 1;
        sd.SampleDesc.Quality                 = 0;
        sd.Windowed                           = TRUE;
        sd.SwapEffect                         = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL featureLevel{};
        const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

        HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            levels, 2, D3D11_SDK_VERSION,
            &sd, &g_swapChain, &g_device, &featureLevel, &g_context);
        if (FAILED(hr))
        {
            DestroyWindow(g_hwnd);
            g_hwnd = nullptr;
            return false;
        }

        CreateRenderTarget();

        ShowWindow(g_hwnd, SW_SHOWDEFAULT);
        UpdateWindow(g_hwnd);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        ImGui::StyleColorsDark();
        ImGui_ImplWin32_Init(g_hwnd);
        ImGui_ImplDX11_Init(g_device, g_context);
        LoadBankrollFont();

        g_lastMenuOpen = g_menuOpen;
        ApplyClickThrough(g_menuOpen);
        return true;
    }

    void Run()
    {
        auto lastTime = std::chrono::steady_clock::now();
        MSG msg{};

        while (Config::Running.load())
        {
            while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
                if (msg.message == WM_QUIT)
                    Config::Running.store(false);
            }
            if (!Config::Running.load()) break;

            if (GetAsyncKeyState(VK_INSERT) & 1)
                g_menuOpen = !g_menuOpen;
            if (GetAsyncKeyState(VK_F2) & 1)
                Config::FuserMode = !Config::FuserMode;
            if (GetAsyncKeyState(VK_END) & 1)
            {
                Config::Running.store(false);
                break;
            }

            if (g_menuOpen != g_lastMenuOpen)
            {
                ApplyClickThrough(g_menuOpen);
                g_lastMenuOpen = g_menuOpen;
            }

            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;
            dt = std::clamp(dt, 0.0001f, 0.1f);

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            FrameSnapshot snap = Game.GetSnapshot();
            RenderVisuals(snap,
                static_cast<float>(g_screenWidth.load()),
                static_cast<float>(g_screenHeight.load()),
                dt);
            RenderMenu(snap);

            ImGui::Render();

            const float clearColor[4] = { 0.f, 0.f, 0.f, Config::FuserMode ? 1.f : 0.f };
            g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
            g_context->ClearRenderTargetView(g_rtv, clearColor);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            g_swapChain->Present(Config::VSync ? 1 : 0, 0);
        }
    }

    void Shutdown()
    {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();

        CleanupRenderTarget();
        if (g_swapChain) { g_swapChain->Release(); g_swapChain = nullptr; }
        if (g_context)   { g_context->Release();   g_context   = nullptr; }
        if (g_device)    { g_device->Release();    g_device    = nullptr; }
        if (g_hwnd)
        {
            DestroyWindow(g_hwnd);
            g_hwnd = nullptr;
        }
        UnregisterClassA(g_wc.lpszClassName, g_wc.hInstance);
    }
}
