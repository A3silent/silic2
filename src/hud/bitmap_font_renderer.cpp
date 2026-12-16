#include "hud/bitmap_font_renderer.h"
#include "ascension_hud.h"
#include "game/ascension.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace silic2 {

void HudBatch::triangle(glm::vec2 a, glm::vec2 b, glm::vec2 c, const glm::vec4& color) {
    vertices.insert(vertices.end(), {{a,color},{b,color},{c,color}});
}
void HudBatch::rect(float x,float y,float w,float h,const glm::vec4& color) {
    if (w <= 0 || h <= 0 || color.a <= 0) return;
    triangle({x,y},{x+w,y},{x+w,y+h},color);
    triangle({x,y},{x+w,y+h},{x,y+h},color);
}
void HudBatch::line(glm::vec2 a,glm::vec2 b,float width,const glm::vec4& color) {
    const glm::vec2 delta=b-a;
    const float length=glm::length(delta);
    if (length <= 0 || width <= 0) return;
    const glm::vec2 n=glm::vec2(-delta.y,delta.x)*(width*0.5f/length);
    triangle(a+n,a-n,b-n,color); triangle(a+n,b-n,b+n,color);
}

std::array<uint8_t,7> BitmapFontRenderer::glyph(char character) {
    // Hand-authored row masks: bit 4 is the leftmost pixel. No font assets.
    switch (std::toupper(static_cast<unsigned char>(character))) {
    case 'A': return {14,17,17,31,17,17,17};
    case 'B': return {30,17,17,30,17,17,30};
    case 'C': return {14,17,16,16,16,17,14};
    case 'D': return {30,17,17,17,17,17,30};
    case 'E': return {31,16,16,30,16,16,31};
    case 'F': return {31,16,16,30,16,16,16};
    case 'G': return {14,17,16,23,17,17,15};
    case 'H': return {17,17,17,31,17,17,17};
    case 'I': return {31,4,4,4,4,4,31};
    case 'J': return {7,2,2,2,18,18,12};
    case 'K': return {17,18,20,24,20,18,17};
    case 'L': return {16,16,16,16,16,16,31};
    case 'M': return {17,27,21,21,17,17,17};
    case 'N': return {17,25,25,21,19,19,17};
    case 'O': return {14,17,17,17,17,17,14};
    case 'P': return {30,17,17,30,16,16,16};
    case 'Q': return {14,17,17,17,21,18,13};
    case 'R': return {30,17,17,30,20,18,17};
    case 'S': return {15,16,16,14,1,1,30};
    case 'T': return {31,4,4,4,4,4,4};
    case 'U': return {17,17,17,17,17,17,14};
    case 'V': return {17,17,17,17,17,10,4};
    case 'W': return {17,17,17,21,21,27,17};
    case 'X': return {17,17,10,4,10,17,17};
    case 'Y': return {17,17,10,4,4,4,4};
    case 'Z': return {31,1,2,4,8,16,31};
    case '0': return {14,17,19,21,25,17,14};
    case '1': return {4,12,4,4,4,4,14};
    case '2': return {14,17,1,2,4,8,31};
    case '3': return {30,1,1,14,1,1,30};
    case '4': return {2,6,10,18,31,2,2};
    case '5': return {31,16,16,30,1,1,30};
    case '6': return {14,16,16,30,17,17,14};
    case '7': return {31,1,2,4,8,8,8};
    case '8': return {14,17,17,14,17,17,14};
    case '9': return {14,17,17,15,1,1,14};
    case ':': return {0,4,4,0,4,4,0};
    case '.': return {0,0,0,0,0,6,6};
    case ',': return {0,0,0,0,6,4,8};
    case '-': return {0,0,0,31,0,0,0};
    case '_': return {0,0,0,0,0,0,31};
    case '/': return {1,2,2,4,8,8,16};
    case '%': return {25,26,2,4,8,11,19};
    case '+': return {0,4,4,31,4,4,0};
    case '[': return {14,8,8,8,8,8,14};
    case ']': return {14,2,2,2,2,2,14};
    case '!': return {4,4,4,4,4,0,4};
    case ' ': return {0,0,0,0,0,0,0};
    default: return {14,17,1,2,4,0,4};
    }
}
float BitmapFontRenderer::width(std::string_view text,float pixelSize) {
    size_t longest=0,current=0;
    for (char c:text) { if(c=='\n') { longest=std::max(longest,current);current=0; } else ++current; }
    longest=std::max(longest,current);
    return longest ? (static_cast<float>(longest)*6-1)*pixelSize : 0;
}
void BitmapFontRenderer::append(HudBatch& batch,std::string_view text,float x,float y,float p,const glm::vec4& color) {
    float start=x;
    for(char c:text) {
        if(c=='\n') { x=start;y+=9*p;continue; }
        auto rows=glyph(c);
        for(int row=0;row<7;++row) {
            // Merge adjacent set pixels into spans to reduce vertex traffic.
            for(int col=0;col<5;) {
                if(!(rows[row] & (1<<(4-col)))) { ++col;continue; }
                int first=col++;
                while(col<5 && (rows[row] & (1<<(4-col)))) ++col;
                batch.rect(x+first*p,y+row*p,(col-first)*p,p,color);
            }
        }
        x+=6*p;
    }
}

namespace {
// Quiet instrument palette. Warm high-intensity color remains reserved for
// actual danger; hit/kill feedback stays cold and distinct from attack warnings.
const glm::vec4 ink(0.038f,0.045f,0.043f,0.94f);
const glm::vec4 bone(0.91f,0.89f,0.82f,1.0f);
const glm::vec4 muted(0.65f,0.66f,0.61f,1.0f);
const glm::vec4 amber(0.76f,0.65f,0.46f,1.0f);
const glm::vec4 feedback(0.88f,0.95f,1.0f,1.0f);
const glm::vec4 warm(1.0f,0.48f,0.28f,1.0f);
float ratio(float hp,float maxHp) { return maxHp>0 ? std::clamp(hp/maxHp,0.0f,1.0f):0; }
std::string integer(float number) { return std::to_string(static_cast<int>(std::ceil(std::max(number,0.0f)))); }
std::string fisheyeReadout(const HudViewModel& m, bool includeKeys = false) {
    std::ostringstream line;
    if (includeKeys) line << "V  ";
    line << "FISHEYE " << (m.fisheyeEnabled ? "ON" : "OFF") << "    ";
    if (includeKeys) line << "[ ]  ";
    line << "HIP STRENGTH " << std::fixed << std::setprecision(2) << m.fisheyeHipStrength;
    return line.str();
}
float fade(float age,float lifetime) { return age>=0 && age<lifetime ? 1-age/lifetime:0; }
void text(HudBatch& b,std::string_view value,float x,float y,float p,const glm::vec4& color=bone) {
    BitmapFontRenderer::append(b,value,std::round(x),std::round(y),p,color);
}
void centered(HudBatch& b,std::string_view value,float x,float y,float p,const glm::vec4& color=bone) {
    text(b,value,x-BitmapFontRenderer::width(value,p)*0.5f,y,p,color);
}
void panel(HudBatch& b,float x,float y,float w,float h) {
    b.rect(x,y,w,h,ink); b.rect(x,y,2,h,amber);
}

const glm::vec4 ice(.47f,.81f,1.f,1.f);
const glm::vec4 midnight(.023f,.046f,.079f,.94f);

void crystalPanel(HudBatch& b,float x,float y,float w,float h) {
    b.rect(x,y,w,h,midnight);
    b.rect(x,y,2,h,ice);
}

void minimap(HudBatch& b,const HudViewModel& m,float x,float y,float size,float p) {
    if(m.endlessSurvival) crystalPanel(b,x,y,size,size+25);
    else panel(b,x,y,size,size+25);
    const float inner=size-16;
    const glm::vec2 lo=m.mapMinXZ, span=glm::max(m.mapMaxXZ-lo,glm::vec2(1));
    auto point=[&](glm::vec2 world) { return glm::vec2(x+8,y+8)+glm::clamp((world-lo)/span,glm::vec2(0),glm::vec2(1))*inner; };
    auto inside=[&](glm::vec2 world) { return world.x>=lo.x && world.y>=lo.y && world.x<=lo.x+span.x && world.y<=lo.y+span.y; };
    b.rect(x+8,y+8,inner,inner,{0.065f,0.075f,0.073f,1});
    for(const auto& terrain:m.terrain) {
        const glm::vec2 a=point(terrain.minXZ),z=point(terrain.maxXZ);
        b.rect(a.x,a.y,z.x-a.x,z.y-a.y,{0.32f,0.35f,0.33f,1});
    }
    for(const auto& r:m.rifts) {
        if(!inside(r.worldXZ)) continue;
        const glm::vec2 q=point(r.worldXZ);
        const glm::vec4 color=r.warning ? warm:amber;
        const float radius=r.warning ? 5.0f:3.0f;
        b.line(q+glm::vec2(0,-radius),q+glm::vec2(radius,0),1.5f,color);
        b.line(q+glm::vec2(radius,0),q+glm::vec2(0,radius),1.5f,color);
        b.line(q+glm::vec2(0,radius),q+glm::vec2(-radius,0),1.5f,color);
        b.line(q+glm::vec2(-radius,0),q+glm::vec2(0,-radius),1.5f,color);
    }
    for(const auto& e:m.enemies) {
        if(!hudEnemyVisible(e) || !inside(e.worldXZ)) continue;
        const glm::vec2 q=point(e.worldXZ);
        b.rect(q.x-2.5f,q.y-2.5f,5,5,warm);
        if(e.sentry) b.rect(q.x-1,q.y-1,2,2,ink);
    }
    const glm::vec2 q=point(m.playerXZ);
    glm::vec2 f=m.playerForwardXZ;
    f=glm::length(f)>0.001f ? glm::normalize(f):glm::vec2(0,-1);
    const glm::vec2 right(-f.y,f.x);
    if(m.endlessSurvival) b.triangle(q+f*8.0f,q-f*5.0f-right*6.0f,q-f*5.0f+right*6.0f,midnight);
    b.triangle(q+f*6.0f,q-f*4.0f-right*4.0f,q-f*4.0f+right*4.0f,bone);
    text(b,"N",x+size-16,y+10,p,muted);
    text(b,"VISIBLE CONTACTS",x+8,y+size+6,m.endlessSurvival?1.5f:1.f,muted);
}

namespace crystal {
bool ascending(const HudViewModel& m) {
    return m.endlessSurvival && m.ascensionMode && m.ascension && m.ascension->rules;
}
bool burn(const HudViewModel& m) {
    return ascending(m) && m.lastDamageSource=="self_damage" && m.ascension->level(Augment::Redline);
}
std::string hipStrength(const HudViewModel& m) {
    std::ostringstream line;
    line << std::fixed << std::setprecision(2) << m.fisheyeHipStrength;
    return line.str();
}
std::string lensLabel(const HudViewModel& m) {
    return m.fisheyeEnabled ? "FISHEYE ON" : "FISHEYE OFF";
}
// A soft falloff puts type over blue-black while leaving the actual arena visible.
// Use the existing interpolated vertex colors, including for the fading footer.
void shade(HudBatch& b,float x,float y,float w,float h,float from,float to,bool vertical=false) {
    const glm::vec4 a(.007f,.019f,.045f,from), z(.007f,.019f,.045f,to);
    HudVertex tl{{x,y},a},tr{{x+w,y},vertical?a:z};
    HudVertex bl{{x,y+h},vertical?z:a},br{{x+w,y+h},z};
    b.vertices.insert(b.vertices.end(),{tl,tr,br,tl,br,bl});
}

// Serif cuts, split stems and the ice-blue numeral are specific to the SILIC2 mark.
// Each strip is read at its letter's width (up to ten bits).
void wordmark(HudBatch& b,float x,float y,float p) {
    struct Letter { int width; uint16_t rows[14]; };
    static constexpr Letter s{10,{
        0b0011111111,0b0111111111,0b1110000111,0b1110000001,
        0b1110000000,0b0111100000,0b0011111100,0b0001111110,
        0b0000001111,0b0000000111,0b1000000111,0b1110000111,
        0b1111111110,0b1111111100}};
    static constexpr Letter i{6,{
        0b111111,0b011110,0b011110,0b011110,0b011110,0b011110,0b011100,
        0b001110,0b011110,0b011110,0b011110,0b011110,0b011110,0b111111}};
    static constexpr Letter l{9,{
        0b111110000,0b011100000,0b011100000,0b011100000,0b011100000,0b011100000,0b011100000,
        0b011100000,0b011100000,0b011100000,0b011100001,0b011100011,0b011111111,0b111111111}};
    static constexpr Letter c{10,{
        0b0011111111,0b0111111111,0b1110000111,0b1110000001,0b1110000000,
        0b1110000000,0b1110000000,0b1110000000,0b1110000000,
        0b1110000000,0b1110000001,0b1110000111,0b0111111111,0b0011111111}};
    static constexpr Letter two{10,{
        0b1111111100,0b1111111110,0b1100000111,0b1000000111,0b0000000111,
        0b0000001110,0b0000011100,0b0000111000,0b0001110000,
        0b0011100000,0b0111000001,0b1110000011,0b1111111111,0b1111111111}};
    const Letter* letters[]={&s,&i,&l,&i,&c,&two};
    for(auto letter:letters) {
        for(int row=0;row<14;++row) {
            const float level=row/13.f;
            const auto color=letter==&two
                ? glm::mix(glm::vec4(.72f,.94f,1,1),glm::vec4(.22f,.62f,.98f,1),level)
                : glm::mix(glm::vec4(1,.97f,.89f,1),glm::vec4(.72f,.78f,.82f,1),level);
            const auto pixels=letter->rows[row];
            auto filled=[&](int col) { return pixels & (1 << (letter->width-1-col)); };
            for(int col=0;col<letter->width;) {
                if(!filled(col)) { ++col; continue; }
                const int first=col++;
                while(col<letter->width && filled(col)) ++col;
                b.rect(x+first*p,y+row*p,(col-first)*p,p,color);
            }
        }
        x+=(letter->width+2)*p;
    }
}

// Only the eyelids and glint move. READY has its own clock, independent of the run.
void eyeRule(HudBatch& b,float x,float y,float width,float p,float seconds) {
    const float cx=std::round(x+width/2);
    const auto glint=glm::mix(ice,feedback,.5f+.5f*std::sin(seconds*1.6f));
    const float t=std::fmod(seconds,5.7f);
    const int lid=static_cast<int>(std::round(4*glm::clamp((t-5.25f)*4.5f,0.f,1.f)));
    const int closure=lid>0 ? std::min(lid,static_cast<int>(std::round((5.7f-t)*18.f))) : 0;
    for(int side:{-1,1}) {
        for(int j=0;j<5;++j) {
            const float offset=std::max(0,4-j-closure);
            const float start=side<0 ? cx-(2*j+2)*p : cx+2*j*p;
            b.rect(start,y-offset*p,2*p,p,ice);
            b.rect(start,y+offset*p,2*p,p,ice);
        }
        const float end=cx+side*11*p;
        b.rect(side<0?x:end,y,width/2-11*p,1,{.35f,.69f,.94f,.65f});
        b.rect(side<0?x:x+width-p*2,y-p*.5f,2*p,p,ice);
    }
    const float radius=std::max(0,2-closure)*p;
    b.rect(cx-p,y-radius,2*p,2*radius+p,glint);
}

float key(HudBatch& b,std::string_view label,float x,float y,float p,bool primary=false) {
    const float width=BitmapFontRenderer::width(label,p)+10*p;
    b.rect(x,y,width,14*p,primary?ice:glm::vec4(.11f,.20f,.28f,1));
    b.rect(x,y+14*p,width,p,primary?glm::vec4(.22f,.55f,.88f,1):glm::vec4(.23f,.36f,.48f,1));
    text(b,label,x+5*p,y+3*p,p,primary?ink:bone);
    return width;
}

// At 800x600 the extra row keeps control labels at a whole two pixels per dot.
void controlGuide(HudBatch& b,const HudViewModel& m,float x,float y,float width,float height) {
    b.rect(x,y,width,1,{.36f,.66f,.90f,.50f});
    const bool paused=m.phase==HudPhase::Paused;
    if(width<1000) {
        const float p=width>=690?2:1.5f;
        const float dy=std::round(height*.275f);
        const float start=std::round(y+height*.5f-dy-3.5f*p);
        auto binding=[&](int row,float col,const char* label,const char* action) {
            const float top=start+row*dy;
            text(b,label,col,top,p,ice);
            text(b,action,col+36*p,top,p,bone);
        };
        const float right=x+width-155*p;
        const float middle=x+(right-x-48*p)*.5f;
        binding(0,x,"WASD","MOVE");
        binding(1,x,"SPACE","JUMP");
        binding(2,x,"C","ROLL");
        binding(0,middle,"SHIFT","TOGGLE SPRINT");
        binding(1,middle,"CTRL","CROUCH/SLIDE");
        binding(2,middle,"ESC",paused?"RESUME":"PAUSE GAME");
        binding(0,right,"LMB","FIRE");
        binding(1,right,"RMB","HOLD TO AIM");
        text(b,"V",right,start+2*dy,p,ice);
        text(b,lensLabel(m),right+12*p,start+2*dy,p,bone);
        text(b,"[ ]",right+84*p,start+2*dy,p,ice);
        text(b,"HIP "+hipStrength(m),right+108*p,start+2*dy,p,bone);
        return;
    }
    struct Pair { const char *a,*b; std::string first,second; };
    const Pair bindings[]={
        {"WASD","SPACE","MOVE","JUMP"},
        {"SHIFT","CTRL","TOGGLE SPRINT","CROUCH/SLIDE"},
        {"C","ESC","GROUND ROLL",paused?"RESUME":"PAUSE GAME"},
        {"LMB","RMB","FIRE","HOLD TO AIM"},
        {"V","[ ]",lensLabel(m),"HIP "+hipStrength(m)}
    };
    // Reserve the full OFF label so changing the lens does not move the keys.
    float advances=0;
    for(const auto& item:bindings) {
        advances+=std::max(BitmapFontRenderer::width(item.a,1),BitmapFontRenderer::width(item.b,1))+9+
                  std::max(BitmapFontRenderer::width(item.first,1),BitmapFontRenderer::width(item.second,1));
    }
    if(m.fisheyeEnabled) advances+=6;
    const float p=2;
    const float span=width-advances*p;
    const float row=std::round(height*.34f);
    const float top=std::round(y+(height-row-7*p)*.5f);
    for(const auto& item:bindings) {
        const float keys=BitmapFontRenderer::width(item.a,p);
        const float keyWidth=std::max(keys,BitmapFontRenderer::width(item.b,p));
        const float start=x+keyWidth+9*p;
        text(b,item.a,x,top,p,ice);
        text(b,item.b,x,top+row,p,ice);
        text(b,item.first,start,top,p,bone);
        text(b,item.second,start,top+row,p,bone);
        x=start+std::max(BitmapFontRenderer::width(item.first,p),BitmapFontRenderer::width(item.second,p))+span*.25f;
    }
}

void readyMenu(HudBatch& b,const HudViewModel& m,float x,float bottom,float w) {
    const float logoPixel=std::floor(std::min(w*.45f/61,bottom*.20f/14));
    const float logoTop=std::round(bottom*.105f),logoWidth=61*logoPixel;
    wordmark(b,x,logoTop,logoPixel);
    eyeRule(b,x,logoTop+14*logoPixel+std::round(bottom*.062f),logoWidth,
            std::max(2.f,std::floor(logoPixel*.48f)),m.readySeconds);

    const float nameY=std::round(bottom*.46f);
    const float nameLimit=std::floor((w*.48f-x-124)/std::max(1.f,BitmapFontRenderer::width(m.mapName,1)));
    const float namePixel=std::clamp(nameLimit,2.f,bottom<460?3.f:bottom<570?4.f:5.f);
    text(b,m.mapName,x,nameY,namePixel);
    const float modeX=x+BitmapFontRenderer::width(m.mapName,namePixel)+22;
    const float mid=nameY+std::round(3.5f*namePixel);
    b.rect(modeX,mid-9,2,18,ice);
    text(b,"ENDLESS",modeX+18,mid-7,2,ice);
    const float copyPixel=w<760?1.5f:2.f;
    text(b,hudReadyObjective(m),x,nameY+7*namePixel+std::round(bottom*.043f),copyPixel);

    // A broken ellipse echoes the Censer's projected landing rings.
    const float cue=std::round(bottom*.70f);
    const glm::vec4 warning(.95f,.67f,.39f,1);
    for(int side:{-1,1}) {
        b.rect(x+5,cue+6+side*5,12,2,warning);
        b.rect(x+10+side*10,cue+4,2,6,warning);
        b.rect(x+10+side*7,cue+2,2,2,warning);
        b.rect(x+10+side*7,cue+10,2,2,warning);
    }
    text(b,"MOVE OUT OF ORANGE RINGS.",x+34,cue,copyPixel,warning);

    const float actions=std::round(bottom*(m.selectableMode?.788f:.825f));
    float left=x+key(b,"ENTER",x,actions,2,true)+14;
    text(b,"BEGIN",left,actions+7,2);
    left+=std::round(std::max(logoWidth,340.f)*.30f);
    left+=key(b,"ESC",left,actions,2)+12;
    text(b,"QUIT",left,actions+7,2,muted);
    if(m.selectableMode) {
        const float y=actions+std::round(bottom*.11f);
        const float p=w<780?1.5f:2;
        text(b,"TAB  ASCENSION",x,y,p,ice);
        text(b,"N  NEW SEED  "+std::to_string(m.seed),x+97*p,y,p,bone);
    }
}

struct HealthReadout {
    std::string value;
    bool low;
};

HealthReadout healthReadout(const HudViewModel& m) {
    // Round up so a living player never reads zero. Reserve the full number
    // for full HP, even on the first fractional tick of contact damage.
    float shown=std::ceil(std::max(0.f,m.hp));
    if(m.hp<m.maxHp && shown>=m.maxHp && shown>1) --shown;
    return {integer(shown),shown<=m.maxHp*.3f};
}

void pausedMenu(HudBatch& b,const HudViewModel& m,float x,float bottom) {
    const float y=std::round(bottom*.5f)-139;
    const auto hp=healthReadout(m);
    const auto heading=m.mapName+" / "+hudClock(m.combatSeconds)+" / ";
    text(b,heading,x,y,2,ice);
    text(b,"HP "+hp.value,x+BitmapFontRenderer::width(heading,2)+2,y,2,hp.low?warm:ice);
    text(b,"PAUSED",x,y+35,6);
    text(b,"USE WASD + C TO ROLL IN ANY DIRECTION.",x,y+99,2);
    text(b,"TAP SPACE AS THE ROLL ENDS TO JUMP.",x,y+122,2);
    text(b,"V  FISHEYE   [  WEAKER   ]  STRONGER",x,y+168,2,muted);
    float left=x+key(b,"ESC",x,y+223,2,true)+14;
    text(b,"RESUME",left,y+230,2);
    left+=120;
    left+=key(b,"M",left,y+223,2)+14;
    text(b,"END RUN / MENU",left,y+230,2);
}

void resultsMenu(HudBatch& b,const HudViewModel& m,float x,float w,float h) {
    const bool won=m.phase==HudPhase::Won;
    const float y=std::round(h*.5f)-203,width=std::min(488.f,w-2*x);
    text(b,m.mapName+" / ENDLESS",x,y,2,ice);
    text(b,won?"WIN":"DEAD",x,y+32,6,won?bone:warm);
    const std::string fatal=won?"NONE":hudFatalSource(m.fatalSource);
    const std::string labels[]={"SURVIVED","KILLS","ACCURACY","HP LOST","FATAL SOURCE"};
    const std::string values[]={hudClock(m.combatSeconds),std::to_string(m.kills),hudAccuracy(m.shotsHit,m.shotsFired),hudHpLoss(m.actualHpLoss),fatal.substr(0,24)};
    b.rect(x,y+99,width,1,ice);
    for(int i=0;i<5;++i) {
        text(b,labels[i],x,y+122+i*31,2,muted);
        text(b,values[i],x+width-BitmapFontRenderer::width(values[i],2),y+122+i*31,2,i==4&&!won?warm:bone);
    }
    b.rect(x,y+282,width,1,ice);
    text(b,"SAME SEED  "+std::to_string(m.seed),x,y+303,2,muted);
    const bool locked=m.resultLockRemaining>0;
    if(locked) {
        const float remaining=std::clamp(m.resultLockRemaining,0.f,1.f);
        const int tenths=static_cast<int>(std::ceil(remaining*10));
        text(b,"RETRY IN "+std::to_string(tenths/10)+"."+std::to_string(tenths%10)+" S",x,y+357,2,muted);
        b.rect(x,y+384,231,3,{.2f,.2f,.18f,1});
        b.rect(x,y+384,231*(1-remaining),3,ice);
    } else {
        const float advance=key(b,m.selectableMode?"R / LMB":"R / LEFT CLICK",x,y+350,2,true);
        text(b,"RETRY",x+advance+14,y+357,2);
        if(m.selectableMode) {
            const float n=key(b,"N",x+214,y+350,2);
            text(b,"NEW SEED",x+214+n+14,y+357,2);
        }
    }
    const float advance=key(b,"M",x+width-96,y+350,2);
    text(b,"MENU",x+width-96+advance+14,y+357,2);
}

void menu(HudBatch& b,const HudViewModel& m,float w,float h) {
    const float margin=std::round(std::min(.056f*w,.12f*h));
    const float footer=std::round(glm::clamp(h*.16f,82.f,122.f));
    const float usable=h-(m.audioStatus==HudAudioStatus::Available?0.f:28.f);
    const bool ready=m.phase==HudPhase::Ready;
    const float dark=ready?std::min(w*.35f,margin+310.f):std::min(w*.80f,margin+460.f);
    if(!ready) b.rect(0,0,w,h,{.005f,.01f,.01f,.52f});
    shade(b,0,0,dark,h,.97f,.77f);
    shade(b,dark,0,ready?w*.5f-dark:std::min(w-dark,.19f*w),h,.77f,0);
    if(ready||m.phase==HudPhase::Paused) {
        const float bottom=usable-footer;
        shade(b,0,bottom-48,w,h-bottom+48,0,.99f,true);
        b.rect(0,bottom,w,h-bottom,{.01f,.026f,.05f,.82f});
        controlGuide(b,m,margin,bottom,w-2*margin,footer);
        if(ready) readyMenu(b,m,margin,bottom,w);
        else pausedMenu(b,m,margin,bottom);
    } else {
        resultsMenu(b,m,margin,w,usable);
    }
}

void objective(HudBatch& b,const HudViewModel& m,float cx,float y) {
    if(ascending(m) && ascension_hud::riftWarning(b,m,cx)) return;
    const auto phase=hudPhaseLabel(m),goal=hudObjectiveLabel(m);
    const float width=2*(cx-185);
    const float p=BitmapFontRenderer::width(goal,2)+24<=width?2.f:1.5f;
    const float strip=std::max(BitmapFontRenderer::width(goal,p),BitmapFontRenderer::width(phase,2))+24;
    b.rect(cx-strip*.5f,y,strip,53,{midnight.r,midnight.g,midnight.b,.88f});
    centered(b,phase,cx,y+8,2,ice);
    centered(b,goal,cx,y+31,p,bone);
}

void vitals(HudBatch& b,const HudViewModel& m,float x,float bottom) {
    const float y=bottom-82;
    crystalPanel(b,x,y,218,82);
    const auto hp=healthReadout(m);
    const auto health=hp.low?warm:bone;
    text(b,"HP",x+12,y+11,2,muted);
    text(b,hp.value+" / "+integer(m.maxHp),x+55,y+11,2,health);
    constexpr float width=194;
    float fill=width*ratio(m.hp,m.maxHp);
    if(m.hp>0 && m.hp<m.maxHp) fill=std::clamp(fill,1.f,width-1);
    b.rect(x+12,y+33,width,10,{.19f,.21f,.20f,1});
    b.rect(x+12,y+33,fill,10,health);
    text(b,m.rolling?"ROLLING":"C  ROLL",x+12,y+57,1.5f,m.rolling?bone:muted);
    const float charge=1-ratio(m.rollCooldownRemaining,m.rollCooldownDuration);
    b.rect(x+92,y+60,114,5,{.19f,.21f,.20f,1});
    b.rect(x+92,y+60,114*charge,5,charge<1?muted:ice);
    float next=y-34;
    if(fade(m.damageAge,1.05f)>0 && m.lastDamageSource!="unknown") {
        const auto source=burn(m)?"REDLINE BURN":hudFatalSource(m.lastDamageSource);
        crystalPanel(b,x,next,BitmapFontRenderer::width(source,2)+24,29);
        text(b,source,x+12,next+8,2,warm);
        next-=34;
    }
    if(m.showFisheyeFeedback) {
        const auto readout=fisheyeReadout(m);
        crystalPanel(b,x,next,BitmapFontRenderer::width(readout,2)+24,29);
        text(b,readout,x+12,next+8,2);
    }
}

void instruments(HudBatch& b,const HudViewModel& m,float w,float h,float margin) {
    crystalPanel(b,margin,margin,158,63);
    text(b,"SURVIVAL TIME",margin+12,margin+9,1.5f,muted);
    text(b,hudClock(m.combatSeconds),margin+12,margin+30,3);
    objective(b,m,w*.5f,margin);
    if(!ascending(m) || !m.ascension->eclipse) minimap(b,m,w-margin-156,margin,156,1);
    vitals(b,m,margin,h-margin);
    if(ascending(m)) {
        ascension_hud::combat(b,m,w,h,margin);
        return;
    }
    b.rect(w-margin-106,h-margin-23,106,23,midnight);
    text(b,"ESC  PAUSE",w-margin-97,h-margin-17,1.5f,muted);
}
} // namespace crystal

void classicInstruments(HudBatch& b,const HudViewModel& m,float w,float h,float margin) {
    const float cx=w*.5f,p=2.f;
    panel(b,margin,margin,178,63);
    text(b,m.exploration?"JOURNEY":"COMBAT",margin+12,margin+10,1,muted);
    text(b,hudClock(m.combatSeconds),margin+12,margin+29,3);
    const std::string phase=hudPhaseLabel(m);
    centered(b,phase,cx,margin+6,p,amber);
    centered(b,hudObjectiveLabel(m),cx,margin+29,1,muted);
    if(m.exploration && m.observationAvailable) {
        centered(b,"OBSERVATION " + std::to_string(int(m.observationProgress*100)) + "%",cx,margin+46,1,amber);
        b.rect(cx-60,margin+59,120,4,ink); b.rect(cx-60,margin+59,120*m.observationProgress,4,bone);
    }
    minimap(b,m,w-margin-156,margin,156,1);
    panel(b,margin,h-margin-67,218,67);
    text(b,"HP",margin+12,h-margin-55,p,muted);
    text(b,integer(m.hp)+" / "+integer(m.maxHp),margin+55,h-margin-55,p);
    b.rect(margin+12,h-margin-25,194,10,{0.19f,0.21f,0.20f,1});
    b.rect(margin+12,h-margin-25,194*ratio(m.hp,m.maxHp),10,m.hp<=m.maxHp*0.3f?warm:bone);
    if (m.phase == HudPhase::Playing && m.showFisheyeFeedback) {
        const std::string readout = fisheyeReadout(m);
        const float top = h - margin - 103;
        panel(b, margin, top, BitmapFontRenderer::width(readout,p)+24, 29);
        text(b, readout, margin+12, top+8, p);
    }
    text(b,"ESC  PAUSE",w-margin-118,h-margin-14,1,muted);
}

void classicMenu(HudBatch& b,const HudViewModel& m,float w,float h,bool live) {
    const float cx=w*.5f,p=2.f;
    b.rect(0,0,w,h,{0.018f,0.023f,0.022f,live?0.72f:0.62f});
    const bool result=m.phase==HudPhase::Won || m.phase==HudPhase::Dead;
    const float pw=std::min(560.0f,w-48),ph=result?390.0f:m.phase==HudPhase::Ready?352.0f:272.0f;
    const float x=cx-pw*0.5f,y=(h-ph)*0.5f;
    panel(b,x,y,pw,ph);
    text(b,(m.arenaSurvival||m.exploration)?"SILIC2 / "+m.mapName:"SILIC2 / MAP",x+26,y+22,1,amber);
    const std::string title=m.phase==HudPhase::Ready?"READY":m.phase==HudPhase::Paused?"PAUSED":m.phase==HudPhase::Won?(m.exploration?"ALIGNED":"WIN"):"DEAD";
    text(b,title,x+26,y+48,5,m.phase==HudPhase::Dead?warm:bone);
    b.rect(x+26,y+102,pw-52,1,{0.29f,0.30f,0.27f,1});
    if(m.phase==HudPhase::Ready) {
        text(b,hudReadyObjective(m),x+26,y+123,p);
        text(b,"WASD     MOVE       C    DODGE ROLL",x+26,y+161,p,muted);
        text(b,"LMB FIRE / HOLD RMB AIM",x+26,y+186,p,muted);
        text(b,"SHIFT    TOGGLE SPRINT",x+26,y+211,p,muted);
        text(b,"CTRL     CROUCH / SLIDE",x+26,y+236,p,muted);
        text(b,"SPACE    JUMP       ESC  PAUSE",x+26,y+261,p,muted);
        text(b,fisheyeReadout(m,true),x+26,y+286,p,muted);
        text(b,"ENTER  BEGIN",x+26,y+309,p,amber);
    } else if(m.phase==HudPhase::Paused) {
        text(b,"COMBAT AND SOUND ARE FROZEN",x+26,y+124,p,muted);
        text(b,fisheyeReadout(m),x+26,y+160,p);
        text(b,"V  TOGGLE    [  DECREASE    ]  INCREASE",x+26,y+186,p,muted);
        text(b,"ESC  RESUME",x+26,y+232,p,amber);
    } else {
        const std::string labels[]={"TIME","KILLS","ACCURACY","HP LOST","FATAL SOURCE"};
        std::string fatal=m.phase==HudPhase::Won?"NONE":hudFatalSource(m.fatalSource);
        if(fatal.size()>20) fatal=fatal.substr(0,19)+".";
        const std::string values[]={hudClock(m.combatSeconds),std::to_string(m.kills),hudAccuracy(m.shotsHit,m.shotsFired),hudHpLoss(m.actualHpLoss),fatal};
        for(int i=0;i<5;++i) {
            text(b,labels[i],x+26,y+125+i*34,p,muted);
            text(b,values[i],x+pw-26-BitmapFontRenderer::width(values[i],p),y+125+i*34,p);
        }
        text(b,m.resultLockRemaining>0 ? "RESTART LOCKED - 1 SECOND":"R / LEFT CLICK  RESTART",x+26,y+327,p,m.resultLockRemaining>0?muted:amber);
        text(b,"SAME SEED  "+std::to_string(m.seed),x+26,y+360,1,muted);
    }
}
} // namespace

void ascension_hud::logo(HudBatch& b,float x,float y,float p,float ruleY,float seconds) {
    crystal::wordmark(b,x,y,p);
    crystal::eyeRule(b,x,ruleY,61*p,std::max(2.f,std::floor(p*.48f)),seconds);
}
void ascension_hud::bindings(HudBatch& b,const HudViewModel& m,float x,float y,float w,float h) {
    crystal::controlGuide(b,m,x,y,w,h);
}
void ascension_hud::pausedHealth(HudBatch& b,const HudViewModel& m,float x,float y) {
    const auto hp=crystal::healthReadout(m);
    text(b,"HP "+hp.value,x,y,2,hp.low?warm:ice);
}

void buildHudGeometry(HudBatch& b,const HudViewModel& m,int logicalWidth,int logicalHeight) {
    b.vertices.clear();
    if(logicalWidth<=0 || logicalHeight<=0) return;
    // Design at at least 640x480; scale the complete layout down only for tiny windows.
    const float scale=ascension_hud::layoutScale(logicalWidth,logicalHeight);
    const float w=logicalWidth/scale,h=logicalHeight/scale,cx=w*0.5f;
    const float margin=20;
    const bool live=m.phase==HudPhase::Playing || (!m.endlessSurvival && m.phase==HudPhase::Paused);
    if(live) {
        for(const auto& e:m.enemies) {
            if(!hudEnemyBarVisible(e)) continue;
            const float x=std::clamp(e.healthAnchor.x*w-25,2.0f,w-52),y=std::clamp(e.healthAnchor.y*h,2.0f,h-8);
            b.rect(x-1,y-1,52,7,ink);b.rect(x,y,50*ratio(e.hp,e.maxHp),5,warm);
        }
        if(m.endlessSurvival) crystal::instruments(b,m,w,h,margin);
        else classicInstruments(b,m,w,h,margin);
        const float cy=h*0.5f;
        const glm::vec4 cross=fade(m.killAge,0.35f)>0 ? feedback:bone;
        if(m.crosshairOpacity>0) for(int s:{-1,1}) {
            const float alpha=glm::clamp(m.crosshairOpacity,0.f,1.f);
            const glm::vec4 outline(ink.r,ink.g,ink.b,ink.a*alpha),reticle(cross.r,cross.g,cross.b,cross.a*alpha);
            b.rect(cx+s*8-1,cy-1,2,2,outline);
            b.rect(cx-1,cy+s*8-1,2,2,outline);
            b.line({cx+s*5,cy},{cx+s*10,cy},3,outline);
            b.line({cx,cy+s*5},{cx,cy+s*10},3,outline);
            b.line({cx+s*5,cy},{cx+s*10,cy},1,reticle);
            b.line({cx,cy+s*5},{cx,cy+s*10},1,reticle);
        }
        const float hit=std::max(fade(m.hitAge,0.16f),fade(m.killAge,0.32f));
        if(hit>0) {
            for(int sx:{-1,1}) for(int sy:{-1,1}) {
                const glm::vec2 a(cx+sx*13,cy+sy*13),z(cx+sx*8,cy+sy*8);
                if(m.endlessSurvival) b.line(a,z,4,{ink.r,ink.g,ink.b,hit});
                b.line(a,z,2,{cross.r,cross.g,cross.b,hit});
            }
        }
        const float kill=fade(m.killAge,.6f);
        if(kill>0 && !m.endlessSurvival) centered(b,"KILL",cx,cy+28,1,{feedback.r,feedback.g,feedback.b,kill});
        else if(kill>0) {
            const float alpha=std::min(1.f,kill*3);
            b.rect(cx-25,cy+24,50,20,{ink.r,ink.g,ink.b,ink.a*alpha});
            centered(b,"KILL",cx,cy+29,1.5f,{feedback.r,feedback.g,feedback.b,alpha});
        }
        const float hurt=fade(m.damageAge,0.8f);
        if(hurt>0 && !crystal::burn(m)) {
            const glm::vec2 d(std::sin(m.damageDirectionRadians),-std::cos(m.damageDirectionRadians));
            const glm::vec2 side(-d.y,d.x),center(cx,cy);
            const auto at=[&](float r,float s){return center+d*r+side*s;};
            if(m.endlessSurvival) b.triangle(at(73,0),at(96,13),at(96,-13),{ink.r,ink.g,ink.b,hurt});
            b.triangle(at(77,0),at(94,9),at(94,-9),{1,.34f,.2f,hurt});
            if(m.endlessSurvival) b.line(at(99,-12),at(99,12),3,{ink.r,ink.g,ink.b,hurt});
            if(m.endlessSurvival) b.line(at(99,-11),at(99,11),1,{1,.79f,.6f,hurt});
        }
    }
    if(m.phase!=HudPhase::Playing) {
        if(crystal::ascending(m)) ascension_hud::menu(b,m,w,h);
        else if(m.endlessSurvival) crystal::menu(b,m,w,h);
        else classicMenu(b,m,w,h,live);
    }
    if(m.audioStatus!=HudAudioStatus::Available) {
        const std::string label=m.audioStatus==HudAudioStatus::Muted ? "AUDIO MUTED":"AUDIO UNAVAILABLE";
        const float p=m.endlessSurvival?1.5f:1.f;
        const float tw=BitmapFontRenderer::width(label,p);
        if(m.endlessSurvival) b.rect(cx-tw*.5f-8,h-23,tw+16,21,midnight);
        else b.rect(cx-tw*.5f-8,h-18,tw+16,16,ink);
        centered(b,label,cx,h-(m.endlessSurvival?18:14),p,warm);
    }
    if(scale!=1) for(auto& v:b.vertices) v.position*=scale;
}
} // namespace silic2
