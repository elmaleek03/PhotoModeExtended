// The invented scene of the photo tests, one row of pixels at a time. In a file of its own because
// it is compiled for speed with loose maths, which the mod and the game's code must not get.
// It is drawn between two camera frames, and the mod takes 400 ms without one as Photo Mode closed.
#include <cmath>
#include <cstdint>

namespace {
// Fine lines, letters-like blocks and smooth shading, as a function of direction only.
inline float hash(int x,int y) {uint32_t n=uint32_t(x)*374761393u+uint32_t(y)*668265263u;n=(n^(n>>13))*1274126177u;return float(int((n^(n>>16))&255))/255;}
inline void scene(float dx,float dy,float dz,float& r,float& g,float& b) {
    const float a=dx/dy,e=dz/dy;
    const float blocks=hash(int(std::floor(a*260)),int(std::floor(e*260))),coarse=hash(int(std::floor(a*30)),int(std::floor(e*30)));
    const float line=std::fabs(std::sin(a*500+e*210))<.25f?0.f:1.f;
    const float ground=e<-.12f?.55f:1.f;
    r+=(60+90*coarse+70*blocks*line)*ground;g+=(50+60*coarse+100*blocks)*ground;b+=(70+50*std::sin(a*9)+80*blocks*line)*ground;
}
inline uint8_t byte(float v) {v+=.5f;return uint8_t(v<0?0:v>255?255:v);}
}
// axes: right, front, up.
void testSceneRow(const float (&axes)[9],float tanX,float tanY,int w,int h,int y,float gain,float vignette,float soft,float pixel,uint8_t* out) {
    const float *right=axes,*front=axes+3,*up=axes+6;
    const float v0=1-2*(float(y)+.5f)/float(h);
    for(int x=0;x<w;x++,out+=4) {
        const float u0=2*(float(x)+.5f)/float(w)-1;
        // Pixels are averages over their own area. The far left is out of focus: a wider average.
        const float midX=front[0]+right[0]*u0*tanX+up[0]*v0*tanY,midY=front[1]+right[1]*u0*tanX+up[1]*v0*tanY;
        const float spread=soft>0&&midX/midY<-.35f?soft:pixel;const int n=spread>1?12:4,all=n*n;
        float us[144],vs[144];
        for(int j=0;j<n;j++) for(int i=0;i<n;i++) {
            us[j*n+i]=(u0+2*spread*((float(i)+.5f)/float(n)-.5f)/float(w))*tanX;
            vs[j*n+i]=(v0+2*spread*((float(j)+.5f)/float(n)-.5f)/float(h))*tanY;
        }
        float r=0,g=0,b=0;
        for(int i=0;i<all;i++) scene(front[0]+right[0]*us[i]+up[0]*vs[i],front[1]+right[1]*us[i]+up[1]*vs[i],front[2]+right[2]*us[i]+up[2]*vs[i],r,g,b);
        const float shade=gain*(1-vignette*(u0*u0+v0*v0)/2)/float(all);
        out[0]=byte(r*shade);out[1]=byte(g*shade);out[2]=byte(b*shade);
    }
}
