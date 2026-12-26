// SPDX-License-Identifier: GPL-3.0-only
#include <juce_audio_processors/juce_audio_processors.h>
#include <lv2.h>
#include "ports.hpp"
#include "instance_seed.hpp"
#include "controls.hpp"
#include "BinaryData.h"
#include <atomic>
#include <array>

const LV2_Descriptor* trackerDescriptor(uint32_t);
void trackerSetSeed(LV2_Handle,std::uint32_t) noexcept;
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
namespace {
using namespace juce;
namespace p=port;
using State=AudioProcessorValueTreeState;
constexpr int numControls=p::correlation-p::timing;
static_assert(std::size(keys)==numControls);
static_assert(std::atomic<float>::is_always_lock_free);

String readout(int k,float v) {
    if(k==p::mix-p::timing) {
        const int dbl=jlimit(0,100,roundToInt(v));
        return String(100-dbl)+":"+String(dbl);
    }
    if(k==8 && v<=0) return "Off";
    if(k==9 && v>=20000) return "Off";
    if(k==8) return String(jmax(40,roundToInt(v)))+" Hz";
    if(k==9) return String(jmin(16.f,v/1000.f),2).trimCharactersAtEnd("0").trimCharactersAtEnd(".")+" kHz";
    if(k==p::hf_fix-p::timing) return String(roundToInt(v*100.f/12.f))+" %";
    if(k>=11) return v>=.5f ? "On":"Off";
    const auto suffix=k==2 ? " ct":(k<2 ? " ms":(k==7 ? " dB":" %"));
    return String((k==1||k==2) ? CharPointer_UTF8("\xc2\xb1") : CharPointer_UTF8(""))
         + String(v,(k==7 || std::abs(v-std::round(v))>.01f) ? 1:0)+suffix;
}
State::ParameterLayout layout() {
    State::ParameterLayout params;
    for(int k=0;k<numControls;++k) {
        const auto i=p::timing+k;
        auto id=ParameterID(keys[k].id,1);
        if(k>=11) {
            params.add(std::make_unique<AudioParameterBool>(id,keys[k].name,p::initial[i]!=0));
        } else {
            auto r=NormalisableRange<float>(p::minimum[i],p::maximum[i],keys[k].step);
            if(k==9) r.setSkewForCentre(6100.f);
            auto text=AudioParameterFloatAttributes()
                .withStringFromValueFunction([k](float v,int){return readout(k,v);})
                .withValueFromStringFunction([k](String t){
                    if(t.trim().equalsIgnoreCase("off"))return k==9?20000.f:0.f;
                    if(k==p::mix-p::timing && t.containsChar(':')) {
                        auto original=t.upToFirstOccurrenceOf(":",false,false).trim().getFloatValue();
                        auto dbl=t.fromFirstOccurrenceOf(":",false,false).trim().getFloatValue();
                        if(original>=0 && dbl>=0 && original+dbl>0) return 100.f*dbl/(original+dbl);
                        return p::initial[p::mix];
                    }
                    auto val=t.retainCharacters("-0123456789.").getFloatValue();
                    if(k==p::hf_fix-p::timing && t.containsChar('%'))return .12f*val;
                    return t.containsIgnoreCase("khz")?1000.f*val:val;
                });
            params.add(std::make_unique<AudioParameterFloat>(id,keys[k].name,r,p::initial[i],text));
        }
    }
    return params;
}

class Processor final: public AudioProcessor {
    const LV2_Descriptor* api=trackerDescriptor(0);
    LV2_Handle instance=nullptr;
    float values[p::count]{};
    std::array<std::atomic<float>*,numControls> parameters{};
    std::array<float,256> mono{};
    double rate=0;
    // The host can rebuild the DSP when the sample rate changes.
    std::atomic<std::uint32_t> voiceSeed{dt::nextVoiceSeed()};
public:
    State state{*this,nullptr,"DoubleTracker",layout()};
    std::array<std::atomic<float>,p::count> meters{};
    Processor(): AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                                .withOutput("Output",AudioChannelSet::stereo(),true)) {
        for(int i=0;i<numControls;++i)parameters[i]=state.getRawParameterValue(keys[i].id);
        for(auto& m:meters)m.store(0);
    }
    ~Processor() override { releaseResources(); }
    const String getName() const override { return "Double Tracker"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return .25; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return "Bright Pick"; }
    void changeProgramName(int,const String&) override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto& in=l.getMainInputChannelSet();
        const auto& out=l.getMainOutputChannelSet();
        return (in==AudioChannelSet::stereo() || in==AudioChannelSet::mono()) &&
               (out==AudioChannelSet::stereo() || (in==AudioChannelSet::mono() && out==in));
    }
    void reset() override {
        if(instance)api->activate(instance);
        for(auto& m:meters)m.store(0,std::memory_order_relaxed);
    }
    void prepareToPlay(double hz,int) override {
        if(instance && hz!=rate)releaseResources();
        if(!instance && hz>=44100 && hz<=192000) {
            rate=hz;
            instance=api->instantiate(api,std::round(hz),nullptr,nullptr);
            if(instance) for(unsigned i=p::timing;i<p::count;++i) api->connect_port(instance,i,values+i);
        }
        reset();
    }
    void releaseResources() override {
        if(instance) api->cleanup(instance);
        instance=nullptr;
    }
    void processBlock(AudioBuffer<float>& b,MidiBuffer&) override {
        ScopedNoDenormals denormals;
        if(!b.getNumChannels() || !b.getNumSamples())return;
        const bool pair=getTotalNumInputChannels()==2;
        const bool stereo=getTotalNumOutputChannels()==2 && b.getNumChannels()>=2;
        if(!instance) {
            if(!pair && stereo)b.copyFrom(1,0,b,0,0,b.getNumSamples());
            return;
        }
        trackerSetSeed(instance,voiceSeed.load(std::memory_order_relaxed));
        for(int k=0;k<numControls;++k) values[p::timing+k]=parameters[k]->load(std::memory_order_relaxed);
        auto* left=b.getWritePointer(0);
        auto* right=stereo ? b.getWritePointer(1):nullptr;
        float single[256];
        for(int offset=0;offset<b.getNumSamples();) {
            const int n=jmin(256,b.getNumSamples()-offset);
            auto* l=left+offset;
            auto* r=stereo ? right+offset:single;
            for(int j=0;j<n;++j) mono[j]=(pair && stereo) ? .5f*l[j]+.5f*r[j]:l[j];
            api->connect_port(instance,p::in,mono.data());
            api->connect_port(instance,p::out_l,l);
            api->connect_port(instance,p::out_r,r);
            api->run(instance,static_cast<uint32_t>(n));
            if(!stereo)for(int j=0;j<n;++j)l[j]=.5f*(l[j]+r[j]);
            offset+=n;
        }
        for(unsigned i=p::correlation;i<p::count;++i)meters[i].store(values[i],std::memory_order_relaxed);
    }
    void getStateInformation(MemoryBlock& data) override {
        auto snapshot=state.copyState();
        snapshot.setProperty("voiceSeed",static_cast<int>(voiceSeed.load()),nullptr);
        if(auto xml=snapshot.createXml())copyXmlToBinary(*xml,data);
    }
    void setStateInformation(const void* data,int bytes) override {
        if(auto xml=getXmlFromBinary(data,bytes))
            if(xml->hasTagName(state.state.getType().toString())) {
                const int saved=xml->getIntAttribute("voiceSeed",0);
                if(saved>0) voiceSeed.store(static_cast<std::uint32_t>(saved));
                state.replaceState(ValueTree::fromXml(*xml));
            }
    }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
};
#include "Editor.hpp"
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
