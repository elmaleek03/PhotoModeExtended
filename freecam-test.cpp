#define PHOTO_VISE
#include "photo.cpp"
#include <cassert>

static int clockMs=0,created=0,destroyed=0;
static bool render=false,playerReady=false;
static bool paused=false,playerControl=true;
static XINPUT_STATE padState{};
static DWORD WINAPI fakeRead(DWORD index,XINPUT_STATE* result) {
    if(index) return ERROR_DEVICE_NOT_CONNECTED;
    *result=padState;return ERROR_SUCCESS;
}
static Vector3 position{},rotation{};
static vise_status_t game(void*,uint64_t id,vise_native_ctx_v1* call) {
    call->return_count=2;
    auto& out=call->returns[0];
    switch(id) {
    case 0xD74E21B50513F772ull:paused=call->args[0]!=0;break;
    case 0xBF3072E0CFFAE89Eull:out=playerControl;break;
    case 0xD9EE36D7A7D55161ull:playerControl=call->args[1]!=0;break;
    case 0x582C0998B0981713ull:out=clockMs;break;
    case 0x6471F11FF69D8A77ull:out=playerReady;break;
    case 0xD1F0E9882BD42914ull:out=1;break;
    case 0xD81D29F467466460ull:assert(call->args[0]==0x019286A9);++created;out=0;break;
    case 0x89B028FBEAC52BA8ull:out=created>destroyed;break;
    case 0x3AC92C60BBEA0759ull:out=render;break;
    case 0x611B6219061182BEull:memcpy(&position,call->args+1,sizeof position);break;
    case 0xF52878E69C20597Eull:memcpy(&rotation,call->args+1,sizeof rotation);break;
    case 0x2802AEBAB1981F49ull:++destroyed;break;
    }
    return VISE_OK;
}
int main() {
    auto file=fs::temp_directory_path()/("pme-"+std::to_string(GetCurrentProcessId())+".png");
    BYTE pixels[32]{};
    assert(!photoCapture::encode(file,pixels,16,2,2));
    memset(pixels,255,sizeof pixels);pixels[3]=0;pixels[12]=0;
    assert(!photoCapture::encode(file,pixels,16,2,2) && !fs::exists(file));
    pixels[16]=0;pixels[17]=0;
    assert(photoCapture::encode(file,pixels,16,2,2));
    Gdiplus::GdiplusStartupInput init;
    ULONG_PTR token=0;
    assert(Gdiplus::GdiplusStartup(&token,&init,nullptr)==Gdiplus::Ok);
    {
        Gdiplus::Bitmap result(file.c_str());
        Gdiplus::Color color;
        assert(result.GetWidth()==2 && result.GetHeight()==2);
        assert(result.GetPixel(0,1,&color)==Gdiplus::Ok && color.GetValue()==0xffff0000);
    }
    Gdiplus::GdiplusShutdown(token);
    fs::remove(file);
    puts("White/black rejection, stride, color and PNG round trip passed.");
    fixedTicks=true;
    controller().list=nullptr;controller().raw=fakeRead;
    padState.Gamepad.wButtons=XINPUT_GAMEPAD_B;
    vise_host_api_v1 h{};host=&h;h.invoke_native=game;
    h.log=[](void*,vise_log_level_t,vise_str_view_t msg){puts(msg.data);};
    selectPhoto(nullptr,{});
    auto step=[](int ms){tickFrame(nullptr,ms,.025f);};
    step(100);step(1000);step(2000);
    assert(!created && start.waiting);
    clockMs=1;step(2025);clockMs=2;step(2050);
    assert(!created);
    playerReady=true;step(2075);step(2100);
    assert(created==1 && session.cam==0 && !start.confirmed);
    assert(!paused&&!playerControl);
    padState.Gamepad.wButtons=0;
    render=true;keyboard(nullptr,'W',1,0);step(2125);
    assert(start.confirmed && paused && position.y>0 && !shown.empty());
    auto before=position;
    keyboard(nullptr,'W',0,0);keyboard(nullptr,'J',1,0);step(2150);
    assert(rotation.z>0 && position.x==before.x && position.y==before.y && position.z==before.z);
    keyboard(nullptr,'J',0,0);
    auto& pad=padState.Gamepad;
    pad.sThumbLX=28000;pad.sThumbRX=19000;pad.bRightTrigger=255;
    pad.wButtons=XINPUT_GAMEPAD_RIGHT_SHOULDER;step(2175);
    assert(session.tab==1 && position.x>before.x && position.z>before.z && rotation.z<.03f);
    pad={};pad.wButtons=XINPUT_GAMEPAD_DPAD_RIGHT;step(2180);
    assert(session.c.fov==51 && paused && !playerControl);
    pad.wButtons=XINPUT_GAMEPAD_RIGHT_THUMB;step(2185);assert(!paused);
    step(2186);assert(!paused);
    pad.wButtons=0;step(2187);pad.wButtons=XINPUT_GAMEPAD_RIGHT_THUMB;step(2188);assert(paused);
    pad.wButtons=XINPUT_GAMEPAD_B;step(2190);
    assert(destroyed==1 && session.cam<0 && !paused && playerControl);
    puts("Gamepad activation debounce, analog travel, tabs, zoom, freeze toggle and restoration passed.");
    selectPhoto(nullptr,{});step(2200);step(15000);
    assert(!start.waiting && created==1);
    puts("Delayed start, handle zero, render confirmation, free translation, in-place yaw, exit and timeout passed.");
}
