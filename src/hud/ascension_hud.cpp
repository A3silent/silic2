#include "ascension_hud.h"
#include "game/ascension.h"
#include "game/riftspine.h"
#include <cmath>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace silic2 {
namespace {
struct Box {
    float x,y,w,h;
    float right() const { return x+w; }
    float bottom() const { return y+h; }
    float mid() const { return x+w*.5f; }
    bool contains(float a,float b) const { return a>=x && a<right() && b>=y && b<bottom(); }
};

struct Choices {
    std::array<Box,3> slots{};
    bool stacked;
    float margin,footer;
};

// Rectangles are independent of animation, keyboard focus and sound availability.
Choices choices(float w,float h,bool draft) {
    const bool stacked=h>=640 && w<h*1.18f;
    // At 640 wide, leave room for a full 20-character effect at 1.5 pixels.
    const float desired=stacked?w*.92f:std::max(w*.92f,std::min(625.f,w-16));
    const float width=std::round(std::min(desired,stacked?720.f:1230.f));
    const float x=std::round((w-width)*.5f);
    const float gap=std::round(std::clamp(width*.014f,8.f,18.f));
    const float footer=h-24-std::round(std::clamp(h*.14f,72.f,100.f));
    const float action=std::round(std::clamp(h*.108f,56.f,78.f));
    const float bottom=draft?h-std::round(std::clamp(h*.155f,92.f,140.f)):footer-action;
    Choices layout{{},stacked,x,footer};
    if(stacked) {
        const float height=draft?std::floor((bottom-std::max(88.f,h*.135f)-2*gap)/3):
                                  std::round(std::min(105.f,h*.128f));
        for(int i=0;i<3;++i)
            layout.slots[i]={x,bottom-height-(2-i)*(height+gap),width,height};
    } else {
        const float height=draft?std::round(std::clamp(h*.61f,300.f,460.f)):
                                 std::round(std::clamp(h*.245f,123.f,198.f));
        const float third=std::floor((width-2*gap)/3);
        const float y=draft?std::round((h-height)*.5f-5):bottom-height;
        for(int i=0;i<3;++i)
            layout.slots[i]={x+i*(third+gap),y,third,height};
    }
    return layout;
}

std::optional<int> hit(float x,float y,int width,int height,bool draft) {
    if(width<=0 || height<=0 || !std::isfinite(x) || !std::isfinite(y)) return {};
    const float scale=ascension_hud::layoutScale(width,height);
    const auto layout=choices(width/scale,height/scale,draft);
    for(int i=0;i<3;++i)
        if(layout.slots[i].contains(x/scale,y/scale)) return i;
    return {};
}
} // namespace

std::optional<int> hudDraftHit(float x,float y,int width,int height) {
    return hit(x,y,width,height,true);
}
std::optional<int> hudLoadoutHit(float x,float y,int width,int height) {
    return hit(x,y,width,height,false);
}
} // namespace silic2

namespace silic2::ascension_hud {
namespace {
using Color=glm::vec4;
using Text=std::string_view;
using std::to_string;

const Color ink(.015f,.033f,.067f,1),bone(.94f,.93f,.86f,1),muted(.68f,.77f,.84f,1);
const Color ice(.48f,.83f,1,1),deep(.12f,.30f,.48f,1),lilac(.80f,.68f,1,1);
const Color amber(1,.76f,.45f,1),warm(1,.48f,.28f,1),slate(.10f,.18f,.27f,1);
const Color glass(.014f,.037f,.072f,.94f);
Color alpha(Color c,float a) { c.a=a;return c; }
float width(Text s,float p) { return BitmapFontRenderer::width(s,p); }
float fit(Text s,float p,float available) {
    while(p>1 && width(s,p)>available) p-=.5f;
    return p;
}
void type(HudBatch& b,Text s,float x,float y,float p,const Color& c=bone) {
    BitmapFontRenderer::append(b,s,std::round(x),std::round(y),p,c);
}
void center(HudBatch& b,Text s,float x,float y,float p,const Color& c=bone) {
    type(b,s,x-.5f*width(s,p),y,p,c);
}
void right(HudBatch& b,Text s,float x,float y,float p,const Color& c=bone) {
    type(b,s,x-width(s,p),y,p,c);
}
void wash(HudBatch& b,const Box& r,Color a,Color z,bool vertical=true) {
    HudVertex tl{{r.x,r.y},a},tr{{r.right(),r.y},vertical?a:z};
    HudVertex bl{{r.x,r.bottom()},vertical?z:a},br{{r.right(),r.bottom()},z};
    b.vertices.insert(b.vertices.end(),{tl,tr,br,tl,br,bl});
}
void rule(HudBatch& b,float x,float y,float length,Color c) {
    const float mid=std::round(y);
    b.rect(x,mid,length,1,c);
    b.rect(x,mid-1,3,3,c);
    b.rect(x+length-3,mid-1,3,3,c);
}
void diamond(HudBatch& b,float x,float y,float rx,float ry,Color edge,Color fill) {
    b.triangle({x,y-ry},{x-rx,y},{x,y+ry},edge);
    b.triangle({x,y-ry},{x+rx,y},{x,y+ry},fill);
}
void highlight(HudBatch& b,Box r,Color c,bool hovered,bool selected) {
    const auto line=selected?c:hovered?bone:alpha(c,.34f);
    const float p=selected?3:(hovered?2:1);
    b.rect(r.x,r.y,r.w,r.h,glass);
    wash(b,r,alpha(c,hovered?.20f:selected?.14f:.06f),alpha(c,0));
    b.rect(r.x,r.y,r.w,p,line);
    for(float x:{r.x,r.right()-p}) {
        b.rect(x,r.y,p,selected||hovered?r.h:10,line);
        b.rect(x,r.bottom()-10,p,10,line);
    }
    b.rect(r.x,r.bottom()-p,r.w,p,line);
}
void badge(HudBatch& b,Text s,float x,float y,float p,Color c,bool solid) {
    const float w=width(s,p)+10*p;
    b.rect(x,y,w,14*p,solid?c:slate);
    b.rect(x,y+14*p,w,p,solid?deep:alpha(c,.52f));
    type(b,s,x+5*p,y+3*p,p,solid?ink:c);
}
struct Action { Text key,label; bool enabled=true; };
void actions(HudBatch& b,std::initializer_list<Action> items,float x,float y,float w) {
    float units=0;
    for(const auto& item:items) units+=width(item.key,1)+16+width(item.label,1);
    const float p=w>=units*2+18*(items.size()-1)?2:1.5f;
    const float gap=std::min(58.f,(w-units*p)/(items.size()-1));
    x+=std::round((w-units*p-(items.size()-1)*gap)*.5f);
    y=std::round(y-7*p);
    for(const auto& item:items) {
        const float left=std::round(x);
        const bool primary=&item==items.begin() && item.enabled;
        badge(b,item.key,left,y,p,item.enabled?ice:muted,primary);
        type(b,item.label,left+width(item.key,p)+16*p,y+3*p,p,item.enabled?bone:muted);
        x+=width(item.key,p)+16*p+width(item.label,p)+gap;
    }
}
Color rarityTint(Rarity value) {
    return value==Rarity::Epic?amber:value==Rarity::Rare?lilac:ice;
}

// Three original side profiles. Each scanline is reduced to unbroken color runs.
// Bright facets move with the selected instrument. Its silhouette stays still.
void silhouette(HudBatch& b,Loadout weapon,float cx,float cy,float maxWidth,float maxHeight,
                bool selected,float seconds) {
    using Mask=std::array<Text,12>;
    static constexpr Mask needler{{
        "            xx     .",
        "           o##x   xxx     +",
        "     o######o##ooooooo###oxx",
        "  xoooxxoxxoxxxxxxoxxoxxxxxxxoooo###>",
        "xoxo++ox#+++++#x+#x+#x+#x+#x+++++++++++",
        "xxxoooxxxooooooxxxxxxxxxxxxxoooo###>",
        "  xxxxxoo######oooxxxooxxoxx",
        "     xoxoxx  xooxoox  ++",
        "     xoox  xx xoxooox",
        "    xoox       xooox",
        "    xxx         xx",
        ""
    }};
    static constexpr Mask scatter{{
        "              ooo   x",
        "       oo####o++oxxoo#oooooo",
        "    o##oxxoxxoxxoo##########oxxo##x",
        "  xoo+ox#x#x#x#xoooooooooxxooox++oxx",
        "xoox++xxoxoxoxox++##+++++++++++xx++x",
        "xxxxooxxooooxxxxoooooooooxxooox++oxx",
        "  xxxoooxo++++xx##oxxoxxoxxoxxxo##x",
        "     xooxxoo#ooxooooooxooooooxxx",
        "    xoox  xoooxxxxxxxxoooooxx",
        "    xoox   xxxx  xxx  xxxxx",
        "   xoxx",
        "   xxx"
    }};
    static constexpr Mask lance{{
        "              o#o",
        "        ooxxoo++oxx    xo         o",
        "       x++xxxxxxxxoo###xo    oo###xx",
        "     oo#oo##oo##oxxxoooxxxooooooxx",
        "oo###oooxxooo++++++##########+++++++++#####ooo",
        "xxoooxxx+++++++++++++++++++++++++++++++",
        "  xxxoo##oxxoxxoxxxooooxxxooooooox######oo",
        "     xooxx  xxoooxx    oo    oo###xx",
        "    xoox     xoxx        x        o",
        "   xoox        x",
        "   xxx",
        ""
    }};
    const auto& mask=weapon==Loadout::Needler?needler:weapon==Loadout::RailLance?lance:scatter;
    int columns=0;
    for(auto row:mask) columns=std::max(columns,int(row.size()));
    const float p=std::max(1.f,std::floor(std::min(maxWidth/columns,maxHeight/mask.size())));
    const float x=std::round(cx-columns*p*.5f),y=std::round(cy-mask.size()*p*.5f);
    const float glow=selected?.5f+.5f*std::sin(seconds*3):0;
    const Color energy=glm::mix(selected?ice:Color(.29f,.62f,.90f,1),bone,glow*.74f);
    const Color shell(.41f,.56f,.68f,1),shadow(.18f,.29f,.39f,1);
    for(unsigned i=0;i<mask.size();++i) {
        auto row=mask[i];
        for(size_t j=0;j<row.size();) {
            auto start=j;
            char k=row[j++];
            while(j<row.size() && row[j]==k) ++j;
            if(k==' ') continue;
            const auto tint=k=='x'?shadow:k=='o'?shell:k=='+'?energy:bone;
            b.rect(x+start*p,y+i*p,(j-start)*p,p,tint);
        }
    }
}

void weaponSlot(HudBatch& b,const HudViewModel& m,const Box& r,int i,bool stacked) {
    const auto& v=*m.ascension;
    const auto weapon=Loadout(i);
    const auto& def=v.rules->emitter(weapon);
    const bool selected=v.loadout==weapon,hover=m.focused && m.hoveredCard==i;
    const float icon=stacked?r.w*.29f:0;
    const bool compact=!stacked && r.w<340;
    const float pad=stacked?12:r.w<230?5:compact?7:14;
    const float left=r.x+pad,top=r.y+(stacked?9:12),x=left+icon;
    highlight(b,r,ice,hover,selected);
    if(selected && !compact) {
        const float blink=.5f+.5f*std::sin(m.readySeconds*3);
        const float p=4+2*blink;
        diamond(b,r.right()-pad-6,top+10,p,8,ice,bone);
    }
    badge(b,to_string(i+1),left,top,compact?1.5f:2,selected?ice:bone,selected);
    const float nameX=x+(stacked?0:compact?29:40);
    const auto namePixel=fit(def.name,stacked||r.w>=340?3:r.w>=237?2:1.5f,r.right()-nameX-pad-28);
    type(b,def.name,nameX,top+14-3.5f*namePixel,namePixel);
    const auto& description=def.primaryText;
    const auto cost=to_string(def.cost);
    const float xp=r.right()-x-pad;
    const float textPixel=fit(description,compact?1.5f:2,xp);
    const float indent=compact?(r.w<230?11:21):36;
    const float specialPixel=fit(def.specialText,compact?1.5f:2,xp-indent-(compact?0:29));
    const float spread=stacked?std::min(22.f,r.h*.255f):r.h>=145?25:19;
    const float fY=r.bottom()-(stacked?9:12)-7*specialPixel;
    const float lY=fY-spread;
    const float imageTop=stacked?r.y+8:top+(compact?24:32);
    const float imageBottom=stacked?r.bottom()-8:lY-3;
    const float cx=stacked?(left+36+x-14)*.5f:r.mid();
    silhouette(b,weapon,cx,(imageTop+imageBottom)*.5f,stacked?icon-52:xp,
               imageBottom-imageTop,selected,m.readySeconds);
    type(b,description,x,lY,textPixel,muted);
    type(b,"F",x,fY,specialPixel,ice);
    type(b,def.specialText,x+indent,fY,specialPixel,ice);
    const float costY=compact?top+14-3.5f*specialPixel:fY;
    diamond(b,r.right()-pad-19,costY+3.5f*specialPixel,4,7,ice,bone);
    right(b,cost,r.right()-pad,costY,specialPixel,ice);
}
void ready(HudBatch& b,const HudViewModel& m,float w,float h) {
    const auto layout=choices(w,h,false);
    const float x=layout.margin,content=w-2*x,top=layout.slots[0].y;
    const float titleP=std::max(2.f,std::floor(std::min(content*.43f/61,top*.28f/14)));
    const float logoY=std::round(top*.075f),ruleY=logoY+titleP*14+std::round(top*.068f);
    const float mapY=ruleY+std::round(top*.082f);
    wash(b,{0,0,w*.62f,h},alpha(ink,.97f),alpha(ink,0),false);
    wash(b,{0,top-88,w,88},alpha(ink,0),alpha(ink,.90f));
    b.rect(0,top,w,h-top,alpha(ink,.88f));
    logo(b,x,logoY,titleP,ruleY,m.readySeconds);
    const float mapP=top>=260?3:2;
    type(b,"CRYSTAL",x,mapY,mapP);
    const float next=x+width("CRYSTAL",mapP)+16;
    b.rect(next,mapY,2,7*mapP,deep);
    type(b,"ASCENSION",next+16,mapY,mapP,ice);
    const float p=w<770?1.5f:2;
    const float captionY=mapY+mapP*7+std::round(top*.044f);
    type(b,"SURVIVE. KILLS EARN AUGMENTS.",x,captionY,p);
    type(b,"SHARDS FUEL F. SLIDE FOR REACH.",x,captionY+p*11,p,ice);
    const float hintY=top-std::round(std::clamp(top*.11f,23.f,36.f));
    if(hintY-captionY>p*34) type(b,"DODGE THE ORANGE RINGS.",x,captionY+p*22,p,amber);
    const float hintP=content<665?1.5f:2;
    type(b,"1-3 OR CLICK TO EQUIP",x,hintY,hintP);
    right(b,"SEED "+to_string(m.seed),w-x,hintY,hintP,muted);
    for(int i=0;i<3;++i) weaponSlot(b,m,layout.slots[i],i,layout.stacked);
    const float centerY=(layout.slots.back().bottom()+layout.footer)*.5f;
    if(m.selectableMode)
        actions(b,{{"ENTER","BEGIN"},{"TAB","ENDLESS"},{"N","NEW SEED"},{"ESC","QUIT"}},x,centerY,content);
    else actions(b,{{"ENTER","BEGIN"},{"ESC","QUIT"}},x,centerY,content);
    bindings(b,m,x,layout.footer,content,h-24-layout.footer);
}

// Original 17 x 17 rune tiles. The edge, facet and core use different values
// so the shape is identifiable independently of the rarity color.
void rune(HudBatch& b,Augment id,float cx,float cy,float p,Color tone) {
    int tile[17][17]{};
    auto dot=[&](int x,int y,int c=2) { tile[y+8][x+8]=c; };
    auto stroke=[&](int x,int y,int X,int Y,int c=2) {
        const int steps=std::max(std::abs(X-x),std::abs(Y-y));
        if(!steps) { dot(x,y,c);return; }
        for(int i=0;i<=steps;++i)
            dot(x+std::lround(float(i*(X-x))/steps),y+std::lround(float(i*(Y-y))/steps),c);
    };
    auto column=[&](int x,int top,int bottom,int c=2) { stroke(x,top,x,bottom,c); };
    auto stripe=[&](int y,int left,int right,int c=2) { stroke(left,y,right,y,c); };
    for(int s:{-1,1}) {
        switch(id) {
        case Augment::Ricochet:
            stroke(s*7,s<0?-4:-7,0,4,2);
            stroke(s*6,s<0?-2:-5,0,5,1);
            stripe(7,s*3,s*7,1); stripe(6,s*2,s*8,2);
            stroke(s*4,3,s*5,2,3);
            stripe(-7,4,8,3);column(8,-7,-3,3);
            break;
        case Augment::SplitCore:
            stroke(0,1,s*7,-6,2);stroke(s*2,1,s*7,-4,1);
            column(s*7,-6,-2,3);stripe(-6,s*7,s*3,3);
            column(s,3,7,1);column(0,2,8,3);column(0,-7,-4,1);
            break;
        case Augment::HeavyChamber:
            for(int y:{-6,-1,4}) {
                stroke(0,y+3,s*7,y,1);
                stroke(0,y+2,s*7,y-1,s<0?3:2);
                stroke(0,y+1,s*7,y-2,s<0?2:1);
            }
            break;
        case Augment::Aftershock:
            for(int d:{-1,1}) {
                stroke(d*8,s,d*5,s*4,1);stroke(d*5,s,d*3,s*3,2);
                stroke(d,s*8,d*4,s*5,1);stroke(d,s*5,d*3,s*3,2);
            }
            stripe(s,-1,1,2);stripe(0,-2,2,3);column(0,-2,2,3);
            break;
        case Augment::SlideLoader:
            for(int x:{-3,2}) {
                stroke(x,s*6,x+5,0,3);stroke(x-1,s*6,x+4,0,2);stroke(x-2,s*6,x+3,0,1);
            }
            stripe(s*2,-8,-5);stripe(0,-6,-4,1);
            break;
        case Augment::AirborneCircuit:
            for(int i=0;i<3;++i) {
                int y=-5+4*i;
                stripe(y,2*s,(8-2*i)*s,i==0?3:2);
                stripe(y+1,2*s,(7-2*i)*s,1);
                stroke(2*s,y,2*s,y+2,2);
            }
            column(0,-7,8,3);column(s,-4,1,2);
            break;
        case Augment::Redline:
            stroke(s*2,7,s*6,3,2);column(s*6,-2,3,1);stroke(s*6,-3,s*4,1,2);
            stroke(s*4,1,s*2,-5,1);stroke(s*2,-5,0,-8,3);
            for(int i=0;i<4;++i) column(s*i,-3+2*i,7-i,i<2?3:2);
            break;
        case Augment::ColdStart:
            column(0,-8,8);stripe(0,-8,8);
            for(int d:{-1,1}) {
                stroke(0,s*4,d*2,s*6,3);stroke(s*4,0,s*6,d*2,3);
                stroke(s,d,4*s,4*d,1);dot(5*s,5*d,2);
            }
            dot(0,0,3);
            break;
        case Augment::BloodPickup:
            stroke(0,-8,s*6,1,2);column(s*6,1,4,1);stroke(s*6,4,s*3,7,2);
            stripe(7,-3,3,2);stripe(1,-3,3,3);stripe(2,-3,3,3);
            column(0,-2,5,3);column(s,-1,4);
            break;
        case Augment::LastChamber:
            stripe(7*s,-2,2,2);column(7*s,-2,2,2);
            for(int d:{-1,1}) stroke(s*4,d*6,s*6,d*4,1);
            stripe(2*s,-2,2,2);column(3*s,-1,1,2);column(0,-3,3,3);
            break;
        case Augment::VoidMark:
            stroke(0,5*s,8,0,2);stroke(0,5*s,-8,0,2);
            column(s,-2,2,1);column(0,-3,3,3);dot(0,s*8,3);
            break;
        case Augment::Eclipse:
            for(int i=0;i<=7;++i) {
                const int outer=std::lround(std::sqrt(49-i*i));
                const int inner=std::lround(std::sqrt(56-i*i))-4;
                stripe(s*i,-outer,-inner,2);dot(-outer,s*i,3);
            }
            column(6,-2,2,3);stripe(0,5,7,3);dot(4,-5,1);
            break;
        case Augment::Count: return;
        }
    }
    cx=std::round(cx-8.5f*p);cy=std::round(cy-8.5f*p);
    const Color palette[]={ink,glm::mix(deep,tone,.35f),tone,bone};
    for(int i=0;i<17;++i) for(int col=0;col<17;) {
        const int start=col,c=tile[i][col++];
        while(col<17 && tile[i][col]==c) ++col;
        if(c) b.rect(cx+start*p,cy+i*p,(col-start)*p,p,palette[c]);
    }
}

void sigil(HudBatch& b,Augment id,float x,float y,float area,Color tint,bool hover) {
    const float size=std::floor(area*.5f);
    diamond(b,x,y,size,size,alpha(tint,.05f),alpha(tint,hover?.14f:.08f));
    const float a=std::round(size*.71f);
    for(int s:{-1,1}) {
        for(int t:{-1,1}) {
            b.line({x+s*a,y+t*size*.09f},{x+s*size*.09f,y+t*a},1,alpha(tint,.23f));
            diamond(b,x+s*size*.64f,y+t*size*.49f,2,3,alpha(tint,.5f),tint);
        }
        diamond(b,x+s*size*.87f,y,3,5,tint,bone);
    }
    rune(b,id,x,y,std::max(1.f,std::floor(area/26)),tint);
}
std::string tags(int mask) {
    std::string result;
    for(int n=0;n<int(Tag::Count);++n) {
        if(!(mask&(1<<n))) continue;
        if(!result.empty()) result+="/";
        result+=toString(Tag(n));
    }
    return result;
}
void card(HudBatch& b,const HudViewModel& m,Box r,int slot,bool stacked) {
    const auto& v=*m.ascension;
    const auto id=v.offers[slot];
    const auto& d=v.rules->card(id);
    const Color tint=rarityTint(d.rarity);
    const bool hover=m.focused && m.hoveredCard==slot;
    const bool tradeoff=id==Augment::HeavyChamber || id==Augment::Redline ||
                        id==Augment::BloodPickup || id==Augment::Eclipse;
    const std::string level="LV "+to_string(v.level(id)+1)+"/"+to_string(d.maxLevel);
    const auto tagLine=tags(d.tags);
    const float pad=stacked?9:r.w<225?5:14;
    const float top=r.y+pad,left=r.x+pad,rightX=r.right()-pad;
    highlight(b,r,tint,false,hover);
    const float metaP=stacked || r.w>278?2:1.5f;
    badge(b,to_string(slot+1),left,top,2,tint,hover);
    const float bodyX=stacked?r.x+std::round(r.w*.30f):left;
    const float bodyW=rightX-bodyX;
    type(b,toString(d.rarity),stacked?bodyX:left+40,top+14-3.5f*metaP,metaP,tint);
    right(b,level,rightX,top+14-3.5f*metaP,metaP,muted);
    if(v.level(id)) {
        const float x=rightX-width(level,metaP)-8;
        right(b,to_string(v.level(id)),x-15,top+14-3.5f*metaP,metaP,muted);
        b.rect(x-11,top+13,11,2,tint);
        b.triangle({x+1,top+14},{x-5,top+9},{x-5,top+19},tint);
    }
    const float titleY=stacked?top+29:r.y+std::round(r.h*.514f);
    const float area=stacked?std::min(r.h-8,bodyX-left-39):std::min(titleY-top-30,bodyW);
    const float artX=stacked?.5f*(left+31+bodyX):r.mid();
    const float artY=stacked?r.y+r.h*.5f:(titleY+top+28)*.5f;
    sigil(b,id,artX,artY,area,tint,hover);
    auto label=[&](Text s,float y,float p,Color c) {
        if(stacked) type(b,s,bodyX,y,p,c);
        else center(b,s,r.mid(),y,p,c);
    };
    const float titleP=fit(d.name,bodyW>=285?3:2,bodyW);
    label(d.name,titleY,titleP,bone);
    const float p=bodyW>=238?2:1.5f;
    const float tagsP=fit(tagLine,metaP,bodyW);
    const float tagY=r.bottom()-pad-tagsP*7;
    const float bodyTop=titleY+titleP*7+(stacked?6:std::round(r.h*.043f));
    const float line=std::floor(std::min(stacked?23.f:28.f,(tagY-bodyTop-5)/3));
    for(int i=0;i<3;++i) label(d.description[i],bodyTop+i*line,p,tradeoff&&i==2?warm:bone);
    if(!stacked) rule(b,left,tagY-std::round(r.h*.042f),bodyW,alpha(tint,.4f));
    label(tagLine,tagY,tagsP,tint);
}

void draftMenu(HudBatch& b,const HudViewModel& m,float w,float h) {
    const auto& v=*m.ascension;
    const auto layout=choices(w,h,true);
    const float x=layout.margin,span=w-2*x;
    const float top=layout.slots.front().y,bottom=layout.slots.back().bottom();
    const float p=top>=125?5:top>=100?4:3;
    b.rect(0,0,w,h,alpha(ink,.8f));
    center(b,"CHOOSE AN AUGMENT",w*.5f,top*.40f-3.5f*p,p);
    const auto pick=v.rules->emitter(v.loadout).name+"   /   PICK "+to_string(v.picks+1)+
                    " OF "+to_string(MaxPicks)+"   /   TIME FROZEN";
    center(b,pick,w*.5f,top*.72f,fit(pick,2,span),ice);
    for(int i=0;i<3;++i) card(b,m,layout.slots[i],i,layout.stacked);
    const float y=std::round((h+bottom-24)*.5f);
    if(m.focused) {
        actions(b,{{"1-3 / LMB","TAKE"},{"R",v.rerolls?"REROLL ONCE":"REROLL USED",v.rerolls>0},
                  {"ESC","SAVE FOR LATER"}},x,y,span);
    } else {
        center(b,"WINDOW INACTIVE  /  REFOCUS TO CHOOSE",w*.5f,y-7,2,amber);
    }
}

std::string sourceLabel(const AscensionView& v,const std::string& raw) {
    return raw=="self_damage" && v.level(Augment::Redline)?"REDLINE BURN":hudFatalSource(raw);
}
void loadoutSummary(HudBatch& b,const AscensionView& v,Box r) {
    const auto& weapon=v.rules->emitter(v.loadout);
    const std::string count=to_string(v.picks)+"/"+to_string(MaxPicks);
    const float p=r.w>=285?2:1.5f;
    type(b,weapon.name,r.x,r.y,fit(weapon.name,2,r.w-89),ice);
    right(b,count,r.right(),r.y,2,ice);
    rule(b,r.x,r.y+23,r.w,deep);
    const float height=std::floor((r.h-26)/MaxPicks);
    const float icon=height>=41?2:1;
    std::array<bool,AugmentCount> used{};
    int row=0;
    for(int i=0;i<v.picks;++i) {
        const auto id=v.stats.choices.at(i);
        if(used[int(id)]) continue;
        used[int(id)]=true;
        const auto& d=v.rules->card(id);
        const Color c=rarityTint(d.rarity);
        const float mid=std::round(r.y+26+height*(.5f+row++));
        const float x=r.x+17*icon+12;
        const auto lv="LV "+to_string(v.level(id));
        const float statWidth=r.w>=455?106:0;
        const float nameP=fit(d.name,p,r.right()-x-width(lv,p)-statWidth-12);
        rune(b,id,r.x+8.5f*icon,mid,icon,c);
        type(b,d.name,x,mid-nameP*3.5f,nameP,bone);
        right(b,lv,r.right()-statWidth,mid-p*3.5f,p,c);
        if(statWidth>0) {
            const auto& effect=v.stats.effects.at(int(id));
            right(b,to_string(effect.triggers)+" USES",r.right(),mid-5,1.5f,muted);
        }
    }
    if(!v.picks) {
        type(b,"NO AUGMENTS YET",r.x,r.y+38,2,muted);
        type(b,"KILLS AND SHARDS GRANT XP.",r.x,r.y+65,fit("KILLS AND SHARDS GRANT XP.",p,r.w));
        type(b,"SLIDE TO REACH MORE SHARDS.",r.x,r.y+88,fit("SLIDE TO REACH MORE SHARDS.",p,r.w),ice);
    }
    if(v.pending) {
        const auto pending=to_string(v.pending)+(v.pending==1?" UNCLAIMED PICK":" UNCLAIMED PICKS");
        type(b,pending,r.x,r.bottom()-16,p,amber);
    }
}
void summary(HudBatch& b,const HudViewModel& m,float w,float h) {
    const auto& v=*m.ascension;
    const bool paused=m.phase==HudPhase::Paused,dead=m.phase==HudPhase::Dead;
    const float content=std::round(std::min(w*.91f,1100.f));
    const float x=std::round((w-content)*.5f);
    const float bottom=paused?choices(w,h,false).footer:h-24;
    const float active=std::min(bottom,670.f),top=std::round((bottom-active)*.5f+active*.055f);
    const float titleY=top+std::round(std::clamp(active*.061f,25.f,38.f));
    const float titleP=active<430?4:6;
    const float actionY=bottom-(top*.55f+20);
    const float notesY=actionY-std::round(std::clamp(active*.084f,39.f,55.f));
    const float dataTop=titleY+7*titleP+std::round(active*.05f),dataH=notesY-dataTop-21;
    const float gap=std::round(content*.07f);
    const float leftW=std::round(content*.416f);
    b.rect(0,0,w,h,alpha(ink,.84f));
    wash(b,{0,0,w*.57f,h},alpha(ink,.85f),alpha(ink,0),false);
    type(b,"CRYSTAL / ASCENSION",x,top,2,ice);
    const auto seed="SEED "+to_string(m.seed);
    right(b,seed,w-x,top,fit(seed,2,content*.53f),muted);
    type(b,paused?"PAUSED":dead?"DEAD":"WIN",x,titleY,titleP,dead?warm:bone);
    const float subY=std::round(titleY+3.5f*titleP-7);
    if(paused) {
        pausedHealth(b,m,w-x-70,subY);
        right(b,hudPhaseLabel(m),w-x-103,subY,2);
    } else {
        const std::string source=dead?sourceLabel(v,m.fatalSource):"NONE";
        const auto cause="FATAL SOURCE  /  "+source;
        const float p=fit(cause,2,content-27*titleP-12);
        right(b,cause,w-x,subY,p,dead?warm:bone);
    }

    const std::pair<Text,std::string> stats[]={
        {"SURVIVED",hudClock(m.combatSeconds)},{"KILLS",to_string(m.kills)},
        {"ACCURACY",hudAccuracy(m.shotsHit,m.shotsFired)},{"DAMAGE",to_string(v.stats.damage)},
        {"HP LOST",hudHpLoss(m.actualHpLoss)},{"HP HEALED",hudHpLoss(v.stats.healed)},
        {"SHARDS",to_string(v.stats.collected)+" / "+to_string(v.stats.dropped)},
        {"SLIDE / ROLL",to_string(v.stats.slideCollected)},{"SPECIALS",to_string(v.stats.specials)}
    };
    const float step=(dataH-14)/(std::size(stats)-1);
    const float p=step>=20 && leftW>=235?2:1.5f;
    for(size_t i=0;i<std::size(stats);++i) {
        const auto& [label,value]=stats[i];
        const float y=dataTop+i*step;
        type(b,label,x,y,p,muted);
        right(b,value,x+leftW,y,fit(value,p,leftW-width(label,p)-10),i==0?ice:bone);
    }
    const Box build{x+leftW+gap,dataTop,content-gap-leftW,dataH};
    loadoutSummary(b,v,build);
    rule(b,x,notesY-11,content,deep);
    if(paused) {
        const auto& weapon=v.rules->emitter(v.loadout);
        const auto special="F  "+weapon.specialText+"  /  "+to_string(weapon.cost)+" CHARGE";
        type(b,special,x,notesY+2,fit(special,2,content*.60f),ice);
        const auto pick=v.pending?"RESUME THEN E":v.picks==MaxPicks?"ALL PICKS CLAIMED":"E WHEN READY";
        right(b,pick,w-x,notesY+2,2,ice);
        actions(b,{{"ESC","RESUME"},{"M","END RUN / MENU"}},x,actionY,content);
        bindings(b,m,x,bottom,content,h-24-bottom);
    } else {
        const auto cost="SELF DAMAGE  "+hudHpLoss(v.stats.selfDamage);
        const auto loss="SHARDS EXPIRED  "+to_string(v.stats.expired);
        type(b,loss,x,notesY+2,2,muted);
        right(b,cost,w-x,notesY+2,fit(cost,2,content-width(loss,2)-14),muted);
        if(m.resultLockRemaining>0) {
            const float lock=std::min(1.f,m.resultLockRemaining);
            const auto delay="RETRY IN "+hudHpLoss(std::ceil(lock*10)*.1f)+" S";
            type(b,delay,x,actionY-7,2,muted);
            b.rect(x,actionY+16,206,3,deep);
            b.rect(x,actionY+16,206*(1-lock),3,ice);
            badge(b,"M",w-x-97,actionY-14,2,ice,false);
            right(b,"MENU",w-x,actionY-7,2);
        } else {
            actions(b,{{"R / LMB","SAME SEED"},{"N","NEW SEED"},{"M","MENU"}},x,actionY,content);
        }
    }
}
} // namespace

void menu(HudBatch& b,const HudViewModel& m,float w,float h) {
    if(m.phase==HudPhase::Ready) ready(b,m,w,h);
    else if(m.phase==HudPhase::Paused && m.ascension->drafting) draftMenu(b,m,w,h);
    else summary(b,m,w,h);
}

namespace {
std::optional<float> incomingWave(const HudViewModel& m,const RiftspineView& r) {
    return r.incomingAt({m.playerXZ.x,m.riftFeetY,m.playerXZ.y});
}

Text waveBearing(const HudViewModel& m,const RiftspineView& r) {
    // The incoming arm, independent of the eye's location or visibility.
    const glm::vec2 from(-r.travel.x,-r.travel.z),f=m.playerForwardXZ;
    const float ahead=glm::dot(f,from),right=glm::dot(glm::vec2(-f.y,f.x),from);
    if(std::abs(right)>std::abs(ahead)) return right>0?"WAVE FROM RIGHT":"WAVE FROM LEFT";
    return ahead<0?"WAVE FROM BEHIND":"RIFTSPINE WAKE";
}
} // namespace

bool riftWarning(HudBatch& b,const HudViewModel& m,float cx) {
    if(!m.riftspine || !m.riftspine->active) return false;
    const auto& r=*m.riftspine;
    Text title="RIFTSPINE",action;
    Color tint=amber,actionColor=bone;
    float remaining=0;
    if(r.broken) {
        if(r.breakAge>=1.f) return false;
        action="WAVE STOPPED";
        tint=glm::mix(bone,ice,std::min(1.f,r.breakAge*4));
        actionColor=ice;
        remaining=1-r.breakAge;
    } else {
        if(r.struck || (!r.wave && !r.warning)) return false;
        const auto arrival=incomingWave(m,r);
        // Approaching the seam can put the jump window before release.
        // A standing jump needs about 80 ms to rise above the low crest.
        const bool timeToJump=arrival && *arrival>=.08f;
        const bool visibleEye=r.warning && !r.wave && r.exposed && r.coreHp>0 &&
                              m.riftCoreVisible && r.age<r.launchAt;
        const bool first=r.passId==1;
        remaining=std::clamp(1-r.age/r.launchAt,0.f,1.f);
        if(timeToJump) {
            // At release, change from counting down charge to the crossing.
            if(r.wave) remaining=*arrival/(*arrival+std::max(0.f,r.age-r.launchAt));
            if(*arrival<=.62f) {
                if(m.riftFeetY>r.origin.y+r.height) return false;
                action="SPACE  JUMP";
                tint=actionColor=warm;
            } else if(!visibleEye) action=first?"JUMP OR USE THE GAP":"JUMP OR USE GAP";
        }
        if(action.empty()) {
            if(!visibleEye) return false;
            action=first?"SHOOT THE ORANGE EYE":"SHOOT THE EYE";
            if(first && timeToJump) action="SHOOT ORANGE EYE OR JUMP";
        } else title=waveBearing(m,r);
    }
    // Use the existing objective slot but clear the arch above the reticle.
    const float p=fit(action,2,2*(cx-197));
    const float half=std::ceil(std::max(width(title,1.5f),width(action,p))*.5f)+10;
    b.rect(cx-half,5,2*half,37,alpha(ink,.90f));
    center(b,title,cx,9,1.5f,tint);
    center(b,action,cx,24,p,actionColor);
    b.rect(cx-half*remaining,42,2*half*remaining,2,tint);
    return true;
}

namespace {
void award(HudBatch& b,const HudViewModel& m,float w,float margin) {
    const auto& v=*m.ascension;
    const float x=margin+11,y=margin+66;
    b.rect(margin,y,158,56,glass);
    b.rect(margin,y,2,56,ice);
    const auto score=to_string(v.xp)+(v.nextXp?" / "+to_string(v.nextXp):"")+" XP";
    type(b,score,x,y+8,fit(score,1.5f,140),muted);
    const float ratio=v.nextXp?std::clamp(float(v.xp)/v.nextXp,0.f,1.f):1;
    b.rect(x,y+24,136,4,slate);
    b.rect(x,y+24,136*ratio,4,ice);
    if(v.nextAt>0) {
        const int left=std::max(0,int(std::ceil(v.nextAt-v.elapsed)));
        type(b,"OR "+to_string(left)+"S TO PICK",x,y+36,1.5f);
    } else type(b,"ALL PICKS EARNED",x,y+36,1.5f,ice);
    if(v.flow>0) {
        b.rect(margin,y+59,158,47,glass);
        b.rect(margin,y+59,2,47,ice);
        const auto count=[&](Text label,int number,float row) {
            type(b,label,x,row,1.5f,muted);
            right(b,to_string(number),x+136,row,1.5f,ice);
        };
        count("SHARDS",v.stats.collected,y+67);
        count("SLIDE/ROLL",v.stats.slideCollected,y+86);
    }
    const float cx=std::round(w*.5f);
    float line=margin+57;
    if(v.pending) {
        const auto label="E  AUGMENT X"+to_string(v.pending);
        const float pulse=.5f+.5f*std::sin(v.elapsed*4.f);
        const float half=std::round(width(label,2)*.5f+18);
        b.rect(cx-half,line,2*half,29,glm::mix(ice,bone,.42f*pulse));
        center(b,label,cx,line+7,2,ink);
        line+=33;
    }
    if(v.picks>0 && m.pickAge>=0 && m.pickAge<1.75f) {
        const auto id=v.stats.choices.at(v.picks-1);
        const auto& d=v.rules->card(id);
        const auto label="+ "+d.name+"  LV "+to_string(v.level(id));
        const float p=fit(label,2,w-2*(margin+180));
        const float half=std::round(width(label,p)*.5f+10);
        const float a=std::min(1.f,(1.75f-m.pickAge)*4);
        const auto tint=rarityTint(d.rarity);
        b.rect(cx-half,line,half*2,25,alpha(ink,a));
        b.rect(cx-half,line+23,half*2*(1-m.pickAge/1.75f),2,alpha(tint,a));
        center(b,label,cx,line+12-p*3.5f,p,alpha(tint,a));
    }
}
// Use the simulation timestamp, including at full charge. The numbers and
// cooldown never move, and the entire pulse stays inside the F instrument.
void chargeReadout(HudBatch& b,const HudViewModel& m,float edge,float y) {
    const auto& v=*m.ascension;
    const float x=edge-81;
    const float duration=m.slidePickup?.46f:.34f;
    const bool active=m.pickupAge>=0 && m.pickupAge<duration;
    const float t=active?m.pickupAge/duration:1;
    const float glow=(1-t)*(1-t*t);
    const float boost=glow*(m.slidePickup?1.f:.63f);
    const Color frost(.81f,1,1,1);
    if(active) {
        wash(b,{x-11,y-14,86,28},alpha(ice,.30f*boost),alpha(ice,.04f*boost),false);
        diamond(b,x,y,10,16,alpha(ice,.55f*boost),alpha(frost,.32f*boost));
        if(m.slidePickup) {
            // Two trailing chips echo the direction of a fast recovery.
            for(int side:{-1,1}) {
                const float u=x-10-8*t;
                const float z=y+side*(5+6*t);
                diamond(b,u,z,3,4,alpha(ice,glow),alpha(frost,glow));
            }
        }
    }
    diamond(b,x,y,5+3*boost,9+4*boost,glm::mix(ice,frost,boost),glm::mix(bone,Color(1),boost));
    right(b,to_string(v.charge)+"/"+to_string(v.rules->maxCharge),edge-11,y-7,2,glm::mix(bone,frost,boost));
}
void skill(HudBatch& b,const HudViewModel& m,float w,float h,float margin) {
    const auto& v=*m.ascension;
    const auto& r=*v.rules;
    const auto& d=r.emitter(v.loadout);
    const float edge=w-margin,x=edge-236,y=h-margin-82;
    const bool charged=v.charge>=d.cost,available=charged&&v.specialCooldown<=0&&!v.specialWindup;
    b.rect(x,y,236,82,glass);b.rect(edge-2,y,2,82,available?ice:deep);
    badge(b,"F",x+10,y+9,2,available?ice:muted,available);
    const auto state=v.specialWindup?"CHARGING":v.specialCooldown>0?
        hudHpLoss(std::ceil(v.specialCooldown*10)*.1f)+" S":charged?"READY":"LOW";
    type(b,state,x+49,y+15,fit(state,2,86),available?ice:charged?muted:amber);
    chargeReadout(b,m,edge,y+22);
    const auto label=d.specialText+"  -"+to_string(d.cost);
    type(b,label,x+11,y+44,fit(label,1.5f,216),bone);
    const float recovery=v.specialCooldown>0?1-v.specialCooldown/d.special.cooldown:1.f;
    b.rect(x+11,y+63,213,5,slate);
    b.rect(x+11,y+63,213*(available||charged?recovery:float(v.charge)/d.cost),5,available?ice:charged?muted:amber);
    float top=y;
    auto status=[&](const std::string& message,Color c,float fraction=-1) {
        top-=26;
        const float p=fit(message,1.5f,208);
        const float size=std::max(142.f,width(message,p)+20);
        b.rect(edge-size,top,size,23,glass);
        right(b,message,edge-10,top+6,p,c);
        if(fraction>=0) {
            b.rect(edge-size,top+21,size,2,slate);
            b.rect(edge-size,top+21,size*std::clamp(fraction,0.f,1.f),2,c);
        }
    };
    if(v.windup>0) status(v.specialWindup?"BURST":"PIERCE",bone,v.windup);
    if(v.overheated) status("HOT  RELEASE LMB",warm,1);
    else if(v.heat>0) status("HEAT "+to_string(int(v.heat*100))+"%",v.heat>.8f?amber:ice,v.heat);
    else if(v.coldReady) status("COLD READY",ice);
    if(v.airJump) status("SPACE  AIR JUMP",ice);
    if(v.lowHp && v.level(Augment::LastChamber)) status("LAST CHAMBER",lilac);
    if(v.flow>0) {
        const int haste=std::lround(v.flow*r.flowHaste);
        status("FLOW  +"+to_string(haste)+"% HASTE",ice,v.flow*.01f);
    }
}
} // namespace

void combat(HudBatch& b,const HudViewModel& m,float w,float h,float margin) {
    const auto& v=*m.ascension;
    award(b,m,w,margin);
    skill(b,m,w,h,margin);
    if(v.eclipse) {
        const float x=w-margin-156;
        b.rect(x,margin,156,85,glass);
        b.rect(x+154,margin,2,85,amber);
        type(b,"ECLIPSE",x+11,margin+11,2,amber);
        type(b,"RADAR OFF",x+11,margin+35,2,bone);
        const auto bonus=to_string(int(std::lround((v.rules->eclipseDamage-1)*100)));
        type(b,"+"+bonus+"% DAMAGE",x+11,margin+61,1.5f,amber);
    }
}
} // namespace silic2::ascension_hud
