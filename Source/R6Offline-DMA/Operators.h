// R6Offline-DMA/Operators.h
#pragma once
#include <cstdint>

namespace Operators
{
    // Shadow Legacy (Y1..Y5S3) CTU / OP lookup table
    inline const char* GetName(uint8_t ctu, uint8_t op)
    {
        switch (ctu)
        {
        case 0: // SAS / Recruit
            switch (op) { case 0: return "RECRUIT"; case 1: return "SMOKE"; case 2: return "MUTE"; case 3: return "SLEDGE"; case 4: return "THATCHER"; }
            break;
        case 1: // FBI SWAT
            switch (op) { case 1: return "CASTLE"; case 2: return "ASH"; case 3: return "PULSE"; case 4: return "THERMITE"; }
            break;
        case 2: // GIGN
            switch (op) { case 1: return "DOC"; case 2: return "ROOK"; case 3: return "TWITCH"; case 4: return "MONTAGNE"; }
            break;
        case 3: // Spetsnaz
            switch (op) { case 1: return "GLAZ"; case 2: return "FUZE"; case 3: return "KAPKAN"; case 4: return "TACHANKA"; }
            break;
        case 4: // GSG9
            switch (op) { case 1: return "BLITZ"; case 2: return "IQ"; case 3: return "JAGER"; case 4: return "BANDIT"; }
            break;
        case 5: // JTF2
            switch (op) { case 1: return "BUCK"; case 2: return "FROST"; }
            break;
        case 6: // Navy SEALs
            switch (op) { case 1: return "BLACKBEARD"; case 2: return "VALKYRIE"; }
            break;
        case 7: // BOPE
            switch (op) { case 1: return "CAPITAO"; case 2: return "CAVEIRA"; }
            break;
        case 8: // SAT
            switch (op) { case 1: return "HIBANA"; case 2: return "ECHO"; }
            break;
        case 9: // GEO
            switch (op) { case 1: return "JACKAL"; case 2: return "MIRA"; }
            break;
        case 10: // SDU
            switch (op) { case 1: return "YING"; case 2: return "LESION"; }
            break;
        case 11: // GROM
            switch (op) { case 1: return "ELA"; case 2: return "ZOFIA"; }
            break;
        case 12: // 707th SMB
            switch (op) { case 1: return "DOKKAEBI"; case 2: return "VIGIL"; }
            break;
        case 13: // CBRN
            switch (op) { case 2: return "LION"; case 3: return "FINKA"; }
            break;
        case 14: // GIS
            switch (op) { case 1: return "MAESTRO"; case 2: return "ALIBI"; }
            break;
        case 15: // GSUTR
            switch (op) { case 1: return "MAVERICK"; case 2: return "CLASH"; }
            break;
        case 16: // GIGR
            switch (op) { case 1: return "NOMAD"; case 2: return "KAID"; }
            break;
        case 17: // SASR
            switch (op) { case 1: return "MOZZIE"; case 2: return "GRIDLOCK"; }
            break;
        case 18: // Jaeger Corps
            switch (op) { case 1: return "NOKK"; }
            break;
        case 19: // Secret Service
            switch (op) { case 1: return "WARDEN"; }
            break;
        case 20: // FES
            switch (op) { case 1: return "GOYO"; }
            break;
        case 21: // APCA
            switch (op) { case 1: return "AMARU"; }
            break;
        case 22: // Nighthaven
            switch (op) { case 1: return "KALI"; case 2: return "WAMAI"; case 3: return "ACE"; }
            break;
        case 23: // REU / Unaffected (Void Edge)
            switch (op) { case 1: return "IANA"; case 2: return "ORYX"; }
            break;
        case 24: // Void Edge / Steel Wave alternates
            switch (op) { case 1: return "ORYX"; case 2: return "IANA"; }
            break;
        case 25: // Inkaba Task Force (Steel Wave)
            switch (op) { case 1: return "MELUSI"; case 2: return "ACE"; }
            break;
        case 26: // ROS (Shadow Legacy)
            switch (op) { case 1: return "ZERO"; }
            break;
        default:
            break;
        }
        return "";
    }
}
