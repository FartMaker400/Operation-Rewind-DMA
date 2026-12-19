// R6Offline-DMA/Offsets.h
#pragma once
#include <cstdint>

// Verified live via DMA against Shadow Legacy (Y5S3, RainbowSix.exe image size 0xBB43000)
namespace Offsets
{
    // Core managers
    constexpr uint64_t GAME_MANAGER        = 0x5E00F28; // Live verified (primary)
    constexpr uint64_t GAME_MANAGER_ALT    = 0x6E3D4A0; // Live verified (alias pointing to same GameManager)
    constexpr uint64_t PROFILE_MANAGER     = 0x5E316E0; // Live verified (+0x88 -> +0x0 -> +0x30 local / +0x220->+0x410->+0x7A0 cam)
    constexpr uint64_t ROUND_MANAGER       = 0x70A47F8; // Live verified (+0x300 gameState: 2=prep, 3=action)
    constexpr uint64_t GLOW_MANAGER        = 0x5E06DD0; // Live verified (+0xB8 -> +0xD0 color, +0x110..+0x11C enc params)
    constexpr uint64_t NETWORK_MANAGER     = 0x3262D1B;
    constexpr uint64_t FOV_MANAGER         = 0x6D0E3D0;
    constexpr uint64_t ANIMATION_MANAGER   = 0x5E06DC8;
    constexpr uint64_t CONTENT_MANAGER     = 0x5DE5C70; // +0x218 -> +0x0 + 0x30C (57 operator unlock slots)
    constexpr uint64_t SPOOF_SPECTATE      = 0x6D0E478; // Live verified (+0x5D byte)
    constexpr uint64_t RUN_AND_GUN         = 0x68E5F80; // Live verified (10-level chain -> +0x178)
    constexpr uint64_t CAVEIRA_VTABLE      = 0x52C71F0; // Marker component vtable RVA

    // Entity replicationInfo (entity + 0xD0) live-verified fields
    constexpr uint64_t REPL_TEAM_ENC_OFF   = 0x98;      // Encrypted team holder
    constexpr uint64_t REPL_CTU_OFF        = 0x1B8;     // uint8_t CTU id
    constexpr uint64_t REPL_OP_OFF         = 0x1B9;     // uint8_t OP id
    constexpr uint64_t REPL_NAME_PTR_OFF   = 0x1E8;     // const char* player name

    // Shadow Legacy service container (FOV changer — live verified)
    constexpr uint64_t SL_SERVICE_CTX      = 0x7040400;
    constexpr uint64_t SL_FOV_SLOT_OFF     = 0xB0;
    constexpr uint64_t SL_FOV_PLAYER_OFF   = 0x40;
    constexpr uint64_t SL_FOV_WEAPON_OFF   = 0x44;
}
