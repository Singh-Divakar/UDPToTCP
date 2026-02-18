#include "gui.h"
#include "network.h"

#include <string>
#include <cstdlib>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static std::string GetEditText(HWND edit) {
    int len = GetWindowTextLengthA(edit);
    if (len == 0) return {};
    std::string buf(len + 1, '\0');
    GetWindowTextA(edit, &buf[0], len + 1);
    buf.resize(len);
    return buf;
}

static HFONT CreateAppFont() {
    return CreateFontA(
        -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
}

// ---------------------------------------------------------------------------
// Construction / Destruction
// ---------------------------------------------------------------------------
AppWindow::AppWindow(HINSTANCE hInst)
    : m_hInst(hInst), m_bridge(new Bridge()) {}

AppWindow::~AppWindow() {
    delete m_bridge;
}

// ---------------------------------------------------------------------------
// Window creation
// ---------------------------------------------------------------------------
bool AppWindow::Create() {
    WNDCLASSEXA wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance      = m_hInst;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(30, 30, 46));
    wc.lpszClassName  = "UdpTcpBridgeWnd";
    wc.hIcon          = LoadIcon(nullptr, IDI_APPLICATION);

    if (!RegisterClassExA(&wc)) return false;

    m_hwnd = CreateWindowExA(
        0, "UdpTcpBridgeWnd", "UDP to TCP Bridge",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 680, 560,
        nullptr, nullptr, m_hInst, this);

    return m_hwnd != nullptr;
}

void AppWindow::Show(int nCmdShow) {
    ShowWindow(m_hwnd, nCmdShow);
    UpdateWindow(m_hwnd);
}

// ---------------------------------------------------------------------------
// WndProc – routes to instance
// ---------------------------------------------------------------------------
LRESULT CALLBACK AppWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppWindow* self = nullptr;

    if (msg == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTA*>(lParam);
        self = reinterpret_cast<AppWindow*>(cs->lpCreateParams);
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<AppWindow*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
    }

    if (self) return self->HandleMessage(msg, wParam, lParam);
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Message handler
// ---------------------------------------------------------------------------
LRESULT AppWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        OnCreate();
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_START: OnStart(); return 0;
        case ID_STOP:  OnStop();  return 0;
        case ID_CLEAR:
            SetWindowTextA(m_logEdit, "");
            return 0;
        }
        break;

    case WM_APPENDLOG: {
        // wParam = pointer to a heap-allocated std::string
        auto* str = reinterpret_cast<std::string*>(wParam);
        // Append to the log edit
        int len = GetWindowTextLengthA(m_logEdit);
        SendMessageA(m_logEdit, EM_SETSEL, len, len);
        SendMessageA(m_logEdit, EM_REPLACESEL, FALSE,
                     reinterpret_cast<LPARAM>(str->c_str()));
        delete str;
        return 0;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetTextColor(hdc, RGB(205, 214, 244));     // Catppuccin text
        SetBkColor(hdc, RGB(49, 50, 68));           // Catppuccin surface0
        static HBRUSH hBrush = CreateSolidBrush(RGB(49, 50, 68));
        return reinterpret_cast<LRESULT>(hBrush);
    }

    case WM_DESTROY:
        m_bridge->Stop();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(m_hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Helper: create a styled label
// ---------------------------------------------------------------------------
static HWND CreateLabel(HWND parent, const char* text, int x, int y, int w, int h,
                        HINSTANCE hInst, HFONT font) {
    HWND lbl = CreateWindowExA(
        0, "STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, w, h, parent, nullptr, hInst, nullptr);
    SendMessageA(lbl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return lbl;
}

// ---------------------------------------------------------------------------
// Helper: create a styled edit
// ---------------------------------------------------------------------------
static HWND CreateEdit(HWND parent, const char* defText, int x, int y, int w, int h,
                       int id, HINSTANCE hInst, HFONT font, DWORD extraStyle = 0) {
    HWND edit = CreateWindowExA(
        WS_EX_CLIENTEDGE, "EDIT", defText,
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | extraStyle,
        x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        hInst, nullptr);
    SendMessageA(edit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return edit;
}

// ---------------------------------------------------------------------------
// Helper: create a styled button
// ---------------------------------------------------------------------------
static HWND CreateBtn(HWND parent, const char* text, int x, int y, int w, int h,
                      int id, HINSTANCE hInst, HFONT font) {
    HWND btn = CreateWindowExA(
        0, "BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
        x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        hInst, nullptr);
    SendMessageA(btn, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return btn;
}

// ---------------------------------------------------------------------------
// OnCreate – build the GUI layout
// ---------------------------------------------------------------------------
void AppWindow::OnCreate() {
    HFONT font = CreateAppFont();

    // ---- Title ----------------------------------------------------------
    HFONT titleFont = CreateFontA(
        -20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

    HWND title = CreateWindowExA(
        0, "STATIC", "  UDP \xE2\x86\x92 TCP Bridge",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 680, 44, m_hwnd, nullptr, m_hInst, nullptr);
    SendMessageA(title, WM_SETFONT, reinterpret_cast<WPARAM>(titleFont), TRUE);

    int y = 60;
    int col1 = 20, col2 = 340;

    // ---- UDP Section ----------------------------------------------------
    CreateLabel(m_hwnd, "UDP Receive (Listen)", col1, y, 200, 20, m_hInst, font);
    y += 28;
    CreateLabel(m_hwnd, "IP Address:", col1, y + 3, 80, 20, m_hInst, font);
    m_udpIpEdit = CreateEdit(m_hwnd, "0.0.0.0", col1 + 85, y, 180, 26, ID_UDP_IP, m_hInst, font);
    y += 34;
    CreateLabel(m_hwnd, "Port:", col1, y + 3, 80, 20, m_hInst, font);
    m_udpPortEdit = CreateEdit(m_hwnd, "5000", col1 + 85, y, 100, 26, ID_UDP_PORT, m_hInst, font, ES_NUMBER);

    // ---- TCP Section ----------------------------------------------------
    y = 60;
    CreateLabel(m_hwnd, "TCP Send (Destination)", col2, y, 220, 20, m_hInst, font);
    y += 28;
    CreateLabel(m_hwnd, "IP Address:", col2, y + 3, 80, 20, m_hInst, font);
    m_tcpIpEdit = CreateEdit(m_hwnd, "127.0.0.1", col2 + 85, y, 180, 26, ID_TCP_IP, m_hInst, font);
    y += 34;
    CreateLabel(m_hwnd, "Port:", col2, y + 3, 80, 20, m_hInst, font);
    m_tcpPortEdit = CreateEdit(m_hwnd, "6000", col2 + 85, y, 100, 26, ID_TCP_PORT, m_hInst, font, ES_NUMBER);

    // ---- Buttons --------------------------------------------------------
    y = 170;
    m_startBtn = CreateBtn(m_hwnd, "  \xE2\x96\xB6  Start  ", col1, y, 130, 36, ID_START, m_hInst, font);
    m_stopBtn  = CreateBtn(m_hwnd, "  \xE2\x96\xA0  Stop   ", col1 + 145, y, 130, 36, ID_STOP, m_hInst, font);
    m_clearBtn = CreateBtn(m_hwnd, "  Clear Log  ", col1 + 300, y, 130, 36, ID_CLEAR, m_hInst, font);
    EnableWindow(m_stopBtn, FALSE);

    // ---- Log Area -------------------------------------------------------
    y = 220;
    CreateLabel(m_hwnd, "Activity Log:", col1, y, 200, 20, m_hInst, font);
    y += 24;

    HFONT monoFont = CreateFontA(
        -13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");

    m_logEdit = CreateWindowExA(
        WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        col1, y, 620, 260,
        m_hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LOG)),
        m_hInst, nullptr);
    SendMessageA(m_logEdit, WM_SETFONT, reinterpret_cast<WPARAM>(monoFont), TRUE);
}

// ---------------------------------------------------------------------------
// AppendLog
// ---------------------------------------------------------------------------
void AppWindow::AppendLog(const std::string& text) {
    // May be called from any thread – post a message to the GUI thread
    auto* copy = new std::string(text + "\r\n");
    PostMessageA(m_hwnd, WM_APPENDLOG, reinterpret_cast<WPARAM>(copy), 0);
}

// ---------------------------------------------------------------------------
// OnStart
// ---------------------------------------------------------------------------
void AppWindow::OnStart() {
    std::string udpIp   = GetEditText(m_udpIpEdit);
    std::string tcpIp   = GetEditText(m_tcpIpEdit);
    uint16_t    udpPort = static_cast<uint16_t>(std::atoi(GetEditText(m_udpPortEdit).c_str()));
    uint16_t    tcpPort = static_cast<uint16_t>(std::atoi(GetEditText(m_tcpPortEdit).c_str()));

    if (udpIp.empty() || tcpIp.empty() || udpPort == 0 || tcpPort == 0) {
        MessageBoxA(m_hwnd, "Please fill in all IP and port fields.", "Validation", MB_ICONWARNING);
        return;
    }

    m_bridge->SetUdpEndpoint(udpIp, udpPort);
    m_bridge->SetTcpEndpoint(tcpIp, tcpPort);
    m_bridge->SetLogCallback([this](const std::string& msg) {
        AppendLog(msg);
    });

    if (!m_bridge->Start()) {
        AppendLog("[Error] Failed to start the bridge.");
        return;
    }

    EnableWindow(m_startBtn, FALSE);
    EnableWindow(m_stopBtn, TRUE);
    EnableWindow(m_udpIpEdit, FALSE);
    EnableWindow(m_udpPortEdit, FALSE);
    EnableWindow(m_tcpIpEdit, FALSE);
    EnableWindow(m_tcpPortEdit, FALSE);

    AppendLog("[Bridge] Running...");
}

// ---------------------------------------------------------------------------
// OnStop
// ---------------------------------------------------------------------------
void AppWindow::OnStop() {
    m_bridge->Stop();

    EnableWindow(m_startBtn, TRUE);
    EnableWindow(m_stopBtn, FALSE);
    EnableWindow(m_udpIpEdit, TRUE);
    EnableWindow(m_udpPortEdit, TRUE);
    EnableWindow(m_tcpIpEdit, TRUE);
    EnableWindow(m_tcpPortEdit, TRUE);
}
