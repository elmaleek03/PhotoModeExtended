// An invented scene that is only a function of the view direction, for the photo tests.
#pragma once
#include "hires.h"
void testSceneRow(const float (&axes)[9],float tanX,float tanY,int w,int h,int y,float gain,float vignette,float soft,float pixel,uint8_t* out);  // test-scene.cpp
namespace testScene {
using namespace hires;
inline Image shoot(const Basis& b,float tanX,float tanY,int w,int h,float gain,float vignette,float soft,float pixel=1) {
    Image out;out.size(w,h);
    const float axes[9]={b.right.x,b.right.y,b.right.z,b.front.x,b.front.y,b.front.z,b.up.x,b.up.y,b.up.z};
    rows(h,[&](int y){testSceneRow(axes,tanX,tanY,w,h,y,gain,vignette,soft,pixel,out.at(0,y));});
    return out;
}
// Mean error over a part of the picture, 0 to 255.
inline double error(const Image& a,const Image& b,float x0,float x1) {
    double sum=0;size_t n=0;
    for(int y=0;y<a.h;y+=2) for(int x=int(float(a.w)*x0);x<int(float(a.w)*x1);x+=2) {for(int c=0;c<3;c++) sum+=std::abs(a.at(x,y)[c]-b.at(x,y)[c]);n+=3;}
    return sum/double(n);
}
}
