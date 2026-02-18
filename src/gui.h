#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>

#include <string>

// Forward
class Bridge;

// Custom message to append log text from any thread
#define WM_APPENDLOG (WM_USER + 1)

// ---------------------------------------------------------------------------
// AppWindow – main application window
// ---------------------------------------------------------------------------
class AppWindow {
public:
    AppWindow(HINSTANCE hInst);
    ~AppWindow();

    bool Create();
    void Show(int nCmdShow);

    HWND GetHandle() const { return m_hwnd; }

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void OnCreate();
    void OnStart();
    void OnStop();
    void AppendLog(const std::string& text);

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd       = nullptr;

    // Controls
    HWND m_udpIpEdit   = nullptr;
    HWND m_udpPortEdit = nullptr;
    HWND m_tcpIpEdit   = nullptr;
    HWND m_tcpPortEdit = nullptr;
    HWND m_startBtn    = nullptr;
    HWND m_stopBtn     = nullptr;
    HWND m_clearBtn    = nullptr;
    HWND m_logEdit     = nullptr;

    // Bridge
    Bridge* m_bridge = nullptr;

    // Control IDs
    enum {
        ID_UDP_IP   = 101,
        ID_UDP_PORT = 102,
        ID_TCP_IP   = 103,
        ID_TCP_PORT = 104,
        ID_START    = 105,
        ID_STOP     = 106,
        ID_CLEAR    = 107,
        ID_LOG      = 108
    };
};
