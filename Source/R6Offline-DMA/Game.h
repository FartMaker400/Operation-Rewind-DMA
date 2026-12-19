// R6Offline-DMA/Game.h
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>
#include "Config.h"
#include "Defs.h"
#include "Memory.h"
#include "Offsets.h"
#include "Operators.h"
#include "Vector.h"

struct CameraData
{
    Vector3 right{};
    Vector3 up{};
    Vector3 forward{};
    Vector3 translation{};
    float   fovX = 0.f;
    float   fovY = 0.f;
    bool    valid = false;
};

struct EntityRecord
{
    uint64_t address     = 0;
    uint64_t info        = 0;

    // Live world-space body joints (single 192-byte scatter read at decInfo+0x1060)
    Vector3  headPos{};
    Vector3  neckPos{};
    Vector3  chestPos{};
    Vector3  stomachPos{};
    Vector3  pelvisPos{};
    Vector3  feetPos{};
    Vector4  headQuat{};
    Vector4  chestQuat{};
    Vector4  rootQuat{};
    bool     hasBones    = false;

    int      health      = 100;
    bool     hasHealth   = false;
    uint8_t  team        = 0;
    uint8_t  ctu         = 0xFF;
    uint8_t  op          = 0xFF;
    char     opName[24]  = {};
    char     playerName[24] = {};

    bool     isLocal     = false;
    bool     isStaticBot = false;
    bool     valid       = false;
};

struct FrameSnapshot
{
    uint8_t  gameState   = 0;
    uint64_t localPlayer = 0;
    uint8_t  localTeam   = 0;
    int      localHealth = 0;
    int      entityCount = 0;
    CameraData camera{};
    std::vector<EntityRecord> entities;
};

class CGame
{
public:
    static constexpr float kMaxWorldCoord = 5000.f;

    static bool IsPosPlausible(const Vector3& p)
    {
        return p.IsFinite() && !p.IsZero() &&
               std::fabs(p.x) <= kMaxWorldCoord &&
               std::fabs(p.y) <= kMaxWorldCoord &&
               std::fabs(p.z) <= kMaxWorldCoord;
    }

    static bool IsQuatValid(const Vector4& q)
    {
        if (!std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.z) || !std::isfinite(q.w))
            return false;
        float len2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        return len2 > 0.65f && len2 < 1.35f;
    }

    static uint64_t DecryptEntityInfoRaw(uint64_t raw)
    {
        uint64_t info = raw;
        info ^= 0x59089C3C53641909ULL;
        info += 0x3E48F409BF6F5A50ULL;
        info ^= 0x155D2A1FBD952158ULL;
        return info;
    }

    static uint64_t DecryptTeamInfoRaw(uint64_t raw)
    {
        uint64_t t = raw;
        t ^= 0x2C27FF3EF7F266E7ULL;
        t += 0xB6E05CEDB1C858E7ULL;
        t = __ROL8__(t, 0x15);
        return t;
    }

    uint64_t DecryptEntityInfo(uint64_t entity)
    {
        if (!IsValidPtr(entity)) return 0;
        uint64_t raw = DmaMem.Read<uint64_t>(entity + 0x50);
        if (!raw) return 0;
        uint64_t info = DecryptEntityInfoRaw(raw);
        return IsValidPtr(info) ? info : 0;
    }

    uint64_t DecryptEventManager(uint64_t entity)
    {
        if (!IsValidPtr(entity)) return 0;
        uint64_t em = DmaMem.Read<uint64_t>(entity + 0x30);
        if (!em) return 0;
        em ^= 0xABD61E6916FBC7F2ULL;
        em += 0x3894F6F1D31B186CULL;
        em ^= 0xC9956FF9443397DEULL;
        return IsValidPtr(em) ? em : 0;
    }

    uint64_t DecryptWeaponInfo(uint64_t entity)
    {
        if (!IsValidPtr(entity)) return 0;
        uint64_t w = DmaMem.Read<uint64_t>(entity + 0x90);
        if (!IsValidPtr(w)) return 0;
        w = DmaMem.Read<uint64_t>(w + 0x70);
        if (!IsValidPtr(w)) return 0;
        w = DmaMem.Read<uint64_t>(w + 0x288);
        if (!w) return 0;
        w = __ROL8__(w, 0x3E);
        w -= 0x68;
        w = __ROL8__(w, 0x15);
        return IsValidPtr(w) ? w : 0;
    }

    uint64_t GetProfileNode()
    {
        if (!DmaMem.base) return 0;
        uint64_t p = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::PROFILE_MANAGER);
        if (!IsValidPtr(p)) return 0;
        p = DmaMem.Read<uint64_t>(p + 0x88);
        if (!IsValidPtr(p)) return 0;
        p = DmaMem.Read<uint64_t>(p + 0x0);
        return IsValidPtr(p) ? p : 0;
    }

    uint64_t GetLocalPlayer()
    {
        uint64_t node = GetProfileNode();
        if (!node) return 0;
        uint64_t lp = DmaMem.Read<uint64_t>(node + 0x30);
        if (!lp) return 0;
        lp -= 0x77;
        lp = __ROL8__(lp, 0x6);
        lp -= 0x59;
        return IsValidPtr(lp) ? lp : 0;
    }

    uint8_t GetGameState()
    {
        if (!DmaMem.base) return 0;
        uint64_t rm = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::ROUND_MANAGER);
        if (!IsValidPtr(rm)) return 0;
        return DmaMem.Read<uint8_t>(rm + 0x300);
    }

    int GetAnimation()
    {
        if (!DmaMem.base) return 0;
        uint64_t a = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::ANIMATION_MANAGER);
        if (!IsValidPtr(a)) return 0;
        a = DmaMem.Read<uint64_t>(a + 0x0);
        if (!IsValidPtr(a)) return 0;
        a = DmaMem.Read<uint64_t>(a + 0x28);
        if (!IsValidPtr(a)) return 0;
        a = DmaMem.Read<uint64_t>(a + 0x0);
        if (!IsValidPtr(a)) return 0;
        a = DmaMem.Read<uint64_t>(a + 0xD8);
        if (!IsValidPtr(a)) return 0;
        a = DmaMem.Read<uint64_t>(a + 0x18);
        if (!IsValidPtr(a)) return 0;
        a = DmaMem.Read<uint64_t>(a + 0xC0);
        if (!IsValidPtr(a)) return 0;
        return DmaMem.Read<int>(a + 0xB94);
    }

    bool GetEntityListAndCount(uint64_t& outList, int& outCount)
    {
        outList = 0;
        outCount = 0;
        if (!DmaMem.base) return false;

        uint64_t gm = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::GAME_MANAGER);
        if (!IsValidPtr(gm))
            gm = DmaMem.Read<uint64_t>(DmaMem.base + Offsets::GAME_MANAGER_ALT);
        if (!IsValidPtr(gm)) return false;

        uint64_t pair[2]{};
        if (!DmaMem.ReadRaw(gm + 0xE0, pair, sizeof(pair))) return false;

        uint64_t el = __ROR8__(pair[0], 0xC);
        el += 0xFDF84BE05A7526D4ULL;
        el ^= 0xCA90740F16A90A3CULL;

        uint64_t ec = __ROR8__(pair[1], 0xC);
        ec += 0xFDF84BE05A7526D4ULL;
        ec ^= 0xCA90740F16A90A3CULL;

        int count = static_cast<int>(ec & 0x3FFFFFFFULL);
        if (!IsValidPtr(el) || count <= 0 || count > 64)
            return false;

        outList = el;
        outCount = count;
        return true;
    }

    CameraData ReadCameraFromProfileNode(uint64_t profileNode)
    {
        CameraData cam{};
        if (!IsValidPtr(profileNode)) return cam;

        uint64_t c1 = DmaMem.Read<uint64_t>(profileNode + 0x220);
        if (!IsValidPtr(c1)) return cam;
        uint64_t c2 = DmaMem.Read<uint64_t>(c1 + 0x410);
        if (!IsValidPtr(c2)) return cam;

        float raw[24]{};
        if (!DmaMem.ReadRaw(c2 + 0x7A0, raw, sizeof(raw)))
            return cam;

        cam.right       = { raw[0],  raw[1],  raw[2]  };
        cam.up          = { raw[4],  raw[5],  raw[6]  };
        cam.forward     = { raw[8],  raw[9],  raw[10] };
        cam.translation = { raw[12], raw[13], raw[14] };
        cam.fovX        = raw[16]; // +0x7E0
        cam.fovY        = raw[21]; // +0x7F4

        float rLen = cam.right.Length();
        float uLen = cam.up.Length();
        float fLen = cam.forward.Length();

        cam.valid = cam.right.IsFinite() && cam.up.IsFinite() &&
                    cam.forward.IsFinite() && cam.translation.IsFinite() &&
                    std::isfinite(cam.fovX) && std::isfinite(cam.fovY) &&
                    std::fabs(cam.fovX) > 0.05f && std::fabs(cam.fovY) > 0.05f &&
                    rLen > 0.8f && rLen < 1.2f &&
                    uLen > 0.8f && uLen < 1.2f &&
                    fLen > 0.8f && fLen < 1.2f &&
                    std::fabs(cam.translation.x) <= kMaxWorldCoord &&
                    std::fabs(cam.translation.y) <= kMaxWorldCoord &&
                    std::fabs(cam.translation.z) <= kMaxWorldCoord;
        return cam;
    }

    static bool WorldToScreen(const Vector3& position, Vector2& outScreen,
                              const CameraData& cam, float screenW, float screenH)
    {
        if (!cam.valid || !position.IsFinite()) return false;

        Vector3 temp = position - cam.translation;
        float x = temp.Dot(cam.right);
        float y = temp.Dot(cam.up);
        float z = temp.Dot(cam.forward * -1.f);

        if (z < 0.1f) return false;

        outScreen.x = (screenW * 0.5f) * (1.f + x / cam.fovX / z);
        outScreen.y = (screenH * 0.5f) * (1.f - y / cam.fovY / z);
        return std::isfinite(outScreen.x) && std::isfinite(outScreen.y);
    }

    void UpdateSnapshot()
    {
        FrameSnapshot snap{};

        if (!DmaMem.base)
        {
            PublishSnapshot(std::move(snap));
            return;
        }

        snap.gameState = GetGameState();

        uint64_t profileNode = GetProfileNode();
        if (profileNode)
        {
            uint64_t lpRaw = DmaMem.Read<uint64_t>(profileNode + 0x30);
            if (lpRaw)
            {
                lpRaw -= 0x77;
                lpRaw = __ROL8__(lpRaw, 0x6);
                lpRaw -= 0x59;
                if (IsValidPtr(lpRaw))
                    snap.localPlayer = lpRaw;
            }
            snap.camera = ReadCameraFromProfileNode(profileNode);
        }

        uint64_t listAddr = 0;
        int rawCount = 0;
        if (!GetEntityListAndCount(listAddr, rawCount))
        {
            PublishSnapshot(std::move(snap));
            return;
        }

        std::vector<uint64_t> rawPtrs(rawCount, 0);
        if (!DmaMem.ReadRaw(listAddr, rawPtrs.data(), rawCount * sizeof(uint64_t)))
        {
            PublishSnapshot(std::move(snap));
            return;
        }

        // Deduplicate entity pointers (Training Grounds static pool may list duplicates)
        std::vector<uint64_t> ptrs;
        ptrs.reserve(rawCount);
        for (uint64_t p : rawPtrs)
        {
            if (!IsValidPtr(p)) continue;
            if (std::find(ptrs.begin(), ptrs.end(), p) == ptrs.end())
                ptrs.push_back(p);
        }

        const int count = static_cast<int>(ptrs.size());
        snap.entityCount = count;
        if (count == 0)
        {
            PublishSnapshot(std::move(snap));
            return;
        }

        const uint64_t modStart = DmaMem.base;
        const uint64_t modEnd   = DmaMem.base + (DmaMem.baseSize ? DmaMem.baseSize : 0xBB43000ULL);
        std::vector<bool> isStaticBot(count, false);
        for (int i = 0; i < count; ++i)
            isStaticBot[i] = (ptrs[i] >= modStart && ptrs[i] < modEnd);

        // Scatter pass 1: entity+0x50 (encInfo) and entity+0xD0 (replicationInfo, heap players only)
        std::vector<uint64_t> encInfos(count, 0);
        std::vector<uint64_t> replInfos(count, 0);
        if (auto sh = DmaMem.CreateScatter())
        {
            for (int i = 0; i < count; ++i)
            {
                DmaMem.PrepareScatter(sh, ptrs[i] + 0x50, sizeof(uint64_t));
                if (!isStaticBot[i])
                    DmaMem.PrepareScatter(sh, ptrs[i] + 0xD0, sizeof(uint64_t));
            }
            if (DmaMem.ExecuteScatter(sh))
            {
                for (int i = 0; i < count; ++i)
                {
                    DmaMem.ReadScatterResult(sh, ptrs[i] + 0x50, &encInfos[i], sizeof(uint64_t));
                    if (!isStaticBot[i])
                        DmaMem.ReadScatterResult(sh, ptrs[i] + 0xD0, &replInfos[i], sizeof(uint64_t));
                }
            }
            DmaMem.CloseScatter(sh);
        }

        std::vector<uint64_t> decInfos(count, 0);
        for (int i = 0; i < count; ++i)
        {
            if (encInfos[i])
            {
                uint64_t dec = DecryptEntityInfoRaw(encInfos[i]);
                if (IsValidPtr(dec)) decInfos[i] = dec;
            }
        }

        // Scatter pass 2:
        //  - decInfo + 0x1060..0x1120 (192 bytes: live head/neck/chest/stomach/pelvis/feet + quats)
        //  - decInfo + 0x18 (posBase)
        //  - replInfo + 0x98 (teamEnc), +0x1B8 (ctu/op bytes), +0x1E8 (namePtr)
        struct RawBoneBlock
        {
            float f[48]; // 192 bytes starting at decInfo + 0x1060
        };
        std::vector<RawBoneBlock> boneBlocks(count);
        std::vector<bool>         boneOk(count, false);
        std::vector<uint64_t>     posBases(count, 0);
        std::vector<uint64_t>     teamEncs(count, 0);
        std::vector<uint16_t>     ctuOpPairs(count, 0xFFFF);
        std::vector<uint64_t>     namePtrs(count, 0);

        if (auto sh = DmaMem.CreateScatter())
        {
            for (int i = 0; i < count; ++i)
            {
                if (decInfos[i])
                {
                    DmaMem.PrepareScatter(sh, decInfos[i] + 0x1060, sizeof(RawBoneBlock));
                    DmaMem.PrepareScatter(sh, decInfos[i] + 0x18, sizeof(uint64_t));
                }
                if (IsValidPtr(replInfos[i]))
                {
                    DmaMem.PrepareScatter(sh, replInfos[i] + Offsets::REPL_TEAM_ENC_OFF, sizeof(uint64_t));
                    DmaMem.PrepareScatter(sh, replInfos[i] + Offsets::REPL_CTU_OFF, sizeof(uint16_t));
                    DmaMem.PrepareScatter(sh, replInfos[i] + Offsets::REPL_NAME_PTR_OFF, sizeof(uint64_t));
                }
            }
            if (DmaMem.ExecuteScatter(sh))
            {
                for (int i = 0; i < count; ++i)
                {
                    if (decInfos[i])
                    {
                        boneOk[i] = DmaMem.ReadScatterResult(sh, decInfos[i] + 0x1060, &boneBlocks[i], sizeof(RawBoneBlock));
                        DmaMem.ReadScatterResult(sh, decInfos[i] + 0x18, &posBases[i], sizeof(uint64_t));
                    }
                    if (IsValidPtr(replInfos[i]))
                    {
                        DmaMem.ReadScatterResult(sh, replInfos[i] + Offsets::REPL_TEAM_ENC_OFF, &teamEncs[i], sizeof(uint64_t));
                        DmaMem.ReadScatterResult(sh, replInfos[i] + Offsets::REPL_CTU_OFF, &ctuOpPairs[i], sizeof(uint16_t));
                        DmaMem.ReadScatterResult(sh, replInfos[i] + Offsets::REPL_NAME_PTR_OFF, &namePtrs[i], sizeof(uint64_t));
                    }
                }
            }
            DmaMem.CloseScatter(sh);
        }

        // Scatter pass 3: feetPos (posBase+0x50), healthD8 (posBase+0xD8), teamByte (decTeam+0x30), playerName
        std::vector<Vector3>  feetPositions(count);
        std::vector<uint64_t> healthD8s(count, 0);
        std::vector<uint8_t>  teams(count, 0);
        std::vector<uint64_t> decTeams(count, 0);
        struct NameBuf { char s[24]{}; };
        std::vector<NameBuf>  playerNames(count);

        for (int i = 0; i < count; ++i)
        {
            if (teamEncs[i])
            {
                uint64_t dt = DecryptTeamInfoRaw(teamEncs[i]);
                if (IsValidPtr(dt)) decTeams[i] = dt;
            }
        }

        if (auto sh = DmaMem.CreateScatter())
        {
            for (int i = 0; i < count; ++i)
            {
                if (IsValidPtr(posBases[i]))
                {
                    DmaMem.PrepareScatter(sh, posBases[i] + 0x50, sizeof(Vector3));
                    DmaMem.PrepareScatter(sh, posBases[i] + 0xD8, sizeof(uint64_t));
                }
                if (decTeams[i])
                {
                    DmaMem.PrepareScatter(sh, decTeams[i] + 0x30, sizeof(uint8_t));
                }
                if (IsValidPtr(namePtrs[i]))
                {
                    DmaMem.PrepareScatter(sh, namePtrs[i], 23);
                }
            }
            if (DmaMem.ExecuteScatter(sh))
            {
                for (int i = 0; i < count; ++i)
                {
                    if (IsValidPtr(posBases[i]))
                    {
                        DmaMem.ReadScatterResult(sh, posBases[i] + 0x50, &feetPositions[i], sizeof(Vector3));
                        DmaMem.ReadScatterResult(sh, posBases[i] + 0xD8, &healthD8s[i], sizeof(uint64_t));
                    }
                    if (decTeams[i])
                    {
                        DmaMem.ReadScatterResult(sh, decTeams[i] + 0x30, &teams[i], sizeof(uint8_t));
                    }
                    if (IsValidPtr(namePtrs[i]))
                    {
                        DmaMem.ReadScatterResult(sh, namePtrs[i], playerNames[i].s, 23);
                        playerNames[i].s[23] = '\0';
                        // Strip non-printable characters safely
                        for (int c = 0; c < 23; ++c)
                        {
                            unsigned char ch = static_cast<unsigned char>(playerNames[i].s[c]);
                            if (ch == 0) break;
                            if (ch < 32 || ch > 126) { playerNames[i].s[c] = '\0'; break; }
                        }
                    }
                }
            }
            DmaMem.CloseScatter(sh);
        }

        // Scatter pass 4 & 5: healthD8+0x8 -> healthObj+0x170
        std::vector<uint64_t> healthObjs(count, 0);
        if (auto sh = DmaMem.CreateScatter())
        {
            for (int i = 0; i < count; ++i)
            {
                if (IsValidPtr(healthD8s[i]))
                    DmaMem.PrepareScatter(sh, healthD8s[i] + 0x8, sizeof(uint64_t));
            }
            if (DmaMem.ExecuteScatter(sh))
            {
                for (int i = 0; i < count; ++i)
                {
                    if (IsValidPtr(healthD8s[i]))
                        DmaMem.ReadScatterResult(sh, healthD8s[i] + 0x8, &healthObjs[i], sizeof(uint64_t));
                }
            }
            DmaMem.CloseScatter(sh);
        }

        std::vector<int> healthVals(count, 0);
        if (auto sh = DmaMem.CreateScatter())
        {
            for (int i = 0; i < count; ++i)
            {
                if (IsValidPtr(healthObjs[i]))
                    DmaMem.PrepareScatter(sh, healthObjs[i] + 0x170, sizeof(int));
            }
            if (DmaMem.ExecuteScatter(sh))
            {
                for (int i = 0; i < count; ++i)
                {
                    if (IsValidPtr(healthObjs[i]))
                        DmaMem.ReadScatterResult(sh, healthObjs[i] + 0x170, &healthVals[i], sizeof(int));
                }
            }
            DmaMem.CloseScatter(sh);
        }

        snap.entities.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            if (!decInfos[i]) continue;

            EntityRecord rec{};
            rec.address     = ptrs[i];
            rec.info        = decInfos[i];
            rec.feetPos     = feetPositions[i];
            rec.hasHealth   = IsValidPtr(healthObjs[i]);
            rec.health      = rec.hasHealth ? std::clamp(healthVals[i], 0, 200) : 100;
            rec.team        = teams[i];
            rec.isLocal     = (snap.localPlayer != 0 && ptrs[i] == snap.localPlayer);
            rec.isStaticBot = isStaticBot[i];

            if (boneOk[i])
            {
                const float* b = boneBlocks[i].f;
                // Offsets relative to decInfo + 0x1060:
                // +0x00 (f[0..3])   headQuat
                // +0x10 (f[4..6])   headPos    (+0x1070)
                // +0x30 (f[12..14]) stomachPos (+0x1090)
                // +0x40 (f[16..19]) chestQuat  (+0x10A0)
                // +0x50 (f[20..22]) chestPos   (+0x10B0)
                // +0x70 (f[28..30]) pelvisPos  (+0x10D0)
                // +0x90 (f[36..38]) neckPos    (+0x10F0)
                // +0xA0 (f[40..42]) rootFeet   (+0x1100)
                // +0xB0 (f[44..47]) rootQuat   (+0x1110)
                rec.headQuat   = { b[0],  b[1],  b[2],  b[3]  };
                rec.headPos    = { b[4],  b[5],  b[6]  };
                rec.stomachPos = { b[12], b[13], b[14] };
                rec.chestQuat  = { b[16], b[17], b[18], b[19] };
                rec.chestPos   = { b[20], b[21], b[22] };
                rec.pelvisPos  = { b[28], b[29], b[30] };
                rec.neckPos    = { b[36], b[37], b[38] };
                Vector3 rootFt = { b[40], b[41], b[42] };
                rec.rootQuat   = { b[44], b[45], b[46], b[47] };

                if (!IsPosPlausible(rec.feetPos) && IsPosPlausible(rootFt))
                    rec.feetPos = rootFt;

                rec.hasBones = IsPosPlausible(rec.headPos) &&
                               IsPosPlausible(rec.neckPos) &&
                               IsPosPlausible(rec.chestPos) &&
                               IsPosPlausible(rec.pelvisPos);
            }

            // Operator & player name resolution
            if (!rec.isStaticBot && ctuOpPairs[i] != 0xFFFF)
            {
                rec.ctu = static_cast<uint8_t>(ctuOpPairs[i] & 0xFF);
                rec.op  = static_cast<uint8_t>((ctuOpPairs[i] >> 8) & 0xFF);
                const char* opStr = Operators::GetName(rec.ctu, rec.op);
                if (opStr && opStr[0] != '\0')
                {
                    strncpy_s(rec.opName, opStr, sizeof(rec.opName) - 1);
                }
                else
                {
                    strncpy_s(rec.opName, "OPERATOR", sizeof(rec.opName) - 1);
                }
                strncpy_s(rec.playerName, playerNames[i].s, sizeof(rec.playerName) - 1);
            }
            else if (rec.isStaticBot)
            {
                strncpy_s(rec.opName, "HOSTILE", sizeof(rec.opName) - 1);
            }

            bool hOk = IsPosPlausible(rec.headPos);
            bool fOk = IsPosPlausible(rec.feetPos);
            if (hOk && !fOk)
                rec.feetPos = { rec.headPos.x, rec.headPos.y, rec.headPos.z - 1.45f };
            else if (fOk && !hOk)
                rec.headPos = { rec.feetPos.x, rec.feetPos.y, rec.feetPos.z + 1.45f };

            rec.valid = hOk || fOk;

            if (rec.isLocal)
            {
                snap.localTeam   = rec.team;
                snap.localHealth = rec.health;
            }
            snap.entities.push_back(rec);
        }

        PublishSnapshot(std::move(snap));
    }

    FrameSnapshot GetSnapshot()
    {
        std::lock_guard<std::mutex> lk(m_snapMtx);
        return m_snapshot;
    }

private:
    std::mutex    m_snapMtx;
    FrameSnapshot m_snapshot;

    void PublishSnapshot(FrameSnapshot&& snap)
    {
        std::lock_guard<std::mutex> lk(m_snapMtx);
        m_snapshot = std::move(snap);
    }
};

inline CGame Game;
