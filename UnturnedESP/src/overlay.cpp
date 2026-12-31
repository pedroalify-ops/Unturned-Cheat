#include "overlay.hpp"
#include "menu_rdr.hpp"
#include "aim_assist.hpp"
#include "aim_targets.hpp"
#include "fov_draw.hpp"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <wrl/client.h>
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif
using Microsoft::WRL::ComPtr;

static const wchar_t* kOverlayClass = L"UnturnedEspOverlayWnd";
static std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {}; std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr); return s;
}
static std::wstring hr_str(const wchar_t* what, HRESULT hr) { wchar_t b[160]{}; swprintf_s(b, L"%s falhou (0x%08X)", what, (unsigned)hr); return b; }
static HWND find_game_window_impl(uint32_t pid) {
    struct Ctx { uint32_t pid; HWND unity=nullptr; HWND any=nullptr; } ctx{pid,nullptr,nullptr};
    EnumWindows([](HWND h, LPARAM lp)->BOOL{
        Ctx* c=(Ctx*)lp; DWORD owner=0; GetWindowThreadProcessId(h,&owner); if(owner!=c->pid) return TRUE; if(!IsWindowVisible(h)) return TRUE;
        wchar_t cls[96]{}; GetClassNameW(h,cls,95); if(_wcsicmp(cls,L"UnityWndClass")==0){ c->unity=h; return FALSE; }
        if(!c->any && GetWindow(h,GW_OWNER)==nullptr){ RECT rc{}; if(GetClientRect(h,&rc) && (rc.right-rc.left)>=320 && (rc.bottom-rc.top)>=240) c->any=h; }
        return TRUE;
    }, (LPARAM)&ctx);
    return ctx.unity ? ctx.unity : ctx.any;
}
static void force_foreground(HWND h){ if(!h||!IsWindow(h)) return; if(IsIconic(h)) ShowWindow(h,SW_RESTORE);
    HWND fg=GetForegroundWindow(); DWORD fgTid=fg?GetWindowThreadProcessId(fg,nullptr):0; DWORD myTid=GetCurrentThreadId(); bool attach=fgTid && fgTid!=myTid;
    if(attach) AttachThreadInput(myTid,fgTid,TRUE); BringWindowToTop(h); SetForegroundWindow(h); if(!attach||fgTid==myTid) SetFocus(h); if(attach) AttachThreadInput(myTid,fgTid,FALSE);
}
static std::wstring find_font_path() {
    wchar_t windir[MAX_PATH]{}; if(!GetWindowsDirectoryW(windir,MAX_PATH)) return {};
    const wchar_t* names[] = {L"segoeui.ttf",L"segoeuib.ttf",L"tahomabd.ttf",L"arial.ttf"};
    for(auto* n:names){ std::wstring p=std::wstring(windir)+L"\\Fonts\\"+n; if(GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES) return p; }
    return {};
}
static ImU32 col(const Rgba& c){ return IM_COL32((int)(c.r*255),(int)(c.g*255),(int)(c.b*255),(int)(c.a*255)); }

struct Overlay::Impl {
    HINSTANCE hinst=nullptr; HWND hwnd=nullptr; HWND gameHwnd=nullptr; uint32_t gamePid=0;
    bool visible=false, menuOpen=false, interactive=false, ready=false;
    std::wstring iniPath, err, status; uint64_t lastFrame=0; int tab=0;
    RECT menuRect{0,0,0,0};
    bool menuHover=false;
    OverlayMenu menu;
    aim_assist::Controller aim;
    std::string lastAimState="Sem teste";
    ComPtr<ID3D11Device> device; ComPtr<ID3D11DeviceContext> ctx; ComPtr<IDXGISwapChain1> swap; ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<IDCompositionDevice> dcomp; ComPtr<IDCompositionTarget> target; ComPtr<IDCompositionVisual> visual; UINT swW=0,swH=0;
    bool imguiWin32=false,imguiDx11=false;

    static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    bool create_device(); bool create_swapchain(int w,int h); bool make_rtv(); bool ensure_size(int w,int h);
    bool init_imgui(const Config& cfg); void set_interactive(bool on); void close_menu();
};

LRESULT CALLBACK Overlay::Impl::wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<Overlay::Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if(self && self->menuOpen) self->menu.input.OnMessage(hwnd,msg,wp,lp);
    if (msg == WM_NCHITTEST) return self && self->menuOpen ? HTCLIENT : HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return self && self->menuOpen ? MA_ACTIVATE : MA_NOACTIVATE;
    
    
    if (msg == WM_SETCURSOR && self && self->menuOpen) {SetCursor(LoadCursorW(nullptr,IDC_ARROW));return TRUE;}
    switch(msg){ case WM_NCCREATE:{ auto* cs=(CREATESTRUCTW*)lp; SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)cs->lpCreateParams); return DefWindowProcW(hwnd,msg,wp,lp);} 
    case WM_CHAR: case WM_SYSCHAR: return 0;
    case WM_ERASEBKGND: return 1; case WM_PAINT:{PAINTSTRUCT ps{}; BeginPaint(hwnd,&ps); EndPaint(hwnd,&ps); return 0;} case WM_DESTROY: return 0; default: break; }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
bool Overlay::Impl::create_device(){
    D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_0};
    HRESULT hr=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,levels,2,D3D11_SDK_VERSION,device.GetAddressOf(),nullptr,ctx.GetAddressOf());
    if(FAILED(hr)) hr=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,levels,2,D3D11_SDK_VERSION,device.GetAddressOf(),nullptr,ctx.GetAddressOf());
    if(FAILED(hr)){ err=hr_str(L"D3D11CreateDevice",hr); return false; }
    ComPtr<IDXGIDevice> dxgiDev; hr=device.As(&dxgiDev); if(FAILED(hr)){ err=hr_str(L"IDXGIDevice",hr); return false; }
    hr=DCompositionCreateDevice(dxgiDev.Get(),__uuidof(IDCompositionDevice),(void**)dcomp.GetAddressOf()); if(FAILED(hr)){ err=hr_str(L"DCompositionCreateDevice",hr); return false; }
    hr=dcomp->CreateTargetForHwnd(hwnd,TRUE,target.GetAddressOf()); if(FAILED(hr)){ err=hr_str(L"CreateTargetForHwnd",hr); return false; }
    return true;
}
bool Overlay::Impl::make_rtv(){ rtv.Reset(); ComPtr<ID3D11Texture2D> back; HRESULT hr=swap->GetBuffer(0,IID_PPV_ARGS(back.GetAddressOf())); if(FAILED(hr)){err=hr_str(L"GetBuffer",hr); return false;} hr=device->CreateRenderTargetView(back.Get(),nullptr,rtv.GetAddressOf()); if(FAILED(hr)){err=hr_str(L"CreateRTV",hr); return false;} return true; }
bool Overlay::Impl::create_swapchain(int w,int h){
    ComPtr<IDXGIDevice> dxgiDev; device.As(&dxgiDev); ComPtr<IDXGIAdapter> adapter; dxgiDev->GetAdapter(adapter.GetAddressOf()); ComPtr<IDXGIFactory2> factory; adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
    DXGI_SWAP_CHAIN_DESC1 d{}; d.Width=w; d.Height=h; d.Format=DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count=1; d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount=2; d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; d.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED; d.Scaling=DXGI_SCALING_STRETCH;
    HRESULT hr=factory->CreateSwapChainForComposition(dxgiDev.Get(),&d,nullptr,swap.GetAddressOf()); if(FAILED(hr)){ err=hr_str(L"CreateSwapChainForComposition",hr); return false; }
    if(!make_rtv()) return false; hr=dcomp->CreateVisual(visual.GetAddressOf()); if(FAILED(hr)){err=hr_str(L"CreateVisual",hr); return false;}
    visual->SetContent(swap.Get()); target->SetRoot(visual.Get()); dcomp->Commit(); swW=w; swH=h; return true;
}
bool Overlay::Impl::ensure_size(int w,int h){ if(w<1||h<1) return false; if(!swap) return create_swapchain(w,h); if((int)swW==w && (int)swH==h) return true; rtv.Reset(); ID3D11RenderTargetView* nullRtv=nullptr; ctx->OMSetRenderTargets(1,&nullRtv,nullptr); HRESULT hr=swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0); if(FAILED(hr)){err=hr_str(L"ResizeBuffers",hr); return false;} swW=w; swH=h; return make_rtv(); }

static void apply_style() {
    ImGuiStyle& st=ImGui::GetStyle();
    st.WindowRounding=14; st.ChildRounding=10; st.FrameRounding=6;
    st.PopupRounding=8; st.ScrollbarRounding=8; st.GrabRounding=6;
    st.WindowBorderSize=1; st.ChildBorderSize=0; st.FrameBorderSize=0;
    st.WindowPadding=ImVec2(22,20); st.FramePadding=ImVec2(12,8);
    st.ItemSpacing=ImVec2(12,10); st.ScrollbarSize=6; st.GrabMinSize=12;
    auto* c=st.Colors;
    c[ImGuiCol_WindowBg]=ImVec4(.055f,.065f,.085f,.99f);
    c[ImGuiCol_ChildBg]=ImVec4(.078f,.090f,.115f,1);
    c[ImGuiCol_PopupBg]=ImVec4(.085f,.10f,.13f,1);
    c[ImGuiCol_Border]=ImVec4(.17f,.19f,.24f,1);
    c[ImGuiCol_Text]=ImVec4(.90f,.93f,.98f,1);
    c[ImGuiCol_TextDisabled]=ImVec4(.45f,.51f,.61f,1);
    c[ImGuiCol_FrameBg]=ImVec4(.12f,.14f,.18f,1);
    c[ImGuiCol_FrameBgHovered]=ImVec4(.16f,.19f,.25f,1);
    c[ImGuiCol_FrameBgActive]=ImVec4(.18f,.22f,.29f,1);
    c[ImGuiCol_Button]=ImVec4(.11f,.13f,.17f,1);
    c[ImGuiCol_ButtonHovered]=ImVec4(.17f,.21f,.28f,1);
    c[ImGuiCol_ButtonActive]=ImVec4(.23f,.30f,.40f,1);
    c[ImGuiCol_CheckMark]=c[ImGuiCol_SliderGrab]=ImVec4(.44f,.68f,1,1);
    c[ImGuiCol_SliderGrabActive]=ImVec4(.67f,.81f,1,1);
    c[ImGuiCol_Separator]=ImVec4(.15f,.18f,.23f,1);
    c[ImGuiCol_ScrollbarBg]=ImVec4(0,0,0,0);
    c[ImGuiCol_ScrollbarGrab]=ImVec4(.22f,.27f,.35f,1);
    c[ImGuiCol_Header]=c[ImGuiCol_Button];
    c[ImGuiCol_HeaderHovered]=c[ImGuiCol_ButtonHovered];
    c[ImGuiCol_HeaderActive]=c[ImGuiCol_ButtonActive];
}

static void Help(const char* text) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        ImGui::BeginTooltip(); ImGui::PushTextWrapPos(300.0f);
        ImGui::TextUnformatted(text); ImGui::PopTextWrapPos(); ImGui::EndTooltip();
    }
}
static void Section(const char* title, const char* subtitle) {
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.40f,0.87f,0.76f,1),"%s",title);
    ImGui::TextWrapped("%s",subtitle); ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
}
static bool Toggle(const char* label, bool* v) {
    ImGui::PushID(label);
    ImVec2 p=ImGui::GetCursorScreenPos(); const float width=ImGui::GetContentRegionAvail().x;
    const float height=30.0f, switchW=34.0f, switchH=18.0f;
    ImGui::InvisibleButton("##toggle",ImVec2(width,height));
    bool clicked=ImGui::IsItemClicked(); if(clicked) *v=!*v;
    ImDrawList* dl=ImGui::GetWindowDrawList();
    if(ImGui::IsItemHovered()) dl->AddRectFilled(p,ImVec2(p.x+width,p.y+height),IM_COL32(255,255,255,9),5);
    dl->AddText(ImVec2(p.x+6,p.y+(height-ImGui::GetFontSize())/2),IM_COL32(224,231,239,255),label);
    const float x=p.x+width-switchW-6, y=p.y+(height-switchH)/2;
    dl->AddRectFilled(ImVec2(x,y),ImVec2(x+switchW,y+switchH),*v?IM_COL32(83,146,234,255):IM_COL32(61,68,80,255),9);
    dl->AddCircleFilled(ImVec2(x+(*v?switchW-9:9),y+9),6,IM_COL32(245,249,252,255));
    ImGui::PopID(); return clicked;
}
static bool AccentSliderFloat(const char* label, float* v, float minv, float maxv, const char* fmt="%.0f") {
    ImGui::PushID(label);
    const ImVec2 pos=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x;
    char value[64]{}; snprintf(value,sizeof(value),fmt,*v);
    ImGui::TextUnformatted(label); ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,ImGui::GetContentRegionAvail().x-ImGui::CalcTextSize(value).x));
    ImGui::TextDisabled("%s",value);
    
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(0,3));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab,ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive,ImVec4(0,0,0,0));
    ImGui::SetNextItemWidth(-1);
    bool changed=ImGui::SliderFloat("##value",v,minv,maxv,"",ImGuiSliderFlags_NoInput);
    ImVec2 a=ImGui::GetItemRectMin(), b=ImGui::GetItemRectMax();
    const float y=(a.y+b.y)*.5f, x=a.x+6+std::clamp((*v-minv)/(maxv-minv),0.f,1.f)*std::max(0.f,width-12);
    auto* dl=ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(a.x+6,y-2),ImVec2(b.x-6,y+2),IM_COL32(40,48,62,255),2);
    dl->AddRectFilled(ImVec2(a.x+6,y-2),ImVec2(x,y+2),IM_COL32(98,164,255,255),2);
    dl->AddCircleFilled(ImVec2(x,y),ImGui::IsItemActive()?7.f:5.f,IM_COL32(206,226,255,255));
    ImGui::PopStyleColor(5); ImGui::PopStyleVar(); ImGui::PopID(); return changed;
}
static bool AccentColor(const char* label, Rgba& c) {
    ImGui::PushID(label); float v[]{c.r,c.g,c.b,c.a};
    ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(label);
    ImGui::SameLine(std::max(100.f,ImGui::GetWindowContentRegionMax().x-54));
    bool changed=ImGui::ColorEdit4("##color",v,ImGuiColorEditFlags_NoInputs|ImGuiColorEditFlags_NoLabel|ImGuiColorEditFlags_AlphaBar);
    if(changed) c={v[0],v[1],v[2],v[3]}; ImGui::PopID(); return changed;
}
static bool NavButton(const char* label, bool selected, float width) {
    ImGui::PushStyleColor(ImGuiCol_Button,selected?ImVec4(.17f,.25f,.37f,1):ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_Text,selected?ImVec4(.72f,.84f,1,1):ImVec4(.51f,.58f,.69f,1));
    bool pressed=ImGui::Button(label,ImVec2(width,36)); ImGui::PopStyleColor(2); return pressed;
}
static void BeginGroup(const char* title) {
    ImGui::PushID(title); ImGui::Spacing();
    ImGui::TextColored(ImVec4(.52f,.68f,.89f,1),"%s",title);
    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
}
static void EndGroup() { ImGui::Spacing(); ImGui::PopID(); }

bool Overlay::Impl::init_imgui(const Config& cfg) {
    IMGUI_CHECKVERSION(); ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename=nullptr; io.LogFilename=nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    apply_style();
    float px = (float)std::clamp(cfg.font_size + 1, 13, 30);
    std::wstring fpath = find_font_path();
    if (!fpath.empty()) { std::string u8=to_utf8(fpath); ImFontConfig fontConfig; fontConfig.OversampleH=3; fontConfig.OversampleV=3; fontConfig.PixelSnapH=true; io.Fonts->AddFontFromFileTTF(u8.c_str(), px, &fontConfig, io.Fonts->GetGlyphRangesCyrillic()); }
    if (io.Fonts->Fonts.empty()) io.Fonts->AddFontDefault();
    if (!ImGui_ImplWin32_Init(hwnd)) { err=L"ImGui_ImplWin32_Init falhou"; return false; } imguiWin32=true;
    if (!ImGui_ImplDX11_Init(device.Get(), ctx.Get())) { err=L"ImGui_ImplDX11_Init falhou"; return false; } imguiDx11=true;
    if(!menu.initialize(device.Get(),ctx.Get())) {err=L"Falha ao iniciar interface RDR"; return false;}
    return true;
}
void Overlay::Impl::set_interactive(bool on) {
    if(!hwnd || interactive==on) return;
    interactive=on;

    LONG_PTR ex=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
    if(on) ex &= ~LONG_PTR(WS_EX_NOACTIVATE|WS_EX_TRANSPARENT);
    else ex |= LONG_PTR(WS_EX_NOACTIVATE|WS_EX_TRANSPARENT);
    SetWindowLongPtrW(hwnd,GWL_EXSTYLE,ex);
    SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    if(on) force_foreground(hwnd);
    else SetCursor(nullptr);
}

void Overlay::Impl::close_menu() {
    const bool returnFocus=GetForegroundWindow()==hwnd;
    menuOpen=false; menuHover=false; menuRect=RECT{0,0,0,0};
    menu.input.ReleaseAll();
    if (GetCapture()==hwnd) ReleaseCapture();
    if (ImGui::GetCurrentContext()) {
        ImGuiIO& io=ImGui::GetIO();
        io.MouseDrawCursor=false;
        io.ClearInputMouse();
        io.WantCaptureMouse=false;
        io.WantCaptureKeyboard=false;
    }
    set_interactive(false);
    if (returnFocus) force_foreground(gameHwnd);
    SetCursor(nullptr);
}

Overlay::Overlay()=default; Overlay::~Overlay(){ destroy(); }
const std::wstring& Overlay::error() const { static std::wstring e; return impl_?impl_->err:e; }
bool Overlay::menu_open() const { return impl_ && impl_->menuOpen; }
bool Overlay::captures_keyboard() const { return impl_ && impl_->menuOpen && impl_->menu.ui.WantsKeyboard(); }
void Overlay::set_status(const std::wstring& s){ if(impl_) impl_->status=s; }

bool Overlay::create(HINSTANCE hInst,const Config& cfg,const std::wstring& iniPath){ if(impl_) destroy(); impl_=new Impl(); Impl& o=*impl_; o.hinst=hInst; o.iniPath=iniPath;
    WNDCLASSEXW wc{}; wc.cbSize=sizeof(wc); wc.lpfnWndProc=&Impl::wndproc; wc.hInstance=hInst; wc.lpszClassName=kOverlayClass; wc.hCursor=nullptr;
    if(!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){ o.err=L"RegisterClassExW falhou"; return false; }
    const DWORD exStyle=WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_NOREDIRECTIONBITMAP;
    o.hwnd=CreateWindowExW(exStyle,kOverlayClass,L"",WS_POPUP,0,0,64,64,nullptr,nullptr,hInst,&o); if(!o.hwnd){ o.err=hr_str(L"CreateWindowExW",HRESULT_FROM_WIN32(GetLastError())); return false; }
    if(!SetLayeredWindowAttributes(o.hwnd,0,255,LWA_ALPHA)) {o.err=hr_str(L"SetLayeredWindowAttributes",HRESULT_FROM_WIN32(GetLastError()));return false;}
    if(!o.create_device()) return false; if(!o.init_imgui(cfg)) return false; o.ready=true; return true;
}
void Overlay::destroy(){ if(!impl_) return; Impl& o=*impl_; o.close_menu(); o.menu.spotify.Stop(); if(ImGui::GetCurrentContext()!=nullptr){ if(o.imguiDx11){ImGui_ImplDX11_Shutdown(); o.imguiDx11=false;} if(o.imguiWin32){ImGui_ImplWin32_Shutdown(); o.imguiWin32=false;} ImGui::DestroyContext(); }
    o.rtv.Reset(); o.swap.Reset(); o.visual.Reset(); o.target.Reset(); o.dcomp.Reset(); o.ctx.Reset(); o.device.Reset(); if(o.hwnd){DestroyWindow(o.hwnd); o.hwnd=nullptr;} if(o.hinst) UnregisterClassW(kOverlayClass,o.hinst); delete impl_; impl_=nullptr; }
void Overlay::hide(){ if(!impl_||!impl_->hwnd) return; Impl& o=*impl_; if(o.menuOpen) return; if(o.visible){ ShowWindow(o.hwnd,SW_HIDE); o.visible=false; } }
void Overlay::toggle_menu(uint32_t gamePid){ if(!impl_||!impl_->hwnd) return; Impl& o=*impl_; if(!o.menuOpen){ if(!o.gameHwnd||!IsWindow(o.gameHwnd)||o.gamePid!=gamePid){ o.gamePid=gamePid; o.gameHwnd=find_game_window_impl(gamePid);} if(!o.gameHwnd||IsIconic(o.gameHwnd)) return; o.menuOpen=true; o.menuRect=RECT{40,40,600,560};
        o.set_interactive(true);
        ShowWindow(o.hwnd,SW_SHOWNOACTIVATE); SetWindowPos(o.hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW); force_foreground(o.hwnd); }
    else { o.close_menu(); } o.lastFrame=0; }

static void draw_text_outlined(ImDrawList* dl, ImFont* font, float size, float x, float y, ImU32 colr, const std::string& s, bool center) {
    if (!font || s.empty()) return;
    size=std::round(size);
    const ImVec2 textSize=font->CalcTextSizeA(size,FLT_MAX,0.0f,s.c_str());
    if(center) x-=textSize.x*0.5f;
    const ImVec2 screen=ImGui::GetIO().DisplaySize;
    x=std::clamp(x,3.0f,std::max(3.0f,screen.x-textSize.x-3));
    y=std::clamp(y,3.0f,std::max(3.0f,screen.y-textSize.y-3));
    const ImU32 sh=IM_COL32(0,0,0,((colr>>24)&255)*3/5);
    dl->AddText(font,size,ImVec2(x+1,y+1),sh,s.c_str());
    dl->AddText(font,size,ImVec2(x,y),colr,s.c_str());
}
static void draw_box(ImDrawList* dl, float l,float t,float r,float b, ImU32 c, float thick) {
    const float length=std::min(r-l,b-t)*0.25f;
    const ImVec2 starts[]{ {l+length,t},{r-length,t},{l+length,b},{r-length,b} };
    const ImVec2 corners[]{ {l,t},{r,t},{l,b},{r,b} };
    const ImVec2 ends[]{ {l,t+length},{r,t+length},{l,b-length},{r,b-length} };
    dl->AddRect(ImVec2(l,t),ImVec2(r,b),IM_COL32(0,0,0,150),0,0,thick+1);
    for(int i=0;i<4;++i) {
        dl->AddLine(starts[i],corners[i],IM_COL32(0,0,0,220),thick+2);
        dl->AddLine(corners[i],ends[i],IM_COL32(0,0,0,220),thick+2);
        dl->AddLine(starts[i],corners[i],c,thick);
        dl->AddLine(corners[i],ends[i],c,thick);
    }
}
static void draw_health_bar(ImDrawList* dl, float l, float t, float b, int health) {
    health = std::clamp(health,0,100); float x0=l-6.0f, x1=l-2.0f; float bh=b-t; float y1=t + bh * (1.0f - health/100.0f);
    dl->AddRectFilled(ImVec2(x0-1,t-1),ImVec2(x1+1,b+1),IM_COL32(10,10,10,220));
    int rr = health>50 ? 90 : 240; int gg = health>50 ? 210 : 70+health*2;
    dl->AddRectFilled(ImVec2(x0,y1),ImVec2(x1,b),IM_COL32(171,110,255,255));
}
static void draw_item_tag(ImDrawList* dl, ImFont* font, float size, float x, float y, ImU32 c, const std::string& s) {
    if (s.empty() || !font) return;
    std::string label=s;
    const float maxWidth=190.f;
    bool shortened=false;
    while(!label.empty() && font->CalcTextSizeA(size,FLT_MAX,0,label.c_str()).x>maxWidth) {
        size_t last=label.size()-1;
        while(last>0 && (static_cast<unsigned char>(label[last])&0xC0)==0x80) --last;
        label.resize(last); shortened=true;
    }
    if(shortened) label+="…";
    draw_text_outlined(dl,font,size,x,y,c,label,true);
}

void Overlay::frame(Game& game, Config& cfg, uint32_t gamePid, bool espOn) {
    if (!impl_ || !impl_->ready) return;
    Impl& o = *impl_;
    const uint64_t now = GetTickCount64();
    if (now - o.lastFrame < 15) return;
    o.menu.frameDt=std::clamp(float(now-o.lastFrame)*.001f,.001f,.25f);
    o.lastFrame = now;

    if (!o.gameHwnd || !IsWindow(o.gameHwnd) || o.gamePid != gamePid) { o.gamePid = gamePid; o.gameHwnd = find_game_window_impl(gamePid); }
    if (!o.gameHwnd || IsIconic(o.gameHwnd)) { hide(); return; }
    if (!o.menuOpen) {
        if (cfg.hide_unfocused && GetForegroundWindow() != o.gameHwnd) { hide(); return; }
        if (!espOn && !cfg.show_debug) { hide(); return; }
    }

    RECT rc{}; if (!GetClientRect(o.gameHwnd, &rc)) { hide(); return; }
    const int w = rc.right - rc.left; const int h = rc.bottom - rc.top; if (w < 64 || h < 64) { hide(); return; }
    POINT pt{0,0}; ClientToScreen(o.gameHwnd, &pt);
    RECT cur{}; GetWindowRect(o.hwnd, &cur);
    if (!o.visible || cur.left!=pt.x || cur.top!=pt.y || (cur.right-cur.left)!=w || (cur.bottom-cur.top)!=h) {
        SetWindowPos(o.hwnd, HWND_TOPMOST, pt.x, pt.y, w, h, SWP_NOACTIVATE|SWP_SHOWWINDOW); o.visible = true;
    }
    if (!o.menuOpen) o.set_interactive(false);
    if (!o.ensure_size(w,h)) { hide(); return; }

    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame();
    ImGuiIO& io=ImGui::GetIO();
    POINT cursor{}; GetCursorPos(&cursor);
    const bool gameFocused=GetForegroundWindow()==o.gameHwnd || (o.menuOpen && GetForegroundWindow()==o.hwnd);
    const bool overMenu=o.menuOpen && gameFocused &&
        cursor.x-pt.x>=o.menuRect.left && cursor.x-pt.x<=o.menuRect.right &&
        cursor.y-pt.y>=o.menuRect.top && cursor.y-pt.y<=o.menuRect.bottom;
    o.menuHover=overMenu;
    io.AddMousePosEvent(overMenu ? float(cursor.x-pt.x) : -FLT_MAX,
                        overMenu ? float(cursor.y-pt.y) : -FLT_MAX);
    io.AddMouseButtonEvent(0,overMenu && (GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0);
    io.MouseDrawCursor=false;
    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont(); const float fsz = ImGui::GetFontSize();

    const bool aimHeld=cfg.aim_key>0 && cfg.aim_key<256 && (GetAsyncKeyState(cfg.aim_key)&0x8000)!=0;
    const bool aimActive=cfg.aim_enabled && aimHeld && !o.menuOpen && GetForegroundWindow()==o.gameHwnd;
    game.update_camera(cfg.fov_override);
    std::vector<PlayerInfo> players;std::vector<ZombieInfo> zombies;
    std::vector<VehicleInfo> vehicles;std::vector<LootInfo> loots;
    if(espOn || aimActive) {
        if(cfg.show_players || aimActive) game.collect_players(players,cfg.show_skeleton && cfg.show_players,
            aimActive?std::max(cfg.max_player_distance,cfg.aim_distance):cfg.max_player_distance,aimActive);
        if(cfg.show_zombies) game.collect_zombies(zombies);
        if(cfg.show_vehicles) game.collect_vehicles(vehicles);
        if(cfg.show_loot) game.collect_loot(loots);
    }
    
    const bool haveCam=game.update_camera(cfg.fov_override);const Camera cam=game.cam;
    auto candidates=aimActive && haveCam ? aim_assist::player_candidates(players,cfg) : std::vector<aim_assist::Candidate>{};
    const bool localAlive=haveCam && game.local_player_alive();
    const bool allowAim=aimActive && haveCam && localAlive;
    const auto motion=o.aim.step(cam,candidates,o.menu.frameDt,aimHeld,allowAim,cfg);
    if((motion.x || motion.y) && allowAim && !o.menuOpen && GetForegroundWindow()==o.gameHwnd) {
        INPUT packet{};packet.type=INPUT_MOUSE;packet.mi.dx=motion.x;packet.mi.dy=motion.y;packet.mi.dwFlags=MOUSEEVENTF_MOVE;
        if(SendInput(1,&packet,sizeof(packet))!=1) o.aim.blocked();
    }
    const bool focused=GetForegroundWindow()==o.gameHwnd;
    const char* reason=o.aim.status();
    if(!cfg.aim_enabled) reason="Desligado";
    else if(o.menuOpen) reason="Menu aberto";
    else if(!focused) reason="Fora de foco";
    else if(!aimHeld) reason="Aguardando tecla";
    else if(!haveCam) reason="Sem camera";
    else if(!localAlive) reason="Personagem indisponivel";
    else if(candidates.empty()) reason="Sem alvos lidos";
    if(cfg.aim_enabled && !o.menuOpen && aimHeld) o.lastAimState=reason;
    o.menu.aimState=reason;o.menu.aimLastState=o.lastAimState.c_str();
    char diagnostic[256]{};
    std::snprintf(diagnostic,sizeof(diagnostic),"%s key=%d held=%d focus=%d alive=%d points=%zu dx=%d dy=%d",reason,cfg.aim_key,int(aimHeld),int(focused),int(localAlive),candidates.size(),motion.x,motion.y);
    game.aim_diagnostics=diagnostic;
    if(cfg.aim_draw_fov && haveCam) {
        const float angle=aim_assist::finite_clamp(cfg.aim_fov,.1f,15,3)*.017453292519943f;
        const float radius=std::tan(angle)*(h*.5f)/std::tan(cam.fov*.00872664625997f);
        if(std::isfinite(radius)) aim_visual::draw(dl,cfg,ImVec2(w*.5f,h*.5f),radius,double(now)*.001);
    }


    int drawnPlayers=0,totalPlayers=0,pLocal=0,pDist=0,pW2S=0,pBox=0,pOff=0;
    int drawnZombies=0,totalZombies=0,zDist=0,zW2S=0,zBox=0,zOff=0;
    int drawnVehicles=0,totalVehicles=0,drawnLoot=0,totalLoot=0;
    float minPDist=999999.0f;

    if (espOn && haveCam && cam.valid) {
        if (cfg.show_players) {
            totalPlayers=(int)players.size();
            for (const auto& p : players) {
                if (p.local) { ++pLocal; continue; }
                if (p.distance < minPDist) minPDist = p.distance;
                if (p.distance > cfg.max_player_distance) { ++pDist; continue; }
                if(cfg.show_skeleton) for(const auto& bone:p.skeleton) {
                    ScreenLine segment;
                    if(!project_bone_segment(bone.from,bone.to,cam,w,h,segment)) continue;
                    const ImVec2 from(segment.x1,segment.y1),to(segment.x2,segment.y2);
                    const float thickness=std::clamp(cfg.snapline_thickness,.7f,2.5f);
                    dl->AddLine(from,to,IM_COL32(0,0,0,125),thickness+1);
                    dl->AddLine(from,to,col(p.admin?cfg.col_admin:cfg.col_player),thickness);
                }
                ScreenBounds box;
                if(!project_body_bounds(p.feet,p.head,.30f,cam,w,h,box)) {++pW2S;continue;}
                const int l=int(std::floor(box.left)),r=int(std::ceil(box.right));
                const int t=int(std::floor(box.top)),b=int(std::ceil(box.bottom));

                ImU32 cc = col(p.admin ? cfg.col_admin : cfg.col_player);
                ImU32 fill = IM_COL32((int)((p.admin?cfg.col_admin.r:cfg.col_player.r)*255),(int)((p.admin?cfg.col_admin.g:cfg.col_player.g)*255),(int)((p.admin?cfg.col_admin.b:cfg.col_player.b)*255),18);
                if (cfg.show_snapline) {
                    dl->AddLine(ImVec2(w*0.5f,(float)h), ImVec2((l+r)*0.5f,(float)b), IM_COL32(0,0,0,160), cfg.snapline_thickness+1.0f);
                    dl->AddLine(ImVec2(w*0.5f,(float)h), ImVec2((l+r)*0.5f,(float)b), cc, cfg.snapline_thickness);
                }
                if (cfg.show_box) { dl->AddRectFilled(ImVec2((float)l,(float)t),ImVec2((float)r,(float)b),fill); draw_box(dl,(float)l,(float)t,(float)r,(float)b,cc,cfg.box_thickness); }
                if (cfg.show_health && p.hasHealth) draw_health_bar(dl,(float)l,(float)t,(float)b,p.health);

                std::wstring label;
                if (cfg.show_names && !p.name.empty()) { label=p.name; if(label.size()>24) { size_t count=24; if(label[count-1]>=0xD800 && label[count-1]<=0xDBFF) --count; label.resize(count); label+=L"…"; } }
                if (cfg.show_distance) { wchar_t d[48]{}; swprintf_s(d,label.empty()?L"%.0fm":L" [%.0fm]", p.distance); label += d; }
                if (!label.empty()) draw_text_outlined(dl,font,fsz,(l+r)*0.5f,(float)t - fsz - 4.0f, col(cfg.col_text), to_utf8(label), true);
                ++drawnPlayers;
            }
        }

        if (cfg.show_zombies) {
            totalZombies=(int)zombies.size();
            for (const auto& z : zombies) {
                if (z.distance > cfg.max_zombie_distance) { ++zDist; continue; }
                ScreenBounds box;
                if(!project_body_bounds(z.feet,z.head,.30f,cam,w,h,box)) {++zW2S;continue;}
                const int l=int(std::floor(box.left)),r=int(std::ceil(box.right));
                const int t=int(std::floor(box.top)),b=int(std::ceil(box.bottom));

                ImU32 cc = col(cfg.col_zombie);
                if (cfg.show_zombie_snapline) {
                    const ImVec2 origin(w*.5f,float(h)),target((l+r)*.5f,float(b));
                    dl->AddLine(origin,target,IM_COL32(0,0,0,160),cfg.snapline_thickness+1.f);
                    dl->AddLine(origin,target,cc,cfg.snapline_thickness);
                }
                if (cfg.show_zombie_box) { dl->AddRectFilled(ImVec2((float)l,(float)t),ImVec2((float)r,(float)b),IM_COL32((int)(cfg.col_zombie.r*255),(int)(cfg.col_zombie.g*255),(int)(cfg.col_zombie.b*255),14)); draw_box(dl,(float)l,(float)t,(float)r,(float)b,cc,cfg.box_thickness); }
                if (cfg.show_zombie_health && z.maxHealth>0 && z.health>=0) draw_health_bar(dl,(float)l,(float)t,(float)b, z.health*100/z.maxHealth);
                if (cfg.show_zombie_distance) { wchar_t d[48]{}; swprintf_s(d,L"%.0fm",z.distance); draw_text_outlined(dl,font,fsz,(l+r)*0.5f,(float)t-fsz-4.0f,cc,to_utf8(d),true); }
                ++drawnZombies;
            }
        }

        if (cfg.show_vehicles) {
            totalVehicles=(int)vehicles.size();
            for (const auto& v : vehicles) {
                if (v.distance > cfg.max_vehicle_distance) continue;
                float sx=0,sy=0; if(!world_to_screen(v.pos, cam, w, h, sx, sy)) continue;
                std::wstring label = v.name.empty()?L"Vehicle":v.name;
                if (cfg.show_distance) { wchar_t d[48]{}; swprintf_s(d,L" [%.0fm]", v.distance); label += d; }
                draw_item_tag(dl,font,fsz,sx,sy,col(cfg.col_vehicle), to_utf8(label));
                ++drawnVehicles;
            }
        }

        if (cfg.show_loot) {
            totalLoot=(int)loots.size();
            for (const auto& it : loots) {
                if(!(cfg.loot_categories&item_catalog::category_bit(item_catalog::category(it.itemId)))) continue;
                if (it.distance > cfg.max_loot_distance) continue;
                float sx=0,sy=0; if(!world_to_screen(it.pos, cam, w, h, sx, sy)) continue;
                std::wstring label = it.name.empty()?L"Loot":it.name;
                if (cfg.show_distance) { wchar_t d[48]{}; swprintf_s(d,L" [%.0fm]", it.distance); label += d; }
                draw_item_tag(dl,font,fsz*0.85f,sx,sy,col(cfg.loot_colors[static_cast<unsigned>(item_catalog::category(it.itemId))]), to_utf8(label));
                ++drawnLoot;
            }
        }
    }

    
    {
        const float y0 = 10.0f;
        
        if (cfg.show_debug) {
            char dbg2[420]{};
            snprintf(dbg2,sizeof(dbg2),"P %d/%d  Z %d/%d  V %d/%d  L %d/%d  cam=%d fov=%.0f yaw=%.0f pitch=%.0f",
                drawnPlayers,totalPlayers,drawnZombies,totalZombies,drawnVehicles,totalVehicles,drawnLoot,totalLoot,(int)cam.valid,cam.fov,game.dbgYaw,game.dbgPitch);
            draw_text_outlined(dl,font,fsz*0.9f,12.0f,y0+(fsz+4.0f),IM_COL32(255,220,130,230),dbg2,false);
            char dbg3[420]{};
            snprintf(dbg3,sizeof(dbg3),"pSkip L%d D%d W%d B%d O%d minD=%.0f | zSkip D%d W%d B%d O%d",
                pLocal,pDist,pW2S,pBox,pOff,(minPDist>999000.f?-1.f:minPDist),zDist,zW2S,zBox,zOff);
            draw_text_outlined(dl,font,fsz*0.9f,12.0f,y0+(fsz+4.0f)*2.0f,IM_COL32(255,200,120,230),dbg3,false);
        }
    }

    const bool wasOpen=o.menuOpen;
    o.menu.renderer.NewFrame({float(w),float(h)});
    if(o.menuOpen && gameFocused) o.menu.input.Poll(o.hwnd);
    else o.menu.input.ReleaseAll();
    o.menu.input.NewFrame(o.menu.frameDt);
    o.menu.ui.NewFrame(o.menu.renderer,o.menu.input);
    if(o.menu.widgets(o.menuOpen,cfg)) save_config(o.iniPath,cfg);
    if(o.menu.contents(cfg,o.menuOpen,espOn)) save_config(o.iniPath,cfg);
    o.menuRect=o.menuOpen ? o.menu.bounds : RECT{};
    if(wasOpen && !o.menuOpen) o.close_menu();
    o.menu.ui.Render(o.menu.renderer);

    ImGui::Render();
    ID3D11RenderTargetView* rtvs[1] = { o.rtv.Get() };
    o.ctx->OMSetRenderTargets(1, rtvs, nullptr);
    const float clear[4] = {0,0,0,0};
    o.ctx->ClearRenderTargetView(o.rtv.Get(), clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    o.menu.renderer.Render(o.rtv.Get());
    o.swap->Present(1, 0);


}
