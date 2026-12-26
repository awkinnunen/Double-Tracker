// SPDX-License-Identifier: GPL-3.0-only
// Build after tools/prepare.py with -Idwarf/include -Idwarf/build -ldl.
// Runs the actual LV2 binary, including in the unpacked Dwarf bundle.
#include "lv2.h"
#include "atom.h"
#include "urid.h"
#include "state.h"
#include "ports.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <string>
#include <vector>

using V=std::vector<float>;
using Pair=std::array<V,2>;
namespace p=port;
const LV2_Descriptor* api;
const LV2_State_Interface* state;
void check(bool value,const char* msg) {
    if(!value){std::fprintf(stderr,"FAIL %s\n",msg);std::exit(1);}
}
uint32_t mapId(void*,const char* uri) {
    if(!std::strcmp(uri,"urn:plugarikehitys:double-tracker#voiceSeed"))return 100;
    if(!std::strcmp(uri,LV2_ATOM__Int))return 101;
    static std::vector<std::string> uris;
    auto it=std::find(uris.begin(),uris.end(),uri);
    if(it!=uris.end())return 1+static_cast<unsigned>(it-uris.begin());
    uris.emplace_back(uri);
    return static_cast<unsigned>(uris.size());
}
LV2_URID_Map mapping{nullptr,mapId};
LV2_Feature feature{LV2_URID__map,&mapping};
const LV2_Feature* features[]={&feature,nullptr};
struct Memory {
    int32_t seed=0;
    uint32_t type=101;
    size_t size=4;
    bool empty=false;
    static LV2_State_Status store(void* h,uint32_t key,const void* ptr,size_t n,uint32_t t,uint32_t flags){
        check(key==100&&t==101&&n==4&&flags==(LV2_STATE_IS_POD|LV2_STATE_IS_PORTABLE),"state format");
        std::memcpy(&static_cast<Memory*>(h)->seed,ptr,n);
        return LV2_STATE_SUCCESS;
    }
    static const void* get(void* h,uint32_t key,size_t* n,uint32_t* t,uint32_t* flags) {
        auto& m=*static_cast<Memory*>(h);
        if(m.empty||key!=100)return nullptr;
        *n=m.size;*t=m.type;*flags=LV2_STATE_IS_POD|LV2_STATE_IS_PORTABLE;
        return &m.seed;
    }
};
struct Host {
    LV2_Handle h;
    float v[p::count];
    explicit Host(unsigned rate,bool mapped=true):h(api->instantiate(api,rate,"./",mapped?features:nullptr)) {
        check(h,"instantiate");
        std::copy_n(p::initial,p::count,v);
        for(unsigned j=p::timing;j<p::count;++j)api->connect_port(h,j,v+j);
    }
    Host(const Host&)=delete;
    ~Host(){api->cleanup(h);}
    void split(){v[p::bass_hz]=v[p::hf_fix]=0;v[p::mix]=50;v[p::body_width]=v[p::width]=100;}
    int32_t save(){
        Memory m;
        check(state->save(h,Memory::store,&m,0,features)==LV2_STATE_SUCCESS&&m.seed>0,"save");
        return m.seed;
    }
    void restore(Memory m,LV2_State_Status expected=LV2_STATE_SUCCESS) {
        check(state->restore(h,Memory::get,&m,0,features)==expected,"restore");
    }
    Pair play(V input,bool irregular=false,bool reset=true,int alias=-1) {
        if(reset)api->activate(h);
        Pair y{V(input.size()),V(input.size())};
        const unsigned lengths[]={1,19,64,127,128,137,255,512,1025,4096,7};
        for(size_t i=0,b=0;i<input.size();++b) {
            unsigned n=std::min(static_cast<unsigned>(input.size()-i),irregular?lengths[b%11]:128u);
            api->connect_port(h,p::in,input.data()+i);
            for(int j=0;j<2;j++)api->connect_port(h,p::out_l+j,(alias==j?input:y[j]).data()+i);
            if(irregular)api->run(h,0);
            api->run(h,n);
            if(alias>=0)std::copy_n(input.data()+i,n,y[alias].data()+i);
            for(unsigned j=p::correlation;j<p::count;++j)check(std::isfinite(v[j]),"finite meter");
            i+=n;
        }
        for(const auto& ch:y)for(float t:ch)check(std::isfinite(t)&&std::abs(t)<8,"finite bound");
        return y;
    }
};
double delta(const V& a,const V& b) {
    double sum=0;
    for(size_t i=a.size()/2;i<a.size();++i)sum+=(a[i]-b[i])*(a[i]-b[i]);
    return std::sqrt(2*sum/double(a.size()));
}
void tests(unsigned rate){
    const double pi=3.141592653589793;
    V x(rate),hi(rate/3),lo(rate/3);
    for(size_t i=0;i<x.size();i++){
        const double t=double(i)/rate;
        x[i]=float(.29*std::cos(2*pi*t*(87+81*t))*std::exp(-34*std::fmod(t,.127)));
        if(i<hi.size()){
            hi[i]=float(.16*std::sin(2*pi*.469*t*rate));
            lo[i]=float(.16*std::sin(2*pi*t*187));
        }
    }
    check(p::initial[p::bass_hz]==200 && p::initial[p::hf_hz]==5500 && p::initial[p::hf_fix]==9,"approved defaults");
    Host a(rate),b(rate),c(rate),restored(rate),plain(rate,false);
    a.split();b.split();c.split();restored.split();plain.split();
    const int32_t s=a.save();
    check(s!=b.save()&&s!=c.save()&&b.save()!=c.save(),"distinct default seeds");
    auto first=a.play(x),left=b.play(first[0]),right=c.play(first[1]);
    check(first[0]==x&&left[0]==x&&right[0]==first[1],"unchanged dry");
    std::array<V,4> feeds{left[0],left[1],right[0],right[1]};
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<i;j++)
        check(delta(feeds[i],feeds[j])>.0001,"four different modeller feeds");
    check(first==a.play(x,true,true,0)&&a.save()==s,"reset + changing blocks + left alias");
    restored.restore({s});
    check(first==restored.play(x,true,true,1),"recall into new instance + right alias");
    restored.restore({0},LV2_STATE_ERR_BAD_TYPE);
    restored.restore({s,100},LV2_STATE_ERR_BAD_TYPE);
    restored.restore({s,101,2},LV2_STATE_ERR_BAD_TYPE);
    restored.restore({0,101,4,true});
    check(restored.save()==s,"invalid and absent state");
    check(plain.play(x)[0]==x,"no map");
    for(unsigned variation:{p::variation,p::detune,p::touch}){
        for(auto* h:{&a,&b}){
            h->v[p::variation]=h->v[p::detune]=h->v[p::touch]=0;
            h->v[variation]=p::initial[variation];
        }
        check(a.play(x)[1]!=b.play(x)[1],"random streams independent across instances");
    }
    a.v[p::variation]=a.v[p::touch]=a.v[p::detune]=0;
    a.v[p::timing]=14;
    V impulse(rate/10);impulse[0]=1;
    auto imp=a.play(impulse);
    check(imp[0]==impulse&&std::max_element(imp[1].begin(),imp[1].end())-imp[1].begin()==std::lround(.014*rate),"latency");
    const auto fixed=a.play(x);
    a.v[p::hf_fix]=12;a.v[p::hf_hz]=20000;
    check(a.play(x)==fixed,"off exact");
    a.v[p::hf_hz]=5500;
    for(float mix:{0.f,25.f,45.f,50.f,75.f,100.f}) {
        a.v[p::mix]=mix;
        a.v[p::hf_fix]=0;
        auto raw=a.play(hi),bass=a.play(lo);
        double prev=2;
        for(float fix:{0.f,3.f,6.f,9.f,12.f}) {
            a.v[p::hf_fix]=fix;
            auto y=a.play(hi,true);
            if(mix<=50)check(y[0]==hi,"HF must preserve original");
            if(!mix){check(y[1]==hi,"100:0");continue;}
            const double r=delta(y[1],hi)/delta(raw[1],hi);
            check(r<prev&&std::abs(r-(1-fix/12.))<.003,"HF residual");
            prev=r;
            auto low=a.play(lo);
            check(std::abs(delta(low[1],lo)/delta(bass[1],lo)-1)<.0002,"LF retained");
            a.v[p::mono_check]=1;
            auto m=a.play(hi);
            a.v[p::mono_check]=0;
            check(m[0]==m[1],"fold");
            for(size_t j=0;j<hi.size();j++) check(std::abs(m[0][j]-.5*(y[0][j]+y[1][j]))<1e-6,"mono sum");
            if(mix==50)std::printf("%u HF %.0f%% fade, remaining %.5f, LF ratio %.6f\n",rate,fix/12*100,r,delta(low[1],lo)/delta(bass[1],lo));
        }
    }
    // Measure both gain and phase of the difference path at the corner.
    // 15 ms at 5.5 kHz is a half-integer cycle delay, so the reference
    // difference is large. Analyse whole cycles after the attack.
    a.split();
    a.v[p::timing]=15;
    V corner(rate/5);
    const double w=2*pi*5500/rate;
    for(size_t i=0;i<corner.size();++i)corner[i]=float(.16*std::sin(w*double(i)));
    auto phasor=[&](const V& y){
        std::complex<double> z{};
        for(size_t i=corner.size()/2;i<corner.size();++i)
            z+=double(y[i]-corner[i])*std::polar(1.,-w*double(i));
        return z;
    };
    const auto reference=phasor(a.play(corner)[1]);
    check(std::abs(reference)>1.,"corner reference");
    for(float fix:{3.f,6.f,9.f,12.f}){
        a.v[p::hf_fix]=fix;
        const double r=1-fix/12.;
        const auto h=phasor(a.play(corner,true)[1])/reference;
        const std::complex<double> expected{std::sqrt(r),(r-1)/std::sqrt(2.)};
        check(std::abs(h-expected)<1e-5,"HF corner gain and phase");
        if(fix==9)std::printf("%u HF 75%% at 5500 Hz: %.3f dB, %.2f degrees\n",
                               rate,20*std::log10(std::abs(h)),std::arg(h)*180/pi);
    }
    Host demo(rate);
    auto d=demo.play(x);
    check(d==demo.play(x,true),"default block independence");
    demo.v[p::enabled]=0;
    auto off=demo.play(x);
    check(off[0]==x&&off[1]==x,"bypass");
    demo.v[p::enabled]=1;
    auto silent=demo.play(V(x.size()));
    check(silent[0]==V(x.size())&&silent[1]==silent[0],"silence");
    auto automate=[&](bool irregular){
        V out;
        for(unsigned k=0;k<36;++k){
            demo.v[p::hf_hz]=k%3==0?20000.f:(k%3==1?16000.f:2000.f);
            demo.v[p::hf_fix]=float((k%5)*3);
            demo.v[p::mix]=float((k%5)*25);
            demo.v[p::enabled]=k%8>1?1.f:0.f;
            const auto part=demo.play(V(x.begin(),x.begin()+1387),irregular,!k);
            for(auto& channel:part)out.insert(out.end(),channel.begin(),channel.end());
        }
        return out;
    };
    check(automate(false)==automate(true),"control changes independent of block size");
    std::printf("PASS %u Hz: seed/restore, 4 distinct feeds, routing, HF, mono, bypass, automation\n",rate);
}
int main(int argc,char** argv){
    if(argc!=2 && argc!=4)return 2;
    void* so=dlopen(argv[1],RTLD_NOW);if(!so){std::puts(dlerror());return 2;}
    const auto desc=reinterpret_cast<LV2_Descriptor_Function>(dlsym(so,"lv2_descriptor"));
    check(desc&&desc(0)&&!desc(1)&&!std::strcmp(desc(0)->URI,p::uri),"descriptor");
    api=desc(0);
    state=static_cast<const LV2_State_Interface*>(api->extension_data(LV2_STATE__interface));
    check(state&&state->save&&state->restore,"LV2 State");
    for(unsigned rate:{44100,48000})tests(rate);
    if(argc==4) {
        Host h(48000);
        h.restore({20261219});
        std::ifstream input(argv[2],std::ios::binary);
        V guitar(8*48000);
        check(bool(input.read(reinterpret_cast<char*>(guitar.data()),guitar.size()*sizeof(float))),"demo input");
        auto y=h.play(guitar,true);
        std::ofstream output(argv[3],std::ios::binary);
        for(auto& ch:y)output.write(reinterpret_cast<const char*>(ch.data()),ch.size()*sizeof(float));
        check(bool(output),"demo output");
    }
    dlclose(so);
}
