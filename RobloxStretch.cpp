// Stretches the middle of the screen (Roblox) to fullscreen on the GPU.
// F6 = white dot on/off, F7 = show/hide sliders, F8 = quit. Does not touch Roblox's memory or files.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <cstring>

static int SW, SH, cropW, cropH;
static HWND panel, barW, barS, boxW, boxH, game, overlay;

static const char* HLSL = R"(
cbuffer C : register(b0) { float2 screen, crop; float2 mouse; float sat, dot_; };
Texture2D tex : register(t0); SamplerState smp : register(s0);
struct V { float4 p : SV_Position; float2 uv : TEXCOORD; };
V vs(uint i : SV_VertexID) { V o; o.uv = float2((i << 1) & 2, i & 2);
  o.p = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }
float4 ps(V v) : SV_Target {
  float2 px = (screen - crop) * 0.5 + v.uv * crop;
  float3 c = tex.Sample(smp, px / screen).rgb;
  float g = dot(c, float3(0.299, 0.587, 0.114));
  c = saturate(lerp(g.xxx, c, sat));
  float d = distance(px, mouse);
  if (dot_ > 0.5 && d < 4) c = d < 2.5 ? 1 : 0;
  return float4(c, 1); }
)";

struct Consts { float sw, sh, cw, ch, mx, my, sat, dot; };

static void fail(const wchar_t* why) { MessageBoxW(0, why, L"RobloxStretch", MB_ICONERROR); ExitProcess(1); }

static void fillBoxes() {
    SetDlgItemInt(panel, 1, cropW, FALSE); SetDlgItemInt(panel, 2, cropH, FALSE);
}
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_HSCROLL && (HWND)l == barW) {
        cropW = clampi(cropH * (int)SendMessageW(barW, TBM_GETPOS, 0, 0) / 100, 100, SW);
        fillBoxes();
    }
    if (m == WM_COMMAND && LOWORD(w) == 3) {
        cropW = clampi(GetDlgItemInt(h, 1, 0, FALSE), 100, SW);
        cropH = clampi(GetDlgItemInt(h, 2, 0, FALSE), 100, SH);
        fillBoxes();
    }
    if (m == WM_CLOSE && h == panel) { ShowWindow(h, SW_HIDE); return 0; }
    return DefWindowProcW(h, m, w, l);
}

static HWND child(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
    return CreateWindowW(cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, panel, (HMENU)(INT_PTR)id, 0, 0);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    SetProcessDPIAware();
    SW = GetSystemMetrics(SM_CXSCREEN); SH = GetSystemMetrics(SM_CYSCREEN);
    cropH = SH; cropW = SH * 4 / 3;
    game = FindWindowW(0, L"Roblox");
    if (!game) fail(L"Open Roblox first, then start this again.");
    InitCommonControls();

    WNDCLASSW wc = {}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"RS";
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.hCursor = LoadCursor(0, IDC_ARROW);
    RegisterClassW(&wc);
    overlay = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                              L"RS", L"", WS_POPUP, 0, 0, SW, SH, 0, 0, inst, 0);
    SetLayeredWindowAttributes(overlay, 0, 255, LWA_ALPHA);
    panel = CreateWindowExW(WS_EX_TOPMOST, L"RS", L"F6 dot, F7 hide, F8 quit", WS_CAPTION | WS_SYSMENU,
                            40, 40, 340, 250, 0, 0, inst, 0);
    child(L"STATIC", L"Width % (lower = more stretched)", 0, 10, 5, 300, 20, 0);
    barW = child(TRACKBAR_CLASSW, L"", 0, 10, 25, 300, 30, 0);
    child(L"STATIC", L"Saturation %", 0, 10, 65, 300, 20, 0);
    barS = child(TRACKBAR_CLASSW, L"", 0, 10, 85, 300, 30, 0);
    child(L"STATIC", L"Width / Height", 0, 10, 130, 300, 20, 0);
    boxW = child(L"EDIT", L"", WS_BORDER | ES_NUMBER, 10, 155, 80, 24, 1);
    boxH = child(L"EDIT", L"", WS_BORDER | ES_NUMBER, 100, 155, 80, 24, 2);
    child(L"BUTTON", L"Apply", BS_PUSHBUTTON, 200, 153, 80, 28, 3);
    SendMessageW(barW, TBM_SETRANGE, TRUE, MAKELPARAM(100, 175)); SendMessageW(barW, TBM_SETPOS, TRUE, 133);
    SendMessageW(barS, TBM_SETRANGE, TRUE, MAKELPARAM(0, 250)); SendMessageW(barS, TBM_SETPOS, TRUE, 100);
    fillBoxes();

    // Direct3D on the graphics card that drives the main screen
    IDXGIFactory1* fac; IDXGIAdapter1* ad = 0; IDXGIOutput* out = 0; IDXGIOutput1* out1;
    CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&fac);
    for (UINT i = 0; !out && fac->EnumAdapters1(i, &ad) == S_OK; i++)
        for (UINT j = 0; ad->EnumOutputs(j, &out) == S_OK; j++) {
            DXGI_OUTPUT_DESC d; out->GetDesc(&d);
            if (d.DesktopCoordinates.left == 0 && d.DesktopCoordinates.top == 0) break;
            out->Release(); out = 0;
        }
    if (!out) fail(L"Main screen not found.");

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferDesc.Width = SW; sd.BufferDesc.Height = SH; sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 1;
    sd.OutputWindow = overlay; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    ID3D11Device* dev; ID3D11DeviceContext* ctx; IDXGISwapChain* sc;
    if (FAILED(D3D11CreateDeviceAndSwapChain(ad, D3D_DRIVER_TYPE_UNKNOWN, 0, 0, 0, 0, D3D11_SDK_VERSION,
                                             &sd, &sc, &dev, 0, &ctx))) fail(L"Could not start Direct3D.");
    out->QueryInterface(__uuidof(IDXGIOutput1), (void**)&out1);
    IDXGIOutputDuplication* dup = 0;
    if (FAILED(out1->DuplicateOutput(dev, &dup))) fail(L"Screen capture failed. Close other capture apps and retry.");

    ID3D11Texture2D* back; ID3D11RenderTargetView* rtv;
    sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back);
    dev->CreateRenderTargetView(back, 0, &rtv);
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = SW; td.Height = SH; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* copy; ID3D11ShaderResourceView* srv;
    dev->CreateTexture2D(&td, 0, &copy); dev->CreateShaderResourceView(copy, 0, &srv);

    ID3DBlob *vsb, *psb;
    if (FAILED(D3DCompile(HLSL, strlen(HLSL), 0, 0, 0, "vs", "vs_4_0", 0, 0, &vsb, 0)) ||
        FAILED(D3DCompile(HLSL, strlen(HLSL), 0, 0, 0, "ps", "ps_4_0", 0, 0, &psb, 0))) fail(L"Shader error.");
    ID3D11VertexShader* vs; ID3D11PixelShader* ps; ID3D11Buffer* cb; ID3D11SamplerState* smp;
    dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), 0, &vs);
    dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), 0, &ps);
    D3D11_BUFFER_DESC bd = { sizeof(Consts), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0 };
    dev->CreateBuffer(&bd, 0, &cb);
    D3D11_SAMPLER_DESC sm = {}; sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sm.MaxLOD = 1000;
    dev->CreateSamplerState(&sm, &smp);

    // hide both windows from capture so the overlay does not capture itself
    if (!SetWindowDisplayAffinity(overlay, 0x11)) fail(L"Needs Windows 10 version 2004 or newer.");
    SetWindowDisplayAffinity(panel, 0x11);

    LONG oldStyle = GetWindowLongW(game, GWL_STYLE); RECT old; GetWindowRect(game, &old);
    ShowWindow(game, SW_RESTORE);
    SetWindowLongW(game, GWL_STYLE, oldStyle & ~(WS_CAPTION | WS_THICKFRAME));
    SetWindowPos(game, 0, 0, 0, SW, SH, SWP_FRAMECHANGED | SWP_NOZORDER);
    ShowWindow(overlay, SW_SHOWNOACTIVATE); ShowWindow(panel, SW_SHOW); SetForegroundWindow(panel);

    typedef BOOL (WINAPI *Init)(); typedef BOOL (WINAPI *Show)(BOOL);
    HMODULE mag = LoadLibraryW(L"magnification.dll");
    Init magInit = (Init)GetProcAddress(mag, "MagInitialize");
    Show magShow = (Show)GetProcAddress(mag, "MagShowSystemCursor");
    magInit();

    bool f7 = false, hidden = false, f6 = false, showDot = true; DWORD lastTop = 0; MSG msg;
    while (!(GetAsyncKeyState(VK_F8) & 0x8000) && IsWindow(game)) {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE))
            if (!IsDialogMessageW(panel, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        bool down = GetAsyncKeyState(VK_F7) & 0x8000;
        if (down && !f7) {
            bool show = !IsWindowVisible(panel);
            ShowWindow(panel, show ? SW_SHOW : SW_HIDE);
            SetForegroundWindow(show ? panel : game);
        }
        f7 = down;
        bool d6 = GetAsyncKeyState(VK_F6) & 0x8000;
        if (d6 && !f6) showDot = !showDot;
        f6 = d6;
        // only show the stretched copy while Roblox or the sliders are in use
        HWND fg = GetForegroundWindow();
        bool wanted = fg == game || fg == panel;
        if (wanted != (bool)IsWindowVisible(overlay))
            ShowWindow(overlay, wanted ? SW_SHOWNOACTIVATE : SW_HIDE);
        bool playing = !IsWindowVisible(panel) && GetForegroundWindow() == game;
        // hide the Windows pointer everywhere except on the slider panel
        POINT at; GetCursorPos(&at); RECT pr; GetWindowRect(panel, &pr);
        bool hide = wanted && !(IsWindowVisible(panel) && PtInRect(&pr, at));
        if (hide != hidden) { hidden = hide; magShow(!hide); }
        if (!playing) ClipCursor(0);
        if (playing) {
            RECT r = { (SW - cropW) / 2, (SH - cropH) / 2, (SW + cropW) / 2, (SH + cropH) / 2 };
            ClipCursor(&r);
        }
        if (GetTickCount() - lastTop > 1000) {
            lastTop = GetTickCount();
            UINT f = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, f);
            SetWindowPos(panel, HWND_TOPMOST, 0, 0, 0, 0, f);
        }

        DXGI_OUTDUPL_FRAME_INFO info; IDXGIResource* res = 0;
        HRESULT hr = dup ? dup->AcquireNextFrame(8, &info, &res) : DXGI_ERROR_ACCESS_LOST;
        if (hr == S_OK) {
            ID3D11Texture2D* frame;
            res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&frame);
            ctx->CopyResource(copy, frame);
            frame->Release(); res->Release(); dup->ReleaseFrame();
        } else if (hr == DXGI_ERROR_ACCESS_LOST) {
            if (dup) dup->Release();
            dup = 0; Sleep(100); out1->DuplicateOutput(dev, &dup);
        }

        POINT p; GetCursorPos(&p);
        Consts c = { (float)SW, (float)SH, (float)cropW, (float)cropH, (float)p.x, (float)p.y,
                     SendMessageW(barS, TBM_GETPOS, 0, 0) / 100.0f, hidden && showDot ? 1.0f : 0.0f };
        ctx->UpdateSubresource(cb, 0, 0, &c, 0, 0);
        D3D11_VIEWPORT vp = { 0, 0, (float)SW, (float)SH, 0, 1 };
        ctx->RSSetViewports(1, &vp); ctx->OMSetRenderTargets(1, &rtv, 0);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs, 0, 0); ctx->PSSetShader(ps, 0, 0);
        ctx->PSSetConstantBuffers(0, 1, &cb); ctx->PSSetShaderResources(0, 1, &srv); ctx->PSSetSamplers(0, 1, &smp);
        ctx->Draw(3, 0);
        sc->Present(1, 0);
    }

    magShow(TRUE); ClipCursor(0);
    if (IsWindow(game)) {
        SetWindowLongW(game, GWL_STYLE, oldStyle);
        SetWindowPos(game, 0, old.left, old.top, old.right - old.left, old.bottom - old.top,
                     SWP_FRAMECHANGED | SWP_NOZORDER);
    }
    return 0;
}
