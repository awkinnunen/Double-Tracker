// SPDX-License-Identifier: GPL-3.0-only
// Coordinates follow the 752 x 540 MOD panel. The display has 20 slots of
// three peaks per channel, written cyclically from left to right.
class Editor final : public AudioProcessorEditor, private Timer {
    static Colour ink() { return Colour(0xff171513); }
    static Colour paper() { return Colour(0xfff2e7d8); }
    static Colour orange() { return Colour(0xffeb6215); }
    static Colour teal() { return Colour(0xff008f82); }
    static Colour mint() { return Colour(0xff14dbc1); }
    static Colour amber() { return Colour(0xffff9a48); }
    const Image mark=ImageCache::getFromMemory(BinaryData::mark_png,BinaryData::mark_pngSize);
    struct Skin final:LookAndFeel_V4 {
        void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,
                              float start,float end,Slider& s) override {
            const float size=(float)jmin(w,h);
            const float cx=x+w*.5f,cy=y+h*.5f,r=.37f*size;
            const auto angle=start+(end-start)*pos;
            auto at=[&](float a,float length){return Point<float>(cx+length*std::sin(a),cy-length*std::cos(a));};
            for(int i=0;i<=16;++i) {
                float a=start+(end-start)*i/16;
                g.setColour(ink());
                g.drawLine(Line<float>(at(a,1.31f*r),at(a,1.42f*r)),1.2f);
            }
            Path arc;
            arc.addCentredArc(cx,cy,r*1.14f,r*1.14f,0,start,angle,true);
            g.setColour(s.findColour(Slider::rotarySliderFillColourId));
            g.strokePath(arc,PathStrokeType(size*.036f));
            g.setColour(Colours::black.withAlpha(.15f));
            for(int i=4;i>0;--i)g.fillEllipse(cx-r-i,cy-r-i+4,2*(r+i),2*(r+i));
            g.setGradientFill(ColourGradient(Colour(0xff615f5d),cx-r,cy-r,Colour(0xff121211),cx+r*.85f,cy+r,false));
            g.fillEllipse(cx-r,cy-r,2*r,2*r);
            g.setColour(s.hasKeyboardFocus(true)?teal():ink());
            g.drawEllipse(cx-r,cy-r,2*r,2*r,1.6f);
            g.setColour(Colours::black.withAlpha(.26f));
            g.drawEllipse(cx-r+5,cy-r+5,2*r-10,2*r-10,1.3f);
            g.setColour(paper());
            g.drawLine(Line<float>(at(angle,2),at(angle,r-2)),size*.035f);
        }
        void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float v,float,float,
                              Slider::SliderStyle,Slider& s) override {
            const float mid=y+h*.5f;
            auto colour=s.findColour(Slider::thumbColourId);
            g.setColour(ink().withAlpha(.45f));
            g.drawLine((float)x,mid,(float)(x+w),mid,5);
            g.setColour(colour);
            g.drawLine((float)x,mid,v,mid,5);
            g.fillEllipse(v-10,mid-10,20,20);
            g.setColour(ink());
            g.fillEllipse(v-7,mid-7,14,14);
            if(s.hasKeyboardFocus(true))g.drawEllipse(v-12,mid-12,24,24,1);
        }
    } skin;
    Processor& engine;
    std::array<Slider,11> knobs;
    TextButton mono{"Mono Check"},power{"Active"};
    std::array<std::unique_ptr<State::SliderAttachment>,11> links;
    std::unique_ptr<State::ButtonAttachment> powerLink;
    bool held=false;

    void hold(bool down) {
        if(held==down)return;
        held=down;
        auto* param=engine.state.getParameter("mono_check");
        if(down)param->beginChangeGesture();
        param->setValueNotifyingHost(down?1.f:0.f);
        if(!down)param->endChangeGesture();
    }
    void timerCallback() override {
        const auto pressed=engine.state.getRawParameterValue("mono_check")->load()>.5f;
        mono.setToggleState(pressed,dontSendNotification);
        repaint(10,39,732,114);
    }
    static void label(Graphics& g,const String& s,int x,int y,int w,int h,float size,Colour colour) {
        g.setColour(colour);
        g.setFont(Font(size,Font::bold));
        g.drawFittedText(s,x,y,w,h,Justification::centred,1);
    }
    void display(Graphics& g) {
        g.setColour(Colour(0xff00241f));
        g.fillRoundedRectangle(11,40,730,112,10);
        label(g,"DRY",14,61,44,21,15,mint());
        label(g,"DOUBLE",15,109,69,21,15,amber());
        float dx=441.f/p::slots;
        for(unsigned j=0;j<p::slots;++j) {
            float x=88+j*dx;
            g.setColour(Colour(0xff47746a));
            for(int y=48;y<=144;y+=4)g.fillRect(x,(float)y,1.f,1.f);
            auto packet=static_cast<unsigned>(engine.meters[p::trace_0+j].load(std::memory_order_relaxed));
            for(int k=0;k<3;++k) {
                const auto peak=packet>>(8*(2-k));
                for(int ch=0;ch<2;++ch) {
                    const float amp=(float)((peak>>(ch?0:4))&15u)*1.46f;
                    g.setColour(ch?amber():mint());
                    if(amp>0)g.fillEllipse(x+k*dx/3+1,(ch?120.f:72.f)-amp,5.5f,2*amp);
                }
            }
        }
        g.setColour(mint().withAlpha(.55f));g.drawHorizontalLine(72,88,529);
        g.setColour(amber().withAlpha(.55f));g.drawHorizontalLine(120,88,529);
        float head=88+dx*engine.meters[p::head].load(std::memory_order_relaxed);
        g.setColour(paper().withAlpha(.72f));
        Path pointer;
        pointer.addTriangle(head-3,48,head+3,48,head,53);
        pointer.addTriangle(head-3,144,head+3,144,head,139);
        g.fillPath(pointer);
        g.drawVerticalLine(539,49,143);
        float corr=engine.meters[p::correlation].load(std::memory_order_relaxed);
        label(g,"Correlation",548,44,112,24,18,paper());
        label(g,(corr>0?"+":String())+String(corr,2),666,44,66,24,16,paper());
        g.setGradientFill(ColourGradient(orange(),555,80,teal(),725,80,false));
        g.fillRoundedRectangle(555,75,170,12,4);
        g.setColour(paper());
        g.drawRoundedRectangle(555,75,170,12,4,1);
        g.fillRect(639,75,2,12);g.fillRect(639+85*corr,72.f,2.5f,18.f);
        label(g,"-1",549,88,26,17,14,paper());label(g,"0",623,88,34,17,14,paper());
        label(g,"+1",700,88,31,17,14,paper());
    }
public:
    explicit Editor(Processor& proc):AudioProcessorEditor(proc),engine(proc) {
        setLookAndFeel(&skin);
        for(int i=0;i<11;++i) {
            auto& s=knobs[i];
            s.setName(keys[i].name);
            s.setTitle(i==p::mix-p::timing?"Mix (original : double)":keys[i].name);
            const bool bar=i==8||i==9;
            s.setSliderStyle(bar?Slider::LinearHorizontal:Slider::RotaryVerticalDrag);
            s.setTextBoxStyle(Slider::NoTextBox,false,0,0);
            s.setColour(Slider::rotarySliderFillColourId,i<4||i==10?orange():teal());
            s.setColour(Slider::thumbColourId,i==8?teal():orange());
            s.setRotaryParameters(MathConstants<float>::pi*1.26f,MathConstants<float>::pi*2.74f,true);
            addAndMakeVisible(s);
            links[i]=std::make_unique<State::SliderAttachment>(proc.state,keys[i].id,s);
            s.setDoubleClickReturnValue(true,p::initial[p::timing+i]);
            s.onValueChange=[this]{repaint();};
            if(i<8) s.setBounds(49+182*(i%4),178+146*(i/4),108,108);
        }
        knobs[8].setBounds(23,477,202,36);
        knobs[9].setBounds(276,477,227,36);
        knobs[10].setBounds(661,448,70,70);
        for(auto* b:{&power,&mono}) {
            b->setColour(TextButton::buttonColourId,Colour(0xff073c36));
            b->setColour(TextButton::buttonOnColourId,teal());
            b->setColour(TextButton::textColourOffId,paper());
            b->setColour(TextButton::textColourOnId,Colours::white);
            addAndMakeVisible(b);
        }
        power.setClickingTogglesState(true);
        power.setBounds(649,6,89,28);
        power.onStateChange=[this]{power.setButtonText(power.getToggleState()?"Active":"Off");repaint();};
        powerLink=std::make_unique<State::ButtonAttachment>(proc.state,"enabled",power);
        mono.setBounds(572,113,137,28);
        mono.onStateChange=[this]{hold(mono.isDown());};
        setSize(752,540);
        startTimerHz(30);
    }
    ~Editor() override {stopTimer();hold(false);setLookAndFeel(nullptr);}
    void paint(Graphics& g) override {
        g.fillAll(paper());
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImageWithin(mark,19,4,44,32,RectanglePlacement::centred);
        g.setColour(ink());g.setFont(Font(33,Font::bold));
        g.drawText("double-tracker",71,0,500,38,Justification::centredLeft);
        display(g);
        for(int i=0;i<8;++i) {
            const int x=13+182*(i%4),y=153+146*(i/4);
            label(g,keys[i].name,x,y,180,22,20,ink());
            label(g,readout(i,(float)knobs[i].getValue()),x,y+119,180,22,18,ink());
        }
        g.setColour(ink());g.drawHorizontalLine(297,12,740);g.drawHorizontalLine(442,12,740);
        g.drawVerticalLine(527,454,528);
        label(g,"Bass Mono",13,452,90,23,17,ink());
        label(g,readout(8,(float)knobs[8].getValue()),110,452,105,23,16,teal());
        label(g,"HF Correlation Fix",266,452,151,23,17,ink());
        label(g,readout(9,(float)knobs[9].getValue()),415,452,95,23,16,orange().darker(.2f));
        for(auto pos:{24,186,280,464}) {
            const String txt=pos==24||pos==464?"Off":(pos==186?"400":"2k");
            label(g,txt,pos,511,36,19,14,ink());
        }
        const float mix=power.getToggleState() ? (float)knobs[6].getValue() : 0.f;
        const float fade=(float)knobs[10].getValue();
        const bool off=knobs[9].getValue()>=20000.;
        label(g,"Mix",539,461,39,24,17,ink());label(g,"HF",539,489,39,24,17,ink());
        label(g,readout(6,mix),580,461,80,24,16,teal());
        label(g,readout(6,mix*(off?1.f:1.f-fade/12.f)),580,489,80,24,16,orange().darker(.2f));
        label(g,off ? "Off" : readout(10,fade),660,517,72,19,14,orange().darker(.2f));
    }
};
