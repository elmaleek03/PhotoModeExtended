#include <windows.h>
#include <vise.h>
#include <cassert>
#include <cstdio>
#include <string>
static vise_pause_select_fn selectRow;
static int live=0, calls=0;
static bool fail=false;
static vise_status_t add(vise_handle_t* id) {*id={unsigned(++live),1};return VISE_OK;}
static vise_status_t drop(void*,vise_handle_t id) {assert(id.id);--live;return VISE_OK;}
int main() {
    auto m=LoadLibraryW(L"vise-package\\plugins\\PhotoModeExtended.asi");assert(m);
    auto init=reinterpret_cast<vise_plugin_entry_fn>(GetProcAddress(m,"vise_plugin_init"));
    auto stop=reinterpret_cast<vise_plugin_shutdown_fn>(GetProcAddress(m,"vise_plugin_shutdown"));
    assert(init&&stop);
    vise_host_api_v1 h{};h.size=sizeof h;h.abi_major=1;h.abi_minor=5;
    h.log=[](void*,vise_log_level_t,vise_str_view_t s){printf("%.*s\n",int(s.len),s.data);};
    h.register_tick=[](void*,vise_tick_fn,void*,vise_handle_t* id){return add(id);};
    h.register_key=[](void*,vise_key_fn,void*,vise_handle_t* id){return add(id);};
    h.register_hud=[](void*,vise_hud_fn,void*,vise_handle_t* id){return add(id);};
    h.register_pause_entry=[](void*,const vise_pause_entry_desc_v1* row,vise_handle_t* id){
        assert(std::string(row->label.data,row->label.len)=="Photo Mode Extended");
        assert(row->size==VISE_PAUSE_ENTRY_DESC_V15_SIZE);
        if(fail) return VISE_ERR_UNAVAILABLE;
        selectRow=row->on_select;return add(id);
    };
    h.unregister_tick=h.unregister_key=h.unregister_hud=h.unregister_pause_entry=drop;
    h.invoke_native=[](void*,uint64_t,vise_native_ctx_v1*){++calls;return VISE_ERR_NOT_SUPPORTED;};
    vise_plugin_info_v1 info{};
    for(int version : {5,10}) {
        h.abi_minor=uint16_t(version);
        assert(init(&h,&info)==VISE_OK && live==4);
        assert(selectRow(nullptr,{4,1})==1 && calls==0);
        stop(&h);assert(live==0);
    }
    fail=true;
    assert(init(&h,&info)==VISE_ERR_UNAVAILABLE && live==0);
    FreeLibrary(m);
    puts("VISE ASI load, registration, selection, cleanup and rejected-row rollback passed.");
}
