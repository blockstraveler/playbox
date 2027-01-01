#include "Processor.h"

namespace {
using namespace juce;
using namespace pb;
using Rect = Rectangle<int>;
const Colour paper(0xffeeeeec), ink(0xff1b1b1b), charcoal(0xff252525),
             grey(0xff666666), line(0xffc8c8c6), silver(0xffbababa), white(0xfffafafa);

Font type(float size,bool bold=false) {
    return Font(FontOptions(size,bold?Font::bold:Font::plain));
}
void text(Graphics& g,Rect r,const String& s,float size,Colour c=ink,
          int alignment=Justification::centredLeft,bool bold=false) {
    g.setColour(c); g.setFont(type(size,bold)); g.drawText(s,r,alignment,false);
}
void rule(Graphics& g,int x,int y,int w,Colour c=line) {
    g.setColour(c); g.fillRect(x,y,w,1);
}
struct Style final : LookAndFeel_V4 {
    Style() {
        setColour(ComboBox::textColourId,ink);
        setColour(PopupMenu::backgroundColourId,white);
        setColour(PopupMenu::highlightedBackgroundColourId,ink);
        setColour(PopupMenu::highlightedTextColourId,white);
        setColour(PopupMenu::textColourId,ink);
        setColour(TextEditor::backgroundColourId,white);
        setColour(TextEditor::textColourId,ink);
        setColour(TextEditor::highlightColourId,grey);
        setColour(TextEditor::highlightedTextColourId,white);
    }
    Font getComboBoxFont(ComboBox&) override { return type(16,true); }
    void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox& box) override {
        g.setColour(box.isMouseOver(true)?white:paper.brighter(.16f));
        g.fillRoundedRectangle(0,0,float(w),float(h),4);
        g.setColour(box.isMouseOver(true)?ink:line.darker(.2f));
        g.drawRoundedRectangle(.5f,.5f,w-1.f,h-1.f,4,1);
        g.setColour(ink);
        g.drawLine(w-20,h*.5f-2,w-15,h*.5f+3,1.6f);
        g.drawLine(w-15,h*.5f+3,w-10,h*.5f-2,1.6f);
    }
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float norm,float start,float end,Slider& slider) override {
        float cx=x+w*.5f,cy=y+h*.5f,r=std::min(w,h)*.5f-3;
        float angle=start+norm*(end-start);
        auto arc=[&](float limit,Colour c,float weight) {
            Path p;
            p.addCentredArc(cx,cy,r,r,0,start,limit,true);
            g.setColour(c); g.strokePath(p,PathStrokeType(weight,PathStrokeType::curved,PathStrokeType::rounded));
        };
        arc(end,line.darker(.1f),2); arc(angle,ink,2.7f);
        float inner=r-4.5f;
        g.setColour(slider.isMouseOverOrDragging()?Colours::black:charcoal);
        g.fillEllipse(cx-inner,cy-inner,2*inner,2*inner);
        g.setColour(white);
        g.drawLine(cx+inner*.32f*std::sin(angle),cy-inner*.32f*std::cos(angle),
                   cx+(inner-1)*std::sin(angle),cy-(inner-1)*std::cos(angle),2.2f);
    }
};
constexpr auto centred=Justification::centred;
constexpr auto rightAlign=Justification::centredRight;
constexpr const char* tips[] = {
    "Natural selects a gesture for each object. Hold Bow or Scrape to sustain.",
    "Transpose the objects in semitones. The wood follows at half the interval.",
    "Change the time it takes vibrations to die away.",
    "Soften the attack or let more high frequencies through.",
    "Set the MIDI contact position. Drag on the board or send CC74 to move the contact point.",
    "Send vibration through the wood to both pickups.",
    "Randomise pitch, strike position, force and decay on each hit.",
    "Control bow pressure and the density of grains under a scraping tool.",
    "Tune each tine in cents. Double-click the value to enter a number.",
    "","","","",
    "Choose an object for mount A, played by MIDI note 48.",
    "Tune the object on mount A in semitones.",
    "Tighten the mount for stronger transfer and a shorter ring.",
    "Choose an object for mount B, played by MIDI note 49.",
    "Tune the object on mount B in semitones.",
    "Tighten the mount for stronger transfer and a shorter ring.",
    "Gain of the contact mic under the main playing surfaces.",
    "Gain of the contact mic beside the mounting rail.",
    "Adjust the contact disc resonance around 4.6 kHz.",
    "Change the preamp high-frequency roll-off.",
    "Push both preamps into soft saturation.",
    "Offset the operating point for asymmetric distortion.",
    "Lower the voltage to reduce headroom and increase supply sag.",
    "Add independent noise to the contact preamps. Zero is silent.",
    "Introduce slow fluctuations in gain and bias on each channel.",
    "Zero mixes to mono. At 100% the centre mic is left and the side mic is right.",
    "Set final output gain. The minimum mutes both channels.",
    "Oversample both nonlinear preamp stages. Higher rates use more CPU.",
    "Choose a tool for any gesture. Try scraping with a coin or bouncing a rubber ball on a rod.",
    "Set how strongly velocity changes force and brightness. Zero gives a fixed touch.",
    "Attach a second resonator to Rod I. It rings when the rod is played.",
    "Transpose the object on Rod I independently of the rod.",
    "A tight clip transfers more vibration and damps the ring. Loosen for extra rattles.",
    "Attach a second resonator to Rod II. It rings when the rod is played.",
    "Transpose the object on Rod II independently of the rod.",
    "A tight clip transfers more vibration and damps the ring. Loosen for extra rattles."
};
static_assert(std::size(tips)==pb::count);

struct Panel final : Component, private Timer {
    using SA=AudioProcessorValueTreeState::SliderAttachment;
    using CA=AudioProcessorValueTreeState::ComboBoxAttachment;
    Playbox& proc;
    Style look;
    std::array<Slider,pb::count> knobs;
    std::array<ComboBox,pb::count> menus;
    std::array<std::unique_ptr<SA>,pb::count> slides;
    std::array<std::unique_ptr<CA>,pb::count> choices;
    ComboBox patches;
    std::array<Rect,pads> zones{};
    int held=-1,hover=-1,seen[pads]{};
    float lights[pads]{};
    String hint;
    Point<float> pointer{};
    int64 lastTime=0;
    float force=0,point=0,travel=0;
    int technique=natural;

    explicit Panel(Playbox& processor):proc(processor) {
        setLookAndFeel(&look);
        setOpaque(true);
        setSize(1040,776);
        for(int i=0;i<pb::count;++i) {
            auto& s=specs[i];
            if(s.options) {
                auto& box=menus[i];
                box.addItemList(StringArray(s.options),1);
                box.setTitle(s.name);
                addAndMakeVisible(box);
                choices[i]=std::make_unique<CA>(proc.state,s.id,box);
                continue;
            }
            bool key=i>=tine1 && i<=tine5;
            auto& k=knobs[i];
            k.setTitle(s.name);
            k.setSliderStyle(key?Slider::LinearBarVertical:Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle(key?Slider::TextBoxLeft:Slider::TextBoxBelow,false,key?50:76,19);
            k.setColour(Slider::textBoxTextColourId,key?white:grey);
            k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
            k.setColour(Slider::textBoxBackgroundColourId,key?Colour(0xff393939):Colours::transparentBlack);
            k.setColour(Slider::trackColourId,Colours::transparentBlack);
            k.setColour(Slider::thumbColourId,Colours::transparentBlack);
            k.setTextValueSuffix(key?"":String(s.unit)=="%"?"%":" "+String(s.unit));
            k.setMouseDragSensitivity(key?800:175);
            addAndMakeVisible(k);
            slides[i]=std::make_unique<SA>(proc.state,s.id,k);
            k.setNumDecimalPlacesToDisplay(key || String(s.unit)=="%"?0:String(s.unit)=="st"?2:1);
            k.setDoubleClickReturnValue(!key,s.initial);
        }
        patches.addItemList({"Bare wood","Low orbit","Rosin","Loose fittings","Spent cell","Glass tines","Bell tree","Brushwork","Ricochet"},1);
        patches.setTextWhenNothingSelected("Load preset");
        patches.onChange=[this] {
            int p=patches.getSelectedId();
            if(!p) return;
            auto v=defaults();
            if(p==2) { v[tune]=-24; v[decay]=80; v[coupling]=76; v[slotB]=longSpring; v[drift]=44; }
            if(p==3) { v[gesture]=bow; v[friction]=41; v[decay]=60; v[slotA]=wire; v[slotB]=clockwork; }
            if(p==4) { v[slotA]=magnets; v[slotB]=marbles; v[clampA]=12; v[clampB]=21; v[variance]=68; }
            if(p==5) { v[battery]=5.6f; v[drive]=18; v[hiss]=48; v[bias]=56; v[drift]=63; v[tone]=41; }
            if(p==6) { v[slotA]=tongue; v[slotB]=mini; v[tine2]=47; v[tine4]=-36; v[tine5]=300; v[decay]=73; v[piezo]=86; }
            if(p==7) { v[clip1]=bell; v[clip2]=glass; v[clipTune2]=-7; v[exciter]=pick; v[decay]=63; }
            if(p==8) { v[gesture]=scrape; v[exciter]=wireBrush; v[clip1]=spiral; v[friction]=68; }
            if(p==9) { v[gesture]=strike; v[exciter]=ball; v[clip1]=keys; v[grip1]=23; v[clip2]=washer; }
            for(int i=0;i<pb::count;++i) {
                if(i==quality || i==level) continue;
                auto* param=proc.state.getParameter(specs[i].id);
                param->beginChangeGesture();
                param->setValueNotifyingHost(param->convertTo0to1(v[i]));
                param->endChangeGesture();
            }
            patches.setSelectedId(0,dontSendNotification);
        };
        addAndMakeVisible(patches);
        patches.setBounds(365,20,184,34);
        menus[quality].setBounds(715,20,76,34);
        menus[gesture].setBounds(670,103,168,32);
        menus[exciter].setBounds(848,103,168,32);
        for(int i=0;i<8;++i)
            knobs[i==7?sensitivity:tune+i].setBounds(666+89*(i%4),i<4?168:270,83,75);
        for(int i=0;i<2;++i) {
            int y=368+105*i;
            menus[slotA+3*i].setBounds(670,y+30,168,32);
            knobs[pitchA+3*i].setBounds(848,y+16,80,74);
            knobs[clampA+3*i].setBounds(936,y+16,80,74);
            int x=24+319*i;
            menus[clip1+3*i].setBounds(x,530,143,32);
            knobs[clipTune1+3*i].setBounds(x+147,521,76,54);
            knobs[grip1+3*i].setBounds(x+223,521,76,54);
        }
        for(int i=0;i<11;++i)
            knobs[centre+i].setBounds(23+87*i+(i>=4?15:0)+(i>=9?21:0),636,86,88);
        for(int i=0;i<5;++i) {
            zones[1+i]={44,133+i*44,271,41};
            zones[7+i]={341+56*i,133,53,119};
            knobs[tine1+i].setBounds(343+56*i,254,49,21);
        }
        zones[6]={341,290,277,60};
        for(int i=0;i<3;++i) zones[i==0?0:11+i]={44+i*195,381,184,85};
        for(int i=0;i<pads;++i) seen[i]=proc.strikes[i];
        timerCallback();
        startTimerHz(30);
    }
    ~Panel() override { release(); setLookAndFeel(nullptr); }
    void timerCallback() override {
        for(int i=0;i<pads;++i) {
            int stamp=proc.strikes[i];
            lights[i]=stamp!=seen[i]?1.f:lights[i]*.84f;
            seen[i]=stamp;
        }
        hint="Click to play. Drag to sweep. Shift softens the hit. Right-drag scrapes and Option-drag bows.";
        if(hover>=0) {
            hint=String(padNames[hover])+"    /    MIDI "+String(padNotes[hover])+"      ";
            if(held>=0)
                hint+="Velocity "+String(roundToInt(force*127))+"     Position "+String(roundToInt(point*100))+"%";
            else if(hover==6) hint+="Left is coarse, right is fine. Move higher for pressure or faster for a denser scratch.";
            else if(hover>=7 && hover<=11) hint+="Move down the tine to change tone. Click farther right for a harder hit.";
            else hint+="Move along the object for tone. Click higher for a harder hit.";
        }
        for(int i=0;i<pb::count;++i) if(knobs[i].isMouseOverOrDragging() || menus[i].isMouseOver(true))
            hint=tips[i>=tine1 && i<=tine5?tine1:i];
        if(patches.isMouseOver(true)) hint="Load a starting point. Output gain and oversampling stay unchanged.";
        repaint();
    }
    int find(Point<int> pt) {
        for(int i=0;i<pads;++i) if(zones[i].contains(pt)) return i;
        return -1;
    }
    void mouseMove(const MouseEvent& e) override {
        hover=find(e.getPosition());
        setMouseCursor(hover<0?MouseCursor::NormalCursor:MouseCursor::PointingHandCursor);
    }
    void mouseExit(const MouseEvent&) override { hover=-1; }
    void release() { if(held>=0) proc.audition(held,0); held=-1; }
    void mouseDown(const MouseEvent& e) override {
        lastTime=0;
        technique=e.mods.isPopupMenu()?scrape:e.mods.isAltDown()?bow:natural;
        mouseDrag(e);
    }
    void mouseDrag(const MouseEvent& e) override {
        mouseMove(e);
        auto now=e.eventTime.toMilliseconds();
        float distance=pointer.getDistanceFrom(e.position);
        float speed=lastTime?jlimit(0.f,1.f,distance/(.95f*std::max(1.f,float(now-lastTime)))):0;
        lastTime=now;
        pointer=e.position;
        if(hover<0) { release(); return; }
        auto r=zones[hover];
        bool key=hover>=7 && hover<=11;
        float x=(pointer.x-r.getX())/r.getWidth();
        float y=(pointer.y-r.getY())/r.getHeight();
        point=key?y:x;
        if(hover>=1 && hover<=5)
            point=jlimit(0.f,1.f,(pointer.x-r.getX()-54)/(hover==2?152.f:200.f));
        force=.12f+.88f*(key?x:1-y);
        if(e.source.isPen() && e.isPressureValid()) force=.08f+.92f*e.pressure;
        if(e.mods.isShiftDown()) force*=.32f;
        if(hover!=held) {
            release();
            held=hover;
            travel=0;
            proc.audition(held,force,point,technique);
            return;
        }
        int action=technique==natural?int(proc.value(gesture)):technique;
        bool rubbing=action==bow || action==scrape || (action==natural &&
            (held==6 || (held>=12 && int(proc.value(held==12?slotA:slotB))==brush)));
        travel+=distance;
        if(!rubbing && travel>=38) {
            travel=0;
            proc.audition(held,force*(.64f+.36f*speed),point,technique);
        } else proc.slide(held,force,point,speed);
    }
    void mouseUp(const MouseEvent&) override { release(); }

    void paint(Graphics& g) override;
    void board(Graphics& g);
};
void Panel::board(Graphics& g) {
    g.setColour(ink);
    g.fillRoundedRectangle(24,82,618,410,9);
    text(g,{45,92,200,32},"SOUND BOARD",15,white,Justification::centredLeft,true);
    text(g,{330,92,287,32},"KALIMBA    /    CENTS",13,silver,rightAlign,true);
    auto screw=[&](float x,float y) {
        g.setColour(silver); g.fillEllipse(x-4,y-4,8,8);
        g.setColour(ink); g.drawLine(x-2,y+1.5f,x+2,y-1.5f,1.4f);
    };
    for(int i=0;i<pads;++i) {
        auto r=zones[i];
        int x=r.getX(),y=r.getY(),cy=r.getCentreY();
        float light=std::max(lights[i],i==held?.65f:i==hover?.29f:0.f);
        g.setColour(charcoal.interpolatedWith(white,.32f*light));
        g.fillRoundedRectangle(r.toFloat(),4);
        if(i>=1 && i<=5) {
            text(g,{x+10,y,44,41},i<=2?"R0"+String(i):"S0"+String(i-2),14,silver,Justification::centredLeft,true);
            float a=x+54,b=x+254;
            g.setColour(white);
            if(i<=2) {
                g.fillRoundedRectangle(a,cy-3.f,(b-a)*(i==1?1.f:.76f),6,3);
                g.setColour(grey); g.drawHorizontalLine(cy+1,a+4,a+(b-a)*(i==1?.98f:.74f));
                int kind=int(proc.value(i==1?clip1:clip2));
                if(kind!=bare) {
                    float cx=a+(b-a)*(i==1?.9f:.67f);
                    g.setColour(ink); g.fillEllipse(cx-11,cy-11.f,22,22);
                    g.setColour(white); g.drawEllipse(cx-10,cy-10.f,20,20,1.5f);
                    text(g,{int(cx)-9,cy-9,18,18},String(clips[kind]).substring(0,1),13,white,centred,true);
                }
            } else {
                Path p;
                p.startNewSubPath(a,cy);
                float n=15+(i-3)*8;
                for(int j=0;j<=640;++j) {
                    float t=j/640.f,phase=t*n*tau;
                    p.lineTo(a+9+(b-a-18)*t-5*std::sin(phase),cy+(14-i)*std::cos(phase));
                }
                p.lineTo(b,cy);
                g.strokePath(p,PathStrokeType(1.3f));
                screw(b,cy);
            }
            screw(a,cy);
        } else if(i>=7 && i<=11) {
            int j=i-7;
            static const char* names[]={"C","D","E","G","A"};
            int len=82-8*j;
            g.setColour(white);
            g.fillRoundedRectangle(x+17.f,y+8.f,19.f,float(len),3);
            g.setColour(silver); g.fillRect(x,y+26,53,6);
            g.setColour(ink); g.fillRect(x+17,y+32,19,2);
            screw(x+26,y+16);
            text(g,{x,y+94,53,22},names[j],14,white,centred,true);
        } else if(i==6) {
            juce::Random random(217);
            for(int j=0;j<1270;++j) {
                float t=std::sqrt(random.nextFloat());
                float dot=1.05f+2.9f*(1-t)*(1-t);
                g.setColour(white.withAlpha(.17f+.72f*random.nextFloat()));
                g.fillEllipse(x+5+265*t,y+4+random.nextFloat()*31,dot,dot);
            }
            text(g,{x+7,y+39,63,18},"COARSE",12,silver,Justification::centredLeft,true);
            text(g,{x+207,y+39,63,18},"FINE",12,silver,rightAlign,true);
            text(g,r.withTop(y+36),"SANDPAPER",14,white,centred,true);
        } else {
            String label=i==0?"Wood":objects[std::clamp(int(proc.value(i==12?slotA:slotB)),0,16)];
            String tag=i==0?"36":i==12?"A  /  48":"B  /  49";
            text(g,{x+12,y+7,158,16},tag,13,silver,Justification::centredLeft,true);
            text(g,{x+12,y+54,161,24},label,16,white,Justification::centredLeft,true);
            screw(x+166,y+15);
            g.setColour(silver);
            int obj=i==0?-1:int(proc.value(i==12?slotA:slotB));
            if(obj==marbles || obj==magnets) {
                for(int j=0;j<13;++j) {
                    float d=6.f+(j%4)*3;
                    g.drawEllipse(x+12.f+j*12,cy-d*.5f,d,d,1.2f);
                }
            } else if(obj==tongue || obj==brush || obj==chopsticks) {
                for(int j=0;j<28;++j) {
                    float x1=x+13+j*5.7f;
                    g.drawLine(x1,cy+9,x1+4,cy-5-(j%6),2);
                }
            } else {
                for(int k=0;k<(i==0?5:1);++k) {
                    Path wave;
                    for(int j=0;j<=320;++j) {
                        float t=j/320.f;
                        float dy=i==0?(k-2)*4+2*std::sin(t*9+k*.68f):
                            obj==0?0:10*std::sin(t*tau*(4+obj))*std::sin(t*tau*.5f);
                        if(j==0) wave.startNewSubPath(x+12,cy+dy);
                        else wave.lineTo(x+12+j*.5f,cy+dy);
                    }
                    g.strokePath(wave,PathStrokeType(1.2f));
                }
            }
        }
    }
    if(held>=0) {
        auto radius=4+force*6;
        g.setColour(ink); g.drawEllipse(pointer.x-radius,pointer.y-radius,2*radius,2*radius,4);
        g.setColour(white); g.drawEllipse(pointer.x-radius,pointer.y-radius,2*radius,2*radius,1.7f);
    }
    rule(g,44,365,574,grey);
}

void Panel::paint(Graphics& g) {
    g.fillAll(paper);
    g.setColour(ink);
    for(int i=0;i<6;++i) {
        int h=std::array<int,6>{12,26,36,20,30,14}[i];
        g.fillRoundedRectangle(25.f+6*i,37.f-h*.5f,4,float(h),2);
    }
    text(g,{71,10,170,50},"Playbox",39,ink,Justification::centredLeft,true);
    text(g,{223,23,135,28},"CONTACT SYNTH",14,grey,Justification::centredLeft,true);
    text(g,{562,20,145,34},"OVERSAMPLING",13,grey,rightAlign,true);
    for(int ch=0;ch<2;++ch) {
        int y=26+ch*15;
        text(g,{821,y-6,20,18},ch?"R":"L",13,grey,centred,true);
        float dbs=Decibels::gainToDecibels(proc.meter[ch].load());
        for(int i=0;i<28;++i) {
            g.setColour(dbs>=-54+i*2?ink:line);
            g.fillRect(849+6*i,y,4,7);
        }
    }
    board(g);
    auto title=[&](int x,int y,const String& label) {
        text(g,{x,y,170,24},label,15,ink,Justification::centredLeft,true);
    };
    title(670,76,"GESTURE"); title(848,76,"EXCITER");
    rule(g,670,356,346);
    title(670,369,"MOUNT A"); title(670,474,"MOUNT B");
    title(24,501,"ROD 01   /   CLIP"); title(343,501,"ROD 02   /   CLIP");
    g.setColour(line); g.fillRect(332,504,1,66);
    for(int i=0;i<pb::count;++i) {
        if(!slides[i] || (i>=tine1 && i<=tine5)) continue;
        auto r=knobs[i].getBounds();
        String label=specs[i].name;
        if(i==pitchA || i==pitchB || i==clipTune1 || i==clipTune2) label="Pitch";
        if(i==grip1 || i==grip2) label="Grip";
        if(i==clampA || i==clampB) label="Clamp";
        text(g,{r.getX(),r.getY()-19,r.getWidth(),20},label,15,ink,centred,true);
    }
    g.addTransform(AffineTransform::translation(0,76));
    rule(g,24,508,992,grey);
    title(24,512,"CONTACT MICS"); title(389,512,"ANALOGUE"); title(846,512,"OUTPUT");
    g.setColour(line); g.fillRect(376,518,1,125); g.fillRect(832,518,1,125);
    rule(g,24,659,992);
    text(g,{24,661,850,35},hint,15,grey);
    text(g,{875,661,140,35},"MIDI   36 - 55   /   60+",14,ink,rightAlign,true);
}

struct Editor final : AudioProcessorEditor {
    Panel panel;
    explicit Editor(Playbox& p):AudioProcessorEditor(p),panel(p) {
        addAndMakeVisible(panel);
        setResizable(true,true);
        setResizeLimits(780,582,1560,1164);
        getConstrainer()->setFixedAspectRatio(1040.0/776);
        setSize(1040,776);
    }
    void resized() override {
        panel.setTransform(AffineTransform::scale(getWidth()/1040.f,getHeight()/776.f));
    }
};
}
juce::AudioProcessorEditor* Playbox::createEditor() { return new Editor(*this); }
