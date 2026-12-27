#define NOMINMAX
#include <windows.h>
#ifdef PHOTO_VISE
#include <Xinput.h>
#include "vise_bridge.h"
#include <vise_wrappers.h>
#else
#include <natives.h>
#endif
#include <atomic>
#include <chrono>
#include <string>
#include <filesystem>
#include "camera.h"

namespace fs = std::filesystem;
namespace {
#ifndef PHOTO_VISE
HMODULE module;
std::atomic<bool> requested{};
#endif
fs::path folder;
bool held[256]{}, pressed[256]{};
#ifdef PHOTO_VISE
#include "controller.h"
#endif
#ifndef PHOTO_VISE
void key(DWORD vk, WORD, BYTE, BOOL, BOOL, BOOL, BOOL up) {
    if (vk >= 256) return;
    if (!up && !held[vk]) pressed[vk]=true;
    held[vk]=!up;
}
void selectPhoto(int,void*) { requested.store(true); }
#endif
Hash hashName(const char* name) {
    Hash h=0;
    for(;*name;name++) {
        h+=static_cast<unsigned char>(*name);
        h+=h<<10; h^=h>>6;
    }
    h+=h<<3; h^=h>>11; return h+(h<<15);
}
const char* message="";
ULONGLONG until=0;
void notify(const char* text) { message=text; until=GetTickCount64()+2500; }
int shot=0;
#ifdef PHOTO_VISE
void capture() { shot=3; }
#else
void capture() {
    if(shot) return;
    auto file=folder/("Photo-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+".png");
    shot=captureScreen(file.u8string().c_str(),FALSE);
    if(!shot) notify("Capture unavailable  /  Check ViceHook.log");
}
#endif
const char* weatherNames[]={"Original","Sunny","Clear","Fog","Rain","Thunderstorm","Tropical storm"};
const char* weatherKeys[]={"","sunny","am_clear","fog","am_heavyrain","am_thunder_storm","am_tropical_storm"};
const char* poseNames[]={"Off","Arms crossed","Selfie","Stretch","Meditate","Yoga"};
const Hash poses[]={0,0x240964F6,0x966B6182,0xD9FB3C93,0x49A7A885,0xEF7C9ECA};
const char* faceNames[]={"Off","Smile","Excited","Angry","Pucker"};
const char* faceClips[]={"","smile_01_loop","excited_01_loop","fake_angry_01_loop","pucker_kiss_01_loop"};
const char* tabs[]={"CAMERA","LENS","CHARACTER","WORLD","PRESETS"};
const char* labels[][5]={{"Move speed","Roll","Near clip","Recenter"},
    {"Field of view","Focus distance","Motion blur"},
    {"Visibility","Heading","Pose","Expression"},
    {"Time of day","Freeze world","Weather","Slow motion"},
    {"Camera slot","Save camera","Load camera"}};
const int counts[]={4,3,4,4,3};
int wrap(int v,int n) { return (v+n)%n; }
struct Session {
    Camera c,initial;
    Ped ped;
    int cam=-1,owner=0,tab=0,row=0,slot=1,weather=0,pose=0,face=0;
    int minutes=0,startMinutes=0,seconds=0,dict=0,clip=0;
    Hash sky=0;
    float heading=0,startHeading=0;
    bool visible=false,startVisible=false,hidden=false,hold=false,slow=false,timeChanged=false;
    ULONGLONG loadDeadline=0,repeat=0;
#ifdef PHOTO_VISE
    Controls controls;
    bool ownsControl=false;
    void freeze(bool on) {
        if(on==hold) return;
        if(on&&!fixedTicks) {notify("Freeze requires game_tick = fixed in vise.ini");return;}
        if(on && slow) {MISC::SET_TIME_SCALE(1.f);slow=false;}
        MISC::SET_GAME_PAUSED(on);
        hold=on;
        logLine(on?"PhotoModeExtended: world pause requested":"PhotoModeExtended: world resumed");
    }
    void suppress() {
        if(vh::invoke<BOOL>(0xBF3072E0CFFAE89Eull,0)) {
            vh::invoke<void>(0xD9EE36D7A7D55161ull,0,FALSE,0);
            ownsControl=true;
        }
        const auto& device=controller();
        if(device.block) device.block(1|2|4);
        for(auto input : {"input_move_lr","input_move_ud","input_move_up_only","input_move_down_only","input_move_left_only","input_move_right_only","input_look_lr","input_look_ud","input_sprint","input_jump","input_duck","input_enter","input_attack","input_attack2","input_aim","input_reload","input_cover","input_context","input_melee_attack_light","input_melee_attack_heavy","input_select_weapon","input_weapon_wheel_ud","input_weapon_wheel_lr","input_phone","input_character_wheel","input_replay_start_stop_recording","input_vehicle_exit","input_veh_exit","input_veh_accelerate","input_veh_brake","input_veh_move_lr","input_veh_move_ud","input_veh_handbrake","input_veh_horn","input_veh_attack","input_veh_aim","input_veh_change_radio_station","input_frontend_accept","input_frontend_cancel","input_frontend_up","input_frontend_down","input_frontend_left","input_frontend_right"})
            vh::invoke<void>(0xF863094301664992ull,0,hashName(input),TRUE);
    }
#endif

    void open() {
        *this=Session{};
        ped=PLAYER::PLAYER_PED_ID();
        if(!ped.valid()||!ENTITY::DOES_ENTITY_EXIST(ped)||ENTITY::IS_ENTITY_DEAD(ped)||CAM::IS_SCREEN_FADED_OUT()) {
            notify("Return to live gameplay to open Photo Mode"); return;
        }
        c.pos=CAM::GET_GAMEPLAY_CAM_COORD();
        auto rotation=CAM::GET_GAMEPLAY_CAM_ROT(2);
        constexpr float degrees=57.29577951f;
        c.rot={rotation.x*degrees,rotation.y*degrees,rotation.z*degrees};
        for(float v:{c.pos.x,c.pos.y,c.pos.z,rotation.x,rotation.y,rotation.z}) {
            if(!std::isfinite(v)) {notify("Invalid camera coordinates");return;}
        }
        float fov=CAM::GET_GAMEPLAY_CAM_FOV();
        c.fov=fov>=5 && fov<=150 ? fov : 50.f;
        c.rot.z=std::remainder(c.rot.z,360.f);
        initial=c;
        cam=CAM::CREATE_CAMERA_WITH_PARAMS(hashName("default_scripted_camera"),c.pos,rotation,c.fov,TRUE,2);
        if(cam<0||!CAM::DOES_CAM_EXIST(cam)) {
            cam=CAM::CREATE_CAMERA(hashName("default_animated_camera"),TRUE);
            if(cam<0||!CAM::DOES_CAM_EXIST(cam)) { cam=-1; notify("Camera creation failed"); return; }
            CAM::SET_CAM_COORD(cam,c.pos,FALSE);
            CAM::SET_CAM_ROT(cam,rotation,2,FALSE);
            CAM::SET_CAM_FOV(cam,c.fov);
        }
        CAM::SET_CAM_ACTIVE(cam,TRUE);
#ifndef PHOTO_VISE
        owner=inputOwnerPush(module,"Photo Mode Extended",VH_BLOCK_KEYBOARD|VH_BLOCK_MOUSE|VH_BLOCK_PAD_NAV);
        if(!owner) { CAM::DESTROY_CAM(cam,FALSE); cam=-1; return; }
#endif
        visible=startVisible=ENTITY::IS_ENTITY_VISIBLE(ped)!=0;
        heading=startHeading=ENTITY::GET_ENTITY_HEADING(ped);
        minutes=startMinutes=CLOCK::GET_CLOCK_HOURS()*60+CLOCK::GET_CLOCK_MINUTES();
        seconds=CLOCK::GET_CLOCK_SECONDS(); sky=MISC::GET_PREV_WEATHER_TYPE_HASH_NAME();
        CAM::RENDER_SCRIPT_CAMS(TRUE,FALSE,0,TRUE,FALSE,0);
#ifdef PHOTO_VISE
        suppress();
#endif
    }
    void setWeather(int index) {
        if(!sky) { notify("Weather unavailable"); return; }
        weather=index;
        MISC::SET_WEATHER_TYPE(index?hashName(weatherKeys[index]):sky,TRUE,TRUE,TRUE,0.f,TRUE,FALSE);
        if(!index) MISC::CLEAR_WEATHER_TYPE_PERSIST();
    }
    void stopPose() {
        if(pose && PED::IS_PED_USING_SCENARIO_HASH(ped,poses[pose])) TASK::CLEAR_PED_TASKS(ped,TRUE,FALSE);
    }
    void releaseFace() {
        if(dict) STREAMING::REMOVE_ANIM_DICT(dict);
        dict=clip=0;
    }
    void expression(int next) {
        if(face) PED::CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(ped);
        releaseFace(); face=next;
        if(!face) return;
        bool male=PED::IS_PED_MALE(ped)!=0;
        dict=int(hashName(male?"face@face_human@jason@selfies@loop":"face@face_human@lucia@selfies@loop"));
        std::string name=male?"ja_":"lu_";
        clip=int(hashName((name+faceClips[face]).c_str()));
        STREAMING::REQUEST_ANIM_DICT(dict); loadDeadline=GetTickCount64()+3000;
    }
    void close() {
#ifdef PHOTO_VISE
        freeze(false);
        if(ownsControl) {vh::invoke<void>(0xD9EE36D7A7D55161ull,0,TRUE,0);ownsControl=false;}
#endif
        if(CAM::DOES_CAM_EXIST(cam)) {
            if(CAM::IS_CAM_RENDERING(cam)) CAM::RENDER_SCRIPT_CAMS(FALSE,FALSE,0,TRUE,FALSE,0);
            CAM::DESTROY_CAM(cam,FALSE);
        }
        STREAMING::CLEAR_FOCUS();
        if(ENTITY::DOES_ENTITY_EXIST(ped)) {
            stopPose();
            if(face) PED::CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(ped);
            if(visible!=startVisible) ENTITY::SET_ENTITY_VISIBLE(ped,startVisible);
            if(heading!=startHeading) ENTITY::SET_ENTITY_HEADING(ped,startHeading);
        }
        releaseFace();
        if(timeChanged) CLOCK::SET_CLOCK_TIME(startMinutes/60,startMinutes%60,seconds,FALSE);
        if(hold) CLOCK::PAUSE_CLOCK(FALSE,FALSE);
        if(slow) MISC::SET_TIME_SCALE(1.f);
        if(weather) setWeather(0);
#ifndef PHOTO_VISE
        inputOwnerPop(owner);
#endif
        cam=-1;
    }
    void preset(bool save) {
        auto path=folder/L"Cameras.ini";
        auto name=std::to_wstring(slot);
        char text[512]{};
        if(save) {
            c.encode(text);
            std::wstring value(text,text+strlen(text));
            notify(WritePrivateProfileStringW(L"Camera",name.c_str(),value.c_str(),path.c_str())?"Camera saved":"Cannot write preset");
        } else {
            wchar_t value[512]{};
            GetPrivateProfileStringW(L"Camera",name.c_str(),L"",value,512,path.c_str());
            WideCharToMultiByte(CP_UTF8,0,value,-1,text,sizeof text,nullptr,nullptr);
            notify(c.decode(text)?"Camera loaded":"Empty or invalid preset");
        }
    }
    void edit(int d,bool accept) {
        if(accept) {
            if(tab==0 && row==3) c=initial;
            if(tab==4 && row) preset(row==1);
            return;
        }
        if(!d) return;
        switch(tab*10+row) {
        case 0:c.speed=std::clamp(c.speed*(d>0?1.25f:.8f),.1f,100.f);break;
        case 1:c.rot.y=std::remainder(c.rot.y+d*1.f,360.f);break;
        case 2:c.clip=std::clamp(c.clip+d*.01f,.01f,1.f);break;
        case 10:c.fov=std::clamp(c.fov+d*1.f,5.f,150.f);break;
        case 11:c.focus=std::clamp(c.focus*(d>0?1.1f:1.f/1.1f),.1f,500.f);break;
        case 12:c.blur=std::clamp(c.blur+d*.05f,0.f,1.f);break;
        case 20:visible=!visible; ENTITY::SET_ENTITY_VISIBLE(ped,visible);break;
        case 21:case 22:
            if(PED::IS_PED_IN_ANY_VEHICLE(ped,FALSE,FALSE,FALSE)) { notify("On foot only"); break; }
            if(row==1) {
                heading=std::fmod(heading+360.f+d*5.f,360.f); ENTITY::SET_ENTITY_HEADING(ped,heading);
            } else {
                stopPose(); pose=wrap(pose+d,6);
                if(pose) TASK::TASK_START_SCENARIO_IN_PLACE_HASH(ped,poses[pose],-1,TRUE,0,heading,FALSE);
            }
            break;
        case 23:expression(wrap(face+d,5));break;
        case 30:minutes=wrap(minutes+d*10,1440); timeChanged=true;
            CLOCK::SET_CLOCK_TIME(minutes/60,minutes%60,0,FALSE);break;
#ifdef PHOTO_VISE
        case 31:freeze(!hold);break;
#else
        case 31:hold=!hold; CLOCK::PAUSE_CLOCK(hold,FALSE);break;
#endif
        case 32:setWeather(wrap(weather+d,7));break;
        case 33:
#ifdef PHOTO_VISE
            if(hold) freeze(false);
#endif
            slow=!slow; MISC::SET_TIME_SCALE(slow?.05f:1.f);break;
        case 40:slot=1+wrap(slot-1+d,10);break;
        }
    }
    void draw() {
        char val[4][48]{};
        auto flag=[](bool b){return b?"On":"Off";};
        switch(tab) {
        case 0:sprintf_s(val[0],"%.1f m/s",c.speed);sprintf_s(val[1],"%.0f deg",c.rot.y);
            sprintf_s(val[2],"%.2f m",c.clip);strcpy_s(val[3],"Enter");break;
        case 1:sprintf_s(val[0],"%.0f deg",c.fov);sprintf_s(val[1],"%.2f m",c.focus);
            sprintf_s(val[2],"%.0f%%",100*c.blur);break;
        case 2:strcpy_s(val[0],visible?"Visible":"Hidden");sprintf_s(val[1],"%.0f deg",heading);
            strcpy_s(val[2],poseNames[pose]);strcpy_s(val[3],faceNames[face]);break;
        case 3:sprintf_s(val[0],"%02d:%02d",minutes/60,minutes%60);strcpy_s(val[1],flag(hold));
            strcpy_s(val[2],weatherNames[weather]);strcpy_s(val[3],flag(slow));break;
        case 4:sprintf_s(val[0],"%02d / 10",slot);strcpy_s(val[1],"Enter");strcpy_s(val[2],"Enter");break;
        }
        bool pad=false;
#ifdef PHOTO_VISE
        pad=controls.usingPad;
#endif
        if(pad && tab==0) strcpy_s(val[3],"Cross");
        if(pad && tab==4) {strcpy_s(val[1],"Cross");strcpy_s(val[2],"Cross");}
        constexpr unsigned white=0xffffffff, mint=0x84f3d5ff, dark=0x10141de8;
        drawRect(.735f,.064f,.235f,.104f,dark);
        drawText("FREE CAM",.745f,.072f,.031f,white,0);
        drawText(hold?"FROZEN":slow?"SLOW":"LIVE",.96f,.078f,.021f,mint,2);
        drawText(tabs[tab],.745f,.124f,.024f,mint,0);
        drawText(pad?"L1   /   R1":"Q   /   E",.96f,.124f,.022f,white,2);
        for(int i=0;i<counts[tab];i++) {
            float y=.172f+.054f*i;
            drawRect(.735f,y,.235f,.052f,i==row?mint:dark);
            drawText(labels[tab][i],.745f,y+.01f,.024f,i==row?dark:white,0);
            drawText(val[i],.96f,y+.01f,.023f,i==row?dark:white,2);
        }
        drawRect(.735f,.394f,.235f,.138f,dark);
        drawText(pad?"D-pad  Adjust     Cross  Select":"Arrows  Adjust     Enter  Select",.745f,.404f,.022f,white,0);
        drawText(pad?"L2 / R2  Height     R3  Freeze":"R / F  Height     T  Freeze",.745f,.446f,.022f,white,0);
        drawText(pad?"Triangle  Photo    Circle  Exit":"Space  Photo    Backspace  Exit",.745f,.488f,.022f,white,0);
    }
    void update(float dt) {
        if(PLAYER::PLAYER_PED_ID()!=ped||!ENTITY::DOES_ENTITY_EXIST(ped)||ENTITY::IS_ENTITY_DEAD(ped)||
           !CAM::DOES_CAM_EXIST(cam)) {close();return;}
        float pitch=float(held['I']-held['K']),yaw=float(held['J']-held['L']);
        float forward=float(held['W']-held['S']),right=float(held['D']-held['A']);
#ifdef PHOTO_VISE
        bool wasConnected=controls.pad.connected;
        controls.read(controller().poll(),GetTickCount64());
        if(controls.pad.connected!=wasConnected) logLine(controls.pad.connected?"PhotoModeExtended: gamepad connected":"PhotoModeExtended: gamepad disconnected");
        for(bool p:pressed) if(p) controls.usingPad=false;
        controls.mapKeys();
        if(pressed['T']) freeze(!hold);
        auto axis=[](const char* input) {
            auto id=hashName(input);
            float v=PAD::GET_CONTROL_UNBOUND_NORMAL(0,id);
            if(!std::isfinite(v)||std::abs(v)<.01f) v=PAD::GET_CONTROL_NORMAL(0,id);
            return std::isfinite(v)&&std::abs(v)>.08f?std::clamp(v,-1.f,1.f):0.f;
        };
        auto& pad=controls.pad;
        if(!pitch) pitch=pad.ry?pad.ry:-axis("input_look_ud");
        if(!yaw) yaw=pad.rx?-pad.rx:-axis("input_look_lr");
        if(!forward) forward=pad.connected?pad.y:-axis("input_move_ud");
        if(!right) right=pad.connected?pad.x:axis("input_move_lr");
        suppress();
#else
        if(!inputOwnerIsTop(owner)) return;
#endif
        if(pressed[VK_BACK]||pressed[VK_GAMEPAD_B]) {close();return;}
        if(pressed['H']) hidden=!hidden;
        if(clip) {
            if(STREAMING::HAS_ANIM_DICT_LOADED(dict)) { PED::PLAY_FACIAL_ANIM(ped,clip,dict); clip=0; }
            else if(GetTickCount64()>loadDeadline) { releaseFace(); face=0; notify("Expression unavailable"); }
        }
        if(!hidden) {
            int page=pressed['E']-pressed['Q'];
            if(page) {tab=wrap(tab+page,5); row=0;}
            row=wrap(row+(pressed[VK_DOWN]||pressed[VK_GAMEPAD_DPAD_DOWN])-(pressed[VK_UP]||pressed[VK_GAMEPAD_DPAD_UP]),counts[tab]);
            int d=(pressed[VK_RIGHT]||pressed[VK_GAMEPAD_DPAD_RIGHT])-(pressed[VK_LEFT]||pressed[VK_GAMEPAD_DPAD_LEFT]);
            auto now=GetTickCount64();
            if(d) repeat=now+350;
            else if(now>=repeat && (tab<2||(tab==2&&row==1)||(tab==3&&row==0))) {
                d=held[VK_RIGHT]-held[VK_LEFT];repeat=now+60;
            }
            edit(d,pressed[VK_RETURN]||pressed[VK_GAMEPAD_A]);
        }
        float turn=dt*(held[VK_SHIFT]?20.f:70.f);
        c.rot.x=std::clamp(c.rot.x+turn*pitch,-89.9f,89.9f);
        c.rot.z=std::remainder(c.rot.z+turn*yaw,360.f);
        float up=float(held['R']-held['F']);
#ifdef PHOTO_VISE
        if(!up) up=pad.r-pad.l;
#endif
        c.fly(forward,right,up,held[VK_SHIFT]?dt*.2f:dt);
        constexpr float rad=.01745329252f;
        CAM::SET_CAM_COORD(cam,c.pos,FALSE);
        CAM::SET_CAM_ROT(cam,{c.rot.x*rad,c.rot.y*rad,c.rot.z*rad},2,FALSE);
        CAM::SET_CAM_FOV(cam,c.fov); CAM::SET_CAM_NEAR_CLIP(cam,c.clip);
        CAM::_SET_CAM_FOCUS_DISTANCE(cam,c.focus); CAM::SET_CAM_MOTION_BLUR_STRENGTH(cam,c.blur);
        STREAMING::SET_FOCUS_POS_AND_VEL(c.pos,{});
        if(pressed[VK_SPACE] && !shot) capture();
        if(!hidden&&!shot) draw();
    }
};

#ifdef PHOTO_VISE
}
#include "vise_plugin.h"
#else
void run() {
    wchar_t local[32768]{};
    auto len=GetEnvironmentVariableW(L"LOCALAPPDATA",local,32768);
    if(!len||len>=32768||getGameVersion()!=1794606036u) {for(;;) WAIT(1000);}
    folder=fs::path(local)/L"PhotoModeExtended";
    std::error_code ec;
    fs::create_directories(folder,ec);
    int pauseRow=pauseRowAdd("Photo Mode Extended","Back out to gameplay to open the camera. Exit with Backspace or controller B.",selectPhoto,nullptr);
    if(!pauseRow) notify("Photo Mode Extended: pause row unavailable");
    Session session;
    auto last=GetTickCount64();
    for(;;) {
        WAIT(0);
        auto now=GetTickCount64();
        float dt=std::min(.05f,float(now-last)*.001f); last=now;
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid!=GetCurrentProcessId()) {
            memset(held,0,sizeof held); memset(pressed,0,sizeof pressed); continue;
        }
        if(shot) {
            int state=captureScreenState(shot);
            if(state) {shot=0;notify(state==1?"PNG saved":"PNG capture failed");}
        }
        VhPauseRowInfo info{};
        bool menu=requested.load() && pauseRowInfo(pauseRow,&info) && !info.pageOpen;
        if(menu) {
            requested.store(false);
            if(session.cam<0 && !inputOwnerTop(nullptr,0)) session.open();
            else if(session.cam<0) notify("Close the other menu and select Photo Mode Extended again");
        }
        else if(session.cam>=0) session.update(dt);
        if(now<until&&!shot) drawText(message,.5f,.06f,.025f,0xffffffff,1);
        memset(pressed,0,sizeof pressed);
    }
}
}
// Identifies this plugin to the optional ordered-row runtime without matching other plugins by caption.
extern "C" __declspec(dllexport) void PhotoModeExtendedEntry() {}
BOOL WINAPI DllMain(HMODULE self,DWORD reason,LPVOID reserved) {
    if(reason==DLL_PROCESS_ATTACH) {
        module=self; keyboardHandlerRegister(key); scriptRegister(self,run);
    } else if(reason==DLL_PROCESS_DETACH && !reserved) {
        keyboardHandlerUnregister(key); scriptUnregister(self);
    }
    return TRUE;
}
#endif
