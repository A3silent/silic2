// Fossil shell, with an almost black underside against the cold nerve running
// through the open chest. Warm material is reserved for the destructible core.
namespace fossil {
using Rig=RiftspineRig;
const Vec Ivory{1.f,.926f,.757f}, Ash{.68f,.565f,.53f}, Bark{.33f,.24f,.32f};
const Vec Flute{.39f,.25f,.64f}, Pith{.168f,.115f,.24f}, Hollow{.045f,.032f,.083f};
const Vec Iris{.60f,1.28f,1.56f};

// A crown of swept antlers rising out of paired cheekbones. The tall cleft
// in the centre of the skull stays open all the way back to the brain case.
void skull(Sculpt& s) {
    s.joint=Rig::Skull;
    s.z({{{0,.43f,-2.45f},.55f,.44f},{{0,.46f,-1.24f},1.43f,1.13f},
         {{0,.24f,-.10f},1.69f,1.52f},{{0,.12f,.71f},1.31f,1.14f}},Pith,10);
    s.z({{{0,.12f,.45f},1.26f,1.17f},{{0,.05f,.96f},1.28f,1.26f},
         {{0,.09f,1.31f},.88f,.92f}},Hollow,9);
    s.z({{{0,0,1.30f},.37f,.54f},{{0,0,1.44f},.18f,.46f},
         {{0,.12f,1.50f},.036f,.28f}},Flute);
    // A second spiral of teeth surrounding the cold channel in the throat.
    for(int i=0;i<13;++i) {
        const float a=i*2.f*Pi/13.f;
        const Vec out=X*std::cos(a)+Y*std::sin(a),across=glm::cross(out,Z);
        shard(s,out*.91f+Z*1.26f,out*(i%2?.54f:.38f)+across*.19f+Z*1.62f,
              across,.19f,.13f,i%2?Bark:Ash);
    }
    shard(s,{0,-.30f,1.49f},{0,.36f,1.52f},X,.14f,.11f,Iris);
    for(float k:{-1.f,1.f}) {
        const float horn=k<0?1.09f:.91f;
        // Arched parietal blade, thick at the jaw hinge and forked at the rear.
        s.loft({{{k*1.17f,-.61f,.45f},.31f,.45f},{{k*1.65f,.25f,.20f},.53f,.74f},
                {{k*1.95f,1.15f,-.23f},.47f,.69f},{{k*2.21f,1.75f,-1.04f},.34f,.49f},
                {{k*2.65f,2.32f*horn,-2.18f},.19f,.25f},
                {{k*2.84f,3.11f*horn,-3.14f*horn},.014f,.025f}},
               X,glm::normalize(Y+Z),6,Ivory,.24f);
        shard(s,{k*1.92f,1.23f,-.38f},{k*3.05f,1.38f,-2.15f},Y,.34f,.24f,Ash);
        s.z({{{k*1.69f,2.33f,-3.49f},.018f,.025f},{{k*1.21f,1.73f,-2.14f},.28f,.39f},
              {{k*.85f,1.52f,-1.17f},.53f,.49f},{{k*.65f,1.29f,.12f},.55f,.50f},
              {{k*.14f,.78f,1.55f},.08f,.10f}},Ivory*.91f);
        // Side-facing deep orbit and a line of small secondary eye slits.
        s.loft({{{k*1.26f,.44f,.50f},.65f,.58f},{{k*1.74f,.46f,.69f},.51f,.55f},
                {{k*1.88f,.55f,.73f},.28f,.42f}},Y,Z,8,Hollow);
        shard(s,{k*1.91f,.33f,.89f},{k*1.94f,.84f,.35f},Y,.23f,.095f,Iris);
        for(int j=0;j<3;++j) {
            const Vec p{k*(2.04f-.26f*j),.24f-.12f*j,.06f-.48f*j};
            shard(s,p,p+Vec(.015f*k,.29f,-.16f),X,.094f,.081f,Iris*.76f);
        }
        // Open branchial combs spread behind the orbit, each with a different
        // tip sweep. Leave sky visible in the notches between the rear hooks.
        for(int j=0;j<3;++j) {
            const float t=float(j);
            s.z({{{k*(2.74f-.34f*t),.26f-.92f*t,-2.97f+.35f*t},.019f,.025f},
                 {{k*(2.44f-.17f*t),.11f-.63f*t,-1.66f+.27f*t},.25f,.31f},
                 {{k*(1.86f-.10f*t),.16f-.56f*t,-.46f+.13f*t},.34f,.47f},
                 {{k*1.37f,.29f-.42f*t,.43f},.27f,.21f}},j==1?Ash:Ivory*.87f,6);
        }
        s.joint=Rig::Beak;
        // A lean nasal bridge and two heavy upper fangs. Teeth do not fill
        // the huge negative space left by the lower tusks when the mouth opens.
        s.z({{{k*1.16f,1.37f,-.59f},.56f,.54f},{{k*1.15f,1.18f,.61f},.65f,.48f},
             {{k*.84f,.97f,1.62f},.65f,.51f},{{k*.55f,.78f,2.63f},.43f,.36f},
             {{k*.26f,.28f,3.15f},.11f,.19f}},Ivory,6);
        shard(s,{k*.33f,.92f,2.06f},{k*.53f,1.95f,-.32f},X,.43f,.24f,Ash);
        s.loft({{{k*.87f,.85f,2.37f},.32f,.46f},{{k*.98f,.49f,2.51f},.23f,.32f},
                {{k*.92f,-.09f,2.57f},.17f,.19f},{{k*.68f,-.70f,2.31f},.018f,.021f}},
               X,Z,6,Ivory);
        for(int j=0;j<3;++j) {
            const Vec p(k*(1.09f+.052f*j),.75f,1.97f-.39f*j);
            shard(s,p,p-Vec(.06f*k,.67f+.16f*(j%2),.12f),Z,.21f,.16f,Ivory*.81f);
        }
        s.joint=k<0?Rig::LeftJaw:Rig::RightJaw;
        s.z({{{k*1.19f,-.52f,-.55f},.42f,.31f},{{k*1.57f,-.84f,.28f},.43f,.55f},
             {{k*1.60f,-1.31f,1.20f},.38f,.47f},{{k*1.28f,-1.41f,2.13f},.33f,.36f},
             {{k*.79f,-1.12f,3.06f},.20f,.24f},{{k*.42f,-.36f,3.68f},.02f,.03f}},Ivory,7);
        shard(s,{k*1.86f,-.91f,.28f},{k*1.90f,-1.66f,2.03f},Y,.33f,.16f,Ash);
        shard(s,{k*1.49f,-1.28f,1.38f},{k*1.96f,-2.16f,-.73f},X,.22f,.21f,Ivory*.81f);
        for(int j=0;j<4;++j) {
            const Vec p(k*(1.42f-j*.126f),-1.28f,1.20f+.42f*j);
            shard(s,p,p+Vec(-.21f*k,.61f+.21f*(j%2),.29f),Z,.21f,.14f,Ivory);
        }
        s.joint=Rig::Skull;
    }
    // High midline horn flanked by smaller tines of exposed geode.
    s.loft({{{0,1.13f,.46f},.44f,.61f},{{0,1.73f,-.07f},.31f,.60f},
            {{-.14f,2.43f,-.75f},.24f,.42f},{{-.19f,3.59f,-1.29f},.018f,.03f}},X,Z,6,Ivory);
    shard(s,{0,1.31f,-.55f},{.12f,2.79f,-2.67f},X,.46f,.34f,Flute);
    shard(s,{0,1.56f,-.69f},{-.16f,2.76f,-2.64f},X,.23f,.21f,Iris*.83f);
}

// Sweeping rib with an enamel keel, a recessed rear bevel and a dark inner
// face. Width is measured along the spine, thickness across the arc. A single
// connected mesh prevents seams where the bone curls around the underside.
void rib(Sculpt& s,int index,float k) {
    struct Section { float x,y,z,width,thick; };
    const float later=k<0?.13f:-.13f;
    const float irregular=std::sin(3.75f*index+k);
    const bool broken=(index==8 && k<0) || (index==14 && k>0) || (index==19 && k<0);
    const float curl=.20f*irregular;
    const Section section[]={
        {.27f,.67f, .34f,.44f,.31f},
        {1.08f,1.09f,.46f,.53f,.33f},
        {1.71f,.89f,.24f,.42f,.26f},
        {2.02f,.32f,-.08f,.31f,.19f},
        {2.f,-.43f,-.46f,.25f,.17f},
        {1.64f+curl,-1.12f,-.97f,.25f,.19f},
        {1.06f+curl,-1.61f+curl,-1.24f,.14f,.12f},
        {.38f+curl,-1.75f+curl,-.79f,.018f,.021f}
    };
    const int count=broken?6:8;
    const float stretch=1.f+.058f*irregular;
    auto at=[&](int j) {
        const auto& p=section[j];
        return Vec(k*p.x*stretch,p.y*(1.f+.039f*k),p.z+later+curl*.47f);
    };
    std::array<Vec,5> prev{};
    const Vec exterior=Ivory*(.96f+.046f*irregular);
    const Vec tint[]={exterior,exterior*.83f,Ash,exterior*.74f,exterior*1.09f};
    for(int j=0;j<count;++j) {
        const Vec center=at(j);
        const Vec d=at(std::min(count-1,j+1))-at(std::max(0,j-1));
        const Vec out=glm::normalize(Vec(-d.y,d.x,0))*k*section[j].thick;
        const Vec width=Z*section[j].width;
        std::array<Vec,5> next={center+out,center+width+out*.41f,center+width*.74f-out,
                               center-width*.56f-out*.78f,center-width+out*.03f};
        for(int face=0;face<5;++face) {
            const int other=(face+1)%5;
            const Vec normal=.5f*(next[face]+next[other])-center;
            Vec pigment=tint[face];
            if(j==1) pigment=glm::mix(Bark,pigment,.53f);
            if(j) {
                s.face(prev[face],next[face],next[other],normal,pigment);
                s.face(prev[face],next[other],prev[other],normal,pigment*.96f);
            }
            if(j==0 || j==count-1) s.face(center,next[face],next[other],j==0?-d:d,Ash);
        }
        prev=next;
    }
    if(index<7 || index%3==1) {
        // A short uncinate process overlaps the next rib without closing the
        // intercostal slot. It disappears before the narrower tail.
        shard(s,at(3),at(3)+Vec(.24f*k,-.11f,-1.48f+curl),Y,.21f,.16f,Ash);
    }
}

void vertebra(Sculpt& s,int index) {
    s.joint=index;
    const int i=index-Rig::Neck;
    const bool terminal=index>=Rig::Tail-2;
    const float rise=1.f+.21f*std::sin(1.24f*i);
    // Overlapping dark vertebral bodies remain connected on the tight turns.
    s.z({{{0,.56f,-1.37f},.60f,.46f},{{0,.49f,-.43f},.81f,.68f},
         {{0,.46f,.46f},.83f,.63f},{{0,.50f,1.28f},.61f,.43f}},Pith,7);
    for(float k:{-1.f,1.f}) {
        if(!terminal) {
            s.z({{{k*.83f,.56f,-1.13f},.14f,.13f},{{k*.89f,.56f,-.27f},.47f,.49f},
                 {{k*.74f,.58f,.48f},.46f,.62f},{{k*.45f,.57f,.91f},.12f,.15f}},Bark,5);
            rib(s,i,k);
        }
        if(i<8 || (i%4==2 && !terminal)) {
            shard(s,{k*.79f,.89f,.06f},{k*1.66f,1.66f*rise,-1.42f},Z,.41f,.25f,Flute);
            shard(s,{k*.93f,.97f,-.16f},{k*1.69f,1.68f*rise,-1.44f},X,.19f,.14f,Ivory);
        }
    }
    // Shingled dorsal saddle and a varying single or bifurcated sail.
    s.z({{{0,1.04f,-1.43f},.16f,.13f},{{0,1.13f,-.44f},.79f,.34f},
         {{0,1.12f,.39f},.82f,.41f},{{0,.91f,1.02f},.40f,.18f}},Ash,5);
    const float crest=rise*(i<6?2.61f:i<14?2.02f:i<23?2.35f:1.63f);
    const Vec tip{.25f*std::sin(i*2.7f),crest,-1.54f};
    shard(s,{0,1.03f,.28f},tip,Z,.58f,.34f,i%3==0?Ivory:Flute);
    if(i%3!=0) shard(s,{0,1.35f,.48f},tip+Y*.13f,Z,.32f,.19f,Ivory*.92f);
    if(index==Rig::Tail-2) {
        for(float k:{-1.f,1.f})
            s.z({{{k*3.83f,-1.52f,-3.34f},.12f,.14f},{{k*2.69f,-.14f,-2.01f},.47f,.56f},
                 {{k*.69f,.37f,-.51f},.62f,.74f},{{k*.34f,.27f,.73f},.45f,.39f}},Ivory);
    }
    if(index==Rig::Tail)
        s.z({{{0,.53f,-2.08f},.09f,.11f},{{0,.37f,-.57f},1.36f,1.52f},
             {{0,.52f,.71f},1.13f,1.16f}},Ivory,5);
}
} // namespace fossil

void buildRiftspine(Sculpt& s) {
    fossil::skull(s);
    for(int i=RiftspineRig::Neck;i<=RiftspineRig::Tail;++i) fossil::vertebra(s,i);
}
