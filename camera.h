#pragma once
#include <types.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

struct Camera {
    Vector3 pos, rot;
    float fov = 50, speed = 4, focus = 5, clip = .05f, blur = 0;

    void fly(float forward, float right, float up, float dt) {
        constexpr float rad = .01745329252f;
        float pitch = rot.x * rad, yaw = rot.z * rad;
        float distance = speed * std::clamp(dt, 0.f, .05f) /
            std::max(1.f, std::sqrt(forward*forward + right*right + up*up));
        pos.x += distance * (right*std::cos(yaw) - forward*std::sin(yaw)*std::cos(pitch));
        pos.y += distance * (right*std::sin(yaw) + forward*std::cos(yaw)*std::cos(pitch));
        pos.z += distance * (up + forward*std::sin(pitch));
    }

    void encode(char (&out)[512]) const {
        sprintf_s(out, "v1 %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g",
            pos.x,pos.y,pos.z,rot.x,rot.y,rot.z,fov,speed,focus,clip,blur);
    }
    bool decode(const char* text) {
        Camera c;
        char extra[2];
        if (sscanf_s(text,"v1 %f %f %f %f %f %f %f %f %f %f %f %1s",
            &c.pos.x,&c.pos.y,&c.pos.z,&c.rot.x,&c.rot.y,&c.rot.z,
            &c.fov,&c.speed,&c.focus,&c.clip,&c.blur,extra,2u) != 11) return false;
        auto in=[](float x,float lo,float hi){ return x>=lo && x<=hi; };
        for(float x : {c.pos.x,c.pos.y,c.pos.z}) if(!in(x,-100000,100000)) return false;
        if(!in(c.rot.x,-90,90)||!in(c.rot.y,-180,180)||!in(c.rot.z,-180,180)||
           !in(c.fov,5,150)||!in(c.speed,.1f,100)||!in(c.focus,.1f,500)||
           !in(c.clip,.01f,1)||!in(c.blur,0,1)) return false;
        *this=c;
        return true;
    }
};
