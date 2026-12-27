#pragma once
template<class T> T symbol(HMODULE m,const char* name) {
    return m?reinterpret_cast<T>(GetProcAddress(m,name)):nullptr;
}
struct PadSample {
    unsigned buttons=0;
    float x=0,y=0,rx=0,ry=0,l=0,r=0;
    bool connected=false;
    bool active() const {return buttons||x||y||rx||ry||l||r;}
};
float stick(int raw) {
    const float v=std::clamp(raw/32767.f,-1.f,1.f);
    return std::copysign(std::max(0.f,(std::abs(v)-.16f)/.84f),v);
}
struct Controller {
    HMODULE sdl=GetModuleHandleW(L"SDL3.dll");
    uint32_t* (*list)(int*)=symbol<decltype(list)>(sdl,"SDL_GetGamepads");
    void* (*find)(uint32_t)=symbol<decltype(find)>(sdl,"SDL_GetGamepadFromID");
    bool (*button)(void*,int)=symbol<decltype(button)>(sdl,"SDL_GetGamepadButton");
    int16_t (*axis)(void*,int)=symbol<decltype(axis)>(sdl,"SDL_GetGamepadAxis");
    void (*release)(void*)=symbol<decltype(release)>(sdl,"SDL_free");
    HMODULE xi=GetModuleHandleW(L"xinput1_4.dll");
    using Read=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
    Read raw=symbol<Read>(xi,"vise_xinput_get_compat_state");
    Read normal=symbol<Read>(xi,"XInputGetState");
    void (*block)(uint32_t)=symbol<decltype(block)>(GetModuleHandleW(L"ViceHook.dll"),"blockGameInput");
    PadSample poll() const {
        PadSample last;
        if(list&&find&&button&&axis&&release) {
            int n=0;
            auto ids=list(&n);
            for(int i=0;ids&&i<n;i++) {
                auto device=find(ids[i]);
                if(!device) continue;
                constexpr unsigned map[]={0x1000,0x2000,0x4000,0x8000,0,0,0,64,128,256,512,1,2,4,8};
                unsigned bits=0;
                for(int k=0;k<15;k++) if(map[k]&&button(device,k)) bits|=map[k];
                last={bits,stick(axis(device,0)),stick(-axis(device,1)),stick(axis(device,2)),stick(-axis(device,3)),
                      std::max(0.f,stick(axis(device,4))),std::max(0.f,stick(axis(device,5))),true};
                if(last.active()) break;
            }
            if(ids) release(ids);
            if(last.active()) return last;
        }
        auto read=raw?raw:normal;
        for(DWORD i=0;read&&i<4;i++) {
            XINPUT_STATE s{};
            if(read(i,&s)!=ERROR_SUCCESS) continue;
            auto& g=s.Gamepad;
            last={g.wButtons,stick(g.sThumbLX),stick(g.sThumbLY),stick(g.sThumbRX),stick(g.sThumbRY),
                  stick(g.bLeftTrigger*128),stick(g.bRightTrigger*128),true};
            if(last.active()) break;
        }
        return last;
    }
};
struct Controls {
    PadSample pad;
    unsigned previous=0,edge=0;
    bool armed=false,usingPad=false;
    ULONGLONG repeatAt=0;
    void read(PadSample next,ULONGLONG now) {
        pad=next;
        if(!armed) {
            armed=next.connected && !next.buttons;
            previous=next.buttons;edge=0;
            usingPad=next.connected;
            return;
        }
        if(!next.connected) { *this=Controls{}; return; }
        if(next.active()) usingPad=true;
        edge=next.buttons&~previous;
        if((next.buttons^previous)&15) repeatAt=now+360;
        else if(now>=repeatAt && (next.buttons&15)) {
            edge|=next.buttons&15;repeatAt=now+95;
        }
        previous=next.buttons;
    }
    void mapKeys() const {
        auto bind=[&](unsigned bit,int vk){ if(edge&bit) pressed[vk]=true; };
        bind(1,VK_UP);bind(2,VK_DOWN);bind(4,VK_LEFT);bind(8,VK_RIGHT);
        bind(256,'Q');bind(512,'E');bind(4096,VK_RETURN);bind(8192,VK_BACK);
        bind(16384,'H');bind(32768,VK_SPACE);bind(128,'T');
        if(pad.buttons&64) held[VK_SHIFT]=true;
    }
};
Controller& controller() {static Controller device;return device;}
bool fixedTicks=false;
bool fixedConfig() {
    wchar_t path[32768]{},mode[64]{};
    auto n=GetModuleFileNameW(nullptr,path,32768);
    if(!n||n>=32768) return false;
    auto ini=fs::path(path).parent_path()/L"vise.ini";
    GetPrivateProfileStringW(L"vise",L"game_tick",L"frame",mode,64,ini.c_str());
    return !_wcsicmp(mode,L"fixed");
}
