// Photo Mode Recorder: a throwaway helper, not part of the mod. While Photo Mode is open it
// writes to vise.log which script calls (natives) start, stop or change their arguments, to find
// the call behind one of the game's own menu options. It changes nothing in the game.
// Built for game build 1.0.2.1 only.
//
// Nearly every native begins by taking the same script lock. The hook on that lock sees the
// native's return address, and its call context, which the native keeps in rsi at that point:
// {uint64* args, uint64* result, int32 argument count}.
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace {
const vise_host_api_v1* host;
uint8_t* game;
vise_handle_t lockHook{},tickHook{},hudHook{};

vise_str_view_t view(const char* s) {return {s,strlen(s)};}
template<class T> T get(const uint8_t* at) {T v;memcpy(&v,at,sizeof v);return v;}

constexpr uint64_t lockRva=0x4B40,scriptLock=0xAAD44E0;
constexpr ULONGLONG warmUp=4000;                 // learn what runs anyway, without logging it
constexpr int maxArgs=6;

std::atomic<bool> recording{};
std::atomic<ULONGLONG> openedAt{};
std::atomic<uint32_t> visit{};

struct Event {uint32_t ms,ret;int kind,count;uint64_t args[maxArgs];};
enum Kind {started,again,changed};
// One writer at a time (whoever holds the script lock), one reader (the overlay).
Event ring[4096];
std::atomic<uint32_t> written{},readUpTo{},dropped{};

// Everything below is only touched while the script lock is held.
struct Site {uint32_t ret;int kind,distinct;};   // kind: 0 unused, 1 native, 2 native without readable context, 3 other code
struct Call {uint32_t ret;uint64_t first;ULONGLONG last,burstAt;int events,burst;bool used,muted;uint64_t rest[maxArgs-1];};
Site sites[8192];
Call calls[16384];
int siteCount,callCount;
uint32_t currentVisit;

bool precededBy(const uint8_t* at,std::initializer_list<uint8_t> bytes) {
    for(int back=int(bytes.size());back<=80;back++) if(!memcmp(at-back,bytes.begin(),bytes.size())) return true;
    return false;
}
Site* siteOf(uint32_t ret) {
    for(uint32_t i=(ret*2654435761u)>>19;;i=(i+1)%std::size(sites)) {
        auto& s=sites[i];
        if(s.kind && s.ret==ret) return &s;
        if(s.kind) continue;
        if(siteCount>=int(std::size(sites))*3/4) return nullptr;
        siteCount++;
        const auto at=game+ret;
        const bool native=precededBy(at,{0x83,0x79,0x10,0x00});               // cmp [rcx+10h],0
        s={ret,!native?3:precededBy(at,{0x48,0x89,0xCE})?1:2,0};              // mov rsi,rcx
        return &s;
    }
}
Call* callOf(Site& site,uint64_t first,bool& fresh) {
    const uint64_t mixed=(first^(uint64_t(site.ret)<<32|site.ret))*0x9E3779B97F4A7C15ull;
    for(uint32_t i=uint32_t(mixed>>50);;i=(i+1)%std::size(calls)) {
        auto& c=calls[i];
        if(c.used && c.ret==site.ret && c.first==first) return &c;
        if(c.used) continue;
        if(site.distinct>=24 || callCount>=int(std::size(calls))*3/4) return nullptr;
        site.distinct++;callCount++;
        c={};c.used=fresh=true;c.ret=site.ret;c.first=first;
        return &c;
    }
}
void record(const uint8_t* context,uint32_t ret) {
    if(const auto now=visit.load();now!=currentVisit) {
        currentVisit=now;siteCount=callCount=0;
        memset(sites,0,sizeof sites);memset(calls,0,sizeof calls);
    }
    const auto site=siteOf(ret);
    if(!site || site->kind==3) return;
    uint64_t args[maxArgs]{};
    int count=0;
    if(site->kind==1) {
        count=std::clamp(get<int32_t>(context+0x10),0,maxArgs);
        if(count) memcpy(args,get<const uint8_t*>(context),size_t(count)*8);
    }
    bool fresh=false;
    const auto call=callOf(*site,args[0],fresh);
    if(!call) return;
    const auto now=GetTickCount64();
    const int kind=fresh?started:now-call->last>300?again:memcmp(call->rest,args+1,sizeof call->rest)?changed:-1;
    call->last=now;
    memcpy(call->rest,args+1,sizeof call->rest);
    if(kind<0 || call->muted) return;
    const auto opened=openedAt.load();
    const bool learning=now<opened+warmUp;
    if(now-call->burstAt>1000) {call->burstAt=now;call->burst=0;}
    call->events++;call->burst++;
    if((learning && call->events>6) || call->burst>12 || call->events>80) call->muted=true;
    if(learning || call->muted) return;
    const uint32_t at=written.load(std::memory_order_relaxed);
    if(at-readUpTo.load(std::memory_order_acquire)>=std::size(ring)) {++dropped;return;}
    auto& e=ring[at%std::size(ring)];
    e.ms=uint32_t(now-opened);e.ret=ret;e.kind=kind;e.count=count;
    memcpy(e.args,args,sizeof args);
    written.store(at+1,std::memory_order_release);
}
void recordSafely(const uint8_t* context,uint32_t ret) {
    __try {record(context,ret);} __except(EXCEPTION_EXECUTE_HANDLER) {}
}

using Lock=uint64_t(*)(void*);
Lock lockOriginal;
// Reached through the thunk below, which adds the caller's rsi and return address.
uint64_t lockTaken(uint8_t* object,const uint8_t* context,const uint8_t* ret) {
    const uint64_t result=lockOriginal(object);
    if(recording.load(std::memory_order_relaxed) && object==game+scriptLock && ret>game && ret<game+0x6000000)
        recordSafely(context,uint32_t(ret-game));
    return result;
}
void* makeThunk() {
    uint8_t code[]={0x48,0x89,0xF2,             // mov rdx,rsi
        0x4C,0x8B,0x04,0x24,                    // mov r8,[rsp]
        0x48,0xB8,0,0,0,0,0,0,0,0,0xFF,0xE0};   // mov rax,lockTaken; jmp rax
    const auto to=&lockTaken;memcpy(code+9,&to,8);
    const auto page=VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!page) return nullptr;
    memcpy(page,code,sizeof code);
    DWORD before;
    if(!VirtualProtect(page,4096,PAGE_EXECUTE_READ,&before)) return nullptr;
    FlushInstructionCache(GetCurrentProcess(),page,sizeof code);
    return page;
}

bool photoOpen() {
    __try {
        const auto director=get<const uint8_t*>(game+0x98C14C8);
        const auto camera=director?get<const uint8_t*>(director+0x2D0):nullptr;
        if(!camera) return false;
        const auto type=get<uint64_t>(camera)-uint64_t(game);
        return type==0x63D96D0||type==0x63D95C0;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}

void flush() {
    static std::mutex one;
    std::unique_lock guard(one,std::try_to_lock);
    if(!guard) return;
    char text[320];
    for(auto at=readUpTo.load();at!=written.load(std::memory_order_acquire);readUpTo.store(++at,std::memory_order_release)) {
        const auto& e=ring[at%std::size(ring)];
        constexpr const char* names[]={"new","again","changed"};
        int n=snprintf(text,sizeof text,"PhotoRec: %.2f %s %07X",e.ms/1000.,names[e.kind],e.ret);
        for(int i=0;i<e.count;i++) n+=snprintf(text+n,sizeof text-n," %llX",static_cast<unsigned long long>(e.args[i]));
        host->log(host->ctx,VISE_LOG_INFO,view(text));
    }
    if(const auto lost=dropped.exchange(0)) {
        snprintf(text,sizeof text,"PhotoRec: %u lines lost",lost);
        host->log(host->ctx,VISE_LOG_WARN,view(text));
    }
}

// The overlay keeps running in Photo Mode, where VISE has no ticks.
void VISE_CALL drawHud(void*,const vise_draw_api_v1* draw) {
    const bool open=lockHook.id && photoOpen();
    if(open!=recording) {
        if(open) {openedAt=GetTickCount64();++visit;}
        recording=open;
        host->log(host->ctx,VISE_LOG_INFO,view(open?"PhotoRec: Photo Mode opened":"PhotoRec: Photo Mode closed"));
    }
    flush();
    if(open && draw) draw->draw_text(draw->ctx,draw->viewport_width/2,draw->viewport_height*.02f,
        view(GetTickCount64()-openedAt<warmUp?"RECORDER: WAIT...":"RECORDER: READY"),1.2f,1,1,1,1,VISE_TEXT_ALIGN_CENTER);
}

constexpr uint8_t lockBytes[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28,0x8B,0x69,0x1C,0x48,0x8B,0x19};
// Hooked from a tick and not at load: VISE checks this function's bytes while it starts.
void VISE_CALL tick(void*,double) {
    static int tries=0;
    static void* thunk=nullptr;
    if(lockHook.id || tries>=20) return;
    tries++;
    if(!thunk) thunk=makeThunk();
    if(!thunk) return;
    vise_hook_desc_v1 d{};
    d.size=sizeof d;
    d.target_rva=lockRva;
    d.detour=thunk;
    d.original=reinterpret_cast<void**>(&lockOriginal);
    d.expected=lockBytes;
    d.expected_len=sizeof lockBytes;
    const auto status=host->register_hook(host->ctx,&d,&lockHook);
    if(status==VISE_ERR_UNAVAILABLE && tries<20) return;
    if(status!=VISE_OK) {tries=20;lockHook={};}
    char text[96];
    snprintf(text,sizeof text,status==VISE_OK?"PhotoRec: ready":"PhotoRec: could not hook the script lock (%d), nothing recorded",int(status));
    host->log(host->ctx,status==VISE_OK?VISE_LOG_INFO:VISE_LOG_ERROR,view(text));
}
void cleanup() {
    recording=false;
    if(hudHook.id) host->unregister_hud(host->ctx,hudHook);
    if(tickHook.id) host->unregister_tick(host->ctx,tickHook);
    if(lockHook.id) host->unregister_hook(host->ctx,lockHook);
    hudHook=tickHook=lockHook={};
}
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info) {
    if(!api||!info||api->abi_major!=1||api->abi_minor<6||
       api->size<offsetof(vise_host_api_v1,unregister_hook)+sizeof(void*)) return VISE_ERR_ABI_MISMATCH;
    host=api;
    *info={sizeof(*info),1,6,view("Photo Mode Recorder"),view("1"),view("PhotoModeExtended")};
    if(!host->log||!host->register_tick||!host->unregister_tick||!host->register_hook||!host->unregister_hook||
       !host->target_image||!host->register_hud||!host->unregister_hud) return VISE_ERR_NOT_SUPPORTED;
    vise_target_image_info_v1 image{};
    image.size=sizeof image;
    if(const auto st=host->target_image(host->ctx,&image);st!=VISE_OK) return st;
    game=reinterpret_cast<uint8_t*>(image.base_address);
    auto status=host->register_tick(host->ctx,tick,nullptr,&tickHook);
    if(status==VISE_OK) status=host->register_hud(host->ctx,drawHud,nullptr,&hudHook);
    if(status!=VISE_OK) cleanup();
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {cleanup();}
