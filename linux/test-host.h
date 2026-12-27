// A stand-in for PengVIn, built on the test's stand-in for VISE. Included by native-test.cpp.
#include <cassert>
static pengvin_mod_entry_fn modEntry;
static pengvin_host_api_t pv;
static pengvin_mod_callbacks_t calls;
static std::string dataFolder;
static const vise_host_api_v1* wanted;
static void loadMod(const char* file) {
    const auto lib=dlopen(file,RTLD_NOW|RTLD_LOCAL);
    if(!lib) printf("%s\n",dlerror());
    assert(lib);
    modEntry=reinterpret_cast<pengvin_mod_entry_fn>(dlsym(lib,"pengvin_mod_entry"));
    assert(modEntry&&!dlsym(lib,"vise_plugin_init"));             // PengVIn takes that name for an old mod
    dataFolder=std::filesystem::absolute(file).parent_path().string();
}
// The frame grab: one request at a time, answered by the next frame shown.
static std::mutex grabLock;static uint32_t grabAsked,grabReady;static hires::Image grabbed;static int grabs;
static uint32_t shownW,shownH;
static void present(const hires::Image& picture) {
    std::lock_guard guard(grabLock);
    shownW=uint32_t(picture.w);shownH=uint32_t(picture.h);
    if(!grabAsked) return;
    grabReady=grabAsked;grabAsked=0;
    grabbed=picture;if(++grabs%9==4) grabbed.size(0,0);            // now and then PengVIn cannot read a frame
    for(size_t i=0;i<grabbed.data.size();i+=4) std::swap(grabbed.data[i],grabbed.data[i+2]);
}
static vise_status_t startMod(const vise_host_api_v1* h,vise_plugin_info_v1*) {
    wanted=h;pv={};calls={};calls.size=sizeof calls;
    pv.abi_version=PENGVIN_MOD_ABI_VERSION;
    pv.size=h->abi_minor<6?uint32_t(offsetof(pengvin_host_api_t,detours)):uint32_t(sizeof pv);
    pv.title_base=uintptr_t(base);pv.title_timestamp=1794606036;pv.title_image_size=0xB200000;
    pv.data_dir={reinterpret_cast<const uint8_t*>(dataFolder.data()),dataFolder.size()};
    pv.log=[](uintptr_t,pengvin_log_level_t,pengvin_utf8_t t){wanted->log(nullptr,VISE_LOG_INFO,{reinterpret_cast<const char*>(t.data),t.len});};
    pv.natives.on_script_thread=[]{return true;};
    pv.natives.invoke=[](uint64_t hash,const uint64_t* args,size_t n,uint64_t* out,size_t cap) {
        vise_native_ctx_v1 c{};c.size=sizeof c;c.arg_count=uint32_t(n);memcpy(c.args,args,n*8);
        if(native(nullptr,hash,&c)!=VISE_OK) return false;
        assert(cap==4);memcpy(out,c.returns,32);return true;
    };
    pv.detours_more.original_bytes=[](uintptr_t,uintptr_t at,uint8_t* out,size_t n) {
        const auto rva=at-uintptr_t(base);
        memcpy(out,rva==0xABD500?collisionSaved:rva==0x4B913E0?sweepSaved:base+rva,n);return true;
    };
    pv.detours.install=[](uintptr_t,const pengvin_detour_desc_t* p,uint64_t* out)->uint32_t {
        assert(p->size==sizeof *p&&!p->flags&&!p->expected&&!p->expected_len);
        vise_hook_desc_v1 d{};d.size=sizeof d;d.target_rva=p->target-uintptr_t(base);d.detour=reinterpret_cast<void*>(p->detour);d.original=reinterpret_cast<void**>(p->out_original);
        vise_handle_t id{};if(addHook(nullptr,&d,&id)!=VISE_OK) return PENGVIN_HOOK_TAKEN;
        *out=id.id+1000;return PENGVIN_HOOK_OK;
    };
    pv.detours.remove=[](uintptr_t,uint64_t id)->uint32_t {return dropHook(nullptr,{uint32_t(id-1000),1})==VISE_OK?PENGVIN_HOOK_OK:PENGVIN_HOOK_NOT_FOUND;};
    pv.gpu_ext.card_grab_last_extent=[](uintptr_t,uint32_t* w,uint32_t* h){std::lock_guard guard(grabLock);*w=shownW;*h=shownH;return shownW>0;};
    pv.gpu_ext.card_grab_request_cropped=[](uintptr_t,uint32_t number,bool rect,const uint32_t (*)[4]){assert(number&&!rect);std::lock_guard guard(grabLock);grabAsked=number;};
    pv.gpu_ext.card_grab_has_ready=[](uintptr_t){std::lock_guard guard(grabLock);return grabReady!=0;};
    pv.gpu_ext.card_grab_take_cropped=[](uintptr_t,pengvin_card_grab_take_fn fn,uintptr_t user) {
        std::lock_guard guard(grabLock);if(!grabReady) return false;
        fn(user,grabReady,uint32_t(grabbed.w),uint32_t(grabbed.h),false,nullptr,grabbed.data.empty()?nullptr:grabbed.data.data(),grabbed.data.size());
        grabReady=0;return true;
    };
    if(!modEntry(&pv,&calls)) {assert(!calls.tick&&!calls.overlay);return VISE_ERR_INTERNAL;}
    assert(calls.tick&&calls.overlay&&calls.shutdown);
    ++ticks;++huds;
    tickFn=[](void*,double dt){static uint32_t n;calls.tick(calls.user,++n,dt,true);};
    // What it draws through PengVIn goes back to the test's collector.
    hudFn=[](void*,const vise_draw_api_v1* d) {
        pengvin_overlay_t o{};o.size=sizeof o;o.ctx=uintptr_t(d);o.width=d->viewport_width;o.height=d->viewport_height;
        o.rect=[](uintptr_t c,float x,float y,float w,float h,float r,float g,float b,float a,float round){auto to=reinterpret_cast<const vise_draw_api_v1*>(c);to->draw_rect(to->ctx,x,y,w,h,r,g,b,a,round);};
        o.measure=[](uintptr_t,pengvin_utf8_t s,float scale,float* w,float* h){*w=float(s.len)*8.f*scale;*h=20*scale;};
        o.text=[](uintptr_t c,float x,float y,pengvin_utf8_t s,float scale,float r,float g,float b,float a,int32_t align) {
            // By this font's measure the reference line (43 letters) is as long as the mod wants it.
            const float px=43*8.f*scale/20.764f;assert(px>20&&px<40);
            auto to=reinterpret_cast<const vise_draw_api_v1*>(c);to->draw_text_px(to->ctx,x,y,{reinterpret_cast<const char*>(s.data),s.len},px,0,r,g,b,a,align);
        };
        calls.overlay(calls.user,&o);
    };
    return VISE_OK;
}
static void stopMod(const vise_host_api_v1*) {calls.shutdown(calls.user);--ticks;--huds;}

// Reads the photo back: checks every checksum, then undoes compression and prediction.
static void readPng(const std::string& path,hires::Image& out) {
    std::ifstream f(path,std::ios::binary);std::string d((std::istreambuf_iterator<char>(f)),{});
    auto number=[&](size_t at){uint32_t v=0;for(int i=0;i<4;i++) v=v<<8|uint8_t(d[at+i]);return v;};
    assert(d.size()>50&&!d.compare(0,8,std::string("\x89PNG\r\n\x1a\n",8)));
    std::string packed;uint32_t w=0,h=0;bool end=false;
    for(size_t at=8;at<d.size();) {
        assert(!end);const uint32_t n=number(at);const std::string kind=d.substr(at+4,4);
        assert(at+12+n<=d.size()&&number(at+8+n)==crc32(0,reinterpret_cast<const uint8_t*>(&d[at+4]),n+4));
        if(kind=="IHDR") {w=number(at+8);h=number(at+12);assert(d[at+16]==8&&d[at+17]==2&&!d[at+18]&&!d[at+19]&&!d[at+20]);}
        if(kind=="IDAT") packed.append(d,at+8,n);
        end=kind=="IEND";at+=12+n;
    }
    assert(end&&w&&h);
    const size_t row=size_t(w)*3;std::vector<uint8_t> raw((row+1)*h);uLongf size=raw.size();
    assert(uncompress(raw.data(),&size,reinterpret_cast<const uint8_t*>(packed.data()),packed.size())==Z_OK&&size==raw.size());
    out.size(int(w),int(h));std::vector<uint8_t> above(row),now(row);
    for(uint32_t y=0;y<h;y++) {
        const uint8_t* p=&raw[y*(row+1)];const int kind=*p++;
        for(size_t x=0;x<row;x++) {
            const int a=x<3?0:now[x-3],b=above[x],c=x<3?0:above[x-3],q=a+b-c;
            const int pa=abs(q-a),pb=abs(q-b),pc=abs(q-c);
            const int g=kind==0?0:kind==1?a:kind==2?b:kind==3?(a+b)/2:pa<=pb&&pa<=pc?a:pb<=pc?b:c;
            now[x]=uint8_t(p[x]+g);
        }
        for(uint32_t x=0;x<w;x++) {uint8_t* to=out.at(int(x),int(y));to[0]=now[x*3+2];to[1]=now[x*3+1];to[2]=now[x*3];to[3]=255;}
        std::swap(above,now);
    }
}
