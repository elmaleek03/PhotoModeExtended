// Runs the game's own script lock and native stubs with the recorder hooked in.
// Usage: native-recorder-test.exe <game exe> <recorder asi>
#include <windows.h>
#include <vise.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#undef NDEBUG
#include <cassert>
static uint8_t* const base=reinterpret_cast<uint8_t*>(0x140000000);
// The lock keeps the thread's number at +0x1454 of the first module's thread storage: this block.
thread_local int32_t slots[4096];
static std::string logged;
static vise_tick_fn tickFn;static vise_hud_fn hudFn;
static uint8_t saved[16];static int hooks,refuse;
static long long effects;                       // what the natives did, to show they still run
static void jump(uint8_t* at,void* to) {const uint8_t code[]={0xFF,0x25,0,0,0,0};memcpy(at,code,6);memcpy(at+6,&to,8);}
static void identify(int number) {for(auto& s:slots) s=number;}
static int count(const char* what) {int n=0;for(size_t at=0;(at=logged.find(what,at))!=std::string::npos;at++) n++;return n;}
struct Context {uint64_t* args;uint64_t* result;int32_t count;};
static void call(uint64_t stub,std::vector<uint64_t> args) {
    uint64_t result[4]{};args.resize(8,0xDEAD);
    int n=0;while(n<8 && args[n]!=0xDEAD) n++;
    Context c{args.data(),result,n};
    reinterpret_cast<void(*)(Context*)>(base+stub)(&c);
}
int main(int argc,char** argv) {
    assert(argc==3);
    setvbuf(stdout,nullptr,_IONBF,0);
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e)->LONG {
        printf("crash %08lX at %p\n",e->ExceptionRecord->ExceptionCode,e->ExceptionRecord->ExceptionAddress);
        for(DWORD i=0;i<e->ExceptionRecord->NumberParameters;i++) printf("  %llX\n",e->ExceptionRecord->ExceptionInformation[i]);
        return EXCEPTION_EXECUTE_HANDLER;});
    assert(VirtualAlloc(base,0xB200000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE)==base);
    std::ifstream f(argv[1],std::ios::binary);assert(f);
    char head[4096];f.read(head,sizeof head);
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(head+reinterpret_cast<IMAGE_DOS_HEADER*>(head)->e_lfanew);
    assert(nt->FileHeader.TimeDateStamp==1794606036);
    auto s=IMAGE_FIRST_SECTION(nt);
    for(int i=0;i<2;i++) {f.seekg(s[i].PointerToRawData);f.read(reinterpret_cast<char*>(base+s[i].VirtualAddress),s[i].SizeOfRawData);}
    assert(f);
    identify(5);
    const uint64_t free=0xFFFFFFFF00000000;memcpy(base+0xAAD44E0,&free,8);const uint32_t spins=2000000000;memcpy(base+0xAAD44E0+0x1C,&spins,4);
    // Real stubs, real lock and unlock; only what the natives finally do is replaced.
    jump(base+0x4512900,(void*)+[](bool on){effects+=1+on;});              // light editing, one bool
    jump(base+0x3C28660,(void*)+[](uint32_t,float){effects+=10;});             // post effect strength: hash, float
    jump(base+0x5DAABF0,(void*)+[](uint32_t){effects+=100;});                  // play post effect: hash
    constexpr uint64_t editing=0x4506540,strength=0x3C12590,play=0x3C0FC80;

    vise_host_api_v1 h{};h.size=sizeof h;h.abi_major=1;h.abi_minor=6;
    h.log=[](void*,vise_log_level_t,vise_str_view_t t){logged.append(t.data,t.len)+="\n";printf("  log: %.*s\n",int(t.len),t.data);};
    h.register_tick=[](void*,vise_tick_fn fn,void*,vise_handle_t* id){tickFn=fn;*id={3,1};return vise_status_t(VISE_OK);};
    h.unregister_tick=[](void*,vise_handle_t){return vise_status_t(VISE_OK);};
    h.register_hud=[](void*,vise_hud_fn fn,void*,vise_handle_t* id){hudFn=fn;*id={4,1};return vise_status_t(VISE_OK);};
    h.unregister_hud=[](void*,vise_handle_t){return vise_status_t(VISE_OK);};
    h.target_image=[](void*,vise_target_image_info_v1* i){i->base_address=uint64_t(base);return vise_status_t(VISE_OK);};
    h.register_hook=[](void*,const vise_hook_desc_v1* d,vise_handle_t* id) {
        if(refuse-->0) return vise_status_t(VISE_ERR_UNAVAILABLE);
        auto at=base+d->target_rva;assert(!memcmp(at,d->expected,d->expected_len));
        auto t=static_cast<uint8_t*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
        memcpy(saved,at,16);memcpy(t,at,5);jump(t+5,at+5);                 // the first three pushes
        *d->original=t;
        auto stub=base+0xB1FF000;jump(stub,d->detour);
        at[0]=0xE9;const int rel=int(stub-(at+5));memcpy(at+1,&rel,4);
        *id={9,1};++hooks;return vise_status_t(VISE_OK);
    };
    h.unregister_hook=[](void*,vise_handle_t){memcpy(base+0x4B40,saved,16);--hooks;return vise_status_t(VISE_OK);};

    call(editing,{1});assert(effects==2);                                     // the set-up works without the recorder
    auto m=LoadLibraryA(argv[2]);assert(m);
    auto init=reinterpret_cast<vise_plugin_entry_fn>(GetProcAddress(m,"vise_plugin_init"));
    auto stop=reinterpret_cast<vise_plugin_shutdown_fn>(GetProcAddress(m,"vise_plugin_shutdown"));
    vise_plugin_info_v1 info{};
    assert(init(&h,&info)==VISE_OK && !hooks);                              // not at load
    refuse=2;tickFn(nullptr,0);tickFn(nullptr,0);assert(!hooks);             // retries when VISE is busy
    tickFn(nullptr,0);tickFn(nullptr,0);assert(hooks==1);
    call(editing,{1});hudFn(nullptr,nullptr);assert(!count(" new "));        // Photo Mode closed: silent

    static uint8_t director[0x1000],camera[0x100];
    const uint64_t orbit=uint64_t(base)+0x63D96D0;memcpy(camera,&orbit,8);
    uint8_t* p=camera;memcpy(director+0x2D0,&p,8);p=director;memcpy(base+0x98C14C8,&p,8);
    float amount=.25f;
    auto bits=[](float v){uint32_t b;memcpy(&b,&v,4);return uint64_t(b);};
    auto frames=[&](int n,bool guide) {                                       // a script that calls every frame
        for(int i=0;i<n;i++) {
            call(editing,{uint64_t(guide)});
            call(strength,{0x1234,bits(amount)});
            call(strength,{0x9999,bits(float(GetTickCount64()%1000))});       // changes all the time
            for(uint64_t k=0;k<40;k++) call(play,{k});                         // many different first arguments
            hudFn(nullptr,nullptr);Sleep(15);
        }
    };
    hudFn(nullptr,nullptr);assert(count("Photo Mode opened")==1);
    frames(280,false);
    printf("  after warm-up: %d lines\n",count("PhotoRec: "));
    assert(!count(" new ")&&!count(" changed ")&&!count(" again "));
    frames(20,true);assert(count("new 450655E 1\n")==1);                    // the switch turned on
    frames(30,false);assert(count("again 450655E 0\n")==1);
    frames(30,true);assert(count("again 450655E 1\n")==1);
    amount=.75f;frames(5,true);assert(count("changed 3C125AE 1234 3F400000\n")==1);
    call(0x4506C90-0,{});                                                      // no arguments: nothing read
    assert(count(" 9999 ")==0 && count("3C0FC9E")==0);
    // Several threads at once: every call must still happen exactly once.
    std::vector<std::thread> threads;
    const long long before=effects;
    for(int t=0;t<8;t++) threads.emplace_back([t]{identify(20+t);for(int i=0;i<200000;i++) call(0x4506540,{0});});
    const auto from=GetTickCount64();
    for(auto& t:threads) t.join();
    assert(effects-before==8*200000);
    printf("  1.6 million calls from 8 threads: %llu ms\n",GetTickCount64()-from);
    const LARGE_INTEGER zero{};(void)zero;
    auto time=[&]{LARGE_INTEGER a,b,f2;QueryPerformanceCounter(&a);for(int i=0;i<2000000;i++) call(0x4506540,{0});QueryPerformanceCounter(&b);QueryPerformanceFrequency(&f2);return (b.QuadPart-a.QuadPart)*1e9/f2.QuadPart/2e6;};
    const double on=time();
    memset(camera,0,8);hudFn(nullptr,nullptr);assert(count("Photo Mode closed")==1);
    const double idle=time();
    stop(&h);assert(!hooks);
    printf("  one call: %.0f ns recording, %.0f ns idle, %.0f ns without\n",on,idle,time());
    puts("Recorder tests passed.");
}
