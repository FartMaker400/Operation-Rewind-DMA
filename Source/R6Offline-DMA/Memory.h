// R6Offline-DMA/Memory.h
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <chrono>
#ifndef _NTDEF_
typedef LONG NTSTATUS;
#endif
#include <Memory/Memory.h>
#include "Defs.h"

class CDmaBackend
{
public:
    uint64_t base      = 0;
    uint64_t baseSize  = 0;
    DWORD    pid       = 0;
    bool     dmaReady  = false;
    bool     kbReady   = false;
    std::string procName = "disconnected";

    bool Initialize()
    {
        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        if (!mem.Init("RainbowSix.exe", false, false) && !mem.vHandle)
        {
            std::printf("[DMA] Failed to initialize FPGA / MemProcFS handle.\n");
            return false;
        }

        dmaReady = true;
        std::printf("[DMA] FPGA handle initialized.\n");

        if (mem.GetKeyboard())
        {
            kbReady = mem.GetKeyboard()->InitKeyboard();
            std::printf("[DMA] Target keyboard monitor: %s\n", kbReady ? "OK" : "unavailable (using host keys)");
        }

        AttachGame();
        return true;
    }

    bool AttachGame()
    {
        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        if (!mem.vHandle) return false;

        static const char* kNames[] = {
            "RainbowSix.exe",
            "RainbowSix_Vulkan.exe",
            "RainbowSix_DX11.exe",
            "RainbowSix_DX12.exe"
        };

        for (const char* name : kNames)
        {
            DWORD foundPid = mem.GetPidFromName(name);
            if (!foundPid) continue;

            mem.current_process.PID = foundPid;
            mem.current_process.process_name = name;
            mem.FixCr3();

            uint64_t modBase = static_cast<uint64_t>(mem.GetBaseDaddy(name));
            if (!modBase) continue;

            // Verify 64-bit PE header so we never attach to a 32-bit launcher
            IMAGE_DOS_HEADER dos{};
            DWORD rd = 0;
            if (VMMDLL_MemReadEx(mem.vHandle, foundPid, modBase, reinterpret_cast<PBYTE>(&dos), sizeof(dos), &rd, VMMDLL_FLAG_NOPAGING) &&
                rd == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew > 0 && dos.e_lfanew < 0x1000)
            {
                uint16_t machine = 0;
                if (VMMDLL_MemReadEx(mem.vHandle, foundPid, modBase + dos.e_lfanew + 4, reinterpret_cast<PBYTE>(&machine), sizeof(machine), &rd, VMMDLL_FLAG_NOPAGING) &&
                    rd == sizeof(machine) && machine != IMAGE_FILE_MACHINE_AMD64)
                {
                    continue;
                }
            }

            pid      = foundPid;
            base     = modBase;
            baseSize = mem.GetBaseSize(name);
            procName = name;
            mem.current_process.base_address = base;
            mem.current_process.base_size    = baseSize;

            std::printf("[DMA] Attached -> %s | PID: %lu | Base: 0x%llX | Size: 0x%llX\n",
                name, pid, base, baseSize);
            return true;
        }

        pid      = 0;
        base     = 0;
        baseSize = 0;
        procName = "waiting for RainbowSix.exe";
        return false;
    }

    bool CheckAlive()
    {
        if (!pid || !base || !mem.vHandle) return false;
        uint16_t mz = 0;
        if (!ReadRaw(base, &mz, sizeof(mz), false) || mz != IMAGE_DOS_SIGNATURE)
        {
            if (++m_failCount >= 30)
            {
                m_failCount = 0;
                pid  = 0;
                base = 0;
                procName = "re-attaching...";
                return false;
            }
            return false;
        }
        m_failCount = 0;
        return true;
    }

    bool ReadRaw(uint64_t address, void* buffer, size_t size, bool nocache = true)
    {
        if (!IsValidPtr(address) || !buffer || !size || !pid || !mem.vHandle)
            return false;

        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        DWORD rd = 0;
        ULONG64 flags = nocache ? (VMMDLL_FLAG_NOCACHE | VMMDLL_FLAG_NOPAGING) : VMMDLL_FLAG_NOPAGING;
        if (!VMMDLL_MemReadEx(mem.vHandle, pid, address, static_cast<PBYTE>(buffer), static_cast<DWORD>(size), &rd, flags))
            return false;
        return rd == size;
    }

    template<typename T>
    T Read(uint64_t address, bool nocache = true)
    {
        T buf{};
        ReadRaw(address, &buf, sizeof(T), nocache);
        return buf;
    }

    bool WriteRaw(uint64_t address, const void* buffer, size_t size)
    {
        if (!IsValidPtr(address) || !buffer || !size || !pid || !mem.vHandle)
            return false;

        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        return VMMDLL_MemWrite(mem.vHandle, pid, address,
            const_cast<PBYTE>(static_cast<const BYTE*>(buffer)), static_cast<DWORD>(size)) == TRUE;
    }

    template<typename T>
    bool Write(uint64_t address, const T& value)
    {
        return WriteRaw(address, &value, sizeof(T));
    }

    VMMDLL_SCATTER_HANDLE CreateScatter()
    {
        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        if (!pid || !mem.vHandle) return nullptr;
        return VMMDLL_Scatter_Initialize(mem.vHandle, pid, VMMDLL_FLAG_NOCACHE | VMMDLL_FLAG_NOPAGING);
    }

    void PrepareScatter(VMMDLL_SCATTER_HANDLE h, uint64_t addr, size_t sz)
    {
        if (!h || !IsValidPtr(addr) || !sz) return;
        VMMDLL_Scatter_Prepare(h, addr, static_cast<DWORD>(sz));
    }

    bool ExecuteScatter(VMMDLL_SCATTER_HANDLE h)
    {
        if (!h) return false;
        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        return VMMDLL_Scatter_ExecuteRead(h) == TRUE;
    }

    bool ReadScatterResult(VMMDLL_SCATTER_HANDLE h, uint64_t addr, void* buf, size_t sz)
    {
        if (!h || !IsValidPtr(addr) || !buf || !sz) return false;
        DWORD rd = 0;
        return VMMDLL_Scatter_Read(h, addr, static_cast<DWORD>(sz), static_cast<PBYTE>(buf), &rd) && rd == sz;
    }

    void CloseScatter(VMMDLL_SCATTER_HANDLE h)
    {
        if (!h) return;
        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        VMMDLL_Scatter_CloseHandle(h);
    }

    void UpdateTargetKeys()
    {
        if (!kbReady || !mem.GetKeyboard()) return;
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastKbUpdate).count() < 8)
            return;
        m_lastKbUpdate = now;
        std::lock_guard<std::recursive_mutex> lk(m_mtx);
        mem.GetKeyboard()->UpdateKeys();
    }

    bool IsKeyDown(int vk)
    {
        if (vk <= 0) return false;
        if ((GetAsyncKeyState(vk) & 0x8000) != 0)
            return true;
        if (kbReady && mem.GetKeyboard())
        {
            std::lock_guard<std::recursive_mutex> lk(m_mtx);
            return mem.GetKeyboard()->IsKeyDown(static_cast<uint32_t>(vk));
        }
        return false;
    }

private:
    std::recursive_mutex m_mtx;
    uint32_t m_failCount = 0;
    std::chrono::steady_clock::time_point m_lastKbUpdate{};
};

inline CDmaBackend DmaMem;
