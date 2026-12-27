#pragma once
#include "window_capture.h"
namespace {
vise_handle_t tickId{},keyId{},hudId{},rowId{};
Session session;
struct Start {
    ULONGLONG since=0, lostSince=0;
    int timer=0, advances=0;
    bool waiting=false, confirmed=false, retried=false;
} start;
bool downKeys[256]{},edges[256]{};
void VISE_CALL keyboard(void*,uint32_t vk,int32_t down,uint32_t) {
    if(vk>=256) return;
    std::lock_guard lock(inputLock);
    if(down && !downKeys[vk]) edges[vk]=true;
    downKeys[vk]=down!=0;
}
void startCamera(ULONGLONG now) {
    const int timer=MISC::GET_GAME_TIMER();
    if(timer!=start.timer) {start.timer=timer; ++start.advances;}
    const auto ped=PLAYER::PLAYER_PED_ID();
    const bool exists=ped.valid()&&ENTITY::DOES_ENTITY_EXIST(ped);
    const bool dead=exists && ENTITY::IS_ENTITY_DEAD(ped);
    const bool faded=CAM::IS_SCREEN_FADED_OUT()!=0;
    const bool switching=STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()!=0;
    if(!exists||dead||faded||switching||start.advances<2) {
        if(now-start.since<12000) return;
        char reason[180];
        sprintf_s(reason,"PhotoModeExtended: start timeout; player=%d dead=%d faded=%d switching=%d timerSteps=%d",exists,dead,faded,switching,start.advances);
        logLine(reason);notify("Free cam unavailable - check vise.log");start.waiting=false;return;
    }
    start.waiting=false;
    session.open();
    if(session.cam<0) {logLine("PhotoModeExtended: creation failed");logLine(message);return;}
    start.lostSince=now;
    char text[150];
    sprintf_s(text,"PhotoModeExtended: free camera created id=%d; checking render",session.cam);
    logLine(text);
}
void updateCamera(ULONGLONG now,float dt) {
    if(CAM::IS_CAM_RENDERING(session.cam)) {
        if(!start.confirmed) {
            logLine("PhotoModeExtended: FREE CAM rendering");start.confirmed=true;
            if(fixedTicks) session.freeze(true);
            else notify("Live mode: set game_tick = fixed for freeze");
        }
        start.lostSince=0;
    } else {
        if(!start.lostSince) start.lostSince=now;
        if(now-start.lostSince>4000) {
            logLine("PhotoModeExtended: scripted camera never rendered or lost rendering; releasing camera");
            session.close();notify("Free cam lost - check vise.log");return;
        }
        if(!start.confirmed && !start.retried && now-start.lostSince>300 && CAM::DOES_CAM_EXIST(session.cam)) {
            CAM::SET_CAM_ACTIVE(session.cam,TRUE);
            CAM::RENDER_SCRIPT_CAMS(TRUE,FALSE,0,TRUE,FALSE,0);
            start.retried=true;
        }
    }
    session.update(dt);
    if(session.cam<0) logLine("PhotoModeExtended: free camera closed");
}
int32_t VISE_CALL selectPhoto(void*,vise_handle_t) {
    requested.store(true);
    return 1;
}
std::future<photoCapture::Result> pendingPhoto;
void advancePhoto(HWND window) {
    if(pendingPhoto.valid()) {
        if(pendingPhoto.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
        auto result=pendingPhoto.get();
        char line[192];
        sprintf_s(line,"PhotoModeExtended: WGC %s %dx%d HRESULT=0x%08lX",result.message,result.width,result.height,result.code);
        logLine(line);notify(result.message);shot=0;
    } else if(shot>0 && --shot==0) {
        try {
            auto file=folder/("Photo-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+".png");
            pendingPhoto=std::async(std::launch::async,photoCapture::run,window,file);
            shot=-1;
        } catch(...) {notify("Could not start capture");}
    }
}
void tickFrame(HWND window,ULONGLONG now,float dt) {
    {
        std::lock_guard lock(inputLock);
        memcpy(held,downKeys,sizeof held);memcpy(pressed,edges,sizeof pressed);memset(edges,0,sizeof edges);
    }
    frame.clear();
    if(requested.exchange(false) && session.cam<0) {
        start={};start.waiting=true;start.since=now;start.timer=MISC::GET_GAME_TIMER();
        logLine("PhotoModeExtended: selected; waiting for live gameplay");
    }
    if(start.waiting) startCamera(now);
    else if(session.cam>=0) updateCamera(now,dt);
    if(start.waiting) drawText("FREE CAM   /   Return to gameplay to start",.5f,.8f,.026f,0x74f4d5ff,1);
    if(session.cam<0) shot=0;
    advancePhoto(window);
    if(now<until&&!shot) drawText(message,.5f,.06f,.025f,0xffffffff,1);
    std::lock_guard lock(drawLock);
    shown.swap(frame);
}
void VISE_CALL tick(void*,double) {
    static ULONGLONG last=0;
    auto now=GetTickCount64();
    float dt=std::min(.05f,float(now-last)*.001f);last=now;
    HWND window=GetForegroundWindow();
    DWORD pid=0;
    GetWindowThreadProcessId(window,&pid);
    if(pid!=GetCurrentProcessId()) {
        std::lock_guard lock(inputLock);
        memset(downKeys,0,sizeof downKeys);memset(edges,0,sizeof edges);shot=0;return;
    }
    tickFrame(window,now,dt);
}
void cleanup() {
    if(rowId.id) host->unregister_pause_entry(host->ctx,rowId);
    if(tickId.id) host->unregister_tick(host->ctx,tickId);
    if(pendingPhoto.valid()) pendingPhoto.wait();
    if(keyId.id) host->unregister_key(host->ctx,keyId);
    if(hudId.id) host->unregister_hud(host->ctx,hudId);
    rowId=tickId=keyId=hudId={};
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info) {
    if(!api||!info||api->abi_major!=1||api->abi_minor<5||api->size<offsetof(vise_host_api_v1,set_pause_page_active)) return VISE_ERR_ABI_MISMATCH;
    host=api;
    *info={sizeof(*info),1,5,view("Photo Mode Extended"),view("0.4.1"),view("PhotoModeExtended")};
    if(!host->log||!host->register_tick||!host->unregister_tick||!host->invoke_native||!host->register_hud||!host->unregister_hud||!host->register_key||!host->unregister_key||!host->register_pause_entry||!host->unregister_pause_entry) return VISE_ERR_NOT_SUPPORTED;
    fixedTicks=fixedConfig();
    logLine(fixedTicks?"PhotoModeExtended: fixed ticks, auto-freeze enabled":"PhotoModeExtended: set [vise] game_tick = fixed to enable freeze");
    wchar_t local[32768]{};
    auto len=GetEnvironmentVariableW(L"LOCALAPPDATA",local,32768);
    if(!len||len>=32768) return VISE_ERR_UNAVAILABLE;
    folder=fs::path(local)/L"PhotoModeExtended";
    std::error_code ec;
    fs::create_directories(folder,ec);
    if(ec) logLine("PhotoModeExtended: preset and photo directory unavailable");
    vise_pause_entry_desc_v1 row{};
    // Stock icon 4 clones the photo widget, including its orbit-mode bindings.
    row.size=VISE_PAUSE_ENTRY_DESC_V15_SIZE;
    row.label=view("Photo Mode Extended");row.on_select=selectPhoto;
    const char* stage="tick";
    auto status=host->register_tick(host->ctx,tick,nullptr,&tickId);
    if(status==VISE_OK) {stage="keyboard";status=host->register_key(host->ctx,keyboard,nullptr,&keyId);}
    if(status==VISE_OK) {stage="HUD";status=host->register_hud(host->ctx,hud,nullptr,&hudId);}
    if(status==VISE_OK) {
        stage="pause menu";
        status=host->register_pause_entry(host->ctx,&row,&rowId);
    }
    char line[160];
    sprintf_s(line,"PhotoModeExtended 0.4.1: VISE 1.%u %s status=%d row=%u",unsigned(api->abi_minor),stage,int(status),rowId.id);
    logLine(line);
    if(status!=VISE_OK) cleanup();
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) { cleanup(); }
