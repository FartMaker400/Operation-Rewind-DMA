// R6Offline-DMA/Makcu.h
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <SetupAPI.h>
#include <devguid.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "setupapi.lib")

// MAKCU V3/V4 CH343 serial driver (VID_1A86&PID_55D3).
// - Probing follows MAKCU V4.122 API: 8N1, no flow control, DTR/RTS disabled,
//   probes 4000000 and 115200 separately with km.version() and requires a valid
//   "km.MAKCU" / "MAKCU" reply before accepting a baud rate.
// - Never sends km.lock_* commands so physical passthrough mouse stays responsive.
// - Enables km.echo(0) + km.buttons(1) after verified handshake and polls hardware
//   mouse button state non-blockingly via ClearCommError (cbInQue) so targeting
//   works on a 2-PC DMA setup even without DMA keyboard support.
class CMakcu
{
public:
    static constexpr uint8_t kBtnLeft   = 0x01;
    static constexpr uint8_t kBtnRight  = 0x02;
    static constexpr uint8_t kBtnMiddle = 0x04;
    static constexpr uint8_t kBtnSide1  = 0x08;
    static constexpr uint8_t kBtnSide2  = 0x10;

    ~CMakcu()
    {
        Disconnect();
    }

    bool Connect(const char* portOverride = nullptr, bool highBaud = true)
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        DisconnectLocked();

        std::string port;
        if (portOverride && portOverride[0] != '\0')
        {
            port = portOverride;
        }
        else
        {
            port = DetectMakcuPort();
        }

        if (port.empty())
        {
            m_status = "not found (plug ch343 usb)";
            std::printf("[MAKCU] %s\n", m_status.c_str());
            return false;
        }

        // Probe preferred baud first, then the alternate baud (MAKCU V4 = 4M, V3 = 115200)
        const DWORD bauds[2] = { highBaud ? 4000000u : 115200u, highBaud ? 115200u : 4000000u };

        for (int attempt = 0; attempt < 2; ++attempt)
        {
            DWORD baud = bauds[attempt];
            if (!OpenPortLocked(port, baud))
                continue;

            std::string resp = ProbeVersionLocked();
            std::string respUp = resp;
            std::transform(respUp.begin(), respUp.end(), respUp.begin(),
                [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

            if (respUp.find("MAKCU") != std::string::npos || respUp.find("KM.") != std::string::npos)
            {
                m_portName  = port;
                m_baud      = baud;
                m_connected = true;
                m_buttonMask.store(0);
                m_rxBuf.clear();

                // Suppress command echo and enable hardware button stream (V3 & V4 compatible)
                const char* initEcho = "km.echo(0)\r\n";
                const char* initBtns = "km.buttons(1)\r\n";
                WriteRawLocked(initEcho, static_cast<DWORD>(std::strlen(initEcho)));
                Sleep(15);
                WriteRawLocked(initBtns, static_cast<DWORD>(std::strlen(initBtns)));
                Sleep(25);
                PurgeComm(m_handle, PURGE_RXCLEAR);

                m_status = port + " @ " + (baud == 4000000u ? "4M" : std::to_string(baud)) + " (ok)";
                std::printf("[MAKCU] Connected -> %s\n", m_status.c_str());
                return true;
            }

            DisconnectLocked();
        }

        m_status = port + " (no km.MAKCU reply)";
        std::printf("[MAKCU] %s\n", m_status.c_str());
        return false;
    }

    void Disconnect()
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        DisconnectLocked();
    }

    bool IsConnected() const { return m_connected.load(); }

    uint8_t GetButtonMask() const { return m_buttonMask.load(); }

    bool IsMouseButtonDown(int vk) const
    {
        if (!m_connected.load()) return false;
        uint8_t mask = m_buttonMask.load();
        switch (vk)
        {
        case 0x01: return (mask & kBtnLeft)   != 0; // VK_LBUTTON
        case 0x02: return (mask & kBtnRight)  != 0; // VK_RBUTTON
        case 0x04: return (mask & kBtnMiddle) != 0; // VK_MBUTTON
        case 0x05: return (mask & kBtnSide1)  != 0; // VK_XBUTTON1
        case 0x06: return (mask & kBtnSide2)  != 0; // VK_XBUTTON2
        default:   return false;
        }
    }

    std::string GetButtonSummary() const
    {
        uint8_t m = m_buttonMask.load();
        if (m == 0) return "none";
        std::string s;
        auto add = [&](const char* name) {
            if (!s.empty()) s += "+";
            s += name;
        };
        if (m & kBtnLeft)   add("LMB");
        if (m & kBtnRight)  add("RMB");
        if (m & kBtnMiddle) add("MMB");
        if (m & kBtnSide1)  add("M4");
        if (m & kBtnSide2)  add("M5");
        return s.empty() ? "none" : s;
    }

    std::string GetStatus()
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        return m_status;
    }

    std::string GetPortName()
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        return m_portName;
    }

    // Non-blocking RX drain & hardware button parser (safe to call every 4ms)
    void PollButtons()
    {
        if (!m_connected.load()) return;

        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_handle == INVALID_HANDLE_VALUE) return;

        DWORD errs = 0;
        COMSTAT cs{};
        if (!ClearCommError(m_handle, &errs, &cs) || cs.cbInQue == 0)
            return;

        uint8_t tmp[256];
        DWORD toRead = (std::min)(cs.cbInQue, static_cast<DWORD>(sizeof(tmp)));
        DWORD got = 0;
        if (!ReadFile(m_handle, tmp, toRead, &got, nullptr) || got == 0)
            return;

        m_rxBuf.insert(m_rxBuf.end(), tmp, tmp + got);
        ParseRxBufferLocked();
    }

    bool Move(int dx, int dy)
    {
        if (!m_connected.load() || (dx == 0 && dy == 0)) return false;

        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_handle == INVALID_HANDLE_VALUE) return false;

        // MAKCU V4 accepts -32768..32767; cap per tick to keep hardware motion smooth
        dx = std::clamp(dx, -250, 250);
        dy = std::clamp(dy, -250, 250);

        char cmd[48];
        int len = std::snprintf(cmd, sizeof(cmd), "km.move(%d,%d)\r\n", dx, dy);
        if (len <= 0) return false;

        return WriteRawLocked(cmd, static_cast<DWORD>(len));
    }

    bool ClickLeft(bool down)
    {
        if (!m_connected.load()) return false;
        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_handle == INVALID_HANDLE_VALUE) return false;

        const char* cmd = down ? "km.left(1)\r\n" : "km.left(0)\r\n";
        return WriteRawLocked(cmd, static_cast<DWORD>(std::strlen(cmd)));
    }

    void TestMoveAsync()
    {
        if (!m_connected.load()) return;
        std::thread([this]() {
            Move(20, 0);
            Sleep(60);
            Move(-20, 0);
        }).detach();
    }

private:
    HANDLE               m_handle     = INVALID_HANDLE_VALUE;
    std::atomic<bool>    m_connected{ false };
    std::atomic<uint8_t> m_buttonMask{ 0 };
    DWORD                m_baud       = 4000000;
    std::string          m_portName;
    std::string          m_status     = "disconnected";
    std::vector<uint8_t> m_rxBuf;
    std::mutex           m_mtx;

    void DisconnectLocked()
    {
        if (m_handle != INVALID_HANDLE_VALUE)
        {
            if (m_connected.load())
            {
                const char* stopBtns = "km.buttons(0)\r\n";
                WriteRawLocked(stopBtns, static_cast<DWORD>(std::strlen(stopBtns)));
            }
            CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
        }
        m_connected.store(false);
        m_buttonMask.store(0);
        m_rxBuf.clear();
        m_status = "disconnected";
    }

    void ParseRxBufferLocked()
    {
        // Supports:
        //  1) V4 km.buttons(1)/(2): "km." + <1-byte mask 0x00..0x1F> + "\r\n"
        //  2) V3 / km.buttons(3): bare single byte 0x00..0x1F (excluding standalone CR/LF)
        // Consumes prompts (">>> ") and text responses cleanly.
        size_t i = 0;
        const size_t n = m_rxBuf.size();

        while (i < n)
        {
            uint8_t b = m_rxBuf[i];

            // V4 prefixed button packet: "km." + maskByte
            if (b == 'k' && i + 3 < n && m_rxBuf[i + 1] == 'm' && m_rxBuf[i + 2] == '.')
            {
                uint8_t m = m_rxBuf[i + 3];
                if (m <= 0x1F)
                {
                    m_buttonMask.store(m & 0x1F);
                    i += 4;
                    if (i < n && m_rxBuf[i] == '\r') ++i;
                    if (i < n && m_rxBuf[i] == '\n') ++i;
                    continue;
                }
                // Other "km...." text line (e.g. "km.pc(...)" or echo) -> skip to end of line
                size_t nl = i;
                while (nl < n && m_rxBuf[nl] != '\n') ++nl;
                if (nl == n) break; // wait for rest of line
                i = nl + 1;
                continue;
            }

            // Incomplete "km." prefix at tail -> keep for next read
            if ((b == 'k' && i + 3 >= n) || (b == 'k' && i + 1 < n && m_rxBuf[i + 1] == 'm' && i + 3 >= n))
                break;

            // Prompt ">>> " or CR/LF or spaces
            if (b == '>' || b == ' ' || b == '\r' || b == '\n')
            {
                ++i;
                continue;
            }

            // Bare V3 / mode-3 mask byte (0x00..0x1F, not CR/LF)
            if (b <= 0x1F)
            {
                m_buttonMask.store(b & 0x1F);
                ++i;
                continue;
            }

            // Any other printable ASCII token (e.g. "ERR") -> advance
            ++i;
        }

        if (i > 0)
            m_rxBuf.erase(m_rxBuf.begin(), m_rxBuf.begin() + static_cast<ptrdiff_t>(i));

        if (m_rxBuf.size() > 512)
            m_rxBuf.clear();
    }

    bool OpenPortLocked(const std::string& port, DWORD baud)
    {
        std::string devPath = "\\\\.\\" + port;
        HANDLE h = CreateFileA(
            devPath.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        );
        if (h == INVALID_HANDLE_VALUE)
            return false;

        SetupComm(h, 4096, 4096);

        DCB dcb{};
        dcb.DCBlength = sizeof(dcb);
        if (!GetCommState(h, &dcb))
        {
            CloseHandle(h);
            return false;
        }

        dcb.BaudRate        = baud;
        dcb.ByteSize        = 8;
        dcb.StopBits        = ONESTOPBIT;
        dcb.Parity          = NOPARITY;
        dcb.fBinary         = TRUE;
        dcb.fParity         = FALSE;
        dcb.fOutxCtsFlow    = FALSE;
        dcb.fOutxDsrFlow    = FALSE;
        dcb.fOutX           = FALSE;
        dcb.fInX            = FALSE;
        dcb.fDsrSensitivity = FALSE;
        // CRITICAL: keep DTR and RTS disabled so CH343 never resets the bridge
        dcb.fDtrControl     = DTR_CONTROL_DISABLE;
        dcb.fRtsControl     = RTS_CONTROL_DISABLE;

        if (!SetCommState(h, &dcb))
        {
            CloseHandle(h);
            return false;
        }

        COMMTIMEOUTS to{};
        to.ReadIntervalTimeout         = MAXDWORD;
        to.ReadTotalTimeoutMultiplier  = 0;
        to.ReadTotalTimeoutConstant    = 15;
        to.WriteTotalTimeoutMultiplier = 0;
        to.WriteTotalTimeoutConstant   = 15;
        SetCommTimeouts(h, &to);

        PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
        m_handle = h;
        return true;
    }

    bool WriteRawLocked(const char* data, DWORD len)
    {
        DWORD written = 0;
        BOOL ok = WriteFile(m_handle, data, len, &written, nullptr);
        return ok && written == len;
    }

    std::string ProbeVersionLocked()
    {
        const char* probe = "km.version()\r\n";
        if (!WriteRawLocked(probe, static_cast<DWORD>(std::strlen(probe))))
            return "";

        Sleep(50);
        char buf[256]{};
        DWORD rd = 0;
        if (ReadFile(m_handle, buf, sizeof(buf) - 1, &rd, nullptr) && rd > 0)
        {
            buf[rd] = '\0';
            return std::string(buf, rd);
        }
        return "";
    }

    static std::string DetectMakcuPort()
    {
        HDEVINFO devInfo = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
        if (devInfo == INVALID_HANDLE_VALUE)
            return "";

        std::string fallbackPort;
        SP_DEVINFO_DATA devData{};
        devData.cbSize = sizeof(devData);

        for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &devData); ++i)
        {
            char friendly[256]{};
            char hwid[512]{};
            SetupDiGetDeviceRegistryPropertyA(devInfo, &devData, SPDRP_FRIENDLYNAME, nullptr,
                reinterpret_cast<PBYTE>(friendly), sizeof(friendly), nullptr);
            SetupDiGetDeviceRegistryPropertyA(devInfo, &devData, SPDRP_HARDWAREID, nullptr,
                reinterpret_cast<PBYTE>(hwid), sizeof(hwid), nullptr);

            std::string fn(friendly);
            std::string hw(hwid);

            size_t lp = fn.rfind("(COM");
            if (lp == std::string::npos) continue;
            size_t rp = fn.find(')', lp);
            if (rp == std::string::npos) continue;
            std::string comName = fn.substr(lp + 1, rp - lp - 1);

            std::string hwUp = hw;
            std::transform(hwUp.begin(), hwUp.end(), hwUp.begin(),
                [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            std::string fnUp = fn;
            std::transform(fnUp.begin(), fnUp.end(), fnUp.begin(),
                [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

            if (hwUp.find("VID_1A86") != std::string::npos &&
                (hwUp.find("PID_55D3") != std::string::npos || hwUp.find("PID_7523") != std::string::npos))
            {
                SetupDiDestroyDeviceInfoList(devInfo);
                return comName;
            }

            if (fnUp.find("CH343") != std::string::npos || fnUp.find("MAKCU") != std::string::npos)
            {
                fallbackPort = comName;
            }
        }

        SetupDiDestroyDeviceInfoList(devInfo);
        return fallbackPort;
    }
};

inline CMakcu Makcu;
