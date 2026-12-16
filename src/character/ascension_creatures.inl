// Included beside Sculpt and Pose. All four inhabitants use the same static
// facet stream, bottom-centred pivots and +Z forward convention as the arena.
const Vec Ivory{.92f,.85f,.74f}, Pearl{.76f,.69f,.86f}, Amethyst{.46f,.24f,.68f};
const Vec Chitin{.27f,.19f,.35f}, Lacuna{.11f,.07f,.16f};
Vec spoke(float angle) { return {std::sin(angle),0,std::cos(angle)}; }
Mat anchoredScale(Vec pivot,Vec scale) {
    return glm::translate(glm::scale(glm::translate(Mat(1),pivot),scale),-pivot);
}

// Brood carrier. The root is a heavy ribbed sac. Pale, crooked legs flank
// the sac and a pair of folded shields guard ONE exposed organ with three
// independently extinguishing facets. Never move the weak point off its hitbox.
enum Brood { Sac, Mantle, Gland, Shutter, RootLeg=Shutter+2, BroodJoints=RootLeg+4 };
constexpr Vec broodEye=crystalCombat::SpawnerCore;
void buildSpawner(Sculpt& s) {
    s.joint=Sac;
    s.loft({{{0,.16f,-.11f},.25f,.23f},{{0,.49f,-.11f},.73f,.62f},
            {{0,1.13f,-.07f},.94f,.88f},{{0,1.57f,-.11f},.79f,.74f},
            {{0,1.92f,-.13f},.57f,.49f},{{0,2.26f,-.16f},.54f,.48f}},X,Z,9,Amethyst,.24f);
    for(int i=0;i<10;++i) {
        const Vec r=spoke((i+.5f)*2*Pi/10),t=glm::cross(Y,r);
        s.loft({{r*.38f+Vec{0,.28f,-.1f},.045f,.05f},
                {r*.82f+Vec{0,.84f,-.08f},.20f,.13f},
                {r*.87f+Vec{0,1.24f,-.07f},.17f,.15f},
                {r*.62f+Vec{0,1.69f,-.11f},.075f,.09f}},t,r,5,i%2?Sinew:Chitin,.18f);
        shard(s,r*.61f+Vec{0,1.78f,-.07f},r*.97f+Vec{0,1.11f,-.075f},t,.135f,.095f,
              i%2?ShellSide:Pearl);
    }
    for(int i=0;i<4;++i) {
        const float k=i%2?1.f:-1.f, f=i<2?1.f:-1.f;
        const Vec hip{k*.64f,1.37f,f*.34f-.07f}, knee{k*.86f,.76f,f*.48f-.08f};
        const Vec toe{k*.66f,.04f,f*.57f-.064f};
        s.joint=RootLeg+i;
        s.limb(hip,knee,.172f,.151f,Root);
        shard(s,hip+Y*.065f,knee-Y*.19f,X,.16f,.194f,Shell);
        s.limb(knee,toe,.103f,.12f,ShellSide);
        shard(s,toe+Y*.4f,toe,X,.085f,.073f,Ivory);
    }
    s.joint=Mantle;
    s.loft({{{0,1.6f,-.20f},.41f,.36f},{{0,2.13f,-.19f},.81f,.63f},
            {{0,2.53f,-.15f},.86f,.68f},{{0,2.96f,-.21f},.63f,.47f},
            {{.04f,3.23f,-.16f},.29f,.21f}},X,Z,8,Chitin,.24f);
    for(int i=0;i<7;++i) {
        const float a=(i-3)*.70f;
        const Vec r=spoke(a), t=glm::cross(Y,r);
        const float top=3.32f-.04f*(i%3);
        s.loft({{r*.82f+Vec{0,2.42f,-.13f},.19f,.068f},
                {r*.72f+Vec{0,2.79f,-.16f},.255f,.093f},
                {r*.41f+Vec{0,3.09f,-.14f},.12f,.10f},
                {r*.26f+Vec{0,top,-.18f},.017f,.021f}},t,r,5,i%2?Shell:Pearl);
    }
    s.joint=Gland;
    const Vec r=crystalCombat::SpawnerCoreRadii;
    s.z({{broodEye-Z*r.z,r.x*.79f,r.y*.8f},{broodEye,r.x,r.y},
         {broodEye+Z*.165f,.486f,.53f},{broodEye+Z*.208f,.32f,.34f},
         {broodEye+Z*.244f,.168f,.19f}},Lacuna,9);
    for(int i=0;i<3;++i) {
        // The last surviving facet is dead centre. Each stands clear of
        // the convex socket, even under the slight upward viewing angle.
        s.channel=FirstMark+i;
        const float k=i==0?-1.f:i==1?1.f:0.f;
        const auto eye=broodEye+Vec{k*.287f,0,i==2?.314f:.282f};
        const float h=i==2?.446f:.35f;
        s.loft({{eye-Y*h-Z*.096f-X*(.043f*k),.019f,.02f},
                {eye-Y*.145f,.115f,.042f},{eye+Y*.102f,.118f,.051f},
                {eye+Y*h-Z*.104f-X*(.027f*k),.017f,.017f}},X,Z,6,Crystal);
    }
    s.channel=Surface;
    for(int i=0;i<2;++i) {
        const float k=i?1.f:-1.f;
        s.joint=Shutter+i;
        s.loft({{{k*.61f,1.69f,.39f},.14f,.12f},{{k*.51f,2.04f,.64f},.265f,.235f},
                {{k*.42f,2.51f,.697f},.347f,.28f},{{k*.35f,2.83f,.534f},.207f,.17f},
                {{k*.45f,3.10f,.25f},.061f,.065f}},X,Z,6,Shell,.18f);
        shard(s,{k*.53f,2.63f,.821f},{k*.31f,1.91f,.817f},X,.121f,.115f,Ivory);
    }
}

int poseSpawner(const CharacterView& c,float time,Pose& m) {
    const float p=c.attackProgress, beat=std::sin(2.9f*time+c.phase);
    const float pulse=phase(c,AttackPhase::Windup)?smooth(p):0;
    const float shock=phase(c,AttackPhase::Interrupted)?1-smooth(p):0;
    m[Sac]=anchoredScale({0,.45f,0},{1+.02f*beat,1+.035f*beat-.11f*shock,1+.025f*beat});
    m[Mantle]=hinge(broodEye,.070f*shock-.04f*pulse,X);
    m[Gland]=Mat(1);
    for(int i=0;i<2;++i) {
        const float k=i?1.f:-1.f;
        const float open=phase(c,AttackPhase::Windup)?.54f+.10f*smooth(4*p):0;
        m[Shutter+i]=m[Mantle]*hinge({k*.65f,2.22f,.44f},k*open,Y);
    }
    for(int i=0;i<4;++i) {
        const float step=(i==0||i==3?1.f:-1.f)*std::sin(time*5.6f+c.phase)*c.movement;
        m[RootLeg+i]=glm::translate(Mat(1),Vec{0,.075f*std::max(step,0.f),step*.115f});
    }
    return BroodJoints;
}

// A low, broad limpet foot and three helical spires enclose a floating
// pulse seed. The spires slide apart while the foot remains planted.
enum Turret { FootRing, Seed, Needle, TurretJoints=Needle+3 };
void buildAnchor(Sculpt& s) {
    s.joint=FootRing;
    s.loft({{{0,.021f,0},.57f,.57f},{{0,.29f,0},1.04f,1.04f},
            {{0,.52f,0},1.005f,1.005f},{{0,.83f,0},.65f,.65f},
            {{0,1.02f,0},.40f,.40f}},X,Z,9,Chitin,.12f);
    for(int i=0;i<9;++i) {
        const auto r=spoke(i*2*Pi/9),t=glm::cross(Y,r);
        s.loft({{r*1.204f+Y*.025f,.045f,.02f},{r*.90f+Y*.213f,.288f,.122f},
                {r*.69f+Y*.62f,.19f,.115f},{r*.51f+Y*.94f,.079f,.064f}},t,r,5,
                i%3?ShellSide:Ivory);
        s.channel=Organ;
        shard(s,r*.74f+Y*.60f,r*1.106f+Y*.19f,t,.066f,.064f,Crystal);
        s.channel=Surface;
    }
    s.joint=Seed;
    s.loft({{Y*.81f,.03f,.035f},{Y*1.42f,.51f,.50f},{Y*1.62f,.49f,.46f},
            {Y*2.28f,.041f,.042f}},X,Z,7,Amethyst,.2f);
    s.channel=Organ;
    for(int i=0;i<6;++i) {
        const auto r=spoke(i*Pi/3),t=glm::cross(Y,r);
        s.loft({{r*.13f+Y*1.02f,.03f,.042f},{r*.48f+Y*1.47f,.183f,.076f},
                {r*.38f+Y*1.74f,.120f,.062f},{r*.094f+Y*2.18f,.018f,.013f}},
               t,r,4,Vein);
    }
    s.channel=Surface;
    for(int i=0;i<3;++i) {
        s.joint=Needle+i;
        const auto r=spoke(Pi+i*2.f*Pi/3), t=glm::cross(Y,r);
        s.loft({{r*.58f+Y*.63f,.31f,.19f},{r*.70f+Y*1.15f,.24f,.165f},
                {r*.66f+t*.11f+Y*1.76f,.124f,.098f},{r*.46f+t*.13f+Y*2.25f,.205f,.112f},
                {r*.19f+Y*(2.63f+.058f*i),.023f,.018f}},t,r,5,Shell);
        shard(s,r*.79f+Y*1.08f,r*.49f+t*.15f+Y*2.28f,t,.081f,.062f,CrystalDark);
        shard(s,r*.47f+t*.12f+Y*2.18f,r*.135f+Y*2.69f,t,.118f,.067f,Ivory);
    }
}
int poseAnchor(const CharacterView& c,float time,Pose& m) {
    const float p=c.attackProgress;
    const float wind=phase(c,AttackPhase::Windup)?smooth(p):0;
    const float kick=phase(c,AttackPhase::Recovery)?1-smooth(p*7.f):0;
    m[Seed]=glm::rotate(glm::translate(Mat(1),Y*(.044f*std::sin(time*2+c.phase)+.105f*wind-.14f*kick)),
                        time*.82f+c.phase+wind*Pi,Y);
    for(int i=0;i<3;++i) {
        auto r=spoke(Pi+i*2.f*Pi/3);
        m[Needle+i]=hinge(r*.63f+Y*.73f,.258f*wind-.065f*kick,glm::cross(Y,r));
    }
    return TurretJoints;
}

// Compact diving parasite. Backward hooks and doubled pinions distinguish its
// silhouette from a Veil Ray. Each shoulder socket is a remaining interrupt hit.
enum Diver { Thorax, Beak, Fin, DiverJoints=Fin+2 };
void buildHarrier(Sculpt& s) {
    s.joint=Thorax;
    s.z({{{0,.54f,-.81f},.062f,.042f},{{0,.58f,-.44f},.34f,.38f},
         {{0,.64f,-.08f},.482f,.507f},{{0,.61f,.29f},.46f,.397f},
         {{0,.52f,.59f},.218f,.234f}},Chitin,8);
    shard(s,{0,.75f,.28f},{0,1.19f,-.35f},X,.219f,.138f,Pearl);
    s.channel=Organ;
    shard(s,{0,.54f,.57f},{0,.08f,-.06f},X,.136f,.15f,Amethyst);
    s.channel=Surface;
    for(int i=0;i<2;++i) {
        const float k=i?1.f:-1.f;
        s.joint=Thorax;
        s.z({{{k*.21f,.65f,-.49f},.12f,.20f},{{k*.23f,.81f,-.11f},.21f,.272f},
             {{k*.191f,.784f,.38f},.184f,.171f},{{k*.052f,.53f,.73f},.038f,.05f}},Shell,6);
        s.channel=FirstMark+i;
        shard(s,{k*.326f,.794f,.415f},{k*.093f,.519f,.678f},Y,.102f,.068f,Vein);
        s.channel=Surface;
        s.joint=Fin+i;
        s.loft({{{k*.29f,.69f,.036f},.303f,.16f},{{k*.648f,.77f,.02f},.326f,.175f},
                {{k*.95f,.70f,-.145f},.228f,.121f},{{k*1.013f,.558f,-.404f},.105f,.081f},
                {{k*.76f,.489f,-.631f},.029f,.028f}},Z,Y,5,Amethyst);
        shard(s,{k*.359f,.755f,.313f},{k*1.041f,.77f,-.147f},Z,.13f,.105f,Ivory);
        shard(s,{k*.965f,.757f,-.074f},{k*.762f,.476f,-.656f},X,.108f,.094f,Pearl);
        shard(s,{k*.406f,.574f,-.085f},{k*.642f,.474f,-.618f},X,.145f,.083f,ShellSide);
        s.channel=Organ;
        shard(s,{k*.492f,.643f,.254f},{k*.958f,.559f,-.212f},Z,.069f,.055f,Crystal);
        s.channel=Surface;
        s.joint=Beak;
        shard(s,{k*.177f,.49f,.316f},{k*.073f,.271f,.795f},X,.081f,.095f,Shell);
    }
}
int poseHarrier(const CharacterView& c,float time,Pose& m) {
    const float p=c.attackProgress;
    const float dive=phase(c,AttackPhase::Attack)?1.f:0;
    const float rest=phase(c,AttackPhase::Recovery)?1-smooth((p-.64f)*3.f):0;
    const float broken=phase(c,AttackPhase::Interrupted)?1-smooth(p):0;
    const float tense=phase(c,AttackPhase::Windup)?smooth(p*3):0;
    const float stroke=std::sin(time*15.f+c.phase)*(1.f-std::max({dive,rest,broken,tense}));
    m[Thorax]=hinge({0,.61f,0},.153f*dive-.08f*tense+.065f*broken,X)*
              anchoredScale({0,.05f,0},{1,1-.091f*rest,1});
    m[Beak]=m[Thorax]*hinge({0,.49f,.31f},.13f*tense-.125f*dive,X);
    for(int i=0;i<2;++i) {
        const float k=i?1.f:-1.f;
        m[Fin+i]=m[Thorax]*hinge({k*.32f,.68f,0},k*(.132f*stroke+.17f*tense-.25f*rest-.20f*broken),Z);
    }
    return DiverJoints;
}

// A broken egg with four feet and two snapping valves; the body never leaves
// the true bite centre during the short stationary windup.
enum Nymph { Egg, Valve, Claw=Valve+2, NymphJoints=Claw+4 };
void buildHatchling(Sculpt& s) {
    s.joint=Egg;
    s.loft({{{0,.12f,0},.15f,.116f},{{0,.33f,-.03f},.32f,.31f},
            {{0,.54f,-.04f},.279f,.27f},{{0,.72f,-.04f},.08f,.093f}},X,Z,6,Chitin);
    s.channel=Organ;
    s.z({{{0,.42f,.16f},.12f,.14f},{{0,.44f,.27f},.159f,.19f},
         {{0,.41f,.344f},.082f,.081f}},Crystal,6);
    s.channel=Surface;
    for(int i=0;i<2;++i) {
        const float k=i?1.f:-1.f;
        s.joint=Valve+i;
        s.loft({{{k*.091f,.22f,.259f},.054f,.044f},{{k*.184f,.39f,.14f},.136f,.20f},
                {{k*.149f,.577f,.064f},.128f,.222f},{{k*.110f,.758f,-.051f},.07f,.102f},
                {{k*.095f,.799f,-.127f},.015f,.016f}},X,Z,5,i?Pearl:Shell,.11f);
        shard(s,{k*.146f,.521f,.273f},{k*.027f,.33f,.37f},X,.075f,.047f,Ivory);
    }
    for(int i=0;i<4;++i) {
        const float k=i%2?1.f:-1.f, d=i<2?1.f:-1.f;
        s.joint=Claw+i;
        const Vec leg{k*.296f,.233f,d*.143f};
        s.limb({k*.137f,.36f,d*.056f},leg,.069f,.061f,Sinew,5);
        shard(s,leg,{k*.258f,.018f,d*.228f},X,.063f,.061f,ShellSide);
    }
}
int poseHatchling(const CharacterView& c,float time,Pose& m) {
    const float p=c.attackProgress;
    const float wind=phase(c,AttackPhase::Windup)?smooth(p*2.5f):0;
    const float strike=phase(c,AttackPhase::Recovery)?1-smooth(p*6.f):0;
    const float step=phase(c,AttackPhase::Approach)?std::sin(time*19+c.phase)*c.movement:0;
    m[Egg]=anchoredScale({0,.10f,0},{1,1-.14f*wind-.043f*std::abs(step),1});
    for(int i=0;i<2;++i) {
        const float k=i?1.f:-1.f;
        m[Valve+i]=m[Egg]*hinge({k*.15f,.46f,.05f},k*(.36f*wind-.093f*strike),Y);
    }
    for(int i=0;i<4;++i) {
        const float stride=(i==0||i==3?1.f:-1.f)*step;
        m[Claw+i]=glm::translate(Mat(1),{0,.048f*std::max(stride,0.f),.051f*stride});
    }
    return NymphJoints;
}
