#include "camera.h"
#include "photo_order.h"
#include <cassert>
int main() {
    struct Row { int id; bool afterPhoto; };
    for(int special=0;special<4;special++) {
        Row rows[]={{1,false},{2,false},{3,false},{4,false}};
        rows[special].afterPhoto=true;
        auto p=makeOrder(rows,4,5);
        assert(p.slot[special]==5 && p.settings==6);
        int next=7;
        for(int i=0;i<4;i++) if(i!=special) assert(p.slot[i]==next++);
        auto fallback=makeOrder(rows,-1,5);
        assert(fallback.special==-1 && fallback.settings==5 && fallback.slot[special]==6+special);
    }
    Row mixed[]={{0,false},{2,true},{0,false},{4,false}};
    auto p=makeOrder(mixed,5,7);
    assert(p.slot[0]==-1 && p.slot[1]==6 && p.settings==8 && p.slot[3]==9);
    puts("Pause row placement, registration order, gaps and fallback passed.");
    Camera a;
    a.fly(1,0,0,1);
    assert(std::abs(a.pos.y-.2f)<.0001f);
    a.rot.z=90;
    a.fly(1,0,0,.025f);
    assert(std::abs(a.pos.x+.1f)<.0001f);
    a.rot.x=90;
    a.fly(1,0,0,.025f);
    assert(std::abs(a.pos.z-.1f)<.0001f);
    char record[512];
    a.fov=14.73f;
    a.encode(record);
    Camera b;
    assert(b.decode(record) && b.fov==a.fov && b.pos.x==a.pos.x && b.rot.z==90);
    assert(!b.decode("v1 nan 1 1 1 1 1 50 1 2 1 0"));
    assert(!b.decode("v1 1 1 1 1 1 1 0 1 2 1 0"));
    assert(!b.decode("v1 1 2 3") && b.fov==a.fov);
    puts("Camera movement, timing and preset checks passed.");
}
