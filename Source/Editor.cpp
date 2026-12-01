#include "Editor.h"
#include "TableGeometry.h"
#include "LanePresets.h"
#include "SelectiveDice.h"
#include "FunBilliardsBrand.h"
#include "UpdateCheck.h"

namespace rb {
using namespace juce;
namespace {
Colour bg{0xff101610}, slab{0xff1a241b}, line{0xff3d4d41}, dim{0xffb1bfb1},
       light{0xfff1eee0}, mint{0xffa1e8b9}, gold{0xffefc67d};
const std::array<Colour,types> ink{Colour(0xff63d7f9),Colour(0xffffad69),Colour(0xffb0aafa),Colour(0xfff6d97d),Colour(0xfff194b8)};

constexpr std::array<const char*,7> ids{"angle","power","speed","elastic","pitch","volume","dark"};
constexpr std::array<const char*,3> rackIds{"balls","coupleamt","friction"};
constexpr std::array<const char*,5> fxIds{"fxmix","chance","repeats","crushamt","ringhz"};
constexpr std::array<const char*,5> fxTitles{"Wet mix","Hit chance","Repeats","Crush depth","Ring freq."};
constexpr std::array<const char*,4> switchIds{"stutter","reverse","crush","ring"};
constexpr std::array<const char*,4> switchNames{"STUTTER","REVERSE","BIT CRUSH","RING MOD"};
const Colour pink{0xfff194c4};
constexpr float materialChipY=418.f, materialChipHeight=23.f;
constexpr float drumY=258.f, drumRowH=62.f;
const Rectangle<float> laneGrid{79.f,288.f,580.f,124.f};
const Rectangle<float> breakWaveBounds{742.f,316.f,274.f,37.f};
Rectangle<float> breakSliceBounds(int in,int out) {
    return breakWaveBounds.withLeft(breakWaveBounds.getX()+breakWaveBounds.getWidth()*.01f*float(in))
                          .withRight(breakWaveBounds.getX()+breakWaveBounds.getWidth()*.01f*float(out));
}
constexpr float laneBadgeY=383.f, laneStepLabelY=393.f;
constexpr float breakGripHeight=16.f,breakEdgeWidth=6.f;
float lanePanOffset(int pan) {return .20f*float(std::clamp(pan,-100,100));}
float laneBallRadius(const LaneSettings& lane,int step) {
    const auto gain=std::clamp(lane.effectiveGain(step),-36.,6.);
    return float(6.4+8.4*std::pow(10.,(gain-6.)/42.))*(lane.count()==16?1.f:1.21f);
}
std::array<Rectangle<float>,2> breakBands(const LaneSettings& lane) {
    const auto band=[&](int start,int end) {
        const auto x1=table::project(laneSlot(start,lane.count())).x;
        const auto x2=table::project(laneSlot(end,lane.count())).x;
        return Rectangle<float>{x1,laneGrid.getY()+4.f,x2-x1,laneGrid.getHeight()-8.f};
    };
    const auto end=lane.breakLastStep();
    if(lane.breakWraps()) return {band(lane.handoff-1,lane.count()),band(0,end)};
    return {band(lane.handoff-1,end),Rectangle<float>{}};
}
constexpr int sidebarTop=98, sidebarBottom=751, rackOpenY=478, rackClosedY=707;
constexpr int initPresetItem=98, openPresetItem=99, savePresetItem=100;
Rectangle<int> sampleRackRow(int row) {return {736,517+41*row,284,36};}
Rectangle<int> drumSampleRow(int row) {return {741,273+32*row,275,29};}
Rectangle<int> drumGridRow(int row) {return {76,int(drumY+drumRowH*row),574,40};}
bool isSampleFile(const File& file) {return file.hasFileExtension("wav;aif;aiff;flac;ogg;mp3");}
File sampleFromDragText(const String& text) {
    const auto value=text.trim();
    if(value.startsWithIgnoreCase("file:")) {
        const URL url(value);
        if(url.isLocalFile()) return url.getLocalFile();
    }
    return File::isAbsolutePath(value)?File(value):File{};
}
constexpr std::array<const char*,7> titles{"Angle","Force","Speed","Elasticity","Pitch fall","Volume decay","High decay"};
String fmt(double v,int d=0){return String(v,d);}
float shotAngle(Point<float> direction) {return float(std::atan2(direction.y,direction.x)*180./pi);}
float pullPower(Point<float> pull) {
    const auto distance=pull.getDistanceFromOrigin();
    return distance<6.f?0.f:std::clamp(distance/162.f,.04f,1.f);
}
Point<float> cueDirection(double angle) {
    const auto radians=angle*pi/180.;
    return {float(std::cos(radians)),float(std::sin(radians))};
}
Font bodyFont(float size,bool heavy=false) {
    return Font(FontOptions(Font::getDefaultSansSerifFontName(),size,heavy?Font::bold:Font::plain));
}
Font numberFont(float size) {
    return Font(FontOptions(Font::getDefaultMonospacedFontName(),size,Font::plain));
}
void word(Graphics& g,String s,Rectangle<float> r,float size,Colour c,Justification align=Justification::centredLeft,bool heavy=false) {
    g.setColour(c);g.setFont(bodyFont(size,heavy));g.drawFittedText(s,r.toNearestInt(),align,1);
}
void displayTitle(Graphics& g,const String& title,Rectangle<int> box,float size) {
    g.setColour(light);g.setFont(Font(FontOptions(Font::getDefaultSerifFontName(),size,Font::bold)));
    g.drawFittedText(title,box,Justification::centredLeft,1);
}
void chevron(Graphics& g,float x,float y,float w,Colour colour,bool up=false) {
    const float side=w*.5f,h=w*.28f*(up?-1.f:1.f);
    Path p;p.startNewSubPath(x-side,y-h);p.lineTo(x,y+h);p.lineTo(x+side,y-h);
    g.setColour(colour);g.strokePath(p,PathStrokeType(1.45f,PathStrokeType::curved,PathStrokeType::rounded));
}
void transportIcon(Graphics& g,Point<float> centre,float size,bool stop,Colour colour) {
    g.setColour(colour);
    if(stop) {
        g.fillRoundedRectangle(Rectangle<float>(size*.84f,size*.84f).withCentre(centre),1.2f);
        return;
    }
    Path triangle;
    triangle.startNewSubPath(centre.x-size*.34f,centre.y-size*.5f);
    triangle.lineTo(centre.x+size*.52f,centre.y);
    triangle.lineTo(centre.x-size*.34f,centre.y+size*.5f);
    triangle.closeSubPath();
    g.fillPath(triangle);
}
void card(Graphics& g,Rectangle<float> b,Colour c,float rad=14) {
    g.setColour(c);g.fillRoundedRectangle(b,rad);
    g.setColour(line);g.drawRoundedRectangle(b,rad,1);
}
const auto& board=table::felt;
const auto& frame=table::frame;
const Colour brass(0xffd4a769), chalk(0xfffff7da), feltEdge(0xff07261e);

PropertiesFile* settingsPreferences() {
    static const auto preferences=[]{
        auto app=std::make_unique<ApplicationProperties>();
        PropertiesFile::Options options;
        options.applicationName="Fun Billiards";
        options.filenameSuffix=".settings";
        options.folderName="Blue Wings Music";
        options.osxLibrarySubFolder="Application Support";
        app->setStorageParameters(options);
        return app;
    }();
    return preferences->getUserSettings();
}

void oval(juce::Graphics& g,juce::Point<float> q,float r,juce::Colour c) {
    g.setColour(c);g.fillEllipse(q.x-r,q.y-r,r*2,r*2);
}
Path straightAimGuide(Point<float> cue,Point<float> direction,double power) {
    Path ray;
    ray.startNewSubPath(cue+direction*12.f);
    ray.lineTo(cue+direction*float(135.+65.*power));
    return ray;
}
void drawCue(Graphics& g,Point<float> cue,Point<float> direction,const Path& ray,double power,bool pulling) {
    const float dashed[]{4.f,5.f};
    Path broken;
    PathStrokeType(1.2f).createDashedStroke(broken,ray,dashed,2);
    g.setColour(chalk.withAlpha(pulling?.83f:.34f));g.fillPath(broken);
    const auto tip=cue-direction*float(14.+(pulling?power*36.:0.));
    const auto butt=tip-direction*110.f;
    g.setGradientFill(ColourGradient(Colour(0xff633a26),butt,Colour(0xfff3ce97),tip,false));
    g.drawLine(Line<float>(butt,tip),4.f);
}
void drawShotStatus(Graphics& g,Rectangle<float> bounds,Colour lamp,const String& status,
                    std::optional<float> power=std::nullopt,const String& detail={}) {
    g.setColour(Colour(0xff111d16));g.fillRoundedRectangle(bounds,9.f);
    g.setColour(lamp.withAlpha(.34f));g.drawRoundedRectangle(bounds,9.f,1.f);
    auto content=bounds.reduced(14.f,0);
    oval(g,{content.getX(),content.getCentreY()},3.4f,lamp);
    content.removeFromLeft(11.f);
    if(power) {
        const auto meter=content.removeFromRight(113.f);
        word(g,"FORCE "+String(roundToInt(*power*100.f))+"%",content.removeFromRight(69.f),10.f,light,Justification::centredLeft,true);
        for(int i=0;i<10;++i) {
            const Rectangle<float> segment(meter.getX()+11.5f*i,meter.getCentreY()-3.f,9.f,6.f);
            g.setColour(Colour(0xff253e30));g.fillRoundedRectangle(segment,1.5f);
            const auto fill=std::clamp(*power*10.f-float(i),0.f,1.f);
            g.setColour(mint.interpolatedWith(gold,float(i)/9.f));
            g.fillRoundedRectangle(segment.withWidth(segment.getWidth()*fill),1.5f);
        }
    }
    if(detail.isNotEmpty())
        word(g,detail,content.removeFromRight(112.f),9,dim,Justification::centredRight,true);
    word(g,status,content,10,light,Justification::centredLeft,true);
}
void pocketArt(juce::Graphics& g,juce::Point<float> q,float r,juce::Colour accent,bool armed) {
    using namespace juce;
    auto box=Rectangle<float>(2*r,2*r).withCentre(q);
    g.setColour(Colours::black.withAlpha(.50f));g.fillEllipse(box.expanded(3.f).translated(0,3.f));
    g.setGradientFill(ColourGradient(Colour(0xffaa7245),q.x-r,q.y-r,Colour(0xff20110d),q.x+r,q.y+r,false));
    g.fillEllipse(box.expanded(1.7f));
    g.setGradientFill(ColourGradient(Colour(0xff42342b),q.x-r*.5f,q.y-r,Colour(0xff080805),q.x+r*.5f,q.y+r,false));
    g.fillEllipse(box.reduced(1.3f));
    auto mouth=box.reduced(5.1f);
    g.setGradientFill(ColourGradient(Colour(0xff17130f),q.x,q.y+r*.40f,Colour(0xff030403),q.x,q.y-r,false));
    g.fillEllipse(mouth);
    g.saveState();
    Path clip;clip.addEllipse(mouth.reduced(1.5f));g.reduceClipRegion(clip);
    g.setColour(Colour(0xffab8661).withAlpha(.25f));
    for(int i=-4;i<=4;++i) {
        const float x=q.x+float(i)*5.5f;
        g.drawLine(x-8,q.y+r*.14f,x+8,q.y+r*.83f,.65f);
        g.drawLine(x+8,q.y+r*.14f,x-8,q.y+r*.83f,.65f);
    }
    g.restoreState();
    g.setColour(Colour(0xffaf7f50).withAlpha(.48f));g.drawEllipse(box.reduced(2.8f),.7f);
    if(armed) {
        g.setColour(accent.withAlpha(.25f));g.drawEllipse(box.expanded(5.f),3.0f);
        g.setColour(accent.withAlpha(.91f));g.drawEllipse(box.expanded(2.2f),1.45f);
    }
}
void diamond(juce::Graphics& g,float x,float y) {
    juce::Path p;p.startNewSubPath(x,y-3.5f);p.lineTo(x+3.8f,y);p.lineTo(x,y+3.5f);
    p.lineTo(x-3.8f,y);p.closeSubPath();
    g.setColour(juce::Colour(0xff1b1009));g.fillPath(p,juce::AffineTransform::translation(0,1.2f));
    g.setColour(chalk.withAlpha(.83f));g.fillPath(p);
}
constexpr float ballRadiusDraw=10.15f;
Path railMouth(Point<float> q,int slot) {
    Path p;
    if(slot%3==1) {
        // A broad, shallow side mouth rather than a circle laid over the cloth.
        p.startNewSubPath(-18.f,-8.f);p.quadraticTo(-14.f,-18.f,0.f,-18.f);
        p.quadraticTo(14.f,-18.f,18.f,-8.f);p.lineTo(14.f,6.f);
        p.quadraticTo(10.f,13.f,0.f,13.f);p.quadraticTo(-10.f,13.f,-14.f,6.f);
    } else {
        p.startNewSubPath(-18.f,-5.f);p.quadraticTo(-13.f,-18.f,0.f,-18.f);
        p.quadraticTo(13.f,-18.f,18.f,-5.f);p.lineTo(13.5f,5.f);
        p.lineTo(6.5f,14.f);p.quadraticTo(0.f,18.f,-6.5f,14.f);p.lineTo(-13.5f,5.f);
    }
    p.closeSubPath();
    constexpr float angle[]{-.7853982f,0.f,.7853982f,-2.3561945f,3.1415927f,2.3561945f};
    p.applyTransform(AffineTransform::rotation(angle[slot]).translated(q.x,q.y));
    return p;
}
void railPocket(Graphics& g,Point<float> q,int slot) {
    auto path=railMouth(q,slot);
    g.setColour(Colours::black.withAlpha(.35f));
    g.fillPath(path,AffineTransform::translation(.4f,1.8f));
    g.setGradientFill(ColourGradient(Colour(0xff251a14),q.x,q.y-15.f,Colour(0xff020503),q.x,q.y+17.f,false));
    g.fillPath(path);
    g.setColour(Colour(0xff0e120e));g.strokePath(path,PathStrokeType(1.9f));
    g.setColour(brass.withAlpha(.40f));
    g.strokePath(path,PathStrokeType(.62f));
    g.saveState();g.reduceClipRegion(path);
    g.setColour(brass.withAlpha(.17f));
    for(int i=-2;i<=2;++i) {
        float x=q.x+i*5.f;
        g.drawLine(x-4.f,q.y+3.f,x+4.f,q.y+17.f,.56f);
        g.drawLine(x+4.f,q.y+3.f,x-4.f,q.y+17.f,.56f);
    }
    g.restoreState();
}
void impactArt(Graphics& g,const VisualHit& h,float f,float verticalOffset=0.f) {
    const auto q=table::project(h.p).translated(0,verticalOffset);
    const float st=std::sqrt(std::clamp(h.strength,.0f,1.f)), a=(1.f-f)*(.43f+.57f*st);
    const auto matte=ink[size_t(std::clamp(h.material,0,types-1))];
    const auto circle=[&](float r,Colour c,float opacity,float w) {
        g.setColour(c.withAlpha(std::clamp(opacity,0.f,1.f)));
        g.drawEllipse(q.x-r,q.y-r,2*r,2*r,w);
    };
    if(h.shape&HitInward) {
        for(int i=0;i<3;++i) circle(3.f+(1-f)*(23.f+i*6.f),pink,(.26f+.49f*f)*st,1.15f);
        return;
    }
    const float r=4+f*(16+12*st);
    circle(r,matte,a*.54f,1.0f);
    if(h.shape&HitStutter) {
        g.setColour(mint.withAlpha(a*.92f));
        for(int i=0;i<5;++i) {
            const float x=q.x-12+6*i, y=q.y+7+f*13, ht=2.f+float((i+1)%3)*2.f;
            g.drawVerticalLine(roundToInt(x),y,y+ht);
        }
    }
    if(h.shape&HitCrush) {
        g.setColour(Colour(0xff78def0).withAlpha(a*.94f));
        for(int i=0;i<5;++i) {
            float ang=float(i)*1.2566f;
            g.fillRect(q.x+r*std::cos(ang)-2,q.y+r*std::sin(ang)-2,3.4f,3.4f);
        }
    }
    if(h.shape&HitReverse) {
        circle(std::max(2.f,21.f-17.f*f),pink,a*.97f,1.35f);
        circle(std::max(2.f,27.f-22.f*f),pink,a*.54f,.75f);
    }
    if(h.shape&HitRing) {
        circle(r*.64f,pink,a*.88f,1.f);
        circle(r*1.26f,pink,a*.72f,.92f);
    }
    if(h.shape&(HitFM|HitAM)) {
        Path wav;
        for(int i=0;i<13;++i) {
            const float v= i/12.f, x=q.x-r+2*r*v;
            const float y=q.y+std::sin(v*float(pi)*((h.shape&HitFM)?6.f:2.f)+f*4.f)*st*6.f*std::sin(v*float(pi));
            if(i==0) wav.startNewSubPath(x,y); else wav.lineTo(x,y);
        }
        g.setColour(((h.shape&HitFM)?Colour(0xffbcafff):gold).withAlpha(a*.96f));
        g.strokePath(wav,PathStrokeType(1.25f));
    }
    if(h.shape&HitPocket) {
        for(int i=0;i<5;++i) {
            const float angle=float(i)*1.2566f+f;
            oval(g,q.translated(r*.67f*std::cos(angle),r*.67f*std::sin(angle)),1.5f,gold.withAlpha(a*.85f));
        }
    }
}
juce::Image makeTableTexture() {
    using namespace juce;
    Image out(Image::ARGB,1056,566,true);Graphics g(out);
    for(int i=12;i>=1;--i) {
        g.setColour(Colours::black.withAlpha(.035f));
        g.fillRoundedRectangle(frame.expanded(float(i)*.55f).translated(0,4.f),27.f);
    }
    auto oak=ColourGradient(Colour(0xff9d633c),frame.getX(),frame.getY(),Colour(0xff331a10),frame.getRight(),frame.getBottom(),false);
    oak.addColour(.24,Colour(0xff5c311e));oak.addColour(.53,Colour(0xff7b492d));
    oak.addColour(.76,Colour(0xff492618));
    g.setGradientFill(oak);g.fillRoundedRectangle(frame,23.f);
    g.setColour(Colour(0xff23130d));g.drawRoundedRectangle(frame,23.f,2.8f);
    g.setColour(brass.withAlpha(.48f));g.drawRoundedRectangle(frame.reduced(3.5f),21.f,1.f);
    g.setColour(Colour(0xff1f120e).withAlpha(.75f));g.drawRoundedRectangle(frame.reduced(7.f),17.f,1.6f);
    g.saveState();
    Path grain;grain.setUsingNonZeroWinding(false);grain.addRoundedRectangle(frame.reduced(5),18.f);
    grain.addRoundedRectangle(board.expanded(4.f),11.f);g.reduceClipRegion(grain);
    Random random(651421);
    for(int i=0;i<112;++i) {
        const float y=frame.getY()+random.nextFloat()*frame.getHeight();
        Path p;p.startNewSubPath(frame.getX()+1,y);
        const float bend=(random.nextFloat()-.5f)*13.f;
        p.cubicTo(frame.getX()+190,y+bend,frame.getRight()-200,y-bend*.54f,frame.getRight()-1,y+1.f);
        g.setColour((i%3==0?Colour(0xffe8a66b):Colour(0xff261009)).withAlpha(.045f+random.nextFloat()*.16f));
        g.strokePath(p,PathStrokeType(i%7==0?1.3f:.57f));
    }
    g.restoreState();
    g.setColour(Colour(0xff140e0c));g.fillRoundedRectangle(board.expanded(5),13.f);
    auto felt=ColourGradient(Colour(0xff237054),board.getX()+board.getWidth()*.34f,board.getY()+board.getHeight()*.30f,
      Colour(0xff0c392e),board.getRight(),board.getBottom(),true);
    felt.addColour(.49,Colour(0xff195a45));g.setGradientFill(felt);g.fillRoundedRectangle(board,10.f);
    g.saveState();
    Path cloth;cloth.addRoundedRectangle(board,10.f);g.reduceClipRegion(cloth);
    for(int i=0;i<23500;++i) {
        const float x=board.getX()+random.nextFloat()*board.getWidth(), y=board.getY()+random.nextFloat()*board.getHeight();
        g.setColour((i%2==0?Colours::white:Colours::black).withAlpha(.017f+random.nextFloat()*.052f));
        g.fillRect(x,y,.48f+random.nextFloat(),.54f);
    }
    g.setColour(feltEdge.withAlpha(.15f));g.drawRoundedRectangle(board.reduced(4),8.f,8.f);
    g.setColour(chalk.withAlpha(.19f));
    g.drawVerticalLine(roundToInt(board.getX()+board.getWidth()*.25f),board.getY()+18,board.getBottom()-18);
    for(float x:{.25f,.5f,.75f}) {
        const Point<float> q(board.getX()+x*board.getWidth(),board.getCentreY());
        oval(g,q,2.2f,chalk.withAlpha(.39f));oval(g,q,1.0f,feltEdge);
    }
    g.restoreState();
    const auto cushion=[&](float start,float stop,float y,bool top) {
        const float inward=top?1.f:-1.f;
        Path p;p.startNewSubPath(start-9,y-6*inward);p.lineTo(stop+9,y-6*inward);
        p.lineTo(stop,y+8*inward);p.lineTo(start,y+8*inward);p.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xff092e24),start,y-7*inward,Colour(0xff2e8560),start,y+8*inward,false));g.fillPath(p);
        g.setColour(Colour(0xff064031));g.drawLine(start,y+8*inward,stop,y+8*inward,1.0f);
        g.setColour(Colour(0xffcdebb2).withAlpha(.25f));g.drawLine(start+3,y+7*inward,stop-3,y+7*inward,.6f);
    };
    for(bool top:{false,true}) {
        const float y=top?board.getY():board.getBottom();
        cushion(board.getX()+22,board.getCentreX()-16,y,top);
        cushion(board.getCentreX()+16,board.getRight()-22,y,top);
    }
    for(bool left:{false,true}) {
        const float x=left?board.getX():board.getRight(), d=left?1.f:-1.f;
        Path p;p.startNewSubPath(x-6*d,board.getY()+21);p.lineTo(x-6*d,board.getBottom()-21);
        p.lineTo(x+8*d,board.getBottom()-30);p.lineTo(x+8*d,board.getY()+30);p.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xff0d372a),x-6*d,board.getY(),Colour(0xff27855f),x+9*d,board.getY(),false));g.fillPath(p);
        g.setColour(Colour(0xffcdebb2).withAlpha(.23f));g.drawLine(x+7*d,board.getY()+33,x+7*d,board.getBottom()-33,.8f);
    }
    for(int i=1;i<=7;++i) if(i!=4) {
        const float x=board.getX()+float(i)*board.getWidth()/8.f;
        diamond(g,x,frame.getY()+8);diamond(g,x,frame.getBottom()-8);
    }
    for(int i=1;i<=3;++i) {
        const float y=board.getY()+float(i)*board.getHeight()/4.f;
        diamond(g,frame.getX()+12,y);diamond(g,frame.getRight()-12,y);
    }
    for(size_t i=0;i<pocketSlots.size();++i) railPocket(g,table::project(pocketSlots[i]),int(i));
    return out;
}
Image makeLaneTexture() {
    Image img(Image::ARGB,1056,778,true);
    Graphics g(img);
    const auto box=frame.reduced(1.f);
    const auto inside=box.reduced(10.f);
    g.setColour(Colours::black.withAlpha(.38f));g.fillRoundedRectangle(box.translated(0,3),19.f);
    auto rim=ColourGradient(Colour(0xff725036),box.getTopLeft(),Colour(0xff291c15),box.getBottomLeft(),false);
    rim.addColour(.48,Colour(0xff483121));
    g.setGradientFill(rim);g.fillRoundedRectangle(box,20.f);
    g.setColour(brass.withAlpha(.65f));g.drawRoundedRectangle(box.reduced(2),18.f,1.f);
    g.setColour(Colour(0xff1b120e));g.fillRoundedRectangle(inside.expanded(2),14.f);
    auto cloth=ColourGradient(Colour(0xff265746),inside.getTopLeft(),Colour(0xff132c23),inside.getBottomRight(),false);
    cloth.addColour(.50,Colour(0xff1c3d31));g.setGradientFill(cloth);g.fillRoundedRectangle(inside,12.f);
    {
        Graphics::ScopedSaveState saved(g);
        Path clip;clip.addRoundedRectangle(inside,12.f);g.reduceClipRegion(clip);
        Random texture(35797);
        for(int i=0;i<6500;++i) {
            const auto x=inside.getX()+texture.nextFloat()*inside.getWidth();
            const auto y=inside.getY()+texture.nextFloat()*inside.getHeight();
            g.setColour((i%2?Colours::black:chalk).withAlpha(.024f+texture.nextFloat()*.040f));
            g.fillRect(x,y,.65f,.65f);
        }
    }
    for(float x:{206.f,370.f,534.f}) {
        diamond(g,x,box.getY()+5.f);diamond(g,x,box.getBottom()-5.f);
    }
    return img;
}
void smallLock(Graphics& g,float x,float y,Colour colour) {
    g.setColour(colour);
    g.drawRoundedRectangle(x-4.f,y+2.f,8.f,6.f,1.f,1.05f);
    g.drawRoundedRectangle(x-2.3f,y-1.5f,4.6f,5.f,2.1f,1.05f);
    g.fillEllipse(x-.65f,y+4.1f,1.3f,1.5f);
}
void laneNumberBadge(Graphics& g,Point<float> q,float r,int semitones) {
    if(semitones==0) return;
    static const auto outlines=[] {
        std::array<Path,97> shapes;
        const auto font=Font(FontOptions(32.f,Font::bold)).withHorizontalScale(.88f);
        for(int pitch=-48;pitch<=48;++pitch) {
            if(pitch==0) continue;
            GlyphArrangement glyphs;
            glyphs.addLineOfText(font,table::laneBallLabel(pitch),0.f,0.f);
            glyphs.createPath(shapes[size_t(pitch+48)]);
        }
        return shapes;
    }();
    const auto size=r*1.44f;
    const auto disk=Rectangle<float>(size,size).withCentre(q);
    g.setColour(Colour(0xff172d25).withAlpha(.42f));
    g.fillEllipse(disk.expanded(.43f));
    g.setGradientFill(ColourGradient(Colour(0xfffdfcf5),q,Colour(0xffe2ddd0),q.translated(size*.5f,0),true));
    g.fillEllipse(disk);
    g.setColour(Colour(0xfffffff7).withAlpha(.75f));g.drawEllipse(disk.reduced(.45f),.50f);

    // Position the visible outline, not the nominal font line box (which has uneven whitespace).
    const auto& ink=outlines[size_t(std::clamp(semitones,-48,48)+48)];
    const auto bounds=ink.getBounds();
    if(bounds.isEmpty()) return;
    const auto scale=std::min(size*.74f/bounds.getWidth(),size*.49f/bounds.getHeight());
    const auto fit=AffineTransform::scale(scale).translated(q.x-bounds.getCentreX()*scale,q.y-bounds.getCentreY()*scale);
    g.setColour(Colour(0xff121615));
    g.fillPath(ink,fit);
}
void ballArt(juce::Graphics& g,juce::Point<float> q,float r,juce::Colour c,int number) {
    using namespace juce;
    auto b=Rectangle<float>(2*r,2*r).withCentre(q);
    g.setColour(Colours::black.withAlpha(.33f));g.fillEllipse(b.expanded(1.3f).translated(1.1f,2.1f));
    auto coat=ColourGradient(c.brighter(.31f),q.x-r*.44f,q.y-r*.65f,c.darker(.94f),q.x+r*.73f,q.y+r*.81f,true);
    coat.addColour(.57,c.darker(.06f));g.setGradientFill(coat);g.fillEllipse(b);
    g.setColour(Colour(0xff111e18).withAlpha(.75f));g.drawEllipse(b,.85f);
    if(number>=0) {
        const auto tag=Rectangle<float>(r*.75f,r*.75f).withCentre(q.translated(r*.11f,r*.09f));
        g.setColour(chalk.withAlpha(.91f));g.fillEllipse(tag);
        word(g,String(number),tag.expanded(1.f),std::max(5.f,r*.54f),Colour(0xff211b15),Justification::centred,true);
    }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(.77f),q.x-r*.42f,q.y-r*.55f,
       Colours::white.withAlpha(.09f),q.x-r*.08f,q.y-r*.30f,false));
    g.fillEllipse(q.x-r*.66f,q.y-r*.70f,r*.63f,r*.27f);
}

}
Editor::Theme::Theme() {
    setColour(Label::textColourId,light);
    setColour(Slider::textBoxTextColourId,Colour(0xfff6deb0));
    setColour(Slider::textBoxOutlineColourId,Colour(0xff536347));
    setColour(Slider::textBoxBackgroundColourId,Colour(0xff111d16));
    setColour(Slider::textBoxHighlightColourId,Colour(0xff425b42));
    setColour(ComboBox::backgroundColourId,Colour(0xff233529));setColour(ComboBox::textColourId,light);
    setColour(ComboBox::outlineColourId,Colour(0xff52614a));setColour(ComboBox::arrowColourId,gold);
    setColour(PopupMenu::backgroundColourId,Colour(0xff1b2a20));setColour(PopupMenu::textColourId,light);
    setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff385341));
    setColour(PopupMenu::highlightedTextColourId,Colour(0xfffff1d5));
    setColour(TextEditor::textColourId,light);setColour(TextEditor::backgroundColourId,slab);
    setColour(TooltipWindow::backgroundColourId,slab);
    setColour(TooltipWindow::textColourId,light);
    setColour(TooltipWindow::outlineColourId,brass);
}
void Editor::Theme::drawComboBox(Graphics& g,int w,int h,bool down,int,int,int,int,ComboBox& box) {
    const auto r=Rectangle<float>(float(w),float(h)).reduced(.6f);
    const bool active=box.isEnabled();
    const bool focused=active&&(box.hasKeyboardFocus(true)||box.isPopupActive());
    const auto base=box.findColour(ComboBox::backgroundColourId);
    const auto edge=focused?gold:box.findColour(ComboBox::outlineColourId);
    g.setGradientFill(ColourGradient(base.brighter(active?.12f:.03f),r.getTopLeft(),base.darker(down?.18f:.28f),r.getBottomLeft(),false));
    g.fillRoundedRectangle(r,6.f);
    g.setColour(edge.withMultipliedAlpha(active?1.f:.42f));g.drawRoundedRectangle(r,6.f,focused?1.15f:.8f);
    const float split=r.getRight()-25.f;
    {
        Graphics::ScopedSaveState save(g);
        Path mask;mask.addRoundedRectangle(r.reduced(1.f),5.f);
        g.reduceClipRegion(mask);
        g.setColour(gold.withAlpha(!active?.04f:focused?.18f:.09f));
        g.fillRect(Rectangle<float>(split,r.getY(),25.f,r.getHeight()));
    }
    g.setColour(edge.withMultipliedAlpha(.70f));g.drawVerticalLine(roundToInt(split),r.getY()+4.f,r.getBottom()-4.f);
    chevron(g,split+12.5f,r.getCentreY(),8.f,box.findColour(ComboBox::arrowColourId).withMultipliedAlpha(active?1.f:.38f),box.isPopupActive());
}
Font Editor::Theme::getComboBoxFont(ComboBox& c) {
    return bodyFont(c.getHeight()>=25?12.4f:11.7f,true);
}
void Editor::Theme::positionComboBoxText(ComboBox& c,Label& label) {
    label.setBounds(9,1,std::max(0,c.getWidth()-38),std::max(0,c.getHeight()-2));
    label.setFont(getComboBoxFont(c));label.setJustificationType(Justification::centredLeft);
}
void Editor::Theme::drawPopupMenuBackground(Graphics& g,int w,int h) {
    g.fillAll(findColour(PopupMenu::backgroundColourId));
    const auto b=Rectangle<float>(float(w),float(h)).reduced(1.f);
    g.setColour(Colour(0xff101b14));g.drawRect(b,1.f);
    g.setColour(brass.withAlpha(.63f));g.drawRoundedRectangle(b.reduced(1.f),5.f,.9f);
}
void Editor::Theme::getIdealPopupMenuItemSize(const String& text,bool separator,int standard,int& w,int& h) {
    h=separator?9:std::max(29,standard);
    w=separator?48:std::max(102,50+GlyphArrangement::getStringWidthInt(bodyFont(12.4f,true),text));
}
void Editor::Theme::drawPopupMenuItem(Graphics& g,const Rectangle<int>& area,bool separator,bool enabled,
                                     bool highlighted,bool ticked,bool submenu,const String& text,
                                     const String& shortcut,const Drawable* icon,const Colour* overrideColour) {
    const auto r=area.toFloat();
    if(separator) {
        g.setColour(line);g.drawHorizontalLine(area.getCentreY(),r.getX()+6,r.getRight()-6);
        return;
    }
    const auto row=r.reduced(2.f,1.5f);
    if(enabled&&(highlighted||ticked)) {
        const auto fill=findColour(PopupMenu::highlightedBackgroundColourId);
        g.setColour(highlighted?fill:fill.withAlpha(.44f));g.fillRoundedRectangle(row,5.f);
        g.setColour(brass.withAlpha(highlighted?.48f:.26f));g.drawRoundedRectangle(row,5.f,.8f);
    }
    const auto alpha=enabled?1.f:.36f;
    const float cx=r.getX()+13.f,cy=r.getCentreY();
    if(ticked) {
        Path mark;mark.startNewSubPath(cx-3.5f,cy);mark.lineTo(cx-1.f,cy+2.7f);mark.lineTo(cx+4.3f,cy-3.2f);
        g.setColour(gold.withMultipliedAlpha(alpha));g.strokePath(mark,PathStrokeType(1.45f,PathStrokeType::curved,PathStrokeType::rounded));
    } else if(icon) icon->drawWithin(g,Rectangle<float>(14,14).withCentre({cx,cy}),RectanglePlacement::centred,alpha);
    const auto colour=overrideColour?*overrideColour:findColour(highlighted?PopupMenu::highlightedTextColourId:PopupMenu::textColourId);
    auto textArea=r.withTrimmedLeft(25.f).withTrimmedRight(submenu?19.f:11.f);
    if(shortcut.isNotEmpty()) {
        const float w=float(GlyphArrangement::getStringWidthInt(numberFont(10.f),shortcut)+7);
        const auto s=textArea.removeFromRight(w);
        g.setFont(numberFont(10.f));g.setColour(dim.withMultipliedAlpha(alpha));g.drawFittedText(shortcut,s.toNearestInt(),Justification::centredRight,1);
        textArea.removeFromRight(7.f);
    }
    word(g,text,textArea,12.f,colour.withMultipliedAlpha(alpha),Justification::centredLeft,highlighted||ticked);
    if(submenu) {
        Graphics::ScopedSaveState save(g);
        const Point<float> q{r.getRight()-9.f,cy};
        g.addTransform(AffineTransform::rotation(float(-pi*.5),q.x,q.y));
        chevron(g,q.x,q.y,7.f,gold.withMultipliedAlpha(alpha));
    }
}
Label* Editor::Theme::createSliderTextBox(Slider& s) {
    auto* label=LookAndFeel_V4::createSliderTextBox(s);
    label->setComponentID("slider-value-field");
    label->setFont(numberFont(s.getComponentID()=="manual-bpm"?12.f:11.3f));
    label->setColour(Label::textWhenEditingColourId,label->findColour(Label::textColourId));
    label->setColour(Label::backgroundWhenEditingColourId,Colours::transparentBlack);
    label->setColour(Label::outlineWhenEditingColourId,Colours::transparentBlack);
    label->setColour(TextEditor::outlineColourId,Colours::transparentBlack);
    label->setColour(CaretComponent::caretColourId,gold);
    label->onEditorShow=[label]{
        if(auto* field=label->getCurrentTextEditor()) {
            field->setIndents(0,0);
            field->setBorder(BorderSize<int>(0,4,0,4));
            field->setJustification(Justification::centred);
        }
    };
    return label;
}
void Editor::Theme::drawLabel(Graphics& g,Label& label) {
    if(label.getComponentID()!="slider-value-field") {
        LookAndFeel_V4::drawLabel(g,label);
        return;
    }
    const auto box=label.getLocalBounds().toFloat().reduced(.6f);
    const bool focused=label.isBeingEdited()||label.hasKeyboardFocus(true);
    const auto* parent=label.getParentComponent();
    const bool syncedTempo=!label.isEnabled() && parent && parent->getComponentID()=="manual-bpm";
    const float alpha=label.isEnabled() || syncedTempo?1.f:.43f;
    const auto top=syncedTempo?Colour(0xff1c2b21):focused?Colour(0xff344635):Colour(0xff24362b);
    g.setGradientFill(ColourGradient(top.withAlpha(alpha),box.getTopLeft(),
        Colour(0xff14231b).withAlpha(alpha),box.getBottomLeft(),false));
    g.fillRoundedRectangle(box,5.f);
    g.setColour((focused?gold:Colour(0xff52654f)).withAlpha(alpha*(focused?.95f:.74f)));
    g.drawRoundedRectangle(box,5.f,focused?1.2f:.8f);
    if(!label.isBeingEdited()) {
        g.setColour((syncedTempo?mint:label.findColour(Label::textColourId)).withMultipliedAlpha(alpha));
        g.setFont(label.getFont());
        g.drawFittedText(label.getText(),label.getLocalBounds().reduced(4,0),Justification::centred,1,.8f);
    }
}
void Editor::Theme::drawButtonBackground(Graphics& g,Button& b,const Colour&,bool hi,bool down) {
    auto bounds=b.getLocalBounds().toFloat().reduced(.5f);
    const auto id=b.getComponentID();
    if(id=="lane-controls-heading" || id=="sample-rack-heading") {
        if(hi || down || b.hasKeyboardFocus(false)) {
            g.setColour(mint.withAlpha(down?.11f:.06f));g.fillRoundedRectangle(bounds,6.f);
            if(b.hasKeyboardFocus(false)) {g.setColour(brass);g.drawRoundedRectangle(bounds,6.f,1.f);}
        }
        return;
    }
    const bool primary=b.getComponentID()=="shot", stop=b.getComponentID()=="stop";
    const bool mode=b.getComponentID().startsWith("mode-");
    const bool active=b.isEnabled(), selected=b.getToggleState(), focus=b.hasKeyboardFocus(false);
    const bool muted=selected&&b.getComponentID().endsWith("-mute");
    const float lift=down?0.f:2.f, rad=b.getHeight()>31?9.f:6.f;
    auto face=bounds.withTrimmedBottom(lift).translated(0,down?1.f:0.f);
    const auto edge=primary?Colour(0xffa4deb0):stop?Colour(0xff976c58):muted?Colour(0xffbf7e75):selected?brass:Colour(0xff53654f);
    const auto lo=primary?Colour(0xff6faa83):stop||muted?Colour(0xff3a2925):selected?Colour(0xff352e21):Colour(0xff182820);
    const auto hiTone=primary?Colour(0xffd1efce):stop||muted?Colour(0xff63463d):selected?Colour(0xff58503a):Colour(0xff354d3b);
    const auto surface=active?hiTone:hiTone.darker(.65f);
    g.setColour(Colour(0xff080f0b).withAlpha(.84f));g.fillRoundedRectangle(bounds,rad);
    g.setGradientFill(ColourGradient(hi&&active?surface.brighter(.13f):surface,face.getTopLeft(),lo,face.getBottomLeft(),false));
    g.fillRoundedRectangle(face,rad);
    g.setColour((focus?gold:edge).withMultipliedAlpha(active?1.f:.55f));g.drawRoundedRectangle(face,rad,focus?1.3f:.9f);
    if(mode&&selected) {
        g.setColour(gold.withAlpha(.84f));g.fillRoundedRectangle(face.getX()+10,face.getCentreY()-1.6f,3.2f,3.2f,1.6f);
    }
}
void Editor::Theme::drawButtonText(Graphics& g,TextButton& b,bool hi,bool down) {
    auto r=b.getLocalBounds().toFloat().reduced(6,0).translated(0,down?1.f:-.5f);
    const bool primary=b.getComponentID()=="shot",stop=b.getComponentID()=="stop";
    const auto colour=(primary?Colour(0xff10271a):stop?Colour(0xffffe1d2):light).withAlpha(b.isEnabled()?1.f:.44f);
    if(primary || stop) {
        transportIcon(g,r.getCentre(),16.f,stop,colour);
        return;
    }
    const auto id=b.getComponentID();
    if(id=="plugin-settings" || id=="settings-close") {
        const auto centre=r.getCentre();
        g.setColour(colour);
        if(id=="settings-close") {
            g.drawLine(Line<float>(centre.translated(-4,-4),centre.translated(4,4)),1.3f);
            g.drawLine(Line<float>(centre.translated(4,-4),centre.translated(-4,4)),1.3f);
        } else {
            Path gear;
            gear.addStar(centre,8,5.6f,8.f);
            g.strokePath(gear,PathStrokeType(1.25f,PathStrokeType::curved,PathStrokeType::rounded));
            g.drawEllipse(Rectangle<float>(5.5f,5.5f).withCentre(centre),1.25f);
            if(b.getProperties()["updateAvailable"]) oval(g,centre.translated(11.f,-8.f),2.8f,mint);
        }
        return;
    }
    if(id=="lock-tool") {
        const auto centre=r.getCentre();
        Graphics::ScopedSaveState keep(g);
        g.addTransform(AffineTransform::scale(1.45f).translated(centre.x,centre.y-4.7f));
        smallLock(g,0.f,0.f,b.getToggleState()?gold:colour);
        return;
    }
    if(id=="lane-controls-heading" || id=="sample-rack-heading") {
        const auto indicator=r.removeFromRight(18);
        word(g,b.getButtonText(),r,13.f,light,Justification::centredLeft,true);
        chevron(g,indicator.getCentreX(),indicator.getCentreY(),8.f,hi?gold:dim,b.getToggleState());
        return;
    }
    if(id=="save-lane-preset") {
        const auto centre=r.getCentre();
        Path disk;
        disk.startNewSubPath(-7,-7);disk.lineTo(4,-7);disk.lineTo(7,-4);
        disk.lineTo(7,7);disk.lineTo(-7,7);disk.closeSubPath();
        disk.startNewSubPath(-3,-7);disk.lineTo(-3,-2);disk.lineTo(3,-2);disk.lineTo(3,-7);
        disk.startNewSubPath(-4,7);disk.lineTo(-4,2);disk.lineTo(4,2);disk.lineTo(4,7);
        g.setColour(hi?mint:colour);
        g.strokePath(disk,PathStrokeType(1.4f,PathStrokeType::curved,PathStrokeType::rounded),
                     AffineTransform::translation(centre.x,centre.y));
        return;
    }
    if(id.endsWith("-mute") || id.endsWith("-solo")) {
        const auto labelColour=b.getToggleState()?(id.endsWith("-mute")?Colour(0xffffc0b5):gold):dim;
        word(g,b.getButtonText(),r,10.f,labelColour,Justification::centred,true);
        return;
    }
    if(id.startsWith("sample-preview-") || id.startsWith("take-preview-") || id=="lane-break-preview") {
        const bool playing=b.getToggleState();
        transportIcon(g,r.getCentre(),10.5f,playing,(playing?gold:mint).withMultipliedAlpha(b.isEnabled()?1.f:.44f));
        return;
    }
    const bool backward=id=="older-takes" || id=="previous-preset" || id=="shift-lane-left" || id.startsWith("previous-sample-");
    if(backward || id=="newer-takes" || id=="next-preset" || id=="shift-lane-right" || id.startsWith("next-sample-")) {
        Graphics::ScopedSaveState keep(g);
        const auto centre=r.getCentre();
        g.addTransform(AffineTransform::rotation(float(backward?pi*.5:-pi*.5),centre.x,centre.y));
        chevron(g,centre.x,centre.y,8.f,colour);
        return;
    }
    const bool load=b.getComponentID().startsWith("sample-load-");
    const bool regenerate=id=="lane-break-regenerate";
    if(load||regenerate||id=="free-table-reset"||id.startsWith("sample-restore-")) {
        Path icon;
        if(load) {
            // Open folder: the flap is angled forward, distinct from a closed file icon.
            icon.startNewSubPath(3.f,15.f);icon.lineTo(3.f,5.f);icon.quadraticTo(3.f,4.f,4.f,4.f);
            icon.lineTo(7.f,4.f);icon.lineTo(9.f,6.f);icon.lineTo(14.f,6.f);
            icon.quadraticTo(15.f,6.f,15.f,7.f);icon.lineTo(15.f,8.5f);
            icon.startNewSubPath(3.f,15.f);icon.lineTo(5.2f,8.5f);icon.lineTo(16.9f,8.5f);
            icon.lineTo(14.7f,15.f);icon.closeSubPath();
        } else {
            icon.addCentredArc(10.f,10.f,5.8f,5.8f,0.f,-.94f,4.40f,true);
            icon.startNewSubPath(5.32f,2.85f);icon.lineTo(5.32f,6.58f);icon.lineTo(9.05f,6.58f);
            if(regenerate) icon.applyTransform(AffineTransform::scale(-1.f,1.f).translated(20.f,0.f));
        }
        const auto pos=r.getCentre()-Point<float>(10.f,10.f);
        g.setColour((load?(hi?mint:light):gold).withMultipliedAlpha(b.isEnabled()?1.f:.44f));
        g.strokePath(icon,PathStrokeType(1.55f,PathStrokeType::curved,PathStrokeType::rounded),
                     AffineTransform::translation(pos.x,pos.y));
        return;
    }
    word(g,b.getButtonText(),r,b.getHeight()>31?13.f:10.8f,colour,Justification::centred,true);
}
void Editor::Theme::drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,Slider::SliderStyle,Slider& s) {
    if(s.getComponentID()=="manual-bpm") return;
    const float cy=float(y)+float(h)*.5f;
    const float begin=float(x)+5.f, end=std::max(begin,float(x+w)-5.f);
    pos=jlimit(begin,end,pos);
    const float alpha=s.isEnabled()?1.f:.32f;
    const auto accent=s.hasKeyboardFocus(true)?gold:mint;
    g.setColour(Colour(0xff102018));g.drawLine(begin,cy,end,cy,4.3f);
    g.setColour(Colour(0xff586851).withMultipliedAlpha(alpha));g.drawLine(begin,cy,end,cy,1.2f);
    g.setColour(accent.withMultipliedAlpha(.66f*alpha));g.drawLine(begin,cy,pos,cy,2.f);
    g.setColour(Colours::black.withAlpha(.35f*alpha));g.fillEllipse(pos-4.4f,cy-3.5f,8.8f,8.8f);
    g.setColour(accent.withMultipliedAlpha(alpha));g.fillEllipse(pos-3.8f,cy-3.8f,7.6f,7.6f);
    g.setColour(Colours::white.withAlpha(alpha*.49f));g.fillEllipse(pos-1.8f,cy-2.2f,2.6f,1.6f);
}
void Editor::Theme::drawToggleButton(Graphics& g,ToggleButton& b,bool hi,bool down) {
    const bool active=b.isEnabled(), selected=b.getToggleState();
    auto r=b.getLocalBounds().toFloat().reduced(.7f).translated(0,down?1.f:0.f);
    const auto accent=b.getComponentID()=="fx"?pink:b.getComponentID()=="fx-bypass"?gold:mint;
    auto c=selected?Colour(0xff25372c).interpolatedWith(accent,.12f):Colour(0xff202d23);
    if(hi&&active)c=c.brighter(.13f);
    g.setColour(c.withMultipliedAlpha(active?1.f:.55f));g.fillRoundedRectangle(r,6.f);
    g.setColour(b.hasKeyboardFocus(false)?gold:selected?accent.withAlpha(active?.54f:.23f):line);
    g.drawRoundedRectangle(r,6.f,1.f);
    auto lamp=Point<float>(r.getX()+10.5f,r.getCentreY());
    const auto colour=(selected?accent:Colour(0xff556b58)).withAlpha(active?1.f:.4f);
    oval(g,lamp,2.55f,colour);
    word(g,b.getButtonText(),r.withTrimmedLeft(10.f).reduced(4.f,0),10.6f,(selected?accent:dim).withAlpha(active?1.f:.43f),Justification::centred,true);
}
void Editor::DiceButton::roll(int face) {
    result=face;when=Time::getMillisecondCounterHiRes();repaint();
}
void Editor::DiceButton::tick() {
    if(!rolling()) return;
    if(Time::getMillisecondCounterHiRes()-when>=485.) when=-1.;
    repaint();
}
void Editor::DiceButton::paintButton(Graphics& g,bool hi,bool down) {
    const float t=rolling()?float(jlimit(0.,1.,(Time::getMillisecondCounterHiRes()-when)/485.)):1.f;
    const float bounce=t<.73f?std::sin(float(pi)*t/.73f)*4.f:std::sin(float(pi)*(t-.73f)/.27f)*1.5f;
    const int face=t<.8f?1+(int(t*23.f)+result)%6:result;
    const auto bounds=getLocalBounds().toFloat();
    const float size=std::min(28.f,bounds.getHeight()-8.f);
    const float scale=size/28.f;
    const auto center=bounds.getCentre().translated(0,-1.f-bounce*scale);
    const auto front=Rectangle<float>(size,size).withCentre(center);
    const float spin=-float(2*pi)*std::pow(1.f-t,1.55f);
    const float alpha=!isEnabled()&&!rolling()?.55f:1.f;
    const bool rhythm=getButtonText().startsWith("ROLL");
    const auto accent=rhythm?mint:gold;
    g.setColour(accent.withAlpha((hi||hasKeyboardFocus(false))?.23f:.12f));
    g.fillRoundedRectangle(bounds.reduced(.5f),9.f);
    g.setColour(accent.withAlpha((hi||hasKeyboardFocus(false))?.69f:.27f));
    g.drawRoundedRectangle(bounds.reduced(.5f),9.f,1.f);
    g.setColour(Colours::black.withAlpha(.46f));g.fillEllipse(Rectangle<float>(33.f*scale,6.f*scale).withCentre(bounds.getCentre().translated(0,13.f*scale)));
    {
        Graphics::ScopedSaveState keep(g);
        g.addTransform(AffineTransform::rotation(spin,center.x,center.y).translated(0,down?2.f:0.f));
        g.setColour(Colour(0xff74532b).interpolatedWith(Colour(0xff315f4c),rhythm?.9f:0.f).withAlpha(alpha));
        g.fillRoundedRectangle(front.translated(0,2.f),6.f);
        auto fade=ColourGradient(Colour(0xfffff5d6).withAlpha(alpha),front.getTopLeft(),
                   accent.interpolatedWith(Colour(0xffeef8dd),.46f).withAlpha(alpha),front.getBottomRight(),false);
        g.setGradientFill(fade);g.fillRoundedRectangle(front,6.f);
        g.setColour(Colour(0xfffffff3).withAlpha(.65f*alpha));g.drawRoundedRectangle(front.reduced(1.f),5.f,1.f);
        auto pip=[&](int x,int y){
            const auto q=center.translated(7.f*x*scale,7.f*y*scale);
            oval(g,q.translated(0,.5f),2.15f*scale,Colour(0xff746746).withAlpha(alpha));
            oval(g,q,1.9f*scale,Colour(0xff1a3429).withAlpha(alpha));
        };
        if(face%2) pip(0,0);
        if(face>=2) {pip(-1,-1);pip(1,1);}
        if(face>=4) {pip(1,-1);pip(-1,1);}
        if(face==6) {pip(-1,0);pip(1,0);}
    }
}
class Editor::Settings final : public Component {
public:
    explicit Settings(Editor& editor):owner(editor),
        wingsLogo(Drawable::createFromImageData(FunBilliardsBrand::bluewings_svg,FunBilliardsBrand::bluewings_svgSize)) {
        setComponentID("plugin-settings-panel");
        setTitle("Fun Billiards settings");
        setWantsKeyboardFocus(true);
        close.setComponentID("settings-close");
        close.setTitle("Close settings");
        close.setTooltip("Close settings (Esc)");
        close.onClick=[this]{owner.setSettingsVisible(false);};
        impact.setComponentID("settings-impact-fx");
        impact.setTooltip("Show collision flashes, ball trails, and scoring effects.");
        impactAttach=std::make_unique<BAttach>(owner.proc.state,"impactui",impact);
        autoCheck.setComponentID("settings-auto-update");
        autoCheck.setTooltip("Check for a published Fun Billiards update when the plug-in editor opens.");
        check.setComponentID("settings-check-update");
        release.setComponentID("settings-view-release");
        release.setTooltip("Open the latest public Fun Billiards release on GitHub.");
        check.onClick=[this]{checkForUpdate();};
        release.onClick=[] {URL(UpdateCheck::releasesPage()).launchInDefaultBrowser();};
        for(auto* child:std::array<Component*,4>{&close,&impact,&autoCheck,&check}) addAndMakeVisible(child);
        addChildComponent(release);
        const bool configured=UpdateCheck::configured();
        autoCheck.setEnabled(configured);check.setEnabled(configured);
        release.setVisible(configured);
        updateStatus=configured?"Check for a newer version on GitHub.":"Updates are not configured for this build.";
        if(configured) {
            if(auto* prefs=settingsPreferences())
                autoCheck.setToggleState(prefs->getBoolValue("autoCheckForUpdates",false),dontSendNotification);
            autoCheck.onClick=[this]{
                if(auto* prefs=settingsPreferences()) {
                    prefs->setValue("autoCheckForUpdates",autoCheck.getToggleState());
                    prefs->saveIfNeeded();
                }
                if(autoCheck.getToggleState()) {
                    owner.proc.claimStartupUpdateCheck();
                    checkForUpdate();
                }
            };
            if(autoCheck.getToggleState() && owner.proc.claimStartupUpdateCheck()) checkForUpdate();
        }
    }

    void poll() {
        const auto completed=updates.takeResult();
        if(!completed) return;
        check.setEnabled(true);
        const bool available=completed->status==UpdateCheck::Status::available;
        owner.settingsButton.getProperties().set("updateAvailable",available);
        owner.settingsButton.setTooltip(available?"Settings. A Fun Billiards update is available.":"Open settings");
        owner.settingsButton.repaint();
        switch(completed->status) {
            case UpdateCheck::Status::available: updateStatus="Update available "+completed->version;break;
            case UpdateCheck::Status::current: updateStatus="You have the latest version.";break;
            case UpdateCheck::Status::noRelease: updateStatus="No public release found.";break;
            case UpdateCheck::Status::unavailable: updateStatus="Could not check for updates. Try again.";break;
        }
        repaint();
    }
    void paint(Graphics& g) override {
        g.fillAll(Colours::black.withAlpha(.57f));
        card(g,panel.toFloat(),slab);
        const auto x=float(panel.getX()),y=float(panel.getY());
        word(g,"SETTINGS",{x+22,y+13,306,25},13,gold,Justification::centredLeft,true);
        if(wingsLogo) wingsLogo->drawWithin(g,{x+22,y+50,46,46},RectanglePlacement::centred,1.f);
        displayTitle(g,"Fun Billiards",{panel.getX()+82,panel.getY()+47,230,34},25.f);
        word(g,"v" JucePlugin_VersionString,{x+325,y+60,63,17},11,dim,Justification::centredRight);
        word(g,String::fromUTF8("Made by BlueWingsMusic（羽翼深蓝）"),{x+83,y+82,305,20},11,light);
        g.setColour(line);g.drawHorizontalLine(panel.getY()+153,x+22,x+394);
        word(g,"UPDATES",{x+22,y+162,306,19},11,gold,Justification::centredLeft,true);
        const bool available=bool(owner.settingsButton.getProperties().getWithDefault("updateAvailable",false));
        word(g,updateStatus,{x+22,y+218,365,22},11,available?mint:dim);
    }
    void resized() override {
        panel=getLocalBounds().withSizeKeepingCentre(416,298);
        const auto x=panel.getX(),y=panel.getY();
        close.setBounds(x+366,y+12,28,25);
        impact.setBounds(x+22,y+114,180,24);
        autoCheck.setBounds(x+22,y+185,254,26);
        check.setBounds(x+22,y+251,169,29);
        release.setBounds(x+202,y+251,151,29);
    }
    void mouseDown(const MouseEvent& e) override {
        if(!panel.contains(e.getPosition())) owner.setSettingsVisible(false);
    }

private:
    void checkForUpdate() {
        if(!updates.start()) return;
        updateStatus="Checking for updates...";
        check.setEnabled(false);
        repaint();
    }
    Editor& owner;
    std::unique_ptr<Drawable> wingsLogo;
    Rectangle<int> panel;
    TextButton close,check{"CHECK FOR UPDATES"},release{"VIEW RELEASE"};
    ToggleButton impact{"IMPACT VISUALS"},autoCheck{"CHECK ON STARTUP"};
    std::unique_ptr<BAttach> impactAttach;
    UpdateCheck updates;
    String updateStatus;
};

Editor::Editor(Processor& p):AudioProcessorEditor(p),proc(p) {
    setWantsKeyboardFocus(true);
    fxViewport.setComponentID("fx-viewport");
    fxViewport.setTitle("FX controls");
    fxViewport.setViewedComponent(&fxBody,false);
    fxViewport.setScrollBarsShown(true,false);
    fxViewport.setScrollBarThickness(8);
    fxViewport.getVerticalScrollBar().setColour(ScrollBar::thumbColourId,mint.withAlpha(.55f));
    addChildComponent(fxViewport);
    for(int i=0;i<int(knobs.size());++i) {
        auto& k=knobs[size_t(i)];
        k.label.setText(titles[size_t(i)],dontSendNotification);
        k.label.setFont(Font(FontOptions(13.f)));
        k.slide.setSliderStyle(Slider::LinearHorizontal);
        k.slide.setTextBoxStyle(Slider::TextBoxRight,false,54,19);
        k.slide.setName(titles[size_t(i)]);
        k.slide.setTitle(titles[size_t(i)]);
        if(i<2) k.attach=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state,ids[size_t(i)],k.slide);
        if(i<2) k.slide.onValueChange=[this]{repaint(27,98,687,516);};
        if(i==0) k.slide.setTextValueSuffix(" deg");
        if(i==4) k.slide.setTextValueSuffix(" st");
        addAndMakeVisible(k.label);addAndMakeVisible(k.slide);
    }
    for(size_t i=0;i<fxKnobs.size();++i) {
        auto& k=fxKnobs[i];
        k.label.setText(fxTitles[i],dontSendNotification); k.label.setFont(Font(FontOptions(13.f)));
        k.slide.setSliderStyle(Slider::LinearHorizontal); k.slide.setTextBoxStyle(Slider::TextBoxRight,false,57,19);
        k.slide.setName(fxTitles[i]); k.slide.setTitle(fxTitles[i]);
        if(i==4) k.slide.setTextValueSuffix(" Hz");
        k.slide.setScrollWheelEnabled(false);
        fxBody.addChildComponent(k.label);fxBody.addChildComponent(k.slide);
    }
    for(size_t i=0;i<fxToggle.size();++i) {
        auto& t=fxToggle[i]; t.setButtonText(switchNames[i]);t.setComponentID("fx");
        fxBody.addChildComponent(t);
    }
    fxToggle[0].setTooltip("Retrigger a short slice at the chosen sync division");
    fxToggle[1].setTooltip("Play the processed slice backward");
    fxToggle[2].setTooltip("Reduce bit depth and hold samples");
    fxToggle[3].setTooltip("Multiply by a sine carrier to create sidebands");
    stepLabel.setText("Repeat step",dontSendNotification); stepLabel.setFont(Font(FontOptions(13.f)));
    for(int i=0;i<5;++i) stepMenu.addItem(kStepLabels[i],i+1);
    stepMenu.setTitle("Repeat step");
    fxBody.addChildComponent(stepLabel);fxBody.addChildComponent(stepMenu);
    fxReverseLabel.setText("Reverse timing",dontSendNotification);
    fxCellMixLabel.setText("Wet mix",dontSendNotification);
    fxSharedLabel.setText("SHARED FX SETTINGS",dontSendNotification);
    fxAllHint.setText("Roll FX and wet mix for every occupied step.",dontSendNotification);
    for(auto* label:{&fxReverseLabel,&fxCellMixLabel,&fxSharedLabel,&fxAllHint}) {
        label->setFont(bodyFont(11.f,label==&fxSharedLabel));
        label->setColour(Label::textColourId,label==&fxSharedLabel?gold:dim);
        fxBody.addChildComponent(*label);
    }
    for(auto* control:std::array<Component*,11>{&gameplayTab,&effectsTab,&motionTab,&rackTab,&playTab,&impactTab,&glitchTab,&fillTab,&laneFxTab,&laneControlsHeading,&sampleRackHeading})
        addChildComponent(control);
    fxBody.addChildComponent(fxPreset);fxBody.addChildComponent(fxClear);fxBody.addChildComponent(fxBypass);
    laneControlsHeading.setComponentID("lane-controls-heading");sampleRackHeading.setComponentID("sample-rack-heading");
    laneControlsHeading.onClick=[this]{setSampleRackExpanded(!sampleRackExpanded);};
    sampleRackHeading.onClick=[this]{setSampleRackExpanded(!sampleRackExpanded);};
    laneFxTab.setComponentID("lane-fx-tab");
    gameplayTab.setComponentID("gameplay-tab");effectsTab.setComponentID("effects-tab");
    motionTab.setComponentID("shot-tab");rackTab.setComponentID("table-tab");impactTab.setComponentID("impact-tab");
    glitchTab.setComponentID("glitch-tab");
    gameplayTab.onClick=[this]{tab(gameplayPage);};effectsTab.onClick=[this]{tab(effectsPage);};
    motionTab.onClick=[this]{tab(Panel::motion);};
    glitchTab.onClick=[this]{tab(Panel::glitch);};
    rackTab.onClick=[this]{if(laneOn) setSampleRackExpanded(false);tab(laneOn?Panel::drums:Panel::rack);};
    impactTab.onClick=[this]{tab(Panel::impact);};fillTab.onClick=[this]{tab(Panel::fill);};
    playTab.onClick=[this]{tab(Panel::play);};
    playTab.setComponentID("pockets-tab");
    laneFxTab.onClick=[this]{setSampleRackExpanded(false);tab(Panel::laneFx);};
    addChildComponent(callPocket);addChildComponent(keyMode);
    callAttach=std::make_unique<BAttach>(proc.state,"callpocket",callPocket);
    pocketSound.setComponentID("pocket-sound");
    pocketSound.setTooltip("Add a short sound when a ball drops into a regular pocket.");
    addChildComponent(pocketSound);
    pocketSoundAttach=std::make_unique<BAttach>(proc.state,kPocketSound,pocketSound);
    callPocket.setTooltip("Calls one pocket, enables the moving table, and gives a payoff only if hit");
    callPocket.onClick=[this]{if(callPocket.getToggleState()) proc.set("breaktable",1);};
    keyMode.setTooltip("Tune FM carriers and tonal grain tails, not sampled percussion transients");
    for(int i=0;i<3;++i) {
        auto& b=bagButtons[size_t(i)];
        b.setButtonText(kBagLabels[i]);b.setTitle(String("Call ")+kBagLabels[i]+" pocket");
        b.onClick=[this,i]{proc.set("target",float(i));};addChildComponent(b);
    }
    for(int i=0;i<4;++i) {groove.addItem(kGrooveLabels[i],i+1);scale.addItem(kScaleLabels[i],i+1);}
    for(int i=0;i<12;++i) root.addItem(kNoteLabels[i],i+1);
    groove.setTitle("Fill groove");root.setTitle("Root note");scale.setTitle("Scale");
    addChildComponent(groove);addChildComponent(root);addChildComponent(scale);addChildComponent(grooveLabel);
    grooveAttach=std::make_unique<CAttach>(proc.state,"groove",groove);
    grooveLabel.setText("Groove",dontSendNotification);grooveLabel.setFont(Font(FontOptions(13.f)));
    grooveStrength.label.setText("Strength",dontSendNotification);grooveStrength.label.setFont(Font(FontOptions(13.f)));
    grooveStrength.slide.setTitle("Groove strength");
    grooveStrength.slide.setSliderStyle(Slider::LinearHorizontal);
    grooveStrength.slide.setTextBoxStyle(Slider::TextBoxRight,false,54,19);
    grooveStrength.attach=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state,"groovemix",grooveStrength.slide);
    addChildComponent(grooveStrength.label);addChildComponent(grooveStrength.slide);

    addChildComponent(glassShot);addChildComponent(reroll);
    constexpr const char* fillNames[]{"FILL TO BEAT","ACCENT SHAPING","GLASS PROFILE","PRISM GATE","CAPTURE POCKET"};
    for(int i=0;i<5;++i) {
        auto& b=fillSwitch[size_t(i)];b.setButtonText(fillNames[size_t(i)]);
        b.setComponentID(i>=3?"fx":"fill");addChildComponent(b);
        if(i<3) fillSwitchAttach[size_t(i)]=std::make_unique<BAttach>(proc.state,kFillIds[i],b);
    }
    fillSwitch[3].setTooltip("Moving Table only. Crossing the gate turns the next three hits into glass/ring tones.");
    fillSwitch[4].setTooltip("Moving Table only. The pocket swallows balls and grains their last hit.");
    for(int i=0;i<4;++i) fillBeats.addItem(kFillLabels[i],i+1);
    fillBeats.setTitle("Lead in to downbeat");
    addChildComponent(fillBeats);addChildComponent(fillBeatsLabel);
    fillBeatsLabel.setText("Lead-in",dontSendNotification);fillBeatsLabel.setFont(Font(FontOptions(13.f)));
    fillBeatsAttach=std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(proc.state,"fillbeats",fillBeats);
    fillDensity.label.setText("Hit budget",dontSendNotification);fillDensity.label.setFont(Font(FontOptions(13.f)));
    fillDensity.slide.setTitle("Maximum hits in the fill");fillDensity.slide.setSliderStyle(Slider::LinearHorizontal);
    fillDensity.slide.setTextBoxStyle(Slider::TextBoxRight,false,54,19);
    fillDensity.attach=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state,"density",fillDensity.slide);
    addChildComponent(fillDensity.label);addChildComponent(fillDensity.slide);
    reroll.onClick=[this]{proc.fire(false,0,true);};
    reroll.setTooltip("New samples and FX random draws using the last throw's physical trajectory");
    glassShot.onClick=[this]{
        proc.set("fill",1);proc.set("accent",1);proc.set("glass",1);
        proc.set("fillbeats",1);proc.set("density",7);
        for(auto* id:switchIds) proc.setModeParameter(id,0);
        proc.powerBreak();
    };
    glassShot.setTooltip("Load a one-beat Glass Suck-In, then play a full-power shot");

    for(auto* control:std::array<Component*,7>{&movingBalls,&fixedTargets,&targetPicker,&targetSize,&solidTarget,&throughTarget,&powerShot})
        addChildComponent(control);
    fixedTargets.setComponentID("fixed-targets");movingBalls.setComponentID("moving-balls");
    solidTarget.setComponentID("target-solid");throughTarget.setComponentID("target-through");
    fixedTargets.setTooltip("Strike stationary targets. Drag a target to reposition it.");
    movingBalls.setTooltip("Use a rack of balls that roll and collide with each other.");
    fixedTargets.onClick=[this]{cancelAim();proc.set("breaktable",0);timerCallback();};
    movingBalls.onClick=[this]{cancelAim();proc.set("breaktable",1);timerCallback();};
    targetPicker.setComponentID("target-picker");targetPicker.setTitle("Fixed target");
    for(size_t i=0;i<pads.size();++i)
        targetPicker.addItem(String(int(i+1)).paddedLeft('0',2)+"  /  "+names[size_t(pads[i].material)],int(i+1));
    targetPicker.setSelectedId(1,dontSendNotification);
    targetPicker.onChange=[this]{updateTableControls(proc.params());repaint();};
    targetSize.setComponentID("target-size");targetSize.setTitle("Selected target size");
    targetSize.setTooltip("Resize the selected target within the available space. Double-click for the default size.");
    targetSize.setSliderStyle(Slider::LinearHorizontal);
    targetSize.setRange(kTargetMinSize,kTargetMaxSize,1);
    targetSize.setTextValueSuffix(" %");
    targetSize.setTextBoxStyle(Slider::TextBoxRight,false,55,22);
    targetSize.setDoubleClickReturnValue(true,100.);
    targetSize.onValueChange=[this]{
        const int selected=targetPicker.getSelectedId()-1;
        if(selected<0) return;
        proc.resizeTarget(size_t(selected),roundToInt(targetSize.getValue()));
        updateTableControls(proc.params());
        repaint();
    };
    auto setTargetCollision=[this](bool passThrough) {
        const int selected=targetPicker.getSelectedId()-1;
        if(selected>=0) proc.set(kTargetIds[selected][2],passThrough?1.f:0.f);
        timerCallback();
    };
    solidTarget.onClick=[setTargetCollision]{setTargetCollision(false);};
    throughTarget.onClick=[setTargetCollision]{setTargetCollision(true);};
    solidTarget.setTooltip("The cue ball bounces off this target.");
    throughTarget.setTooltip("Play the material when the cue ball enters, without changing its path or speed.");
    powerShot.setTooltip("Switch to Moving Balls, aim at the rack and launch at full force");
    powerShot.onClick=[this]{proc.powerBreak();timerCallback();};
    rackMaterial.setComponentID("rack-ball-material");rackMaterial.setTitle("Selected rack ball material");
    rackMaterial.setTooltip("Choose the material sound for the selected ball.");
    rackMaterial.addItem("Rack default",1);
    for(int i=0;i<types;++i) rackMaterial.addItem(names[size_t(i)],i+2);
    rackMaterial.onChange=[this]{
        if(selectedRackBall<1 || rackMaterial.getSelectedId()<1) return;
        proc.setModeParameter(kRackBallMaterialIds[selectedRackBall-1],float(rackMaterial.getSelectedId()-1));
        repaint(27,98,1004,516);
    };
    addChildComponent(rackMaterial);
    couplingLabel.setText("Collision",dontSendNotification);couplingLabel.setFont(Font(FontOptions(13.f)));
    for(int i=0;i<4;++i) coupling.addItem(kCouplingLabels[i],i+1);
    coupling.setTitle("Ball-to-ball collision sound");
    addChildComponent(couplingLabel);addChildComponent(coupling);
    constexpr const char* rackTitles[]{"Rack balls","Cross depth","Rolling drag"};
    for(int i=0;i<3;++i) {
        auto& k=rackKnobs[size_t(i)];
        k.label.setText(rackTitles[i],dontSendNotification);k.label.setFont(Font(FontOptions(13.f)));
        k.slide.setSliderStyle(Slider::LinearHorizontal);k.slide.setTextBoxStyle(Slider::TextBoxRight,false,54,19);
        k.slide.setName(rackTitles[i]);k.slide.setTitle(rackTitles[i]);
        addChildComponent(k.label);addChildComponent(k.slide);
    }
    fxPreset.onClick=[this]{
        for(auto* id:{"stutter","reverse","crush","chance"}) proc.setModeParameter(id,1);
        proc.setModeParameter("ring",0);proc.setModeParameter("fxmix",.84f);
        proc.setModeParameter("repeats",5);proc.setModeParameter("fxstep",2);proc.setModeParameter("crushamt",.66f);
    };
    fxPreset.setTooltip("Load the factory Stutter, Reverse and Bit Crush combination.");
    fxClear.setComponentID("fx-clear");
    fxClear.setTitle("Clear global FX");
    fxClear.setTooltip("Turn off global FX and reset their controls to factory defaults.");
    fxClear.onClick=[this]{proc.clearGlobalFx();};
    fxBypass.setComponentID("fx-bypass");
    fxBypass.setTitle("Bypass FX");
    fxBypass.onClick=[this]{
        proc.set(laneOn?kLaneFxBypass:kFreeFxBypass,fxBypass.getToggleState()?1.f:0.f);
    };
    addAndMakeVisible(sync);addAndMakeVisible(shuffle);
    sync.setComponentID("tempo-sync");
    sync.setTitle("Sync tempo to host");
    sync.setTooltip("Follow the host tempo. Turn Sync off to set BPM manually.");
    sync.onClick=[this]{updateTempoControls();};
    bpm.setComponentID("manual-bpm");
    bpm.setTitle("Tempo in BPM");
    bpm.setTooltip("Click to type or drag up or down. Turn Sync off to edit.");
    bpm.setSliderStyle(Slider::LinearBarVertical);
    bpm.setTextBoxStyle(Slider::TextBoxRight,false,94,28);
    bpm.setSliderSnapsToMousePosition(false);
    bpm.setMouseDragSensitivity(240);
    bpm.setMouseCursor(MouseCursor::UpDownResizeCursor);
    bpm.setScrollWheelEnabled(false);
    addAndMakeVisible(bpm);
    shot.setComponentID("shot");halt.setComponentID("stop");
    halt.setTitle("Stop");halt.setTooltip("Stop playback (Esc)");
    addAndMakeVisible(shot);addAndMakeVisible(dice);addAndMakeVisible(halt);
    shot.setTooltip("Fire at the selected angle and force");
    shot.onClick=[this]{launch();};halt.onClick=[this]{cancelAim();proc.stop();repaint();};
    saveTake.setComponentID("save-take");saveTake.setTitle("Save take");
    saveTake.setTooltip("Save one pass to the Take Tray. While playing, save the loop you hear.");
    saveTake.onClick=[this]{savingTake=proc.saveLane();timerCallback();};
    addChildComponent(saveTake);
    dice.setComponentID("roll-dice");
    dice.onClick=[this] {
        if(dice.rolling() || proc.busy.load()) return;
        auto& rng=Random::getSystemRandom();
        const int face=1+rng.nextInt(6);
        const auto seed=uint32_t(rng.nextInt())|1u;
        if(proc.get("steplane")>.5?proc.rollPattern(seed,face):proc.fire(true,seed)) dice.roll(face);
    };
    for(int i=0;i<4;++i) palette.addItem(paletteNames[i],i+1);
    palette.setTitle("Factory sound palette");
    palette.setTooltip("Default sound bank for Sample Rack, Free Table and Step Lane balls set to Rack.");
    addAndMakeVisible(palette);paletteAttach=std::make_unique<CAttach>(proc.state,"palette",palette);
    paletteLayer.slide.setSliderStyle(Slider::LinearHorizontal);
    paletteLayer.slide.setTextBoxStyle(Slider::TextBoxRight,false,47,17);
    paletteLayer.slide.setTitle("Hybrid electronic layer depth");
    paletteLayer.attach=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state,"palblend",paletteLayer.slide);
    addChildComponent(paletteLayer.slide);
    reverseTiming.addItem("After Hit",1);reverseTiming.addItem("Suck-In",2);
    reverseTiming.setTitle("Reverse timing");
    reverseTiming.setTooltip("After Hit reverses the slice. Suck-In rises before the collision and keeps the original attack.");
    fxBody.addChildComponent(reverseTiming);
    auto addSampleButtons=[this](TextButton& preview,TextButton& load,TextButton& restore,int slot,
                                const String& suffix,const String& name) {
        preview.setComponentID("sample-preview-"+suffix);
        load.setComponentID("sample-load-"+suffix);
        restore.setComponentID("sample-restore-"+suffix);
        preview.setTitle("Preview "+name+" sample");load.setTitle("Load custom "+name+" sample");
        restore.setTitle("Restore factory "+name+" sounds");
        for(auto* button:{&preview,&load,&restore}) {
            button->setTooltip(button->getTitle());
            addChildComponent(*button);
        }
        preview.onClick=[this,slot] {
            if(slot<types) proc.toggleMaterialPreview(slot);
            else proc.toggleDrumPreview(slot-types);
            timerCallback();
        };
        load.onClick=[this,slot]{import(slot);};
        restore.onClick=[this,slot]{loadSampleIntoSlot(slot,{});};
    };
    for(int i=0;i<types;++i) {
        addSampleButtons(samplePreviews[size_t(i)],imports[size_t(i)],reset[size_t(i)],i,String(i),names[i]);
        auto& previous=previousSample[size_t(i)];
        auto& next=nextSample[size_t(i)];
        previous.setComponentID("previous-sample-"+String(i));next.setComponentID("next-sample-"+String(i));
        previous.setTitle("Previous "+String(names[i])+" sound");next.setTitle("Next "+String(names[i])+" sound");
        previous.setTooltip(previous.getTitle());next.setTooltip(next.getTitle());
        const auto select=[this,i](int direction) {
            const auto current=proc.selectedMaterialSlot(i)+1;
            proc.selectMaterialSlot(i,(current+materialSlotCount+1+direction)%(materialSlotCount+1)-1);
            timerCallback();
        };
        previous.onClick=[select]{select(-1);};next.onClick=[select]{select(1);};
        addChildComponent(previous);addChildComponent(next);
    }
    for(int row=0;row<drumRows;++row) {
        auto& buttons=drumSampleButtons[size_t(row)];
        addSampleButtons(buttons.preview,buttons.load,buttons.restore,types+row,"drum-"+String(row),kDrumLabels[row]);
    }
    for(int i=0;i<3;++i) {
        auto& preview=previews[size_t(i)];
        preview.setComponentID("take-preview-"+String(i));
        preview.setTooltip("Preview the selected WAV export. Click again to stop.");
        preview.onClick=[this,i] {
            if(auto* c=row(i)) proc.toggleTakePreview(c->id);
            timerCallback();
        };
        addChildComponent(preview);
        auto& d=drags[size_t(i)];d.setButtonText("DRAG WAV");d.setTitle("Drag WAV for take "+String(i+1));
        d.setTooltip("Drag to your DAW. Click to copy the selected export's temporary file path.");
        d.onDrag=[this,i]{drag(i);};
        d.onClick=[this,i]{if(auto* c=row(i)) SystemClipboard::copyTextToClipboard(c->exportFile(proc.get("exportstart")>.5).getFullPathName());};
        addChildComponent(d);
    }
    addAndMakeVisible(older); addAndMakeVisible(newer);
    older.setComponentID("older-takes");newer.setComponentID("newer-takes");
    older.setTitle("Older takes"); newer.setTitle("Newer takes");
    older.setTooltip(older.getTitle());newer.setTooltip(newer.getTitle());
    older.onClick=[this]{++page;timerCallback();repaint();}; newer.onClick=[this]{--page;timerCallback();repaint();};
    addAndMakeVisible(laneMode);addAndMakeVisible(tableMode);addAndMakeVisible(clubMode);addChildComponent(newRack);
    tableMode.setComponentID("mode-table");laneMode.setComponentID("mode-lane");clubMode.setComponentID("mode-club");
    tableMode.setTooltip("Free Table: aim and shoot a physical or fixed-pad table");
    laneMode.setTooltip("Step Lane: arrange ball hits on a BPM grid. Click again to return from Drum Rack.");
    clubMode.setTooltip("A whole game of six-ball pool. Does not generate production takes.");
    newRack.setComponentID("club-new-rack");
    newRack.setTooltip("Start a new six-ball round. Keeps your session best.");
    newRack.onClick=[this]{if(proc.resetClub()){clubReplay.reset();clubView=proc.currentClub();clubAngle=0.f;clubPower=.76f;aiming=false;repaint();}};
    freeTableReset.setComponentID("free-table-reset");
    freeTableReset.setTitle("Reset Free Table");
    freeTableReset.setTooltip("Restore the Free Table to its factory settings.");
    freeTableReset.onClick=[this]{
        if(clubOn || laneOn || proc.busy.load()) return;
        cancelAim();
        if(!proc.resetFreeTable()) return;
        selectedRackBall=-1;
        targetPicker.setSelectedId(1,dontSendNotification);
        freePage=gameplayPage=Panel::motion;
        effectsPage=Panel::impact;
        modeChanged(false);
        timerCallback();
    };
    addChildComponent(freeTableReset);
    tableMode.onClick=[this]{if(clubOn)setClubMode(false);if(laneOn){proc.set("steplane",0);modeChanged(false);}};
    laneMode.onClick=[this]{
        if(clubOn)setClubMode(false);
        if(!laneOn){proc.set("steplane",1);modeChanged(true);}
        else if(panel==Panel::drums) tab(Panel::laneFx);
    };
    clubMode.onClick=[this]{if(!clubOn)setClubMode(true);};
    for(int count=1;count<=maxLaneSteps;++count)
        laneCount.addItem(String(count)+(count==1?" Step":" Steps"),count);
    laneCount.setTitle("Lane step count");
    laneCount.setComponentID("lane-count");
    laneCount.setTooltip("Set the number of steps shared by Step Lane and Drum Rack.");
    laneCount.onChange=[this]{proc.setLaneStepCount(laneCount.getSelectedId());repaint();};
    std::array<PopupMenu,3> rhythmMenus;
    for(int note=1;note<=128;note*=2)
        for(size_t i=0;i<laneDivisions.size();++i) {
            const auto& division=laneDivisions[i];
            if(division.note==note) rhythmMenus[size_t(division.feel)].addItem(int(i)+1,division.label);
        }
    const std::array<const char*,3> rhythmNames{"Straight","Triplet","Dotted"};
    for(size_t i=0;i<rhythmMenus.size();++i)
        laneDivision.getRootMenu()->addSubMenu(rhythmNames[i],rhythmMenus[i]);
    laneDivision.setComponentID("lane-division");
    laneDivision.setTitle("Lane note division");
    laneDivision.setTooltip("Set the duration of one step. T = triplet, D = dotted.");
    laneDivision.onChange=[this]{
        if(const auto id=laneDivision.getSelectedId();id>0) proc.setLaneDivision(id-1);
        repaint();
    };
    laneClear.setTooltip("Clear the visible steps. Hidden steps stay available when you expand the grid.");
    laneClear.onClick=[this]{
        for(int i=0;i<proc.params().lane.count();++i) proc.clearLaneSlot(i);
        if(selectedLane>=0) selectedLane=-1;
        refreshLaneInspector(proc.params().lane);repaint();
    };
    auto makeLaneSlider=[this](Slider& s,const char* title,const char* id,double lo,double hi,double inc,const char* suffix,double reset) {
        s.setComponentID(id);s.setTitle(title);s.setName(title);
        s.setSliderStyle(Slider::LinearHorizontal);
        s.setRange(lo,hi,inc);s.setTextValueSuffix(suffix);
        s.setTextBoxStyle(Slider::TextBoxRight,false,55,22);
        s.setDoubleClickReturnValue(true,reset);addChildComponent(s);
    };
    makeLaneSlider(laneSwing,"Swing","lane-swing",50,75,1,"%",50);
    laneSwing.setTooltip("50% is straight. Higher values delay the second slot of each step pair.");
    laneSwingAttach=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state,"laneswing",laneSwing);
    makeLaneSlider(lanePitch,"Selected ball pitch","lane-pitch",-48,48,1," st",0);
    lanePitch.setTooltip("Relative to this sample's original pitch. Double-click to reset.");
    makeLaneSlider(laneGain,"Selected volume","lane-gain",-36,6,.1," dB",0);
    laneGain.setTooltip("Adjust the selected ball or Break volume. Double-click to reset.");
    makeLaneSlider(lanePan,"Selected pan","lane-pan",-100,100,1,"",0);
    lanePan.setTooltip("Adjust the stereo position of the selected ball or Break. Double-click to center.");
    lanePan.textFromValueFunction=[](double value) {
        const auto pan=roundToInt(value);
        return pan==0?String("C"):String(pan<0?"L":"R")+String(std::abs(pan));
    };
    lanePan.valueFromTextFunction=[](const String& text) {
        const auto value=text.trim().toUpperCase();
        if(value.startsWithChar('L')) return -std::abs(value.substring(1).getDoubleValue());
        if(value.startsWithChar('R')) return std::abs(value.substring(1).getDoubleValue());
        return value.getDoubleValue();
    };
    lanePan.updateText();
    lanePalette.setComponentID("lane-sound-bank");
    lanePalette.setTitle("Selected ball sound bank");
    lanePalette.setTooltip("Rack follows Sample Rack and its custom sample. Choose a factory bank for this ball.");
    lanePalette.setTextWhenNothingSelected("Select ball");
    lanePalette.addItem("Rack",1);
    for(size_t i=0;i<std::size(paletteNames);++i)
        lanePalette.addItem(paletteNames[i],int(i)+2);
    lanePalette.onChange=[this]{
        const auto bank=lanePalette.getSelectedId();
        if(bank>0 && selectedLane>=0 && proc.get(kLaneStepIds[selectedLane])>0)
            proc.set(kLanePaletteIds[selectedLane],float(bank-1));
    };
    addChildComponent(lanePalette);
    laneRhythm.setComponentID("lane-ball-rhythm");
    laneRhythm.setTitle("Selected ball rhythm");
    laneRhythm.setTooltip("Triplet plays three evenly spaced hits. Dotted plays at the start and three quarters through the step.");
    laneRhythm.setTextWhenNothingSelected(laneRhythmLabels[0]);
    for(size_t i=0;i<std::size(laneRhythmLabels);++i) laneRhythm.addItem(laneRhythmLabels[i],int(i)+1);
    laneRhythm.onChange=[this]{
        const auto rhythm=laneRhythm.getSelectedId();
        if(rhythm>0 && selectedLane>=0 && proc.get(kLaneStepIds[selectedLane])>0) {
            proc.set(kLaneRhythmIds[selectedLane],float(rhythm-1));
            repaint();
        }
    };
    addChildComponent(laneRhythm);
    lanePitch.onValueChange=[this]{
        if(selectedLane>=0 && proc.get(kLaneStepIds[selectedLane])>0)
            proc.set(kLanePitchIds[selectedLane],float(lanePitch.getValue()));
    };
    laneGain.onValueChange=[this]{
        if(selectedLane==breakSelection) proc.set(kBreakGain,float(laneGain.getValue()));
        else if(selectedLane>=0) proc.setLaneGain(selectedLane,float(laneGain.getValue()));
    };
    lanePan.onValueChange=[this]{
        if(selectedLane==breakSelection) proc.set(kBreakPan,float(lanePan.getValue()));
        else if(selectedLane>=0 && proc.get(kLaneStepIds[selectedLane])>0) {
            proc.set(kLanePanIds[selectedLane],float(lanePan.getValue()));
            repaint(laneGrid.toNearestInt());
        }
    };
    for(auto* c:std::array<Component*,3>{&laneCount,&laneDivision,&laneClear}) addChildComponent(*c);
    diceScope.addItemList({"Rhythm + Material","Material Only","Rhythm Only"},1);
    diceScope.setTitle("Dice scope");
    diceScopeAttach=std::make_unique<CAttach>(proc.state,"laneroll",diceScope);
    lockTool.setClickingTogglesState(true);
    lockTool.setComponentID("lock-tool");
    lockTool.setTitle("Lock Tool");
    lockTool.setTooltip("Toggle locks by clicking balls or empty steps. Alt-click also works.");
    lockTool.onClick=[this]{repaint();};
    undoDice.setTooltip("Restore the pattern before the latest roll");
    undoDice.onClick=[this]{if(proc.undoRoll()) {refreshLaneInspector(proc.params().lane);repaint();}};
    shiftLaneLeft.setComponentID("shift-lane-left");shiftLaneRight.setComponentID("shift-lane-right");
    shiftLaneLeft.setTitle("Shift pattern left");shiftLaneRight.setTitle("Shift pattern right");
    shiftLaneLeft.setTooltip("Move Step Lane balls, effects and Break left by one step, wrapping around.");
    shiftLaneRight.setTooltip("Move Step Lane balls, effects and Break right by one step, wrapping around.");
    shiftLaneLeft.onClick=[this]{shiftLanePattern(-1);};
    shiftLaneRight.onClick=[this]{shiftLanePattern(1);};
    addChildComponent(shiftLaneLeft);addChildComponent(shiftLaneRight);
    handoff.addItem("Clear range",1);
    breakEnd.addItem("Full shot",1);
    for(int i=1;i<=16;++i) {
        const auto step="Step "+String(i).paddedLeft('0',2);
        handoff.addItem(step,i+1);breakEnd.addItem(step,i+1);
    }
    handoff.setComponentID("lane-handoff");
    handoff.setTitle("Start of Break");
    handoff.setTooltip("The first step replaced by the Break clip.");
    handoff.onChange=[this]{
        const int start=handoff.getSelectedId()-1;
        if(start<0) return;
        const auto lane=proc.params().lane;
        if(start>0 && !lane.hasBreak() && lane.breakEnd==0)
            proc.set("lanebreakend",float(lane.count()));
        if(start==0) proc.set(kBreakMute,0.f);
        proc.set("lanehandoff",float(start));
        if(start==0) proc.clearGeneratedBreak();
        const auto updated=proc.params().lane;
        updateBreakControls(updated);
        refreshLaneInspector(updated);
        repaint();
    };
    breakEnd.setComponentID("lane-break-end");breakEnd.setTitle("Last step of Break");
    breakEnd.setTooltip("Last step of the clip. A step before Start wraps to the next pass.");
    breakEnd.onChange=[this]{
        const int end=breakEnd.getSelectedId()-1;
        if(end>=0) proc.set("lanebreakend",float(end));
        updateBreakControls(proc.params().lane);
        repaint();
    };
    breakSource.setComponentID("lane-break-source");breakSource.setTitle("Break audio source");
    breakSource.setTooltip("Use a rendered random rack or a Take from its first sound. Break uses its own mix; material mute and solo do not remix the file.");
    breakSource.onChange=[this]{
        const int id=breakSource.getSelectedId();
        if(id>=100) {
            breakTakeImportTicket=proc.requestBreakTakeImport(id-100);
            loadingBreakTakeId=breakTakeImportTicket?id-100:0;
        } else if(id==1 || id==2) {
            proc.cancelBreakTakeImport(breakTakeImportTicket);
            breakTakeImportTicket=0;loadingBreakTakeId=0;
            if(id==1) proc.setBreakTake(0);
        }
        if(loadingBreakTakeId) {saveTake.setEnabled(false);saveLanePreset.setEnabled(false);}
        updateBreakControls(proc.params().lane);
        repaint();
    };
    breakRegenerate.setComponentID("lane-break-regenerate");
    breakRegenerate.setTitle("Regenerate Random rack");
    breakRegenerate.setTooltip("Generate a different rack sound with the current Break settings.");
    breakRegenerate.onClick=[this]{
        if(proc.regenerateBreakRack()) breakRegenerate.setEnabled(false);
    };
    addChildComponent(breakRegenerate);
    breakPreview.setComponentID("lane-break-preview");
    breakPreview.setTitle("Preview Break");
    breakPreview.setTooltip("Audition the Break with its current slice, speed and mix. Click again to stop.");
    breakPreview.onClick=[this]{proc.toggleBreakPreview();timerCallback();};
    addChildComponent(breakPreview);
    breakTab.setComponentID("lane-break-tab");breakButton.setComponentID("lane-break-button");
    auto showBreak=[this]{setSampleRackExpanded(false);tab(Panel::laneBreak);};
    breakTab.onClick=showBreak;
    breakButton.onClick=[this,showBreak]{
        const auto lane=proc.params().lane;
        if(!lane.hasBreak()) {
            proc.set("lanehandoff",float(lane.count()/2+1));
            proc.set("lanebreakend",float(lane.count()));
        }
        proc.set(kBreakMute,lane.playsBreak()?1.f:0.f);
        selectedLane=breakSelection;
        showBreak();
        refreshLaneInspector(proc.params().lane);
    };
    for(auto* c:std::array<Component*,8>{&diceScope,&handoff,&breakEnd,&breakSource,&breakTab,&breakButton,&lockTool,&undoDice})
        addChildComponent(*c);
    makeLaneSlider(breakIn,"Break source in","lane-break-in",0,99,1,"%",0);
    makeLaneSlider(breakOut,"Break source out","lane-break-out",1,100,1,"%",100);
    makeLaneSlider(breakSpeed,"Break speed","lane-break-speed",.25,4,.01,"x",1);
    for(auto* slider:{&breakIn,&breakOut,&breakSpeed})
        slider->setTextBoxStyle(Slider::TextBoxRight,false,51,20);
    breakIn.onValueChange=[this]{setBreakTrim(false,roundToInt(breakIn.getValue()));};
    breakOut.onValueChange=[this]{setBreakTrim(true,roundToInt(breakOut.getValue()));};
    breakSpeed.onValueChange=[this]{
        boundBreak(proc.params().lane);
        proc.set(kBreakSpeed,float(breakSpeed.getValue()));
    };
    breakReverse.setComponentID("lane-break-reverse");
    breakReverse.onClick=[this]{
        boundBreak(proc.params().lane);
        proc.set(kBreakReverse,breakReverse.getToggleState()?1.f:0.f);
    };
    breakDice.setComponentID("lane-break-dice");breakDice.setButtonText("ROLL BREAK");
    breakDice.setTitle("Randomize Break source slice, speed and direction");
    breakDice.setTooltip(breakDice.getTitle());
    breakDice.onClick=[this]{
        const auto lane=proc.params().lane;
        if(breakDice.rolling() || !lane.hasBreak()) return;
        boundBreak(lane);
        auto& rng=Random::getSystemRandom();
        const auto in=rng.nextInt(66);
        const auto out=std::min(100,in+25+rng.nextInt(46));
        constexpr float speeds[]{.5f,.75f,1.f,1.25f,1.5f,2.f};
        proc.set(kBreakIn,float(in));proc.set(kBreakOut,float(out));
        proc.set(kBreakSpeed,speeds[rng.nextInt(int(std::size(speeds)))]);
        proc.set(kBreakReverse,rng.nextBool()?1.f:0.f);
        breakDice.roll(1+rng.nextInt(6));
        updateBreakControls(proc.params().lane);repaint();
    };
    addChildComponent(breakReverse);addChildComponent(breakDice);
    exportStart.addItemList({"Keep Grid Start","Trim to First Sound"},1);exportStart.setTitle("WAV export start");
    exportStart.setTooltip("Sets the start of the WAV you preview or drag from the Take Tray.");
    addAndMakeVisible(exportStart);
    exportStartAttach=std::make_unique<CAttach>(proc.state,"exportstart",exportStart);
    lanePresets.setComponentID("lane-presets");
    lanePresets.setTitle("Step Lane presets");lanePresets.setTextWhenNothingSelected("LOAD PRESET");
    previousPreset.setComponentID("previous-preset");nextPreset.setComponentID("next-preset");
    previousPreset.setTitle("Previous factory preset");nextPreset.setTitle("Next factory preset");
    previousPreset.setTooltip(previousPreset.getTitle());nextPreset.setTooltip(nextPreset.getTitle());
    previousPreset.onClick=[this]{stepFactoryPreset(-1);};
    nextPreset.onClick=[this]{stepFactoryPreset(1);};
    addChildComponent(previousPreset);addChildComponent(nextPreset);
    PopupMenu classics,fills,drumPatterns;
    std::array<PopupMenu,std::size(drumKitNames)> byKit;
    for(int i=0;i<int(std::size(factoryLaneNames));++i) {
        if(size_t(i)<factoryClassicCount) classics.addItem(i+1,factoryLaneNames[i]);
        else if(size_t(i)<factoryBeatStart) fills.addItem(i+1,factoryLaneNames[i]);
        else byKit[size_t(factoryLane(size_t(i)).kit)].addItem(i+1,factoryLaneNames[i]);
    }
    for(size_t i=0;i<byKit.size();++i) drumPatterns.addSubMenu(drumKitNames[i],byKit[i]);
    lanePresets.addItem(initPresetName,initPresetItem);
    lanePresets.addSeparator();
    auto* rootMenu=lanePresets.getRootMenu();
    rootMenu->addSubMenu("Original fills",classics);
    rootMenu->addSubMenu("More fills",fills);
    rootMenu->addSubMenu("Drum grooves",drumPatterns);
    lanePresets.addSeparator();
    lanePresets.addItem("Open preset file...",openPresetItem);
    lanePresets.addItem("Save preset file...",savePresetItem);
    addChildComponent(lanePresets);
    lanePresets.onChange=[this] {
        const int id=lanePresets.getSelectedId();lanePresets.setSelectedId(0,dontSendNotification);
        if(id==initPresetItem) {
            if(proc.loadInitLane()) showLoadedPreset();
        } else if(id==openPresetItem || id==savePresetItem) {
            chooseLanePresetFile(id==savePresetItem);
        } else {
            selectFactoryPreset(id-1);
        }
    };
    fxTarget.setComponentID("step-fx-picker");
    fxTarget.setTitle("FX target");
    fxTarget.addItem("Global",globalFxTarget);
    fxTarget.addItem("All occupied steps",allFxSteps);
    fxTarget.addSeparator();
    for(int i=0;i<16;++i) fxTarget.addItem("Step "+String(i+1).paddedLeft('0',2),firstFxStep+i);
    fxTarget.setSelectedId(globalFxTarget,dontSendNotification);
    fxTarget.onChange=[this]{updateFxControls();repaint();};
    fxDice.setComponentID("fx-dice");
    fxDice.setButtonText("ROLL FX");
    fxDice.onClick=[this]{rollLaneFx();};
    fxBody.addChildComponent(fxDice);
    fxCellGlobal.onClick=[this]{
        const auto i=selectedFxStep();
        if(i<0) return;
        proc.set(kLaneFxIds[i],-1);proc.set(kLaneMixIds[i],-1);proc.set(kLaneReverseIds[i],-1);
        refreshCellFx(proc.params().lane);repaint();
    };
    fxCellDry.onClick=[this]{
        if(const auto i=selectedFxStep();i>=0) proc.set(kLaneFxIds[i],0);
        refreshCellFx(proc.params().lane);repaint();
    };
    for(int i=0;i<4;++i) {
        auto& t=fxCellChips[size_t(i)];t.setButtonText(switchNames[size_t(i)]);
        t.setComponentID("fx");fxBody.addChildComponent(t);
        t.onClick=[this,i] {
            const auto step=selectedFxStep();
            if(step<0) return;
            int mask=int(proc.get(kLaneFxIds[step]));
            if(mask<0) mask=0;
            if(fxCellChips[size_t(i)].getToggleState()) mask|=(1<<i);
            else mask&=~(1<<i);
            proc.set(kLaneFxIds[step],float(mask));refreshCellFx(proc.params().lane);repaint();
        };
    }
    fxCellMix.setTitle("Step dry/wet mix");fxCellMix.setSliderStyle(Slider::LinearHorizontal);
    fxCellMix.setRange(-1.,100.,1.);fxCellMix.setTextBoxStyle(Slider::TextBoxRight,false,66,22);
    fxCellMix.textFromValueFunction=[](double v){return v<0.?"Global":String(roundToInt(v))+" %";};
    fxCellMix.valueFromTextFunction=[](const String& v){return v.equalsIgnoreCase("Global")?-1.:double(v.getIntValue());};
    fxCellMix.setDoubleClickReturnValue(true,-1.);
    fxCellMix.setScrollWheelEnabled(false);
    fxCellMix.onValueChange=[this]{
        if(const auto i=selectedFxStep();i>=0) proc.set(kLaneMixIds[i],float(fxCellMix.getValue()));
    };
    fxCellReverse.addItem("Global",1);fxCellReverse.addItem("After Hit",2);fxCellReverse.addItem("Suck-In",3);
    fxCellReverse.setTitle("Step reverse timing");
    fxCellReverse.onChange=[this]{
        if(const auto i=selectedFxStep();i>=0) proc.set(kLaneReverseIds[i],float(fxCellReverse.getSelectedId()-2));
    };
    saveLanePreset.setComponentID("save-lane-preset");
    saveLanePreset.setTitle("Save preset");
    saveLanePreset.setTooltip("Save the pattern, FX, mix and custom samples to a preset file.");
    saveLanePreset.onClick=[this]{chooseLanePresetFile(true);};
    addChildComponent(saveLanePreset);
    for(auto* c:std::array<Component*,5>{&fxTarget,&fxCellDry,&fxCellGlobal,&fxCellMix,&fxCellReverse})
        fxBody.addChildComponent(*c);
    for(int i=0;i<int(std::size(drumKitNames));++i) drumKitMenu.addItem(drumKitNames[i],i+1);
    drumKitMenu.setTitle("Drum kit");
    drumVolume.setSliderStyle(Slider::LinearHorizontal);drumVolume.setTitle("Drum level");
    drumVolume.setTextBoxStyle(Slider::TextBoxRight,false,55,22);
    drumVolume.setDoubleClickReturnValue(true,.82);
    for(auto* c:std::array<Component*,4>{&drumKitMenu,&drumMaster,&drumVolume,&clearDrumGrid}) addChildComponent(*c);
    drumMasterAttach=std::make_unique<BAttach>(proc.state,"drumsenabled",drumMaster);
    drumKitAttach=std::make_unique<CAttach>(proc.state,"drumkit",drumKitMenu);
    drumVolumeAttach=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state,"drumlevel",drumVolume);
    auto addMixButtons=[this](MixButtons& buttons,const char* const* ids,const String& prefix,const String& title) {
        buttons.mute.setComponentID(prefix+"-mute");buttons.solo.setComponentID(prefix+"-solo");
        buttons.mute.setTitle("Mute "+title);buttons.solo.setTitle("Solo "+title);
        for(auto* button:{&buttons.mute,&buttons.solo}) {
            button->setClickingTogglesState(true);
            button->setTooltip(button->getTitle());
            addChildComponent(*button);
        }
        buttons.muteAttach=std::make_unique<BAttach>(proc.state,ids[0],buttons.mute);
        buttons.soloAttach=std::make_unique<BAttach>(proc.state,ids[1],buttons.solo);
    };
    addMixButtons(laneGroupMix,kLaneGroupMixIds,"lane-group","Step Lane");
    addMixButtons(drumGroupMix,kDrumGroupMixIds,"drum-group","Drum Rack");
    for(size_t i=0;i<materialMixer.size();++i) {
        addMixButtons(materialMixer[i],kLaneMaterialMixIds[i],"lane-material-"+String(int(i)),names[i]);
        materialMixer[i].mute.setTooltip("Mute live "+String(names[i])+" steps. The printed Break is unchanged.");
        materialMixer[i].solo.setTooltip("Solo live "+String(names[i])+" steps. Use Balls Solo to include the Break.");
    }
    for(size_t i=0;i<drumRowMixer.size();++i)
        addMixButtons(drumRowMixer[i],kDrumRowMixIds[i],"drum-row-"+String(int(i)),kDrumLabels[i]);
    clearDrumGrid.onClick=[this]{
        const auto hidden=uint16_t(~((1u<<proc.laneStepCount())-1u));
        for(auto* id:kDrumIds) proc.set(id,float(uint16_t(proc.get(id))&hidden));
        repaint();
    };
    settingsButton.setComponentID("plugin-settings");
    settingsButton.setTitle("Settings");
    settingsButton.setTooltip("Open settings");
    settingsButton.onClick=[this]{setSettingsVisible(!settings->isVisible());};
    addAndMakeVisible(settingsButton);
    settings=std::make_unique<Settings>(*this);
    addChildComponent(*settings);
    const auto params=proc.params();
    setLookAndFeel(&theme);
    modeChanged(params.lane.enabled);
    if(params.lane.enabled && params.lane.drumsEnabled) tab(Panel::drums);
    setSize(1056,778);
    startTimerHz(35);
    timerCallback();
}
Editor::~Editor() {stopTimer();proc.cancelBreakTakeImport(breakTakeImportTicket);cancelAim();setLookAndFeel(nullptr);}
void Editor::setSettingsVisible(bool visible) {
    settings->setVisible(visible);
    settingsButton.setToggleState(visible,dontSendNotification);
    if(visible) {
        cancelAim();
        settings->toFront(true);
        settings->grabKeyboardFocus();
    } else {
        settingsButton.grabKeyboardFocus();
    }
}
bool Editor::launch() {
    if(clubOn) return proc.shootClub(clubAngle,clubPower);
    return !aiming && proc.fire(false);
}
void Editor::setClubMode(bool on) {
    if(clubOn==on) return;
    cancelAim();proc.stop();clubOn=on;draggingTarget=-1;draggingBag=-1;laneDragSlot=-1;dropSample=-1;
    setMouseCursor(MouseCursor::NormalCursor);
    clubMode.setToggleState(on,dontSendNotification);
    for(auto* c:std::array<Component*,4>{&exportStart,&older,&newer,&dice}) c->setVisible(!on);
    newRack.setVisible(on);
    saveTake.setVisible(!on && laneOn);
    if(on) {
        clubView=proc.currentClub();clubReplay=proc.latestClub();
        tableMode.setToggleState(false,dontSendNotification);laneMode.setToggleState(false,dontSendNotification);
        showLaneControls(false);paletteLayer.slide.setVisible(false);
        shot.setButtonText("SHOOT");shot.setTitle("Shoot");
        shot.setTooltip("Shoot in the current aim direction with the current force");
        tab(panel);
    } else modeChanged(proc.get("steplane")>.5);
    timerCallback();repaint();
}
void Editor::modeChanged(bool on) {
    laneOn=on;
    drumStroke.reset();
    breakDrag.reset();breakSliceDrag.reset();
    tableMode.setToggleState(!on,dontSendNotification);laneMode.setToggleState(on,dontSendNotification);
    lockTool.setToggleState(false,dontSendNotification);
    relayShowing=false;hoverSlot=-1;
    cancelAim();draggingTarget=-1;draggingBag=-1;laneDragSlot=-1;
    setMouseCursor(MouseCursor::NormalCursor);
    showLaneControls(on);
    saveTake.setVisible(on);
    if(on) refreshLaneInspector(proc.params().lane);
    dice.setButtonText(on?"ROLL PATTERN":"RANDOM SHOT");
    dice.setTitle(on?"Roll a new rhythm and samples":"Play and capture a random shot");
    dice.setTooltip(on?"Roll a new rhythm and samples. Switch the sound immediately while looping.":
        "Randomize angle and force, fire, and capture the WAV.");
    rackTab.setButtonText(on?"DRUMS":"TABLE");
    shot.setButtonText(on?"PLAY LANE":"FIRE");
    shot.setTitle(on?"Play Step Lane":"Fire a shot");
    shot.setTooltip(on?"Loop the pattern until Stop. With Sync, start on the next host beat.":"Fire at the selected angle and force");
    tab(!on?freePage:panel==Panel::drums||panel==Panel::laneBreak?panel:Panel::laneFx);
}
void Editor::showLaneControls(bool on) {
    for(auto* c:std::array<Component*,3>{&laneCount,&laneDivision,&laneSwing}) c->setVisible(on);
    for(auto* c:std::array<Component*,4>{&lanePresets,&previousPreset,&nextPreset,&saveLanePreset}) c->setVisible(laneOn&&!clubOn);
    laneGroupMix.setVisible(laneOn&&!clubOn);drumGroupMix.setVisible(laneOn&&!clubOn);
    for(auto& buttons:materialMixer) buttons.setVisible(on&&panel!=Panel::drums);
    for(auto& buttons:drumRowMixer) buttons.setVisible(on&&panel==Panel::drums);
    for(auto* c:std::array<Component*,8>{&laneClear,&laneGain,&lanePan,&diceScope,&lockTool,&undoDice,&shiftLaneLeft,&shiftLaneRight})
        c->setVisible(on && panel!=Panel::drums);
    lanePitch.setVisible(laneGain.isVisible() && selectedLane!=breakSelection);
    lanePalette.setVisible(lanePitch.isVisible());
    laneRhythm.setVisible(lanePitch.isVisible());
    breakButton.setBounds(relayShowing?Rectangle<int>{169,104,88,24}:Rectangle<int>{520,255,135,24});
    breakButton.setVisible(laneOn && !clubOn && (relayShowing || (on && panel!=Panel::drums)));
}
void Editor::updateBreakControls(const LaneSettings& lane) {
    const auto source=proc.breakTakeSelection();
    if(source!=shownBreakSource || captures.size()!=shownBreakCaptures) {
        shownBreakSource=source;shownBreakCaptures=captures.size();
        breakSource.clear(dontSendNotification);
        breakSource.addItem("Random rack (audio)",1);
        if(source.first==0 && source.second.isNotEmpty())
            breakSource.addItem(source.second+" (saved)",2);
        for(auto item=captures.rbegin();item!=captures.rend();++item)
            breakSource.addItem("Take "+String(item->id).paddedLeft('0',2),100+item->id);
    }
    breakSource.setSelectedId(loadingBreakTakeId>0?100+loadingBreakTakeId:
                              source.first>0?100+source.first:source.second.isNotEmpty()?2:1,dontSendNotification);
    for(int i=1;i<=16;++i) {
        handoff.setItemEnabled(i+1,i<=lane.count());
        breakEnd.setItemEnabled(i+1,i<=lane.count());
    }
    const bool legacy=lane.breakEnd==0 && lane.hasBreak() && source.second.isEmpty() && lane.breakPlayback.isDefault();
    breakEnd.setItemEnabled(1,legacy);
    breakEnd.setEnabled(lane.hasBreak());
    handoff.setSelectedId(lane.handoff+1,dontSendNotification);
    breakEnd.setSelectedId(legacy?1:lane.breakLastStep()+1,dontSendNotification);
    const auto first=String(lane.handoff).paddedLeft('0',2);
    const auto last=String(lane.breakLastStep()).paddedLeft('0',2);
    const auto range=legacy?"BREAK @ "+first:"BREAK "+first+String::fromUTF8("–")+last;
    breakButton.setButtonText(!lane.hasBreak()?String("BREAK OFF"):lane.breakMuted?String("BREAK MUTED"):range);
    breakButton.setToggleState(lane.playsBreak(),dontSendNotification);
    breakButton.setTitle(lane.playsBreak()?"Mute Break":"Enable Break");
    breakButton.setTooltip(breakButton.getTitle()+" and open Break controls.");
    if(panel==Panel::laneBreak) {
        const auto takeWave=proc.breakTakeWaveform();
        const bool fromTake=takeWave.seconds>0.;
        const auto wave=fromTake?takeWave:proc.breakRackWave(lane.breakEnd>0 || !lane.breakPlayback.isDefault());
        if(wave.seconds!=shownBreakWave.seconds || wave.peaks!=shownBreakWave.peaks) {
            shownBreakWave=wave;
            repaint(742,292,274,62);
        }
        breakRegenerate.setEnabled(lane.hasBreak() && !fromTake && !proc.busy.load() && !loadingBreakTakeId);
        const bool previewing=proc.previewingBreak();
        breakPreview.setEnabled(previewing || (lane.hasBreak() && !proc.busy.load() && !loadingBreakTakeId));
        breakPreview.setToggleState(previewing,dontSendNotification);
        breakPreview.setTitle(previewing?"Stop Break preview":"Preview Break");
        const auto& playback=lane.breakPlayback;
        const auto in=std::clamp(playback.in,0,99);
        breakIn.setValue(in,dontSendNotification);
        breakOut.setValue(std::clamp(playback.out,in+1,100),dontSendNotification);
        breakSpeed.setValue(playback.speed,dontSendNotification);
        breakReverse.setToggleState(playback.reverse,dontSendNotification);
        for(auto* c:std::array<Component*,5>{&breakIn,&breakOut,&breakSpeed,&breakReverse,&breakDice})
            c->setEnabled(lane.hasBreak());
    }
}
void Editor::boundBreak(const LaneSettings& lane) {
    if(lane.hasBreak() && lane.breakEnd==0) proc.set("lanebreakend",float(lane.count()));
}
void Editor::setBreakTrim(bool end,int value) {
    const auto lane=proc.params().lane;
    const auto& current=lane.breakPlayback;
    const auto in=std::clamp(current.in,0,99), out=std::clamp(current.out,in+1,100);
    if(end) setBreakSlice(lane,in,std::clamp(value,in+1,100));
    else setBreakSlice(lane,std::clamp(value,0,out-1),out);
}
void Editor::setBreakSlice(const LaneSettings& lane,int in,int out) {
    const auto& current=lane.breakPlayback;
    if(in!=current.in || out!=current.out) {
        boundBreak(lane);
        const auto writeIn=[&]{if(in!=current.in) proc.set(kBreakIn,float(in));};
        const auto writeOut=[&]{if(out!=current.out) proc.set(kBreakOut,float(out));};
        if(in>current.in) {writeOut();writeIn();}
        else {writeIn();writeOut();}
    }
    updateBreakControls(proc.params().lane);repaint();
}
void Editor::selectFactoryPreset(int index) {
    if(proc.loadFactoryLane(index)) showLoadedPreset();
}
void Editor::stepFactoryPreset(int direction) {
    const auto count=int(std::size(factoryLaneNames));
    const auto factoryPresetIndex=proc.currentLanePreset().factoryIndex;
    const auto index=factoryPresetIndex<0?(direction>0?0:count-1):(factoryPresetIndex+count+direction)%count;
    selectFactoryPreset(index);
}
void Editor::showLoadedPreset() {
    selectedLane=-1;
    breakDrag.reset();breakSliceDrag.reset();
    const auto lane=proc.params().lane;
    refreshLaneInspector(lane);
    refreshCellFx(lane);
    if(lane.drumsEnabled) tab(Panel::drums);
    else if(panel==Panel::drums) tab(Panel::laneFx);
    timerCallback();
    repaint();
}
void Editor::setLaneMaterial(int material) {
    if(material<1 || material>types) return;
    const auto lane=proc.params().lane;
    if(lane.enabled && selectedLane>=0 && selectedLane<lane.count()) {
        if(const auto old=lane.steps[size_t(selectedLane)];old>0) {
            const auto voice=material+(old>types?types:0);
            if(old!=voice) proc.set(kLaneStepIds[selectedLane],float(voice));
            inspectedLaneMaterial={selectedLane,material};
        }
    }
    laneMaterial=material;
    repaint();
}
void Editor::refreshLaneInspector(const LaneSettings& p) {
    if(selectedLane>=p.count() || (selectedLane>=0 && !p.steps[size_t(selectedLane)])) selectedLane=-1;
    if(selectedLane==breakSelection && !p.hasBreak()) selectedLane=-1;
    const bool ballSelected=selectedLane>=0, breakSelected=selectedLane==breakSelection;
    const int material=ballSelected?(p.steps[size_t(selectedLane)]-1)%types+1:0;
    const auto selection=std::pair{selectedLane,material};
    if(selection!=inspectedLaneMaterial) {
        inspectedLaneMaterial=selection;
        if(material>0) laneMaterial=material;
    }
    const bool showBallControls=laneGain.isVisible() && !breakSelected;
    lanePitch.setVisible(showBallControls);
    lanePalette.setVisible(showBallControls);
    laneRhythm.setVisible(showBallControls);
    lanePitch.setEnabled(ballSelected);
    lanePalette.setEnabled(ballSelected);
    laneRhythm.setEnabled(ballSelected);
    laneGain.setEnabled(ballSelected||breakSelected);
    lanePan.setEnabled(ballSelected||breakSelected);
    lanePalette.setSelectedId(ballSelected?p.paletteOverrides[size_t(selectedLane)]+2:0,dontSendNotification);
    laneRhythm.setSelectedId(ballSelected?int(p.rhythms[size_t(selectedLane)])+1:0,dontSendNotification);
    lanePitch.setValue(ballSelected?p.semitones[size_t(selectedLane)]:0,dontSendNotification);
    laneGain.setValue(breakSelected?p.breakGainDb:ballSelected?p.effectiveGain(selectedLane):0,dontSendNotification);
    lanePan.setValue(breakSelected?p.breakPan:ballSelected?p.pan[size_t(selectedLane)]:0,dontSendNotification);
}
void Editor::shiftLanePattern(int direction) {
    if(!proc.rotateLanePattern(direction)) return;
    const auto lane=proc.params().lane;
    if(selectedLane>=0 && selectedLane<lane.count())
        selectedLane=shiftLaneStep(selectedLane+1,lane.count(),direction)-1;
    if(const auto step=selectedFxStep();step>=0 && step<lane.count())
        fxTarget.setSelectedId(firstFxStep+shiftLaneStep(step+1,lane.count(),direction)-1,dontSendNotification);
    hoverSlot=-1;
    refreshLaneInspector(lane);
    refreshCellFx(lane);
    updateBreakControls(lane);
    repaint();
}
int Editor::selectedFxStep() const {
    const auto target=fxTarget.getSelectedId();
    return target>=firstFxStep && target<allFxSteps?target-firstFxStep:-1;
}
void Editor::refreshCellFx(const LaneSettings& lane) {
    const auto selected=selectedFxStep();
    const bool all=fxTarget.getSelectedId()==allFxSteps;
    fxDice.setEnabled(!all || std::any_of(lane.steps.begin(),lane.steps.begin()+lane.count(),[](int ball){return ball>0;}));
    for(int i=0;i<16;++i) fxTarget.setItemEnabled(firstFxStep+i,i<lane.count());
    if(selected<0) return;
    const auto index=size_t(std::min(selected,lane.count()-1));
    if(size_t(selected)!=index) fxTarget.setSelectedId(firstFxStep+int(index),dontSendNotification);
    const int mask=lane.fxMask[index];fxCellGlobal.setToggleState(mask<0,dontSendNotification);
    fxCellDry.setToggleState(mask==0,dontSendNotification);
    for(int i=0;i<4;++i) fxCellChips[size_t(i)].setToggleState(mask>0 && (mask&(1<<i)),dontSendNotification);
    fxCellMix.setEnabled(mask!=0);fxCellMix.setValue(lane.fxMix[index],dontSendNotification);
    fxCellReverse.setEnabled(mask<0 || (mask&LaneReverse)!=0);
    fxCellReverse.setSelectedId(lane.fxReverse[index]+2,dontSendNotification);
}
void Editor::rollLaneFx() {
    if(fxDice.rolling() || !laneOn || panel!=Panel::laneFx) return;
    const auto p=proc.params();
    auto& rng=Random::getSystemRandom();
    auto rollMask=[&rng](int previous) {
        const int bit=rng.nextInt(4);
        int mask=1<<bit;
        if(rng.nextBool()) mask|=1<<((bit+1+rng.nextInt(3))%4);
        if(mask==previous) mask=mask==(1<<bit)?1<<((bit+1)%4):1<<bit;
        return mask;
    };
    auto rollStep=[&](int i) {
        proc.set(kLaneFxIds[i],float(rollMask(p.lane.fxMask[size_t(i)])));
        proc.set(kLaneMixIds[i],float(rng.nextInt({30,81})));
    };
    if(fxTarget.getSelectedId()==allFxSteps) {
        if(!fxDice.isEnabled()) return;
        for(int i=0;i<p.lane.count();++i)
            if(p.lane.steps[size_t(i)]>0) rollStep(i);
    } else if(const auto step=selectedFxStep();step>=0) {
        rollStep(std::min(step,p.lane.count()-1));
    } else {
        const int previous=(p.glitch.stutter?LaneStutter:0)|(p.glitch.reverse?LaneReverse:0)|
            (p.glitch.crush?LaneCrush:0)|(p.glitch.ring?LaneRing:0);
        const auto mask=rollMask(previous);
        for(size_t i=0;i<switchIds.size();++i) proc.set(switchIds[i],(mask&(1<<i))?1.f:0.f);
        proc.set("fxmix",.01f*float(rng.nextInt({30,81})));
        proc.set("chance",.01f*float(rng.nextInt({65,101})));
    }
    fxDice.roll(1+rng.nextInt(6));
    refreshCellFx(proc.params().lane);
    repaint();
}
void Editor::chooseLanePresetFile(bool save) {
    chooser=std::make_unique<FileChooser>(save?"Save a Step Lane preset":"Open a Step Lane preset",save?File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("My Fill.fbpreset"):File{},"*.fbpreset");
    const auto safe=Component::SafePointer<Editor>(this);
    const int flags=FileBrowserComponent::canSelectFiles |
        (save?(FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting):FileBrowserComponent::openMode);
    chooser->launchAsync(flags,[safe,save](const FileChooser& c) {
        if(!safe || c.getResult()==File{}) return;
        auto path=c.getResult();
        bool ok=false;
        if(save) {
            const auto target=path.withFileExtension("fbpreset");
            if(target==path || !target.existsAsFile()) ok=safe->proc.saveLanePreset(target);
        }
        else if(path.existsAsFile() && path.getSize()<=Processor::maxPresetBytes)
            ok=safe->proc.loadLanePreset(path.loadFileAsString(),path.getFileNameWithoutExtension());
        safe->presetStatus=ok?(save?"PRESET SAVED":""):(save?"SAVE FAILED":"LOAD FAILED");
        safe->presetStatusUntil=Time::getMillisecondCounterHiRes()+4000.;
        if(ok && !save) safe->showLoadedPreset();
        safe->repaint();
    });
}
void Editor::bindModeControls() {
    const bool independent=proc.usesIndependentFreeTableSettings();
    if(boundToFreeTable==independent) return;
    boundToFreeTable=independent;
    const auto bind=[this](auto& attachment,const char* id,auto& component) {
        using Attachment=typename std::remove_reference_t<decltype(attachment)>::element_type;
        attachment.reset();
        attachment=std::make_unique<Attachment>(proc.state,proc.modeParameterId(id),component);
    };
    for(size_t i=2;i<knobs.size();++i) bind(knobs[i].attach,ids[i],knobs[i].slide);
    for(size_t i=0;i<rackKnobs.size();++i) bind(rackKnobs[i].attach,rackIds[i],rackKnobs[i].slide);
    for(size_t i=0;i<fxKnobs.size();++i) bind(fxKnobs[i].attach,fxIds[i],fxKnobs[i].slide);
    for(size_t i=0;i<fxToggle.size();++i) bind(fxAttachments[i],switchIds[i],fxToggle[i]);
    for(size_t i=3;i<fillSwitch.size();++i) bind(fillSwitchAttach[i],kFillIds[i],fillSwitch[i]);
    bind(aSync,"sync",sync);bind(aShuffle,"shuffle",shuffle);bind(aBpm,"bpm",bpm);
    bpm.setDoubleClickReturnValue(false,120.);
    bpm.textFromValueFunction=[this](double manual){
        const auto host=proc.tempo();
        if(sync.getToggleState() && host>0.) return fmt(host,1)+" BPM";
        return fmt(manual)+" BPM";
    };
    bind(stepAttach,"fxstep",stepMenu);bind(reverseAttach,"revstyle",reverseTiming);
    bind(couplingAttach,"couple",coupling);
    bind(keyAttach,"keymode",keyMode);bind(rootAttach,"keyroot",root);bind(scaleAttach,"keyscale",scale);
    updateTempoControls();
}
void Editor::tab(Panel next) {
    const auto previous=panel;
    panel=next;
    if(next!=Panel::drums || clubOn) drumStroke.reset();
    const bool free=!clubOn&&!laneOn, lane=!clubOn&&laneOn;
    const bool glitch=!clubOn&&next==Panel::glitch, motion=!clubOn&&next==Panel::motion;
    const bool fill=free&&next==Panel::fill, play=free&&next==Panel::play, impact=free&&next==Panel::impact;
    const bool laneFx=lane&&next==Panel::laneFx, drums=lane&&next==Panel::drums;
    const bool editingBreak=lane&&next==Panel::laneBreak;
    const bool effects=free&&(glitch||fill||impact), gameplay=free&&!effects;
    bindModeControls();
    freeTableReset.setVisible(free);
    if(free) {
        freePage=next;
        (effects?effectsPage:gameplayPage)=next;
    }
    gameplayTab.setVisible(free);effectsTab.setVisible(free);
    gameplayTab.setToggleState(gameplay,dontSendNotification);effectsTab.setToggleState(effects,dontSendNotification);
    motionTab.setVisible(gameplay);rackTab.setVisible(gameplay||lane);playTab.setVisible(gameplay);
    impactTab.setVisible(effects);glitchTab.setVisible(effects);fillTab.setVisible(effects);
    laneFxTab.setVisible(lane);laneFxTab.setToggleState(laneFx,dontSendNotification);
    breakTab.setVisible(lane);breakTab.setToggleState(editingBreak,dontSendNotification);
    handoff.setVisible(editingBreak);breakEnd.setVisible(editingBreak);breakSource.setVisible(editingBreak);
    breakRegenerate.setVisible(editingBreak);
    breakPreview.setVisible(editingBreak);
    for(auto* c:std::array<Component*,5>{&breakIn,&breakOut,&breakSpeed,&breakReverse,&breakDice})
        c->setVisible(editingBreak);
    if(!editingBreak) breakSliceDrag.reset();
    if(lane) updateBreakControls(proc.params().lane);
    if(lane) {
        rackTab.setBounds(741,135,88,24);laneFxTab.setBounds(834,135,88,24);breakTab.setBounds(927,135,89,24);
    } else {
        motionTab.setBounds(741,143,88,24);rackTab.setBounds(834,143,88,24);playTab.setBounds(927,143,89,24);
        impactTab.setBounds(741,143,88,24);glitchTab.setBounds(834,143,88,24);fillTab.setBounds(927,143,89,24);
    }
    if(!clubOn) {
        dice.setButtonText(drums?"ROLL BALLS":laneOn?"ROLL PATTERN":"RANDOM SHOT");
        if(laneOn) dice.setTooltip(drums?"Roll the balls while keeping the drum grid. Switch immediately while looping.":
                                          "Roll a new rhythm and samples. Switch the sound immediately while looping.");
    }
    for(auto* c:std::array<Component*,4>{&drumKitMenu,&drumMaster,&drumVolume,&clearDrumGrid}) c->setVisible(drums);
    for(auto& buttons:drumSampleButtons)
        for(auto* button:{&buttons.preview,&buttons.load,&buttons.restore}) button->setVisible(drums);
    if(!clubOn && laneOn) showLaneControls(!relayShowing);
    playTab.setToggleState(play,dontSendNotification);
    callPocket.setVisible(play);keyMode.setVisible(impact);
    pocketSound.setVisible(play);
    for(auto& b:bagButtons)b.setVisible(play);
    groove.setVisible(fill);root.setVisible(impact);scale.setVisible(impact);grooveLabel.setVisible(fill);
    grooveStrength.label.setVisible(fill);grooveStrength.slide.setVisible(fill);
    fillTab.setToggleState(fill,dontSendNotification);
    for(size_t i=0;i<fillSwitch.size();++i) fillSwitch[i].setVisible(i<3?fill:play);
    fillDensity.label.setVisible(fill);fillDensity.slide.setVisible(fill);
    fillBeats.setVisible(fill);fillBeatsLabel.setVisible(fill);glassShot.setVisible(fill);reroll.setVisible(fill);
    motionTab.setToggleState(motion,dontSendNotification);glitchTab.setToggleState(glitch,dontSendNotification);
    impactTab.setToggleState(impact,dontSendNotification);rackTab.setToggleState((free&&next==Panel::rack)||drums,dontSendNotification);
    for(size_t i=0;i<knobs.size();++i) {
        auto& k=knobs[i];
        const bool show=i<4?motion&&free:impact;
        k.label.setVisible(show); k.slide.setVisible(show);
    }
    updateTableControls(proc.params());
    shuffle.setVisible(impact);
    if(clubOn) bpm.hideTextBox(true);
    sync.setVisible(!clubOn);bpm.setVisible(!clubOn);
    updateSampleRack();
    updateFxControls();
    if(previous!=next) fxViewport.setViewPosition(0,0);
    repaint();
}
void Editor::setSampleRackExpanded(bool expanded) {
    if(sampleRackExpanded==expanded) return;
    sampleRackExpanded=expanded;
    if(!expanded && dropSample>=0 && dropSample<types) dropSample=-1;
    updateSampleRack();
    layoutFxControls();
    repaint();
}
void Editor::updateSampleRack() {
    const bool lane=laneOn&&!clubOn;
    const bool visible=!clubOn&&(!lane || sampleRackExpanded);
    const int rackY=visible?rackOpenY:rackClosedY;
    laneControlsHeading.setVisible(lane);sampleRackHeading.setVisible(lane);
    laneControlsHeading.setToggleState(!sampleRackExpanded,dontSendNotification);
    sampleRackHeading.setToggleState(sampleRackExpanded,dontSendNotification);
    laneControlsHeading.setTitle(sampleRackExpanded?"Expand controls":"Restore compact controls");
    sampleRackHeading.setTitle(sampleRackExpanded?"Collapse Sample Rack":"Expand Sample Rack");
    laneControlsHeading.setTooltip(laneControlsHeading.getTitle());
    sampleRackHeading.setTooltip(sampleRackHeading.getTitle());
    sampleRackHeading.setBounds(735,rackY+4,284,visible?30:35);
    palette.setBounds(891,485,lane?104:125,25);
    palette.setVisible(visible);
    paletteLayer.slide.setVisible(visible && proc.get("palette")==3);
    for(int i=0;i<types;++i)
        for(auto* button:{&samplePreviews[size_t(i)],&imports[size_t(i)],&reset[size_t(i)],&previousSample[size_t(i)],&nextSample[size_t(i)]})
            button->setVisible(visible);
}
void Editor::updateFxControls() {
    const bool lane=!clubOn&&laneOn&&panel==Panel::laneFx;
    const bool free=!clubOn&&!laneOn&&panel==Panel::glitch;
    const bool global=free||(lane&&fxTarget.getSelectedId()==globalFxTarget);
    const bool perStep=lane&&selectedFxStep()>=0;
    const bool all=lane&&fxTarget.getSelectedId()==allFxSteps;
    fxViewport.setVisible(lane||free);
    fxTarget.setVisible(lane);fxDice.setVisible(lane);
    fxDice.setTitle(all?"Randomize FX for all occupied steps":perStep?"Randomize this step's FX":"Randomize global FX");
    fxDice.setTooltip(fxDice.getTitle()+" and wet mix.");
    fxAllHint.setVisible(all);fxSharedLabel.setVisible(lane);
    for(auto& toggle:fxToggle) toggle.setVisible(global);
    for(auto& toggle:fxCellChips) toggle.setVisible(perStep);
    for(auto* control:std::array<Component*,4>{&fxCellDry,&fxCellGlobal,&fxCellMix,&fxCellReverse})
        control->setVisible(perStep);
    fxCellMixLabel.setVisible(perStep);
    for(size_t i=0;i<fxKnobs.size();++i) {
        const bool visible=global||(lane&&i>=2);
        fxKnobs[i].label.setVisible(visible);fxKnobs[i].slide.setVisible(visible);
    }
    stepLabel.setVisible(lane||free);stepMenu.setVisible(lane||free);
    reverseTiming.setVisible(global);fxReverseLabel.setVisible(global||perStep);
    reverseTiming.setEnabled(lane || proc.getModeParameter("reverse")>.5);
    fxPreset.setVisible(global);fxClear.setVisible(global);fxBypass.setVisible(global);
    fxBypass.setToggleState(proc.get(lane?kLaneFxBypass:kFreeFxBypass)>.5,dontSendNotification);
    fxBypass.setTooltip(lane?"Temporarily bypass the lane's Global and step FX. Click again to restore them.":
                             "Temporarily bypass Glitch for new shots. Click again to restore it.");
    if(lane) refreshCellFx(proc.params().lane);
    layoutFxControls();
}
void Editor::layoutFxControls() {
    const bool lane=laneOn&&panel==Panel::laneFx;
    const bool perStep=lane&&selectedFxStep()>=0;
    const bool all=lane&&fxTarget.getSelectedId()==allFxSteps;
    constexpr int actionSpace=36;
    const int sharedY=!lane?114+actionSpace:perStep?227:all?103:183+actionSpace;
    const int viewportY=lane?169:174;
    const int controlsBottom=lane&&!sampleRackExpanded?rackClosedY-13:rackOpenY-13;
    const int width=lane?274:282;
    fxViewport.setBounds(736,viewportY,284,controlsBottom-viewportY);
    fxBody.setSize(width,!lane?277:perStep||all?sharedY+115:sharedY+149);
    fxTarget.setBounds(5,2,width-54,29);fxDice.setBounds(width-42,2,36,30);
    fxAllHint.setBounds(2,46,width-5,28);
    fxSharedLabel.setBounds(2,sharedY-26,width-8,19);
    const int rightColumn=(width+4)/2, chipWidth=rightColumn-10;
    fxCellGlobal.setBounds(5,43,chipWidth,27);fxCellDry.setBounds(rightColumn,43,chipWidth,27);
    const int actionY=lane?43:0;
    fxPreset.setBounds(5,actionY,width-168,28);
    fxClear.setBounds(width-156,actionY,63,28);
    fxBypass.setBounds(width-86,actionY,81,28);
    for(int i=0;i<4;++i) {
        const int x=i%2?rightColumn:5;
        fxToggle[size_t(i)].setBounds(x,actionY+actionSpace+29*(i/2),chipWidth,24);
        fxCellChips[size_t(i)].setBounds(x,80+29*(i/2),chipWidth,24);
    }
    fxCellMixLabel.setBounds(0,140,101,25);fxCellMix.setBounds(100,140,width-106,25);
    fxCellReverse.setBounds(107,174,width-113,26);
    for(int i=0;i<5;++i) {
        auto& knob=fxKnobs[size_t(i)];
        const int y=i<2?(lane?108:62)+actionSpace+26*i:sharedY+26*(i-2);
        knob.label.setBounds(0,y,101,22);
        knob.slide.setBounds(100,y,width-105,22);
    }
    stepLabel.setBounds(0,sharedY+79,102,25);stepMenu.setBounds(107,sharedY+79,width-112,25);
    const int reverseY=perStep?174:sharedY+(lane?110:107);
    fxReverseLabel.setBounds(0,reverseY,105,lane?26:20);
    reverseTiming.setBounds(107,reverseY,width-112,lane?26:20);
}
void Editor::updateTableControls(const Params& p) {
    const bool free=!clubOn&&!laneOn;
    const bool table=free&&panel==Panel::rack, impact=free&&panel==Panel::impact;
    const bool showType=table||(free&&panel==Panel::motion);
    fixedTargets.setVisible(showType);movingBalls.setVisible(showType);
    fixedTargets.setToggleState(!p.rack.enabled,dontSendNotification);
    movingBalls.setToggleState(p.rack.enabled,dontSendNotification);
    const bool fixed=table&&!p.rack.enabled;
    targetPicker.setVisible(fixed);targetSize.setVisible(fixed);
    solidTarget.setVisible(fixed);throughTarget.setVisible(fixed);
    const auto selected=size_t(std::max(0,targetPicker.getSelectedId()-1));
    solidTarget.setToggleState(!p.targets[selected].passThrough,dontSendNotification);
    throughTarget.setToggleState(p.targets[selected].passThrough,dontSendNotification);
    if(fixed) targetSize.setValue(roundToInt(p.targets[selected].r*100./pads[selected].r),dontSendNotification);
    powerShot.setVisible(table);
    if(selectedRackBall>p.rack.balls) selectedRackBall=-1;
    rackMaterial.setVisible(table && p.rack.enabled && selectedRackBall>0);
    if(rackMaterial.isVisible())
        rackMaterial.setSelectedId(p.rack.ballMaterials[size_t(selectedRackBall-1)]+1,dontSendNotification);
    for(size_t i=0;i<rackKnobs.size();++i) {
        const bool show=i==1?impact:table&&p.rack.enabled;
        rackKnobs[i].label.setVisible(show);rackKnobs[i].slide.setVisible(show);
    }
    coupling.setVisible(impact);couplingLabel.setVisible(impact);
    coupling.setEnabled(p.rack.enabled);rackKnobs[1].slide.setEnabled(p.rack.enabled);
}
void Editor::updateTempoControls() {
    const bool editable=!sync.getToggleState();
    if(!editable && bpm.isEnabled()) bpm.hideTextBox(true);
    if(bpm.isEnabled()!=editable) {
        bpm.setEnabled(editable);
        bpm.setMouseCursor(editable?MouseCursor::UpDownResizeCursor:MouseCursor::NormalCursor);
    }
    bpm.updateText();
}
void Editor::resized() {
    laneMode.setBounds(489,36,98,31);tableMode.setBounds(591,36,99,31);clubMode.setBounds(694,36,100,31);
    newRack.setBounds(220,562,173,43);
    sync.setBounds(822,36,63,28);bpm.setBounds(891,36,95,28);
    settingsButton.setBounds(1000,34,31,33);
    if(settings) settings->setBounds(getLocalBounds());
    laneCount.setBounds(77,196,94,26);
    lanePresets.setBounds(297,102,200,27);previousPreset.setBounds(501,104,26,24);nextPreset.setBounds(532,104,26,24);
    saveLanePreset.setBounds(263,103,30,26);
    freeTableReset.setBounds(669,103,28,24);
    laneControlsHeading.setBounds(735,102,284,28);
    drumMaster.setBounds(742,173,274,26);
    laneGroupMix.setBounds(282,154,24,24);drumGroupMix.setBounds(391,154,24,24);
    for(size_t i=0;i<materialMixer.size();++i) materialMixer[i].setBounds(101+115*int(i),443,24,17);
    for(size_t i=0;i<drumRowMixer.size();++i) drumRowMixer[i].setBounds(77,int(drumY+drumRowH*i)+19,24,21);
    drumKitMenu.setBounds(844,206,172,25);drumVolume.setBounds(835,239,181,26);
    for(int row=0;row<drumRows;++row) {
        auto& buttons=drumSampleButtons[size_t(row)];
        const auto y=drumSampleRow(row).getY()+3;
        buttons.preview.setBounds(913,y,29,23);
        buttons.load.setBounds(948,y,29,23);
        buttons.restore.setBounds(983,y,29,23);
    }
    clearDrumGrid.setBounds(742,416,274,30);
    laneDivision.setBounds(183,196,209,26);
    laneClear.setBounds(571,196,84,26);
    laneSwing.setBounds(412,197,145,25);
    diceScope.setBounds(77,255,161,24);lockTool.setBounds(252,255,39,24);
    undoDice.setBounds(299,255,93,24);
    shiftLaneLeft.setBounds(451,255,29,24);shiftLaneRight.setBounds(485,255,29,24);
    breakSource.setBounds(742,195,194,28);
    breakPreview.setBounds(942,195,34,28);breakRegenerate.setBounds(982,195,34,28);
    handoff.setBounds(742,255,132,26);breakEnd.setBounds(884,255,132,26);
    breakIn.setBounds(742,376,132,23);breakOut.setBounds(884,376,132,23);
    breakSpeed.setBounds(742,428,132,26);breakReverse.setBounds(884,429,86,24);
    breakDice.setBounds(978,421,38,34);
    exportStart.setBounds(221,631,163,24);
    lanePalette.setBounds(79,483,103,25);
    laneRhythm.setBounds(189,483,99,25);
    lanePitch.setBounds(295,483,115,25);
    laneGain.setBounds(417,483,112,25);
    lanePan.setBounds(536,483,115,25);
    paletteLayer.slide.setBounds(896,725,120,19);
    gameplayTab.setBounds(741,107,135,29);effectsTab.setBounds(881,107,135,29);
    callPocket.setBounds(742,181,274,29);
    pocketSound.setBounds(742,378,132,27);
    for(int i=0;i<3;++i) bagButtons[size_t(i)].setBounds(742+i*93,220,88,25);
    grooveLabel.setBounds(740,299,97,26);groove.setBounds(843,299,173,26);
    grooveStrength.label.setBounds(740,331,97,24);grooveStrength.slide.setBounds(839,331,178,24);
    keyMode.setBounds(742,376,274,28);
    root.setBounds(742,414,79,27);scale.setBounds(828,414,188,27);
    fillSwitch[0].setBounds(742,180,274,27);
    fillSwitch[1].setBounds(742,266,132,27);fillSwitch[2].setBounds(883,266,133,27);
    fillSwitch[3].setBounds(742,333,132,27);fillSwitch[4].setBounds(883,333,133,27);
    fillBeats.setBounds(843,213,174,25);fillBeatsLabel.setBounds(740,213,97,25);
    fillDensity.label.setBounds(740,240,97,25);fillDensity.slide.setBounds(839,240,178,25);
    glassShot.setBounds(742,407,145,37);reroll.setBounds(894,407,122,37);
    movingBalls.setBounds(742,180,132,30);fixedTargets.setBounds(883,180,133,30);
    targetPicker.setBounds(843,232,173,26);
    targetSize.setBounds(843,266,173,26);
    solidTarget.setBounds(742,322,132,29);throughTarget.setBounds(883,322,133,29);
    rackKnobs[0].label.setBounds(740,232,97,24);rackKnobs[0].slide.setBounds(839,232,178,24);
    couplingLabel.setBounds(740,310,97,26);coupling.setBounds(843,310,174,26);
    rackKnobs[1].label.setBounds(740,342,97,24);rackKnobs[1].slide.setBounds(839,342,178,24);
    rackKnobs[2].label.setBounds(740,266,97,24);rackKnobs[2].slide.setBounds(839,266,178,24);
    powerShot.setBounds(742,406,275,42);
    rackMaterial.setBounds(843,345,173,26);
    for(size_t i=0;i<knobs.size();++i) {
        const int y=i<4?224+int(i)*34:183+(int(i)-4)*29;
        knobs[i].label.setBounds(740,y,97,26);
        knobs[i].slide.setBounds(839,y,178,26);
    }
    shuffle.setBounds(742,272,274,27);
    shot.setBounds(42,562,90,43);halt.setBounds(142,562,68,43);dice.setBounds(220,562,80,43);
    saveTake.setBounds(312,562,108,43);
    for(int i=0;i<types;++i) {
        const auto y=523+i*41;
        previousSample[size_t(i)].setBounds(850,y,22,25);
        nextSample[size_t(i)].setBounds(912,y,22,25);
        samplePreviews[size_t(i)].setBounds(939,y,22,25);
        imports[size_t(i)].setBounds(967,y,22,25);
        reset[size_t(i)].setBounds(994,y,22,25);
    }
    for(int i=0;i<3;++i) {
        previews[size_t(i)].setBounds(535,660+i*29,34,25);
        drags[size_t(i)].setBounds(577,660+i*29,105,25);
    }
    older.setBounds(628,632,26,22); newer.setBounds(660,632,26,22);
    layoutFxControls();
}
const Capture* Editor::row(int i) const {
    const int index=int(captures.size())-1-page*3-i;
    return index>=0&&index<int(captures.size())? &captures[size_t(index)]:nullptr;
}
void Editor::timerCallback() {
    if(settings) settings->poll();
    if(!clubOn && laneOn!=(proc.get("steplane")>.5)) modeChanged(!laneOn);
    bool breakImportFinished=false;
    if(breakTakeImportTicket) {
        if(clubOn || !laneOn) proc.cancelBreakTakeImport(breakTakeImportTicket);
        const auto result=proc.pollBreakTakeImport(breakTakeImportTicket);
        if(result!=Processor::BreakImportStatus::loading) {
            breakTakeImportTicket=0;loadingBreakTakeId=0;breakImportFinished=true;
            if(result==Processor::BreakImportStatus::applied) {
                const auto lane=proc.params().lane;
                if(lane.breakEnd==0) proc.set("lanebreakend",float(lane.count()));
                if(!lane.hasBreak()) proc.set("lanehandoff",float(lane.count()/2+1));
            }
        }
    }
    bindModeControls();
    updateTempoControls();
    auto fresh=proc.latest();
    bool playbackChanged=false;
    if(auto snapshot=proc.playbackSnapshot()) {
        playbackChanged=snapshot->clip!=playingClip || snapshot->cursor!=lastUiCursor ||
            snapshot->hostPaused!=lastUiHostPaused;
        playingClip=std::move(snapshot->clip);
        lastUiCursor=snapshot->cursor;
        lastUiHostPaused=snapshot->hostPaused;
    }
    const int cursor=lastUiCursor;
    const auto tempo=proc.tempo();
    auto& controls=proc.getParameters();
    bool dirty=breakImportFinished||fresh!=active||playbackChanged||tempo!=lastUiTempo||aiming||draggingBag>=0||draggingTarget>=0;
    if(presetStatus.isNotEmpty() && Time::getMillisecondCounterHiRes()>=presetStatusUntil) {
        presetStatus.clear();dirty=true;
    }
    if(uiParams.size()!=size_t(controls.size())) uiParams.assign(size_t(controls.size()),-1.f);
    for(int i=0;i<controls.size();++i) {
        const auto v=controls[i]->getValue();
        if(v!=uiParams[size_t(i)]) {uiParams[size_t(i)]=v;dirty=true;}
    }
    lastUiTempo=tempo;
    if(clubOn) {
        const auto replay=proc.latestClub();
        if(replay!=clubReplay) {clubReplay=replay;clubView=proc.currentClub();dirty=true;}
    }
    active=std::move(fresh);
    if(captures.size()!=proc.takeCount()) {
        if(hasPaintedHistory) takeArrival=Time::getMillisecondCounterHiRes();
        captures=proc.history();page=0;dirty=true;
    }
    hasPaintedHistory=true;
    if(takeArrival>=0.) {
        if(Time::getMillisecondCounterHiRes()-takeArrival>=430.) takeArrival=-1.;
        repaint(40,658,650,29);
    }
    page=std::clamp(page,0,captures.empty()?0:(int(captures.size())-1)/3);
    older.setEnabled((page+1)*3<int(captures.size()));newer.setEnabled(page>0);
    const auto audition=proc.previewingTake();
    const bool trim=proc.get("exportstart")>.5;
    for(int i=0;i<3;++i) {
        const auto* capture=row(i);
        const bool canExport=!clubOn && capture && capture->exportFile(trim)!=File{};
        const bool auditioning=!clubOn && capture && capture->id==audition;
        auto& preview=previews[size_t(i)];
        dirty|=preview.getToggleState()!=auditioning;
        preview.setToggleState(auditioning,dontSendNotification);
        preview.setVisible(canExport||auditioning);
        drags[size_t(i)].setVisible(canExport);
        if(preview.isVisible()) {
            preview.setTitle(String(auditioning?"Stop preview of take ":"Preview take ")+String(capture->id));
        }
    }
    auto updatePreview=[](TextButton& preview,bool playing,const String& label) {
        if(playing==preview.getToggleState()) return;
        preview.setToggleState(playing,dontSendNotification);
        preview.setTitle(String(playing?"Stop preview of ":"Preview ")+label+" sample");
        preview.setTooltip(preview.getTitle());
    };
    const auto materialAudition=proc.previewingMaterial();
    for(int i=0;i<types;++i) {
        updatePreview(samplePreviews[size_t(i)],materialAudition==i,names[i]);
        auto value=proc.materialLabel(i);
        const auto slot=proc.selectedMaterialSlot(i);
        if(slot!=materialSlots[size_t(i)]) {materialSlots[size_t(i)]=slot;dirty=true;}
        if(value!=captions[size_t(i)]) {captions[size_t(i)]=std::move(value);dirty=true;}
    }
    const auto drumAudition=proc.previewingDrum();
    for(int row=0;row<drumRows;++row) {
        updatePreview(drumSampleButtons[size_t(row)].preview,drumAudition==row,kDrumLabels[row]);
        auto value=proc.drumSampleLabel(row);
        if(value!=drumCaptions[size_t(row)]) {drumCaptions[size_t(row)]=std::move(value);dirty=true;}
    }
    reverseTiming.setEnabled(laneOn || proc.getModeParameter("reverse")>.5);
    paletteLayer.slide.setVisible(palette.isVisible() && proc.get("palette")==3);
    auto busy=proc.busy.load();
    if(!busy) savingTake=false;
    saveTake.setEnabled(!busy && !loadingBreakTakeId);
    shiftLaneLeft.setEnabled(!busy);shiftLaneRight.setEnabled(!busy);
    lanePresets.setEnabled(!busy);previousPreset.setEnabled(!busy);nextPreset.setEnabled(!busy);
    saveLanePreset.setEnabled(!busy && !loadingBreakTakeId);
    shot.setEnabled(clubOn?proc.canShootClub():!busy);newRack.setEnabled(!busy);dice.setEnabled(!busy);dice.tick();powerShot.setEnabled(!busy);
    freeTableReset.setEnabled(!busy);
    fxDice.tick();
    breakDice.tick();
    auto error=proc.errorText();
    reroll.setEnabled(!busy && active!=nullptr && !active->take.lane.enabled);glassShot.setEnabled(!busy);
    auto p=proc.params();
    fxBypass.setToggleState(p.glitch.bypassed,dontSendNotification);
    updateTableControls(p);
    if(laneOn && !clubOn) {
        const auto preset=proc.currentLanePreset();
        const auto label=preset.name.isNotEmpty()?preset.name:String("LOAD PRESET");
        if(lanePresets.getTextWhenNothingSelected()!=label)
            lanePresets.setTextWhenNothingSelected(label);
        laneCount.setSelectedId(p.lane.count(),dontSendNotification);
        laneDivision.setSelectedId(p.lane.division+1,dontSendNotification);
        refreshLaneInspector(p.lane);
        if(panel==Panel::laneFx) refreshCellFx(p.lane);
        const bool isBreak=selectedLane!=breakSelection && !p.lane.breakMuted &&
                           laneDragSlot<0 && !drumStroke && !breakDrag && playingClip && playingClip->take.breakScene &&
                           cursor>=0 && double(cursor)/playingClip->take.rate>=playingClip->take.breakAt;
        if(isBreak!=relayShowing) {
            relayShowing=isBreak;showLaneControls(!isBreak);hoverSlot=-1;dirty=true;
        }
        undoDice.setEnabled(!busy && proc.canUndoRoll());
        updateBreakControls(p.lane);
    }
    fillSwitch[3].setEnabled(p.rack.enabled);fillSwitch[4].setEnabled(p.rack.enabled&&!p.play.call);
    pocketSound.setEnabled(p.rack.enabled);
    for(int i=0;i<3;++i) {
        bagButtons[size_t(i)].setEnabled(p.play.call);
        bagButtons[size_t(i)].setToggleState(p.play.call&&i==p.play.target,dontSendNotification);
    }
    auto preceding=status;
    status=loadingBreakTakeId>0?"LOADING BREAK TAKE "+String(loadingBreakTakeId).paddedLeft('0',2):
        busy?(savingTake?"SAVING TAKE":laneOn?"UPDATING LOOP":"RENDERING TAKE"):proc.previewingBreak()?"PREVIEWING BREAK":
        audition>0?"PREVIEWING TAKE "+String(audition).paddedLeft('0',2):error.isNotEmpty()?error:cursor==-2?
        (playingClip && playingClip->take.lane.enabled?"QUEUED / NEXT BEAT":playingClip && playingClip->take.anchor>0?"QUEUED / DOWNBEAT":"QUEUED / 1/16"):
        lastUiHostPaused?"PAUSED / HOST":
        cursor>=0&&playingClip&&playingClip->id>0?(relayShowing?"PLAYING BREAK":laneOn?"PLAYING LOOP":"PLAYING TAKE"):pullingTable()?"RELEASE TO FIRE":"READY";
    if(clubOn) {
        const bool clubPlaying=cursor>=0 && clubReplay && playingClip==clubReplay->clip &&
            double(cursor)/clubReplay->clip->take.rate<clubReplay->clip->take.scene.stop;
        status=busy?"PREPARING SHOT":aiming?"RELEASE TO SHOOT":clubPlaying?"BALLS IN PLAY":clubView.won?"TABLE CLEARED":"READY";
    }
    if(dirty||status!=preceding) repaint();
}
void Editor::import(int slot) {
    const auto* name=slot<types?names[slot]:kDrumLabels[slot-types];
    chooser=std::make_unique<FileChooser>(String("Load a ")+name+" sample",File{},"*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    auto safe=Component::SafePointer<Editor>(this);
    const int variant=slot<types?proc.selectedMaterialSlot(slot):-1;
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe,slot,variant](const FileChooser& fc) {
        if(safe!=nullptr && fc.getResult()!=File{}) safe->loadSampleIntoSlot(slot,fc.getResult(),variant);
    });
}
void Editor::loadSampleIntoSlot(int slot,const File& file,int variant) {
    if(slot<types) proc.loadMaterialSample(slot,variant,file);
    else proc.loadDrumSample(slot-types,file);
    timerCallback();
}
bool Editor::isInterestedInFileDrag(const StringArray& paths) {
    if(clubOn || settings->isVisible()) return false;
    for(const auto& p:paths) if(isSampleFile(File(p))) return true;
    return false;
}
int Editor::sampleSlotAt(int x,int y) const {
    if(clubOn || settings->isVisible()) return -1;
    if(palette.isVisible())
        for(int i=0;i<types;++i) if(sampleRackRow(i).contains(x,y)) return i;
    if(laneOn && panel==Panel::drums)
        for(int row=0;row<drumRows;++row)
            if(drumSampleRow(row).contains(x,y) || (!relayShowing && drumGridRow(row).contains(x,y))) return types+row;
    return -1;
}
void Editor::fileDragEnter(const StringArray& files,int x,int y) {fileDragMove(files,x,y);}
void Editor::fileDragMove(const StringArray& files,int x,int y) {
    const int slot=isInterestedInFileDrag(files)?sampleSlotAt(x,y):-1;
    if(slot!=dropSample) {dropSample=slot;repaint();}
}
void Editor::fileDragExit(const StringArray&) {
    if(dropSample!=-1) {dropSample=-1;repaint();}
}
void Editor::filesDropped(const StringArray& files,int x,int y) {
    fileDragExit(files);
    const int slot=sampleSlotAt(x,y);
    if(slot<0) return;
    for(const auto& path:files) {
        const auto file=File(path);
        if(isSampleFile(file)) {
            loadSampleIntoSlot(slot,file);
            if(slot>=types) return;
        }
    }
}
bool Editor::isInterestedInTextDrag(const String& text) {
    const auto file=sampleFromDragText(text);
    return !clubOn && !settings->isVisible() && isSampleFile(file) && file.existsAsFile();
}
void Editor::textDragEnter(const String& text,int x,int y) {textDragMove(text,x,y);}
void Editor::textDragMove(const String& text,int x,int y) {
    fileDragMove({sampleFromDragText(text).getFullPathName()},x,y);
}
void Editor::textDragExit(const String&) {fileDragExit({});}
void Editor::textDropped(const String& text,int x,int y) {
    filesDropped({sampleFromDragText(text).getFullPathName()},x,y);
}
void Editor::drag(int index) {
    auto* c=row(index);
    if(!c) return;
    const auto file=c->exportFile(proc.get("exportstart")>.5);
    if(!file.existsAsFile()) return;
    performExternalDragDropOfFiles({file.getFullPathName()},false,&drags[size_t(index)]);
}
Point<float> Editor::view(V p) const {
    return table::project(p);
}
namespace {
int targetAt(Point<float> point,const std::array<Pad,pads.size()>& targets) {
    for(size_t i=0;i<targets.size();++i)
        if(point.getDistanceFrom(table::project(targets[i].p))<=targets[i].r*board.getHeight()) return int(i);
    return -1;
}
}
bool Editor::tableShotPlaying() const {
    return active && !active->take.lane.enabled &&
        proc.audibleClip.load()==active->id && proc.playedSamples.load()!=-1;
}
Editor::CueAim Editor::currentAim(double angle,double power) const {
    if(!aiming) return {angle,power};
    const auto pull=aimOrigin-aimPosition;
    const auto force=pullPower(pull);
    return {force>0.f?shotAngle(pull):angle,force};
}
void Editor::beginAim(Point<float> point) {
    aimOrigin=aimPosition=point;
    aiming=true;
    repaint();
}
void Editor::updateTablePull(Point<float> point) {
    const auto pull=aimOrigin-point;
    const auto power=pullPower(pull);
    if(power==0.f && !tablePull) return;
    auto& angleParam=*proc.state.getParameter("angle");
    auto& forceParam=*proc.state.getParameter("power");
    if(!tablePull) {
        tablePull=TablePull{angleParam.getValue(),forceParam.getValue()};
        angleParam.beginChangeGesture();
        forceParam.beginChangeGesture();
    }
    const auto angle=power>0.f?angleParam.convertTo0to1(shotAngle(pull)):tablePull->initialAngle;
    const auto force=power>0.f?forceParam.convertTo0to1(power):tablePull->initialForce;
    if(angle!=angleParam.getValue()) angleParam.setValueNotifyingHost(angle);
    if(force!=forceParam.getValue()) forceParam.setValueNotifyingHost(force);
}
void Editor::finishTablePull(bool commit) {
    if(!tablePull) return;
    if(!commit) updateTablePull(aimOrigin);
    proc.state.getParameter("angle")->endChangeGesture();
    proc.state.getParameter("power")->endChangeGesture();
    tablePull.reset();
}
bool Editor::pullingTable() const {
    return aiming && tablePull && pullPower(aimOrigin-aimPosition)>0.f;
}
void Editor::cancelAim() {
    finishTablePull(false);
    aiming=false;
}
int Editor::laneSlotAt(Point<float> pos,int size) const {
    if(!laneGrid.contains(pos) || pos.y>=laneStepLabelY) return -1;
    const float maxDx=std::min(22.f,(view(laneSlot(1,size)).x-view(laneSlot(0,size)).x)*.5f-.3f);
    for(int i=0;i<size;++i) {
        const auto q=view(laneSlot(i,size));
        if(std::abs(q.x-pos.x)<=maxDx) return i;
    }
    return -1;
}
std::optional<Editor::BreakHandle> Editor::breakHandleAt(Point<float> point,const LaneSettings& lane) const {
    if(!lane.hasBreak()) return {};
    const auto bands=breakBands(lane);
    const bool onFirst=bands[0].expanded(breakEdgeWidth,0.f).contains(point);
    const bool onSecond=!bands[1].isEmpty() && bands[1].expanded(breakEdgeWidth,0.f).contains(point);
    if(!onFirst && !onSecond) return {};
    if(point.y>=bands[0].getY()+breakGripHeight) {
        const int step=laneSlotAt(point,lane.count());
        if(step>=0 && lane.steps[size_t(step)]>0) {
            const auto ball=view(laneSlot(step,lane.count())).translated(0,lanePanOffset(lane.pan[size_t(step)]));
            if(ball.getDistanceFrom(point)<=laneBallRadius(lane,step)+2.f) return {};
        }
    }
    const auto endBand=lane.breakWraps()?1u:0u;
    const auto atStart=onFirst && std::abs(point.x-bands[0].getX())<=breakEdgeWidth;
    const auto atEnd=std::abs(point.x-bands[endBand].getRight())<=breakEdgeWidth;
    if(atStart && (!atEnd || point.x>=bands[0].getX())) return BreakHandle::start;
    if(atEnd) return BreakHandle::end;
    return BreakHandle::move;
}
void Editor::dragBreak(float x) {
    const auto drag=*breakDrag;
    const auto lane=proc.params().lane;
    if(lane.count()!=drag.count || !lane.hasBreak()) return;
    const float stepWidth=view(laneSlot(1,drag.count)).x-view(laneSlot(0,drag.count)).x;
    const int delta=roundToInt((x-drag.x)/stepWidth);
    const bool wrapped=drag.end<drag.start;
    int start=drag.start,end=drag.end+(wrapped?drag.count:0);
    switch(drag.handle) {
        case BreakHandle::move: {
            const auto shift=wrapped?delta:std::clamp(delta,1-start,drag.count-end);
            start+=shift;end+=shift;
            break;
        }
        case BreakHandle::start: start=std::clamp(start+delta,wrapped?end-drag.count+1:1,end);break;
        case BreakHandle::end: end=std::clamp(end+delta,start,wrapped?start+drag.count-1:drag.count);break;
    }
    start=shiftLaneStep(start,drag.count,0);end=shiftLaneStep(end,drag.count,0);
    if(start==lane.handoff && end==lane.breakLastStep()) return;
    if(start!=lane.handoff) proc.set("lanehandoff",float(start));
    if(end!=lane.breakEnd) proc.set("lanebreakend",float(end));
    updateBreakControls(proc.params().lane);
    repaint();
}
Editor::BreakHandle Editor::breakSliceHandleAt(float x) const {
    const auto slice=breakSliceBounds(roundToInt(breakIn.getValue()),roundToInt(breakOut.getValue()));
    const auto grip=std::min(breakEdgeWidth,slice.getWidth()*.28f);
    if(x<=slice.getX()+grip) return BreakHandle::start;
    if(x>=slice.getRight()-grip) return BreakHandle::end;
    return BreakHandle::move;
}
void Editor::dragBreakSlice(float x) {
    const auto drag=*breakSliceDrag;
    const auto lane=proc.params().lane;
    if(!lane.hasBreak()) return;
    const int delta=roundToInt(100.f*(x-drag.x)/breakWaveBounds.getWidth());
    int in=drag.in,out=drag.out;
    switch(drag.handle) {
        case BreakHandle::move: {
            const auto shift=std::clamp(delta,-in,100-out);
            in+=shift;out+=shift;
            break;
        }
        case BreakHandle::start: in=std::clamp(in+delta,0,out-1);break;
        case BreakHandle::end: out=std::clamp(out+delta,in+1,100);break;
    }
    if(in!=lane.breakPlayback.in || out!=lane.breakPlayback.out) setBreakSlice(lane,in,out);
}
void Editor::mouseMove(const MouseEvent& e) {
    if(clubOn) {
        if(aiming || e.mods.isAnyMouseButtonDown() || !board.contains(e.position) || clubView.balls.empty()) return;
        const auto direction=e.position-view(clubView.balls.front().p);
        if(direction.getDistanceFromOrigin()<6.f || !proc.canShootClub()) return;
        clubAngle=shotAngle(direction);
        repaint(board.expanded(4.f).toNearestInt());
        return;
    }
    if(!laneOn) {
        const bool onTarget=board.contains(e.position) && !e.mods.isAnyMouseButtonDown() && !aiming &&
            proc.get("breaktable")<.5 && !proc.busy.load() && !tableShotPlaying() && targetAt(e.position,proc.params().targets)>=0;
        setMouseCursor(onTarget?MouseCursor::PointingHandCursor:MouseCursor::NormalCursor);
    }
    const bool onLane=laneOn&&!relayShowing&&panel!=Panel::drums;
    std::optional<BreakHandle> handle;
    if(panel==Panel::laneBreak && breakIn.isEnabled() && breakWaveBounds.expanded(2.f,0.f).contains(e.position))
        handle=breakSliceHandleAt(e.position.x);
    else if(onLane && laneGrid.contains(e.position) && proc.get("lanehandoff")>0 &&
       !lockTool.getToggleState() && !e.mods.isShiftDown() && !e.mods.isAltDown())
        handle=breakHandleAt(e.position,proc.params().lane);
    if(laneOn)
        setMouseCursor(handle?(*handle==BreakHandle::move?MouseCursor::PointingHandCursor:MouseCursor::LeftRightResizeCursor):
                             MouseCursor::NormalCursor);
    const int hover=onLane&&!handle?laneSlotAt(e.position,proc.laneStepCount()):-1;
    if(hover!=hoverSlot) {hoverSlot=hover;repaint(laneGrid.toNearestInt());}
}
void Editor::mouseExit(const MouseEvent&) {
    if(hoverSlot!=-1) {hoverSlot=-1;repaint(laneGrid.toNearestInt());}
    if(draggingTarget<0 && !breakDrag && !breakSliceDrag) setMouseCursor(MouseCursor::NormalCursor);
}
void Editor::mouseDown(const MouseEvent& e) {
    const bool left=e.mods.isLeftButtonDown()&&!e.mods.isPopupMenu();
    if(left && !clubOn && panel==Panel::laneBreak && breakIn.isEnabled() &&
       breakWaveBounds.expanded(2.f,0.f).contains(e.position)) {
        const auto handle=breakSliceHandleAt(e.position.x);
        const auto slice=breakSliceBounds(roundToInt(breakIn.getValue()),roundToInt(breakOut.getValue()));
        if(!slice.contains(e.position)) {
            const auto value=roundToInt(100.f*(e.position.x-breakWaveBounds.getX())/breakWaveBounds.getWidth());
            setBreakTrim(handle==BreakHandle::end,value);
        }
        breakSliceDrag=BreakSliceDrag{handle,e.position.x,roundToInt(breakIn.getValue()),roundToInt(breakOut.getValue())};
        setMouseCursor(handle==BreakHandle::move?MouseCursor::DraggingHandCursor:MouseCursor::LeftRightResizeCursor);
        return;
    }
    if(!frame.contains(e.position)) return;
    grabKeyboardFocus();
    if(clubOn) {
        if(board.contains(e.position) && e.mods.isLeftButtonDown() && !e.mods.isPopupMenu() && proc.canShootClub()) {
            beginAim(e.position);
        }
        return;
    }
    const auto p=proc.params();
    if(p.lane.enabled) {
        if(relayShowing) return;
        if(panel==Panel::drums) {
            const bool erase=e.mods.isRightButtonDown() || e.mods.isPopupMenu();
            if(erase || e.mods.isLeftButtonDown()) beginDrumStroke(e.position,p.lane.count(),erase);
            return;
        }
        if(e.mods.isLeftButtonDown() && e.position.y>=materialChipY && e.position.y<materialChipY+materialChipHeight) {
            const int chip=int(std::floor((e.position.x-75.f)/115.f));
            if(chip>=0 && chip<types && e.position.x<180.f+chip*115.f) {
                setLaneMaterial(chip+1);return;
            }
        }
        if(left && !lockTool.getToggleState() && !e.mods.isShiftDown() && !e.mods.isAltDown()) {
            if(const auto handle=breakHandleAt(e.position,p.lane)) {
                selectedLane=breakSelection;
                laneDragSlot=-1;
                if(panel!=Panel::laneBreak) tab(Panel::laneBreak);
                refreshLaneInspector(p.lane);
                breakDrag=BreakDrag{*handle,e.position.x,p.lane.handoff,p.lane.breakLastStep(),p.lane.count()};
                hoverSlot=-1;
                setMouseCursor(*handle==BreakHandle::move?MouseCursor::DraggingHandCursor:MouseCursor::LeftRightResizeCursor);
                repaint();
                return;
            }
        }
        const int i=laneSlotAt(e.position,p.lane.count());
        if(i<0) return;
        const int brush=laneMaterial,old=p.lane.steps[size_t(i)];
        laneDragSlot=-1;
        if(e.mods.isPopupMenu()) {
            proc.clearLaneSlot(i);
            if(selectedLane==i) selectedLane=-1;
        } else if(e.mods.isLeftButtonDown()) {
            if(e.mods.isAltDown() || lockTool.getToggleState()) {
                proc.toggleLaneLock(i);repaint();return;
            }
            if(!old || e.mods.isShiftDown()) proc.set(kLaneStepIds[i],float(brush+(old>types?types:0)));
            selectedLane=i;
            if(panel==Panel::laneFx && (selectedFxStep()>=0 || (old>0 && fxTarget.getSelectedId()==allFxSteps)))
                fxTarget.setSelectedId(firstFxStep+i,sendNotificationSync);
            if(old && !e.mods.isShiftDown()) {
                laneDragSlot=i;laneDragY=e.position.y;laneDragDb=float(p.lane.effectiveGain(i));
            }
        }
        refreshLaneInspector(proc.params().lane);repaint();return;
    }
    if(proc.busy.load() || !e.mods.isLeftButtonDown() || e.mods.isPopupMenu()) return;
    if(p.rack.enabled && !tableShotPlaying()) {
        const auto balls=setupBreak(p.rack.balls,&p.rack.ballMaterials);
        for(size_t i=1;i<balls.size();++i) if(e.position.getDistanceFrom(view(balls[i].p))<=ballRadiusDraw) {
            selectedRackBall=int(i);
            tab(Panel::rack);
            return;
        }
    }
    if(!p.rack.enabled) {
        const int selected=targetAt(e.position,p.targets);
        if(selected>=0) {
            if(!tableShotPlaying()) {
                draggingTarget=selected;
                targetDragOffset=p.targets[size_t(selected)].p-table::unproject(e.position);
                targetPicker.setSelectedId(selected+1,dontSendNotification);
                if(panel==Panel::rack) updateTableControls(p);
                else tab(Panel::rack);
                setMouseCursor(MouseCursor::DraggingHandCursor);
                repaint();
            }
            return;
        }
    }
    if(p.rack.enabled && p.play.call) {
        float nearest=float(pocketRadius)*board.getHeight()+5;
        for(int i=0;i<3;++i) {
            const auto dist=e.position.getDistanceFrom(view(p.play.pockets[size_t(i)]));
            if(dist<nearest) {nearest=dist;draggingBag=i;}
        }
        if(draggingBag>=0) {proc.set("target",float(draggingBag));return;}
        if(const int slot=table::socketNear(e.position,35.f);slot>=0) {
            draggingBag=std::clamp(p.play.target,0,2);
            const auto q=pocketSlots[size_t(slot)];const auto& ids=kBagAxes[draggingBag];
            proc.set(ids[0],float(q.x));proc.set(ids[1],float(q.y));repaint();return;
        }
    }
    if(board.contains(e.position) && !tableShotPlaying()) beginAim(e.position);
}
void Editor::mouseDrag(const MouseEvent& e) {
    if(breakDrag) {dragBreak(e.position.x);return;}
    if(breakSliceDrag) {dragBreakSlice(e.position.x);return;}
    if(drumStroke) {dragDrumStroke(e.position);return;}
    if(draggingTarget>=0) {
        if(proc.get("breaktable")<.5)
            proc.moveTarget(size_t(draggingTarget),table::unproject(e.position)+targetDragOffset);
        repaint();return;
    }
    if(laneDragSlot>=0) {
        const auto delta=laneDragY-e.position.y;
        if(e.getDistanceFromDragStart()>4 && std::abs(delta)>2.f) {
            proc.setLaneGain(laneDragSlot,jlimit(-36.f,6.f,laneDragDb+delta*.25f));
            refreshLaneInspector(proc.params().lane);repaint(77,285,582,245);
        }
        return;
    }
    if(draggingBag>=0) {
        const auto& ids=kBagAxes[draggingBag];
        const auto dock=table::socketNear(e.position,26.f);
        const auto q=dock>=0?pocketSlots[size_t(dock)]:table::unproject(e.position);
        proc.set(ids[0],float(q.x));proc.set(ids[1],float(q.y));repaint();
    } else if(aiming) {
        aimPosition=e.position;
        if(!clubOn) updateTablePull(e.position);
        repaint();
    }
}
void Editor::mouseUp(const MouseEvent& e) {
    if(breakDrag) {
        dragBreak(e.position.x);breakDrag.reset();
        setMouseCursor(MouseCursor::NormalCursor);repaint();
        return;
    }
    if(breakSliceDrag) {
        dragBreakSlice(e.position.x);breakSliceDrag.reset();
        setMouseCursor(MouseCursor::NormalCursor);
        return;
    }
    if(drumStroke) {
        dragDrumStroke(e.position);
        if(drumStroke && !drumStroke->dragging) {
            const auto& stroke=*drumStroke;
            editDrumGrid({stroke.last,stroke.last},stroke.steps,stroke.erase?DrumEdit::erase:DrumEdit::toggle);
        }
        drumStroke.reset();
        timerCallback();
        return;
    }
    if(draggingTarget>=0) {
        draggingTarget=-1;setMouseCursor(MouseCursor::NormalCursor);repaint();return;
    }
    if(laneDragSlot>=0) {laneDragSlot=-1;timerCallback();return;}
    if(draggingBag>=0) {draggingBag=-1;return;}
    if(!aiming) return;
    const auto pull=aimOrigin-e.position;
    const auto power=pullPower(pull);
    aiming=false;
    repaint();
    if(power>0.f) {
        if(clubOn) {clubAngle=shotAngle(pull);clubPower=power;}
        else {updateTablePull(e.position);finishTablePull(true);}
        launch();
    } else if(tablePull) finishTablePull(false);
    else if(!clubOn && board.contains(e.position)) {
        const auto cue=view(proc.get("breaktable")>.5?breakStart:start);
        const auto direction=e.position-cue;
        if(direction.getDistanceFromOrigin()>=6.f) proc.set("angle",shotAngle(direction));
    }
}
bool Editor::keyPressed(const KeyPress& key) {
    if(settings && settings->isVisible()) {
        if(key==KeyPress::escapeKey) setSettingsVisible(false);
        return true;
    }
    if(key==KeyPress::spaceKey) return launch();
    if(key==KeyPress::escapeKey) {cancelAim();proc.stop();repaint();return true;}
    return false;
}
void Editor::drawTable(Graphics& g,bool relay) {
    if(!tableTexture.isValid()) tableTexture=makeTableTexture();
    g.drawImageAt(tableTexture,0,0);
    g.saveState();
    g.reduceClipRegion(frame.expanded(1.f).toNearestInt());
    const auto* take=playingClip && playingClip->id>0 && lastUiCursor>=0?&playingClip->take:nullptr;
    const Scene* playback=take?(relay?take->breakScene.get():take->lane.enabled?nullptr:&take->scene):nullptr;
    double t=playback?double(lastUiCursor)/take->rate:-1.;
    if(relay && playback) t=std::max(0.,t-take->breakAt);
    auto p=proc.params();
    const double soundTime=t;
    const bool showImpact=proc.get("impactui")>.5;
    if(t>=0 && take->anchor>0.) t=t/take->anchor*playback->stop;
    auto sink=[&](size_t i,V original) {
        if(t<0||playback->bodies.empty()) return std::make_pair(original,1.f);
        const auto& scene=*playback;
        const auto gone=scene.gone[i];
        if(t<gone) return std::make_pair(original,1.f);
        const double span=railPocketSinkSeconds*(take->anchor>0. && scene.stop>0.?scene.stop/take->anchor:1.);
        const double f=std::clamp((t-gone)/span,0.,1.);
        const auto slot=scene.pocketAt[i];
        const auto to=slot>=0?pocketSlots[size_t(slot)]:scene.called>=0?scene.bags[size_t(scene.called)]:pocketCenter;
        return std::make_pair(original+(to-original)*f,float(1.-f*f));
    };
    const bool moving=t>=0?!playback->bodies.empty():p.rack.enabled;
    auto cue=moving?breakStart:start;
    auto ball=t>=0?(moving?ballAt(*playback,0,t):at(*playback,t)):cue;
    if(moving) {
        const bool gate=t>=0?playback->hasPrism:p.fill.prism;
        const bool bag=t>=0?playback->hasPocket:p.fill.pocket;
        if(gate) {
            const auto a=view({prismX,prismLow}),b=view({prismX,prismHigh});
            g.setColour(pink.withAlpha(.25f));g.drawLine(Line<float>(a,b),13.f);
            g.setColour(pink);g.drawLine(Line<float>(a,b),2.f);
            word(g,"PRISM",{a.x-26,a.y-21,52,16},9,pink,Justification::centred,true);
        }
        if(bag || (t<0 && p.play.call)) {
            const int called=t>=0?playback->called:p.play.call?p.play.target:-1;
            const auto& bags=t>=0?playback->bags:p.play.pockets;
            const Colour tones[]{mint,gold,pink};
            for(int i=0;i<(called>=0?3:1);++i) {
                auto q=view(called>=0?bags[size_t(i)]:pocketCenter);
                const int slot=table::socketNear(q,4.f);
                const bool docked=slot>=0;
                const float r=docked?18.f:20.f;
                auto box=Rectangle<float>(2*r,2*r).withCentre(q);
                const bool armed=called<0||called==i;
                auto c=called<0?brass:tones[i];
                if(!docked) pocketArt(g,q,r,c,armed);
                else if(armed) {
                    const auto outline=railMouth(q,slot);
                    g.setColour(c.withAlpha(.21f));g.strokePath(outline,PathStrokeType(3.5f));
                    g.setColour(c.withAlpha(.96f));g.strokePath(outline,PathStrokeType(1.25f));
                }
                const auto label=called<0?"POCKET":kBagLabels[i];
                if(docked) {
                    const auto yy=q.y+((q.y<board.getCentreY())?35.f:-50.f);
                    word(g,label,{q.x-27,yy,54,16},10,c.withAlpha(armed?1.f:.72f),Justification::centred,true);
                } else word(g,label,box,10,c.withAlpha(armed?1.f:.66f),Justification::centred,true);
            }
        }
        const auto rack=t>=0?std::vector<Body>{}:setupBreak(p.rack.balls,&p.rack.ballMaterials);
        const auto& balls=t>=0?playback->bodies:rack;
        for(size_t i=1;i<balls.size();++i) {
            auto& b=balls[i];const auto where=sink(i,t>=0?ballAt(*playback,i,t):b.p);
            if(where.second<.04f) continue;
            const auto q=view(where.first);const auto c=ink[size_t(b.material)];
            const float r=ballRadiusDraw*where.second;
            if(t>=0 && showImpact && where.second==1.f) {
                auto prev=view(ballAt(*playback,i,std::max(0.,t-.052)));
                g.setColour(c.withAlpha(.37f));g.drawLine(Line<float>(prev,q),2.f);
            }
            ballArt(g,q,r,c,int(i));
            if(t<0 && int(i)==selectedRackBall) {
                g.setColour(gold);
                g.drawEllipse(Rectangle<float>(2*r+6,2*r+6).withCentre(q),1.4f);
            }
        }
    } else {
        const auto& targets=t>=0?playback->targets:p.targets;
        for(size_t i=0;i<targets.size();++i) {
            const auto& pad=targets[i];const auto center=view(pad.p);const float rad=float(pad.r)*board.getHeight();
            const auto b=Rectangle<float>(2*rad,2*rad).withCentre(center);
            const auto c=ink[size_t(pad.material)];
            if(pad.passThrough) {
                g.setColour(c.withAlpha(.09f));g.fillEllipse(b);
                Path ring,dashed;
                ring.addEllipse(b);
                const float pattern[]{4.f,4.f};
                PathStrokeType(1.5f).createDashedStroke(dashed,ring,pattern,2);
                g.setColour(c.withAlpha(.86f));g.fillPath(dashed);
            } else {
                g.setColour(Colours::black.withAlpha(.33f));g.fillEllipse(b.expanded(4).translated(0,4));
                g.setGradientFill(ColourGradient(c.withAlpha(.37f),center.x,center.y-rad,slab,center.x,center.y+rad,false));g.fillEllipse(b);
                g.setColour(c.withAlpha(.84f));g.drawEllipse(b,1.5f);
                g.setColour(c.withAlpha(.32f));g.drawEllipse(b.reduced(5),1);
            }
            if(t<0 && (int(i)==draggingTarget || (panel==Panel::rack && int(i+1)==targetPicker.getSelectedId()))) {
                g.setColour(gold.withAlpha(.9f));g.drawEllipse(b.expanded(4.f),1.3f);
            }
            word(g,String(int(i)+1).paddedLeft('0',2),b,12,c,Justification::centred,true);
        }
    }
    if(t<0 && draggingBag<0 && draggingTarget<0) {
        const auto origin=view(cue);
        const auto direction=cueDirection(p.angle);
        auto ray=straightAimGuide(origin,direction,p.power);
        if(!moving) {
            p.shuffle=false;
            const auto guess=trace(p);
            ray.clear();ray.startNewSubPath(origin);
            for(size_t k=1;k<std::min<size_t>(4,guess.points.size());++k) ray.lineTo(view(guess.points[k].p));
        }
        Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(board.expanded(4.f).toNearestInt());
        drawCue(g,origin,direction,ray,p.power,pullingTable());
    }
    if(soundTime>=0 && showImpact) {
        const auto& list=relay?take->breakVisuals:take->visuals;
        const auto lo=std::lower_bound(list.begin(),list.end(),soundTime-.28,[](const auto& e,double t){return e.t<t;});
        auto it=std::upper_bound(lo,list.end(),soundTime,[](double t,const auto& e){return t<e.t;});
        int budget=12, inspected=0;
        while(it!=lo && budget>0 && inspected++<48) {
            --it;
            const auto age=soundTime-it->t;
            if(age>=0 && age<it->life) { impactArt(g,*it,float(age/it->life)); --budget; }
        }
    }
    const auto cueDrop=sink(0,ball);
    if(cueDrop.second>.04f)
        ballArt(g,view(cueDrop.first),ballRadiusDraw*cueDrop.second,Colour(0xfff8edcf),-1);
    g.restoreState();
}
void Editor::drawLane(Graphics& g,const Params& p) {
    const int cursor=lastUiCursor;
    const bool showingTake=playingClip && playingClip->take.lane.enabled && cursor!=-1;
    const auto& lane=p.lane;
    const auto audible=laneAudibility(lane);
    const int count=lane.count();
    const bool selectedBreak=selectedLane==breakSelection && lane.hasBreak();
    const bool sameGrid=showingTake && playingClip->take.lane.count()==count && playingClip->take.lane.division==lane.division;
    const double time=sameGrid&&cursor>=0?double(cursor)/playingClip->take.rate:-1.;
    const double bpm=showingTake?playingClip->take.laneBpm:std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
    const double span=count*lane.beatStep()*60./bpm;
    auto now=view(laneStart);
    if(time>=0) now=view(at(playingClip->take.scene,std::min(time,span)));
    auto end=view(laneEnd);
    if(!laneTexture.isValid()) laneTexture=makeLaneTexture();
    g.drawImageAt(laneTexture,0,0);
    displayTitle(g,"Step Lane",{77,146,166,36},24.f);
    auto badge=Rectangle<float>(466,155,189,26);
    g.setColour(Colour(0xff122b22));g.fillRoundedRectangle(badge,8);
    g.setColour(brass.withAlpha(.40f));g.drawRoundedRectangle(badge,8,1);
    word(g,fmt(bpm,1)+" BPM  /  "+fmt(count*lane.beatStep(),2)+" BEATS",badge,11,chalk,Justification::centred,true);
    word(g,"GRID",{77,178,94,16},10,dim,Justification::centredLeft,true);
    word(g,"DIVISION",{183,178,94,16},10,dim,Justification::centredLeft,true);
    word(g,"SWING",{415,178,66,16},10,dim,Justification::centredLeft,true);
    const auto hint=lockTool.getToggleState()?"LOCK TOOL ON   /   CLICK A BALL OR REST TO TOGGLE ITS LOCK":
                 "CLICK TO PLACE / SELECT     SHIFT TO RECOLOUR     RIGHT-CLICK TO ERASE";
    word(g,hint,{77,228,578,20},10,lockTool.getToggleState()?gold:dim,Justification::centredLeft,true);
    g.setGradientFill(ColourGradient(Colour(0xff0a1d16),laneGrid.getTopLeft(),
                                   Colour(0xff173229),laneGrid.getBottomLeft(),false));
    g.fillRoundedRectangle(laneGrid,13);
    g.setColour(brass.withAlpha(.52f));g.drawRoundedRectangle(laneGrid,13,1.f);
    g.setColour(Colour(0xff0a2017));g.drawRoundedRectangle(laneGrid.reduced(2),11,1.f);
    g.setColour(mint.withAlpha(.30f));g.drawLine(view(laneStart).x,now.y,end.x,now.y,1.f);
    if(time>=0) {
        g.setColour(mint.withAlpha(.61f));g.drawLine(view(laneStart).x,now.y,now.x,now.y,2.f);
    }
    if(lane.hasBreak()) {
        const bool playingBreak=!lane.breakMuted && time>=0 && playingClip->take.breakUntil>time &&
            (playingClip->take.breakAt<=time || time<playingClip->take.breakUntil-playingClip->take.scene.stop);
        const auto tint=lane.breakMuted?dim:pink;
        const auto bands=breakBands(lane);
        const auto endBand=lane.breakWraps()?size_t(1):size_t(0);
        for(size_t i=0;i<=endBand;++i) {
            const auto band=bands[i];
            g.setColour(tint.withAlpha(playingBreak?.20f:selectedBreak?.15f:.085f));g.fillRoundedRectangle(band,4.f);
            g.setColour(tint.withAlpha((selectedBreak||playingBreak||breakDrag)?.94f:.46f));
            g.drawRoundedRectangle(band,4.f,selectedBreak?1.5f:1.f);
            const auto grip=band.withHeight(breakGripHeight);
            g.setColour(tint.withAlpha(.14f));g.fillRoundedRectangle(grip,3.f);
            g.setColour(tint.withAlpha(.83f));
            if(i==0) g.fillRoundedRectangle(band.getX()+3.f,grip.getY()+4.f,1.5f,grip.getHeight()-8.f,1.f);
            if(i==endBand) g.fillRoundedRectangle(band.getRight()-4.f,grip.getY()+4.f,1.5f,grip.getHeight()-8.f,1.f);
            word(g,lane.breakMuted?"MUTED":"BREAK",grip.reduced(6.f,0.f),9,tint,Justification::centred,true);
        }
    }
    const auto locks=proc.laneLocks();
    for(int i=0;i<count;++i) {
        const auto q=view(laneSlot(i,count));
        const auto v=lane.steps[size_t(i)];
        const auto ball=q.translated(0,v>0?lanePanOffset(lane.pan[size_t(i)]):0.f);
        const auto ballOutline=Rectangle<float>(count==16?30.f:42.f,40.f).withCentre(ball);
        const bool locked=(locks&(uint16_t(1)<<i))!=0;
        const bool replaced=!lane.breakMuted && lane.breakCovers(i);
        const auto mask=lane.fxMask[size_t(i)];
        if(locked) smallLock(g,q.x-(mask>0?7.f:0.f),laneBadgeY,gold);
        if(panel==Panel::laneFx && !selectedBreak && i==selectedFxStep()) {
            g.setColour(gold.withAlpha(.43f));g.drawRoundedRectangle(ballOutline,8,1);
        }
        if(mask>0) {
            const auto dotsX=q.x+(locked?1.f:-6.f);
            for(int bit=0;bit<4;++bit) if(mask&(1<<bit))
                oval(g,{dotsX+4.f*bit,laneBadgeY+2.f},1.35f,ink[size_t((bit+2)%types)]);
        }
        if(i==hoverSlot && !showingTake) {
            g.setColour((lockTool.getToggleState()?gold:mint).withAlpha(.16f));
            g.fillRoundedRectangle(ballOutline,9);
        }
        Graphics::ScopedSaveState fadeSlot(g);
        if(replaced) {
            const float width=count==16?33.f:45.f;
            const Rectangle<float> clip(q.x-.5f*width,laneGrid.getY(),width,laneGrid.getHeight());
            g.reduceClipRegion(clip.toNearestInt());
            g.beginTransparencyLayer(.32f);
        }
        if(lane.startsOnBeat(i)) {
            g.setColour(brass.withAlpha(.43f));g.drawVerticalLine(roundToInt(q.x),301,377);
        }
        const float r=laneBallRadius(lane,i);
        if(v>0) {
            const auto material=size_t((v-1)%types);
            const auto c=ink[material];
            if(ball.y!=q.y) {
                g.setColour(mint.withAlpha(.42f));g.drawLine(Line<float>(q,ball),1.f);
            }
            if(i==selectedLane) {
                g.setColour(mint.withAlpha(.93f));
                g.drawEllipse(ball.x-r-3,ball.y-r-3,2*r+6,2*r+6,1.15f);
            }
            const bool silent=!(audible.materials&(1u<<material));
            if(silent) g.beginTransparencyLayer(.41f);
            ballArt(g,ball,r,c,-1);
            laneNumberBadge(g,ball,r,lane.semitones[size_t(i)]);
            if(silent) g.endTransparencyLayer();
        } else {
            oval(g,q,5.4f,Colour(0xff20382e));g.setColour(dim.withAlpha(.38f));g.drawEllipse(q.x-5,q.y-5,10,10,1.f);
        }
        auto stepLabel=String(i+1).paddedLeft('0',2);
        if(v>0) {
            const auto rhythm=lane.rhythms[size_t(i)];
            if(rhythm==LaneRhythm::triplet) stepLabel+=" T";
            if(rhythm==LaneRhythm::dotted) stepLabel+=" D";
        }
        word(g,stepLabel,{q.x-15,laneStepLabelY,30,15},10,lane.startsOnBeat(i)?gold:dim,Justification::centred,true);
        if(replaced) g.endTransparencyLayer();
    }
    if(time>=0 && proc.get("impactui")>.5) {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(laneGrid.toNearestInt());
        const auto& marks=playingClip->take.visuals;
        int budget=8;
        for(auto it=marks.rbegin();it!=marks.rend()&&budget>0;++it) {
            const auto age=time-it->t;
            if(age>=0 && age<it->life) {
                const int step=laneSlotAt(view(it->p),count);
                impactArt(g,*it,float(age/it->life),step>=0?lanePanOffset(lane.pan[size_t(step)]):0.f);
                --budget;
            }
        }
    }
    g.setColour(chalk.withAlpha(.31f));g.drawVerticalLine(roundToInt(now.x),281,laneGrid.getBottom());
    ballArt(g,now,8.5f,chalk,-1);
    for(int i=0;i<types;++i) {
        const auto x=79.f+115.f*i;
        const bool selected=laneMaterial==i+1;
        g.setColour(ink[size_t(i)].withAlpha(selected?.19f:.045f));g.fillRoundedRectangle(x-4,materialChipY,105,materialChipHeight,7);
        g.setColour(ink[size_t(i)].withAlpha(selected?.55f:.14f));g.drawRoundedRectangle(x-4,materialChipY,105,materialChipHeight,7,1);
        oval(g,{x+9,materialChipY+materialChipHeight*.5f},5.f,ink[size_t(i)]);
        word(g,names[size_t(i)],{x+22,materialChipY,78,materialChipHeight},12,selected?light:dim);
    }
    g.setColour(line);g.drawHorizontalLine(460,77,651);
    if(selectedBreak) {
        const auto range=String(lane.handoff).paddedLeft('0',2)+String::fromUTF8("–")+
                         String(lane.breakLastStep()).paddedLeft('0',2);
        word(g,"BREAK "+range,{79,480,252,26},12,lane.breakMuted?dim:pink,Justification::centredLeft,true);
    } else {
        const bool selected=selectedLane>=0 && selectedLane<count && lane.steps[size_t(selectedLane)]>0;
        word(g,selected?"STEP "+String(selectedLane+1).paddedLeft('0',2)+" / BANK":"SOUND BANK",
             {79,466,103,15},9,selected?mint:dim,Justification::centredLeft,true);
        word(g,"RHYTHM",{189,466,99,15},9,dim,Justification::centredLeft,true);
        word(g,"SEMITONES",{295,466,115,15},9,dim,Justification::centredLeft,true);
    }
    word(g,"VOLUME",{417,466,112,15},9,dim,Justification::centredLeft,true);
    word(g,selectedBreak?String("PAN"):String::fromUTF8("PAN   L ↑   R ↓"),{536,466,115,15},9,dim,Justification::centredLeft,true);
    if(showingTake || !selectedBreak)
        word(g,showingTake?"EDITS UPDATE THE PLAYING LOOP":
             "DRAG A BALL UP / DOWN FOR VOLUME     /     BLANK BALL = ORIGINAL PITCH",
             {79,514,570,15},9,dim);
}
namespace {
constexpr float drumX=160.f, drumWidth=490.f;
Rectangle<float> drumCell(int row,int slot,int count) {
    const float w=drumWidth/count;
    return {drumX+w*slot, drumY+drumRowH*row,w-3.f,40.f};
}
}
void Editor::beginDrumStroke(Point<float> point,int steps,bool erase) {
    for(int row=0;row<drumRows;++row) for(int step=0;step<steps;++step)
        if(drumCell(row,step,steps).contains(point)) {
            drumStroke=DrumStroke{point,steps,erase};
            return;
        }
}
void Editor::dragDrumStroke(Point<float> point) {
    auto& stroke=*drumStroke;
    const int visibleSteps=proc.laneStepCount();
    if(stroke.steps!=visibleSteps || proc.get("steplane")<.5) {drumStroke.reset();return;}
    if(stroke.last==point || (!stroke.dragging && stroke.last.getDistanceFrom(point)<2.f)) return;
    editDrumGrid({stroke.last,point},stroke.steps,stroke.erase?DrumEdit::erase:DrumEdit::write);
    stroke.last=point;
    stroke.dragging=true;
}
void Editor::editDrumGrid(Line<float> path,int steps,DrumEdit edit) {
    bool changed=false, added=false;
    for(int row=0;row<drumRows;++row) {
        unsigned touched=0;
        for(int step=0;step<steps;++step)
            if(drumCell(row,step,steps).intersects(path)) touched|=1u<<step;
        if(!touched) continue;
        const auto before=unsigned(proc.get(kDrumIds[row]));
        const auto after=edit==DrumEdit::write?before|touched:edit==DrumEdit::erase?before&~touched:before^touched;
        if(after==before) continue;
        proc.set(kDrumIds[row],float(after));
        changed=true;
        added|=(after&~before)!=0;
    }
    if(added && proc.get("drumsenabled")<.5) proc.set("drumsenabled",1);
    if(changed) repaint(76,258,574,226);
}
void Editor::drawDrums(Graphics& g,const Params& p) {
    const auto& lane=p.lane;const auto count=lane.count();
    const auto audible=laneAudibility(lane);
    if(!laneTexture.isValid()) laneTexture=makeLaneTexture();
    g.drawImageAt(laneTexture,0,0);
    displayTitle(g,"Drum Rack",{77,146,166,36},24.f);
    const bool playingLane=playingClip && playingClip->take.lane.enabled;
    const auto bpm=playingLane?playingClip->take.laneBpm:std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
    word(g,fmt(bpm,1)+" BPM  /  "+fmt(count*lane.beatStep(),2)+" BEATS",{470,155,179,23},11,chalk,Justification::centredRight,true);
    word(g,"GRID",{77,178,94,16},10,dim,Justification::centredLeft,true);
    word(g,"DIVISION",{183,178,94,16},10,dim,Justification::centredLeft,true);
    word(g,"SWING",{415,178,66,16},10,dim,Justification::centredLeft,true);
    word(g,"CLICK TO TOGGLE  /  DRAG TO WRITE  /  RIGHT-DRAG TO ERASE",{77,226,565,20},10,lane.drumsEnabled?dim:gold);
    int play=-1;
    if(playingLane && playingClip->take.lane.drumsEnabled && lastUiCursor>=0 &&
        playingClip->take.lane.count()==count && playingClip->take.lane.division==lane.division) {
        const auto& last=playingClip->take.lane;
        const auto t=double(lastUiCursor)/playingClip->take.rate;
        const auto step=last.beatStep()*60./bpm;
        if(t<count*step) for(int i=0;i<count;++i) if(t>=step*last.gridIndex(i)) play=i;
    }
    const Colour accents[]{gold,pink,mint,ink[0]};
    for(int row=0;row<4;++row) {
        const auto c=accents[row];const auto r=drumCell(row,0,count);
        if(dropSample==types+row) {
            const auto highlight=drumGridRow(row).expanded(3).toFloat();
            g.setColour(c.withAlpha(.23f));g.fillRoundedRectangle(highlight,7.f);
            g.setColour(c.withAlpha(.7f));g.drawRoundedRectangle(highlight,7.f,1.f);
        }
        const bool plays=audible.drums&(1u<<row);
        word(g,kDrumLabels[row],{77,r.getY(),74,17},12,plays?c:dim,Justification::centredLeft,true);
        for(int i=0;i<count;++i) {
            const bool on=lane.drumMasks[size_t(row)]&(1u<<i);
            const auto pad=drumCell(row,i,count);
            const auto base=on?Colour(0xff213a2b).interpolatedWith(c,plays?.34f:.12f):Colour(0xff112b21);
            g.setColour(base);g.fillRoundedRectangle(pad,6.f);
            g.setColour(i==play?chalk.withAlpha(.85f):c.withAlpha(on?.65f:lane.startsOnBeat(i)?.30f:.14f));
            g.drawRoundedRectangle(pad,6.f,1.f);
            if(on) oval(g,pad.getCentre(),4.f,c.withAlpha(plays?1.f:.38f));
            if(row==3)
                word(g,String(i+1),pad.withY(pad.getBottom()+1).withHeight(15),9,dim,Justification::centred,true);
        }
    }
}
void Editor::drawClub(Graphics& g) {
    card(g,{27,98,687,516},slab);
    word(g,"01   /   CLUB GAME",{42,103,235,25},13,light,Justification::centredLeft,true);
    word(g,"MOVE TO AIM / PULL BACK + RELEASE",{437,103,260,25},10,dim,Justification::centredRight,true);
    if(!tableTexture.isValid()) tableTexture=makeTableTexture();
    g.drawImageAt(tableTexture,0,0);
    double time=-1.;
    if(clubReplay && playingClip==clubReplay->clip && lastUiCursor>=0)
        time=double(lastUiCursor)/clubReplay->clip->take.rate;
    const Scene* sc=clubReplay?&clubReplay->clip->take.scene:nullptr;
    const bool moving=sc&&time>=0&&time<sc->stop;
    const auto aim=currentAim(clubAngle,clubPower);
    const auto& bodies=moving?sc->bodies:clubView.balls;
    auto tally=clubView;
    const bool inShot=clubReplay&&time>=0;
    if(inShot) {
        tally=clubReplay->before;++tally.shots;
        for(const auto& mark:clubReplay->marks) if(mark.t<=time) {
            tally.score=mark.score;tally.streak=mark.combo;tally.potted=mark.count;
            tally.bestStreak=std::max(tally.bestStreak,mark.combo);
        }
        if(!moving) tally=clubView;
        if(clubReplay->winTime>=0.) tally.won=time>=clubReplay->winTime;
    }
    {
        Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(board.expanded(4.f).toNearestInt());
        for(size_t i=0;i<bodies.size();++i) {
            auto q=view(moving?ballAt(*sc,i,time):bodies[i].p);
            float fade=1.f;
            if(moving && sc->pocketAt[i]>=0 && time>=sc->gone[i]) {
                const float sink=float(std::clamp((time-sc->gone[i])/.18,0.,1.));
                const auto to=view(pocketSlots[size_t(sc->pocketAt[i])]);
                q=q+(to-q)*sink;fade=1.f-sink;
            }
            if(fade<.05f) continue;
            const auto material=i==0?chalk:ink[size_t(bodies[i].material)];
            const auto r=(i==0?10.7f:10.f)*fade;
            ballArt(g,q,r,material,-1);
            if(i>0 && fade>.55f) laneNumberBadge(g,q,r,bodies[i].label);
        }
        if(!moving && !clubView.balls.empty() && !tally.won) {
            const auto cue=view(clubView.balls[0].p);
            const auto direction=cueDirection(aim.angle);
            drawCue(g,cue,direction,straightAimGuide(cue,direction,aim.power),aim.power,aiming);
        }
    }
    if(inShot && proc.get("impactui")>.5) {
        int budget=6;
        for(auto mark=clubReplay->marks.rbegin();mark!=clubReplay->marks.rend() && budget>0;++mark) {
            const auto age=time-mark->t;
            if(age<0 || age>.62) continue;
            const auto q=view(pocketSlots[size_t(mark->slot)]);
            const auto alpha=float(std::sin(pi*std::min(.94,age/.72)));
            const auto tint=mark->scratch?pink:gold;
            oval(g,q,16.f+20.f*float(age),tint.withAlpha(alpha*.13f));
            auto pos=q+(board.getCentre()-q)*.14f;
            word(g,(mark->points>0?"+":"")+String(mark->points),{pos.x-37,pos.y-13,74,25},14,
                tint.withAlpha(alpha),Justification::centred,true);
            --budget;
        }
    }
    if(tally.won) {
        card(g,{178,224,382,168},Colour(0xff0e281e).withAlpha(.96f),16);
        g.setColour(brass);g.drawRoundedRectangle(180,226,378,164,15,1.4f);
        word(g,"SIX BALLS  /  TABLE CLEARED",{193,240,352,23},13,gold,Justification::centred,true);
        displayTitle(g,"Final score",{209,272,191,36},27.f);
        word(g,String(tally.score),{394,268,138,44},34,light,Justification::centredRight,true);
        word(g,String(tally.shots)+String::fromUTF8(" SHOTS   /   BEST COMBO ×")+String(tally.bestStreak),
            {195,328,348,24},12,mint,Justification::centred,true);
        word(g,"NEW RACK TO PLAY AGAIN",{193,361,352,18},10,dim,Justification::centred,true);
    }
    drawShotStatus(g,{405,563,291,41},tally.won?gold:mint,aiming?"RELEASE":status,
        aiming?std::optional<float>(float(aim.power)):std::nullopt);
    card(g,{725,98,306,367},slab);
    word(g,"02   /   SCOREBOARD",{742,106,272,25},13,gold,Justification::centredLeft,true);
    word(g,"S C O R E",{742,155,272,19},11,dim,Justification::centred,true);
    word(g,String(tally.score),{735,176,286,76},57,light,Justification::centred,true);
    g.setColour(brass.withAlpha(.40f));g.drawHorizontalLine(270,744,1012);
    auto score=[&](String label,String value,int y) {
        word(g,label,{745.f,float(y),175,33},12,dim);
        word(g,value,{904.f,float(y),105,33},15,mint,Justification::centredRight,true);
    };
    score("BALLS POTTED",String(tally.potted)+" / 6",278);
    score("COMBO",String::fromUTF8("×")+String(tally.streak),316);
    score("SHOTS",String(tally.shots),354);
    score("SESSION BEST",String(proc.clubPersonalBest()),403);
    card(g,{725,478,306,273},slab);
    word(g,"03   /   HOUSE RULES",{741,485,270,26},13,gold,Justification::centredLeft,true);
    word(g,"01   Any ball. Any pocket.",{741,533,274,24},14,light,Justification::centredLeft,true);
    word(g,"02   First pot +100. Each combo adds 50.",{741,578,274,24},12,dim);
    word(g,String::fromUTF8("03   Scratch −50 and resets the combo."),{741,620,274,24},12,dim);
    word(g,"04   No pot breaks the streak.",{741,664,274,24},12,dim);
    word(g,"GAME AUDIO DOES NOT GO TO THE TAKE TRAY",{741,718,276,17},9,gold);
    card(g,{27,625,687,126},slab);
    word(g,"04   /   SIX-BALL CHALLENGE",{43,633,405,25},13,light,Justification::centredLeft,true);
    static const auto standardRack=newClubRound().balls;
    for(int i=1;i<=clubBallCount;++i) {
        const auto start=std::find_if(clubView.balls.begin(),clubView.balls.end(),[&](const auto& ball){return ball.label==i;});
        const Point<float> q{69.f+43.f*(i-1),699.f};
        bool present=start!=clubView.balls.end();
        if(sc&&moving) {
            const auto found=std::find_if(sc->bodies.begin(),sc->bodies.end(),[&](const auto& ball){return ball.label==i;});
            present=found!=sc->bodies.end() && sc->gone[size_t(found-sc->bodies.begin())]>time;
        }
        if(present) {ballArt(g,q,13.f,ink[size_t(standardRack[size_t(i)].material)],-1);laneNumberBadge(g,q,13.f,i);}
        else {g.setColour(gold.withAlpha(.40f));g.drawEllipse(q.x-13,q.y-13,26,26,1);}
    }
    word(g,String::fromUTF8("BEST COMBO ×")+String(tally.bestStreak),{365,674,310,42},13,gold,Justification::centredRight,true);
}
void Editor::drawBreakSource(Graphics& g,const LaneSettings& lane) {
    const auto& wave=shownBreakWave;
    const auto area=breakWaveBounds;
    const auto in=std::clamp(lane.breakPlayback.in,0,99);
    const auto out=std::clamp(lane.breakPlayback.out,in+1,100);
    const auto selection=breakSliceBounds(in,out);
    card(g,area,Colour(0xff132019),4.f);
    if(lane.hasBreak()) {
        g.setColour(pink.withAlpha(.14f));g.fillRoundedRectangle(selection,3.f);
    }
    if(loadingBreakTakeId>0) {
        word(g,"LOADING TAKE "+String(loadingBreakTakeId).paddedLeft('0',2),
             {750,320,258,28},9,dim,Justification::centred);
    } else if(wave.seconds>0.) {
        for(size_t i=0;i<wave.peaks.size();++i) {
            const auto x=area.getX()+(float(i)+.5f)*area.getWidth()/float(wave.peaks.size());
            const auto peak=std::sqrt(std::clamp(wave.peaks[i],0.f,1.f));
            const auto h=std::max(.4f,peak*(area.getHeight()*.5f-3.f));
            g.setColour(x>=selection.getX() && x<=selection.getRight()?mint.withAlpha(.79f):dim.withAlpha(.43f));
            g.drawLine(x,area.getCentreY()-h,x,area.getCentreY()+h,1.f);
        }
        word(g,fmt(wave.seconds,2)+" s",{924,292,92,19},10,dim,Justification::centredRight);
    } else if(lane.hasBreak()) {
        word(g,"PREVIEW OR REGENERATE TO VIEW THE RACK",
             {750,320,258,28},9,dim,Justification::centred);
    }
    if(lane.hasBreak()) {
        g.setColour(pink.withAlpha(.76f));
        g.drawRoundedRectangle(selection,3.f,1.f);
        for(const auto x:{selection.getX(),selection.getRight()})
            g.fillRoundedRectangle(x-1.f,selection.getCentreY()-6.f,2.f,12.f,1.f);
    }
}
void Editor::paint(Graphics& g) {
    g.setGradientFill(ColourGradient(Colour(0xff25362b),106.f,-55.f,bg,430.f,415.f,true));
    g.fillRect(getLocalBounds());
    const Point<float> crest{48.f,49.f};
    ballArt(g,crest,22.f,Colour(0xff1f382e),-1);laneNumberBadge(g,crest,22.f,8);
    oval(g,{61.f,67.f},4.f,brass);
    displayTitle(g,"Fun Billiards",{84,16,444,46},37.f);
    word(g,"BILLIARD SEQUENCER   /   COLLISION INSTRUMENT", {86,60,435,19},11,gold,Justification::centredLeft,true);
    card(g,{481,29,321,45},Colour(0xff131e16),11.f);
    if(clubOn) word(g,"CLUB ARCADE",{811,36,175,28},12,mint,Justification::centredRight,true);
    g.setColour(brass.withAlpha(.64f));g.drawHorizontalLine(87,28,1030);
    if(clubOn){drawClub(g);return;}
    card(g,{27,98,687,516},slab);
    auto p=proc.params();
    const bool relay=p.lane.enabled && relayShowing;
    word(g,relay?"01   /   RELAY BREAK":p.lane.enabled?"01   /   STEP LANE":p.rack.enabled?"01   /   MOVING BALLS":"01   /   FIXED TARGETS",{42,103,310,25},13,light,Justification::centredLeft,true);
    const auto tableHint=p.rack.enabled&&p.play.call?"CLICK OR DRAG A POCKET":"CLICK TO AIM / PULL BACK TO SHOOT";
    if(!p.lane.enabled) word(g,tableHint,{377,103,280,25},10,dim,Justification::centredRight,true);
    if(p.lane.enabled && panel==Panel::drums && !relay) drawDrums(g,p);
    else if(p.lane.enabled && !relay) drawLane(g,p); else drawTable(g,relay);
    if(p.lane.enabled) {
        if(relay) card(g,{239,150,211,31},Colour(0xff0d251a),6.f);
        word(g,"BALLS",{247,154,34,24},9,dim,Justification::centredLeft,true);
        word(g,"DRUMS",{350,154,40,24},9,dim,Justification::centredLeft,true);
    }
    const auto lamp=status=="READY"?mint:status.startsWith("PLAYING")?mint:gold;
    drawShotStatus(g,p.lane.enabled?Rectangle<float>{432,563,264,41}:Rectangle<float>{312,563,384,41},
        lamp,pullingTable()?"RELEASE TO FIRE":status,p.lane.enabled?std::nullopt:std::optional<float>(float(p.power)),
        p.lane.enabled?presetStatus:String{});
    const bool rackOpen=!p.lane.enabled||sampleRackExpanded;
    const int rackY=rackOpen?rackOpenY:rackClosedY;
    card(g,{725,sidebarTop,306.f,float(rackY-13-sidebarTop)},slab);
    if(!p.lane.enabled) {
        g.setColour(line.withAlpha(.65f));g.drawHorizontalLine(174,741,1016);
    }
    if(panel==Panel::drums && p.lane.enabled) {
        word(g,"KIT",{742,206,89,25},11,dim,Justification::centredLeft,true);
        word(g,"KIT LEVEL",{742,239,89,26},11,dim,Justification::centredLeft,true);
        const Colour accents[]{gold,pink,mint,ink[0]};
        for(int i=0;i<drumRows;++i) {
            const auto row=drumSampleRow(i).toFloat();
            const auto colour=accents[i];
            const bool hot=dropSample==types+i;
            g.setColour(colour.withAlpha(hot?.2f:.055f));g.fillRoundedRectangle(row,6.f);
            g.setColour(colour.withAlpha(hot?.82f:.16f));g.drawRoundedRectangle(row,6.f,1.f);
            word(g,kDrumLabels[i],{748,row.getY()+1,160,13},10.5f,light,Justification::centredLeft,true);
            word(g,hot?"Release to load sample":drumCaptions[size_t(i)],{748,row.getY()+14,160,13},9.5f,dim);
        }
    } else if(panel==Panel::play) {
        String result=p.play.call&&p.rack.enabled?"CLICK OR DRAG A POCKET TO PLACE IT.":"CALL A POCKET TO USE MOVING BALLS.";
        if(active && active->take.scene.called>=0 && !proc.busy.load() && proc.playedSamples.load()==-1)
            result=String(active->take.scene.sunk?"LANDED: ":"MISSED: ")+kBagLabels[active->take.scene.called];
        word(g,result,{742,255,274,23},10,mint,Justification::centredLeft,true);
        g.setColour(line);g.drawHorizontalLine(296,742,1016);
        word(g,"TABLE TOYS",{742,305,274,20},10,dim,Justification::centredLeft,true);
        if(!p.rack.enabled) word(g,"PRISM GATE AND CAPTURE POCKET USE MOVING BALLS.",{742,367,274,22},10,dim);
    } else if(panel==Panel::fill) {
        word(g,p.fill.enabled?"GROOVE SHAPES THE LEAD-IN TO THE DOWNBEAT.":"ENABLE FILL TO BEAT TO USE GROOVE.",{742,366,274,22},10,dim);
    } else if(panel==Panel::rack) {
        if(p.rack.enabled) {
            if(selectedRackBall>0)
                word(g,"Ball "+String(selectedRackBall).paddedLeft('0',2),{742,345,95,26},12,light);
            else word(g,"CLICK A BALL TO CHOOSE ITS MATERIAL.",{742,345,274,26},10,dim);
        } else {
            const auto& target=p.targets[size_t(std::max(0,targetPicker.getSelectedId()-1))];
            word(g,"Target",{742,232,95,26},12,light);
            word(g,"Size",{742,266,95,26},12,light);
            word(g,"COLLISION",{742,302,274,18},10,dim,Justification::centredLeft,true);
            word(g,target.passThrough?"PLAYS ON ENTRY. THE CUE BALL CONTINUES.":"THE CUE BALL BOUNCES OFF THIS TARGET.",{742,356,274,20},10,dim);
            word(g,"DRAG A TARGET TO REPOSITION IT.",{742,378,274,20},10,mint);
        }
    } else if(panel==Panel::impact) {
        if(!p.rack.enabled) word(g,"BALL-TO-BALL EFFECTS USE MOVING BALLS.",{742,445,274,14},9,dim);
    } else if(panel==Panel::laneBreak && p.lane.enabled) {
        word(g,"AUDIO SOURCE",{742,171,99,20},10,dim,Justification::centredLeft,true);
        word(g,"SEPARATE FROM MATERIAL MIX",{844,171,172,20},9,dim,Justification::centredRight);
        word(g,"START",{742,231,132,20},10,dim,Justification::centredLeft,true);
        word(g,"THROUGH",{884,231,132,20},10,dim,Justification::centredLeft,true);
        word(g,"SOURCE SLICE",{742,292,165,19},10,dim,Justification::centredLeft,true);
        drawBreakSource(g,p.lane);
        word(g,"IN",{742,355,132,19},9,dim,Justification::centredLeft,true);
        word(g,"OUT",{884,355,132,19},9,dim,Justification::centredLeft,true);
        word(g,"SPEED",{742,406,132,20},9,dim,Justification::centredLeft,true);
    }
    card(g,{725,float(rackY),306.f,float(sidebarBottom-rackY)},slab);
    if(rackOpen) {
        if(!p.lane.enabled) word(g,"03   /   SAMPLE RACK",{741,485,145,26},13,light,Justification::centredLeft,true);
        for(int i=0;i<types;++i) {
            const int y=527+i*41;
            const auto colour=ink[size_t(i)];
            const auto row=sampleRackRow(i).toFloat();
            g.setColour(colour.withAlpha(dropSample==i?.20f:.055f));g.fillRoundedRectangle(row,7);
            g.setColour(colour.withAlpha(dropSample==i?.82f:.16f));g.drawRoundedRectangle(row,7,1);
            g.setColour(colour);g.fillRoundedRectangle(740.f,float(y)-4,2.4f,24,1.2f);
            word(g,names[size_t(i)],{751.f,float(y)-3,96,15},12,light,Justification::centredLeft,true);
            word(g,dropSample==i?"Drop to load":captions[size_t(i)],{751.f,float(y)+11,96,16},10,dim);
            const auto slot=materialSlots[size_t(i)];
            word(g,slot<0?String("AUTO"):String(slot+1).paddedLeft('0',2)+"/10",
                 {873.f,float(y)-3,38,24},9,dim,Justification::centred,true);
        }
        if(p.palette==3) word(g,"ELECTRONIC LAYER",{741,727,147,16},10,dim);
        else word(g,"10 SLOTS PER MATERIAL  /  DROP FILE ON A ROW",{741,728,277,15},10,dim);
    }
    card(g,{27,625,687,126},slab);
    word(g,"04   /   TAKE TRAY",{42,630,210,25},13,light,Justification::centredLeft,true);
    word(g,"24-BIT WAV  /  THIS SESSION",{407,630,213,25},10,dim,Justification::centredRight,true);
    if(captures.empty()) {
        g.setColour(line);g.drawRoundedRectangle(42,662,645,73,8,1);
        word(g,"Your recordings land here",{56,672,405,27},15,light,Justification::centredLeft,true);
        word(g,p.lane.enabled?"Use Save Take, then preview or drag the WAV out.":"Fire once, then preview or drag the WAV out.",{56,701,601,21},11,dim);
        return;
    }
    for(int i=0;i<3;++i) {
        auto* item=row(i);if(!item) break;
        float y=659.f+29.f*i;
        auto& c=*item;
        const Rectangle<float> rowBounds(40.f,y+1.f,649.f,27.f);
        const bool current=previews[size_t(i)].getToggleState() ||
            (c.sourceClip>0 && playingClip && lastUiCursor>=0 && playingClip->id==c.sourceClip);
        g.setColour(current?Colour(0xff2a4534):Colour(0xff152019));g.fillRoundedRectangle(rowBounds,5.f);
        if(takeArrival>=0. && page==0 && i==0) {
            const auto t=float(jlimit(0.,1.,(Time::getMillisecondCounterHiRes()-takeArrival)/430.));
            const float lightUp=1.f-t;
            const float stripeX=43.f+std::pow(t,.51f)*643.f;
            g.setGradientFill(ColourGradient(gold.withAlpha(.16f*lightUp),stripeX,y+13.f,
                              gold.withAlpha(0.f),stripeX-108.f,y+13.f,true));
            g.fillRoundedRectangle(41,y+1,646,26,5);
            g.setColour(gold.withAlpha(.76f*lightUp));g.drawRoundedRectangle(41,y+1,646,26,5,1.f);
        }
        g.setColour(line);g.drawHorizontalLine(roundToInt(y),43,682);
        word(g,"TAKE "+String(c.id).paddedLeft('0',2),{44,y+1,90,24},11,mint,Justification::centredLeft,true);
        const bool trim=proc.get("exportstart")>.5;
        const auto seconds=trim?c.seconds-c.gridPadSeconds-c.trimSeconds:c.seconds;
        const auto caption=trim && c.trimSeconds>0.?fmt(seconds,2)+"s / −"+String(roundToInt(c.trimSeconds*1000.))+"ms":
                                                     fmt(seconds,2)+"s / "+String(c.hits)+" hits";
        word(g,caption,{399,y+1,128,24},11,dim,Justification::centredRight);
        const auto waveform=Rectangle<float>(132.f,rowBounds.getY()+3.f,262.f,rowBounds.getHeight()-6.f);
        Graphics::ScopedSaveState keep(g);
        g.reduceClipRegion(waveform.toNearestInt());
        g.setColour(mint.withAlpha(.68f));
        const auto centre=waveform.getCentreY(), peakHeight=waveform.getHeight()*.5f-.5f;
        const auto waveScale=!trim && c.gridPadSeconds>0. && c.seconds>0.?
            float((c.seconds-c.gridPadSeconds)/c.seconds):1.f;
        for(size_t k=0;k<c.wave.size();++k) {
            const auto peak=std::clamp(c.wave[k],0.f,1.f);
            const auto h=std::max(.55f,std::sqrt(peak)*peakHeight), x=133.f+float(k)*1.81f*waveScale;
            g.drawLine(x,centre-h,x,centre+h,1.f);
        }
    }
}
}
