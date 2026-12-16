// Test harness: hosts the plugin like Total Commander's Lister and saves a screenshot BMP.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
typedef HWND (__stdcall *LoadW)(HWND, WCHAR*, int);
static HWND g_child;
static LRESULT CALLBACK P(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SIZE && g_child) MoveWindow(g_child, 0, 0, LOWORD(l), HIWORD(l), TRUE);
    if (m == WM_DESTROY) PostQuitMessage(0);
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { DestroyWindow(h); return 0; }
    return DefWindowProcW(h, m, w, l);
}
int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) { printf("LoadLibrary failed %lu\n", GetLastError()); return 3; }
    LoadW ll = (LoadW)GetProcAddress(dll, "ListLoadW");
    WNDCLASSW wc = {}; wc.lpfnWndProc = P; wc.hInstance = GetModuleHandle(0); wc.lpszClassName = L"H"; wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassW(&wc);
    HWND w = CreateWindowW(L"H", L"harness", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 900, 700, 0, 0, wc.hInstance, 0);
    RECT r; GetClientRect(w, &r);
    if (_wgetenv(L"HARNESS_TINY")) SetWindowPos(w, 0, 0, 0, 1, 700, SWP_NOMOVE | SWP_NOZORDER);   // like a panel not yet laid out
    g_child = ll(w, argv[2], 0);
    if (_wgetenv(L"HARNESS_TINY")) { SetWindowPos(w, 0, 0, 0, 900, 700, SWP_NOMOVE | SWP_NOZORDER); GetClientRect(w, &r); }
    printf("child=%p\n", g_child);
    if (!g_child) return 4;
    MoveWindow(g_child, 0, 0, r.right, r.bottom, TRUE);
    if (argc > 4) for (int i = 0; i < _wtoi(argv[4]); i++) PostMessageW(g_child, WM_KEYDOWN, VK_LEFT, 0);   // optional: rotate N steps
    if (argc > 6) { LPARAM lp = MAKELPARAM(_wtoi(argv[5]), _wtoi(argv[6])); PostMessageW(g_child, WM_LBUTTONDOWN, MK_LBUTTON, lp); PostMessageW(g_child, WM_LBUTTONUP, 0, lp); }   // optional: click at x y
    const wchar_t* shot = argc > 3 ? argv[3] : 0;
    DWORD t0 = GetTickCount(); bool done = false;
    MSG m;
    while (true) {
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) return 0; TranslateMessage(&m); DispatchMessageW(&m); }
        if (shot && !done && GetTickCount() - t0 > 1500) {
            done = true;
            POINT p = {0, 0}; ClientToScreen(w, &p); GetClientRect(w, &r);
            HDC sd = GetDC(0), md = CreateCompatibleDC(sd);
            HBITMAP bmp = CreateCompatibleBitmap(sd, r.right, r.bottom); SelectObject(md, bmp);
            BitBlt(md, 0, 0, r.right, r.bottom, sd, p.x, p.y, SRCCOPY);
            BITMAPINFOHEADER bi = {sizeof bi, r.right, r.bottom, 1, 24, BI_RGB};
            int stride = (r.right * 3 + 3) & ~3; BYTE* buf = new BYTE[stride * r.bottom];
            GetDIBits(md, bmp, 0, r.bottom, buf, (BITMAPINFO*)&bi, DIB_RGB_COLORS);
            BITMAPFILEHEADER fh = {0x4D42, (DWORD)(54 + stride * r.bottom), 0, 0, 54};
            FILE* f = _wfopen(shot, L"wb"); fwrite(&fh, 14, 1, f); fwrite(&bi, 40, 1, f); fwrite(buf, stride * r.bottom, 1, f); fclose(f);
            PostMessageW(w, WM_CLOSE, 0, 0);
        }
        Sleep(10);
    }
}
