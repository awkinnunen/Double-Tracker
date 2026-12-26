// Browser host for the same LV2 entry point used on Dwarf.
#include <lv2.h>
#include "ports.hpp"
#include <algorithm>
#include <cstdint>

extern "C" const LV2_Descriptor* lv2_descriptor(uint32_t);
void trackerSetSeed(LV2_Handle,std::uint32_t) noexcept;

namespace {
constexpr unsigned capacity=8*48000, step=768;
constexpr unsigned meters=port::count-port::correlation;
static_assert(capacity%step==0,"preview block size");
float dry[capacity], values[port::count], result[2*capacity + (capacity/step)*meters];
}
extern "C" float* input() { return dry; }
extern "C" float* controls() { return values+port::timing; }
extern "C" float* render(unsigned n,unsigned seed) {
    if(!n || n>capacity || n%step)return nullptr;
    const auto* api=lv2_descriptor(0);
    const LV2_Feature* features[]={nullptr};
    const auto handle=api->instantiate(api,48000,"./",features);
    if(!handle)return nullptr;
    trackerSetSeed(handle,seed);
    for(unsigned i=port::timing;i<port::count;++i)api->connect_port(handle,i,&values[i]);
    api->activate(handle);
    auto* trace=result+2*n;
    for(unsigned i=0;i<n;i+=step) {
        api->connect_port(handle,port::in,dry+i);
        api->connect_port(handle,port::out_l,result+i);
        api->connect_port(handle,port::out_r,result+n+i);
        api->run(handle,step);
        trace=std::copy_n(values+port::correlation,meters,trace);
    }
    api->cleanup(handle);
    return result;
}
