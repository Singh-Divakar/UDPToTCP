
#include <commctrl.h>
#include <windows.h>
#include <winsock2.h>


#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "comctl32.lib")

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
  // Initialise Winsock
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    MessageBoxA(nullptr, "WSAStartup failed.", "Fatal", MB_ICONERROR);
    return 1;
  }

  // Initialise Common Controls (visual styles)
  INITCOMMONCONTROLSEX icc{};
  icc.dwSize = sizeof(icc);
  icc.dwICC = ICC_STANDARD_CLASSES;
  InitCommonControlsEx(&icc);

  // Create & show main window
  AppWindow app(hInstance);
  if (!app.Create()) {
    MessageBoxA(nullptr, "Failed to create window.", "Fatal", MB_ICONERROR);
    WSACleanup();
    return 1;
  }
  app.Show(nCmdShow);

  // Message loop
  MSG msg{};
  while (GetMessageA(&msg, nullptr, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }

  WSACleanup();
  return static_cast<int>(msg.wParam);
}
