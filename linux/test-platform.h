// The Windows calls native-test.cpp uses, on Linux.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <string>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>
#include <zlib.h>
#include "include/pengvin_mod.h"
#define GAME_CALL __attribute__((ms_abi))
#define refused(status) VISE_ERR_INTERNAL  // PengVIn is only told yes or no
using ULONGLONG=unsigned long long;using LONGLONG=long long;
struct LARGE_INTEGER {LONGLONG QuadPart;};
constexpr int MEM_RESERVE=0,MEM_COMMIT=0,PAGE_EXECUTE_READWRITE=0;
inline void* VirtualAlloc(void* at,size_t size,int,int) {
    void* p=mmap(at,size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE|(at?MAP_FIXED_NOREPLACE:0),-1,0);
    return p==MAP_FAILED?nullptr:p;
}
inline LONGLONG nanoseconds() {timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000000000LL+t.tv_nsec;}
inline ULONGLONG GetTickCount64() {return ULONGLONG(nanoseconds()/1000000);}
inline void QueryPerformanceCounter(LARGE_INTEGER* t) {t->QuadPart=nanoseconds();}
inline void Sleep(unsigned ms) {usleep(ms*1000);}
inline void* _aligned_malloc(size_t size,size_t align) {return aligned_alloc(align,size);}
// The little of a PE file's headers the test reads.
struct IMAGE_DOS_HEADER {uint8_t skip[60];int32_t e_lfanew;};
struct IMAGE_NT_HEADERS64 {uint32_t signature;struct {uint16_t Machine,NumberOfSections;uint32_t TimeDateStamp,symbols,count;uint16_t SizeOfOptionalHeader,flags;} FileHeader;};
struct IMAGE_SECTION_HEADER {uint8_t Name[8];uint32_t VirtualSize,VirtualAddress,SizeOfRawData,PointerToRawData;uint8_t skip[16];};
inline IMAGE_SECTION_HEADER* IMAGE_FIRST_SECTION(IMAGE_NT_HEADERS64* nt) {
    return reinterpret_cast<IMAGE_SECTION_HEADER*>(reinterpret_cast<uint8_t*>(nt)+24+nt->FileHeader.SizeOfOptionalHeader);
}
// Game code finds its thread through gs. An empty block is enough for what the test runs.
inline void fakeThread() {
    static uint8_t block[0x2000],slot[0x4000];static void* slots[64];
    for(auto& s:slots) s=slot;
    void* p=slots;memcpy(block+0x58,&p,8);p=block;memcpy(block+0x30,&p,8);
    syscall(SYS_arch_prctl,0x1001,block);
}
