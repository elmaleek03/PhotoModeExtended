#pragma once
#include <vise.h>
#include <types.h>
#include <cstring>
#include <mutex>
#include <type_traits>
#include <vector>
#include <string>
#include <gdiplus.h>
#include <atomic>

namespace {
const vise_host_api_v1* host;
std::atomic<bool> requested{};
vise_str_view_t view(const char* s) { return {s,strlen(s)}; }
void logLine(const char* s) { host->log(host->ctx,VISE_LOG_INFO,view(s)); }
struct Item {
    float x,y,w,h;
    unsigned color;
    int align;
    std::string text;
};
std::vector<Item> frame,shown;
std::mutex drawLock,inputLock;
void drawText(const char* text,float x,float y,float size,unsigned color,int align) {
    frame.push_back({x,y,0,size,color,align,text});
}
void drawRect(float x,float y,float w,float h,unsigned color) {
    frame.push_back({x,y,w,h,color,0,{}});
}
void VISE_CALL hud(void*,const vise_draw_api_v1* d) {
    if(!d||!d->draw_rect||!d->draw_text) return;
    const float w=d->viewport_width,h=d->viewport_height;
    if(requested.load()) {
        d->draw_rect(d->ctx,.25f*w,.78f*h,.5f*w,.075f*h,.04f,.07f,.09f,.96f,4);
        d->draw_text(d->ctx,.5f*w,.8f*h,view("FREE CAM   /   Return to gameplay to start"),1.2f,.45f,1,.84f,1,1);
        return;
    }
    std::lock_guard lock(drawLock);
    for(const auto& i:shown) {
        auto channel=[&](int shift){return float((i.color>>shift)&255)/255.f;};
        if(i.w) d->draw_rect(d->ctx,i.x*w,i.y*h,i.w*w,i.h*h,channel(24),channel(16),channel(8),channel(0),0);
        else if(d->size>=offsetof(vise_draw_api_v1,measure_text_px)+sizeof(void*) && d->draw_text_px) {
            const float px=i.h*std::min(h,w*9.f/16.f);
            d->draw_text_px(d->ctx,i.x*w,i.y*h,view(i.text.c_str()),px,VISE_TEXT_WEIGHT_SEMIBOLD,
                            channel(24),channel(16),channel(8),channel(0),i.align);
        } else d->draw_text(d->ctx,i.x*w,i.y*h,view(i.text.c_str()),i.h*h/18.f,channel(24),channel(16),channel(8),channel(0),i.align);
    }
}
}
// Use the generated native signatures with VISE's two-cell vector/entity ABI.
namespace vh {
template<class R,class... Args> R invoke(uint64_t id,Args... args) {
    vise_native_ctx_v1 ctx{};
    ctx.size=sizeof ctx;
    static_assert((0 + ... + ((sizeof(Args)+7)/8)) <= VISE_NATIVE_MAX_ARGS);
    auto push=[&](const auto& v){
        memcpy(ctx.args+ctx.arg_count,&v,sizeof v);
        ctx.arg_count+=uint32_t((sizeof v+7)/8);
    };
    (push(args),...);
    auto status=host->invoke_native(host->ctx,id,&ctx);
    if constexpr(!std::is_void_v<R>) {
        R result{};
        if(status==VISE_OK && ctx.return_count>=(sizeof(R)+7)/8) memcpy(&result,ctx.returns,sizeof result);
        return result;
    }
}
}
