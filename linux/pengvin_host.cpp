// Runs Photo Mode Extended as a native PengVIn mod. The mod itself (native_photo.cpp) is the same
// as on Windows and asks for a VISE host; this is that host, made of PengVIn's own services.
// VISE is not needed.
#include "platform.h"
#include <atomic>
#include <mutex>
#include <vector>
#include <vise.h>

extern "C" vise_status_t vise_plugin_init(const vise_host_api_v1*,vise_plugin_info_v1*);
extern "C" void vise_plugin_shutdown(const vise_host_api_v1*);

const pengvin_host_api_t* platform::pengvin;
using platform::pengvin;

namespace {
constexpr uint32_t gameBuild=1794606036;                            // 1.0.2.1
std::atomic<vise_tick_fn> tickFn{};
std::atomic<vise_hud_fn> hudFn{};
bool playerReady=false;                                             // script thread only
std::vector<uint64_t> links;                                        // PengVIn's detours, handle id - 1

pengvin_utf8_t utf8(vise_str_view_t s) {return {reinterpret_cast<const uint8_t*>(s.data),size_t(s.len)};}
void say(pengvin_log_level_t level,const char* text) {pengvin->log(pengvin->ctx,level,{reinterpret_cast<const uint8_t*>(text),strlen(text)});}

void log(void*,vise_log_level_t level,vise_str_view_t text) {
    pengvin->log(pengvin->ctx,level==VISE_LOG_ERROR?PENGVIN_LOG_ERROR:level==VISE_LOG_WARN?PENGVIN_LOG_WARN:PENGVIN_LOG_INFO,utf8(text));
}
vise_status_t addTick(void*,vise_tick_fn fn,void*,vise_handle_t* id) {tickFn=fn;*id={1,1};return VISE_OK;}
vise_status_t dropTick(void*,vise_handle_t) {tickFn=nullptr;return VISE_OK;}
vise_status_t addHud(void*,vise_hud_fn fn,void*,vise_handle_t* id) {hudFn=fn;*id={1,1};return VISE_OK;}
vise_status_t dropHud(void*,vise_handle_t) {hudFn=nullptr;return VISE_OK;}

vise_status_t image(void*,vise_target_image_info_v1* out) {
    out->coff_timestamp=pengvin->title_timestamp;out->base_address=pengvin->title_base;out->image_size=pengvin->title_image_size;
    return VISE_OK;
}
vise_status_t native(void*,uint64_t hash,vise_native_ctx_v1* c) {
    if(!playerReady||!pengvin->natives.on_script_thread()) return VISE_ERR_UNAVAILABLE;
    memset(c->returns,0,sizeof c->returns);
    return pengvin->natives.invoke(hash,c->args,c->arg_count,c->returns,VISE_NATIVE_MAX_RETURNS)?VISE_OK:VISE_ERR_INTERNAL;
}
vise_status_t addHook(void*,const vise_hook_desc_v1* d,vise_handle_t* id) {
    const uintptr_t target=pengvin->title_base+d->target_rva;
    // The function as the game's file has it, whoever has hooked it already.
    uint8_t own[32];
    const auto& more=pengvin->detours_more;
    if(d->expected_len>sizeof own||!more.original_bytes(more.ctx,target,own,d->expected_len)||memcmp(own,d->expected,d->expected_len)) return VISE_ERR_NOT_FOUND;
    pengvin_detour_desc_t p{};
    p.size=sizeof p;p.target=target;p.detour=reinterpret_cast<uintptr_t>(d->detour);
    p.out_original=reinterpret_cast<uintptr_t*>(d->original);
    uint64_t link=0;
    if(const auto answer=pengvin->detours.install(pengvin->detours.ctx,&p,&link);answer!=PENGVIN_HOOK_OK) {
        char text[120];snprintf(text,sizeof text,"PhotoModeExtended: function %llX could not be hooked, answer %u%s",static_cast<unsigned long long>(d->target_rva),answer,
            answer==PENGVIN_HOOK_TAKEN?": another mod holds it":"");
        say(PENGVIN_LOG_ERROR,text);
        return VISE_ERR_UNAVAILABLE;
    }
    links.push_back(link);
    *id={uint32_t(links.size()),1};
    return VISE_OK;
}
vise_status_t dropHook(void*,vise_handle_t id) {
    if(!id.id||id.id>links.size()) return VISE_ERR_NOT_FOUND;
    return pengvin->detours.remove(pengvin->detours.ctx,links[id.id-1])==PENGVIN_HOOK_OK?VISE_OK:VISE_ERR_INTERNAL;
}
const vise_host_api_v1& host() {
    static const vise_host_api_v1 made=[] {
        vise_host_api_v1 h{};
        h.size=sizeof h;h.abi_major=1;h.abi_minor=6;
        h.log=log;h.register_tick=addTick;h.unregister_tick=dropTick;h.register_hud=addHud;h.unregister_hud=dropHud;
        h.target_image=image;h.invoke_native=native;h.register_hook=addHook;h.unregister_hook=dropHook;
        return h;
    }();
    return made;
}

// Drawing. PengVIn sizes text by a scale; how many pixels that is depends on its font.
struct Canvas {const pengvin_overlay_t* to;float perPixel;};
const Canvas& canvas(void* ctx) {return *static_cast<const Canvas*>(ctx);}
float textScale(const pengvin_overlay_t* to) {
    // PengVIn's own reference (Overlay::text_scale): this line is 20.764 times as long as its size.
    static float height=0,known=1/16.f;                             // the overlay has one thread
    if(height==to->height) return known;
    const float px=to->height/50;
    float w=0,h=0,scale=px/16;
    for(int i=0;i<3;i++) {
        to->measure(to->ctx,PENGVIN_UTF8_LIT("The quick brown fox jumps over the lazy dog"),scale,&w,&h);
        if(!(w>1)) return 1/16.f;
        scale*=20.764f*px/w;
    }
    height=to->height;
    return known=std::clamp(scale/px,1/40.f,1/8.f);
}
void rect(void* ctx,float x,float y,float w,float h,float r,float g,float b,float a,float round) {const auto to=canvas(ctx).to;to->rect(to->ctx,x,y,w,h,r,g,b,a,round);}
void textPx(void* ctx,float x,float y,vise_str_view_t s,float px,int32_t,float r,float g,float b,float a,int32_t align) {
    const auto& c=canvas(ctx);c.to->text(c.to->ctx,x,y,utf8(s),px*c.perPixel,r,g,b,a,align);
}

void onTick(uintptr_t,uint32_t,double dt,bool ready) noexcept {
    playerReady=ready;
    if(const auto fn=tickFn.load()) fn(nullptr,dt);
    playerReady=false;
}
void onOverlay(uintptr_t,const pengvin_overlay_t* to) noexcept {
    const auto fn=hudFn.load();
    if(!fn||!to||!(to->width>0&&to->height>0)) return;
    Canvas c{to,textScale(to)};
    vise_draw_api_v1 d{};
    d.size=sizeof d;d.ctx=&c;d.viewport_width=to->width;d.viewport_height=to->height;
    d.draw_rect=rect;d.draw_text_px=textPx;
    fn(nullptr,&d);
}
void onShutdown(uintptr_t) noexcept {vise_plugin_shutdown(&host());}
}

std::string platform::settingsFile() {
    const auto& folder=pengvin->data_dir;
    return folder.len?std::string(reinterpret_cast<const char*>(folder.data),folder.len)+"/PhotoModeExtended.dat":std::string();
}

extern "C" __attribute__((visibility("default"))) bool pengvin_mod_entry(const pengvin_host_api_t* api,pengvin_mod_callbacks_t* callbacks) {
    if(!api||!callbacks||api->abi_version!=PENGVIN_MOD_ABI_VERSION||callbacks->size<sizeof *callbacks||
       api->size<offsetof(pengvin_host_api_t,detours_more)+sizeof api->detours_more) return false;
    pengvin=api;
    try {
        if(api->title_timestamp!=gameBuild) {say(PENGVIN_LOG_ERROR,"PhotoModeExtended: only for game build 1.0.2.1, nothing changed");return false;}
        links.clear();
        vise_plugin_info_v1 info{};
        if(vise_plugin_init(&host(),&info)!=VISE_OK) return false;
    } catch(...) {return false;}
    callbacks->tick=onTick;callbacks->overlay=onOverlay;callbacks->shutdown=onShutdown;
    return true;
}
