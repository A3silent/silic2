namespace {
// A changing crystal cross section. Split the dorsal surface into a narrow
// bevel and two different planes; the visible spine carries a recessed vein.
struct BladeRing { float z,x,y,w,h; };
void blade(Builder& b,float sign,std::initializer_list<BladeRing> rings,float glow) {
    std::array<glm::vec3,6> last{};
    std::vector<glm::vec3> ridge;
    for(const auto& r:rings) {
        const glm::vec3 c(sign*r.x,r.y,r.z);
        const glm::vec3 x(sign*r.w,0,0),y(0,r.h,0);
        const std::array<glm::vec3,6> current{c+y,c+x*.84f+y*.52f,c+x-y*.08f,
                                               c+x*.23f-y,c-x*.78f-y*.39f,c-x+y*.25f};
        for(int i=0;i<6;++i) {
            const auto j=(i+1)%6;
            if(ridge.empty()) b.tri(c,current[i],current[j],Edge);
            else {
                constexpr size_t tint[]={Facet,Edge,Armor,Cavity,Armor,Facet};
                b.quad(last[i],current[i],current[j],last[j],tint[i]);
            }
            if(ridge.size()+1==rings.size()) b.tri(c,current[j],current[i],i%2?Facet:Armor);
        }
        last=current;
        ridge.push_back(c+y+glm::vec3(0,.00045f,0));
    }
    if(glow<=0) return;
    b.ribbon(ridge,glow*1.7f,{0,1,0},EnergyReflect);
    for(auto& p:ridge) p.y+=.00035f;
    b.ribbon(ridge,glow,{0,1,0},Energy);
    for(auto& p:ridge) p.y+=.00023f;
    b.ribbon(ridge,glow*.38f,{0,1,0},Core);
}

WeaponAsset scatterCrown() {
    Builder b;
    // A squat bloom of six articulated petals. Each encloses a different
    // depth of blue crystal. The two halves close around the charged bud.
    b.plate({{-.294f,.009f},{-.204f,.046f},{.050f,.043f},{.157f,.016f},
             {.24f,-.053f},{.028f,-.105f},{-.235f,-.062f}},.054f,.008f,Armor,.004f);
    b.plate({{.06f,.016f},{.124f,.047f},{.23f,.021f},{.320f,-.032f},
             {.288f,-.113f},{.146f,-.087f}},.038f,.006f,Armor,.004f);
    for(float k:{-1.f,1.f}) {
        for(int i=0;i<3;++i) {
            const float d=i*.028f, h=-i*.035f;
            b.joint={k*(1.f-.20f*i),1};
            blade(b,k,{{-.371f+d,.098f-d,.034f+h,.007f,.006f},
                       {-.263f+d,.107f-d*.4f,.031f+h,.027f,.021f},
                       {-.145f+d,.093f-d*.4f,.020f+h,.036f,.030f},
                       {-.038f+d,.073f-d*.4f,.005f+h,.024f,.028f},
                       {.029f+d,.044f,-.009f+h,.011f,.009f}},.0068f);
        }
        b.joint={k*.48f,1};
        blade(b,k,{{-.326f,.054f,.017f,.006f,.009f},{-.198f,.046f,.042f,.024f,.019f},
                   {-.112f,.045f,.023f,.031f,.031f},{-.034f,.028f,.005f,.022f,.021f}},.007f);
        b.joint={0,1};
        for(int i=0;i<3;++i) {
            const float z=.024f+.066f*i, d=.004f*i;
            blade(b,k,{{z-.086f,.066f-d,.035f,.005f,.006f},
                       {z,.063f-d,.016f,.024f,.028f},
                       {z+.069f,.050f-d,-.004f,.018f,.027f},
                       {z+.129f,.033f,-.03f,.012f,.013f}},.005f);
        }
        // Paired aft crescents, a broad Y silhouette even when sighted.
        blade(b,k,{{.079f,.021f,.018f,.009f,.009f},{.134f,.048f,.038f,.019f,.015f},
                   {.199f,.054f,.025f,.026f,.027f},{.263f,.036f,.018f,.021f,.029f},
                   {.313f,.011f,-.025f,.009f,.009f}},.0073f);
        b.ribbon({{k*.089f,.01f,-.03f},{k*.074f,-.045f,.061f},{k*.070f,-.021f,.175f},
                  {k*.059f,-.031f,.243f},{k*.045f,-.069f,.29f}},.006f,{k,0,0},Energy);
    }
    blade(b,1,{{-.325f,0,.025f,.003f,.003f},{-.159f,0,.036f,.019f,.015f},
               {.045f,0,.022f,.031f,.011f}},.008f);
    for(int i=0;i<3;++i) {
        const float z=.146f+i*.038f,y=.045f-i*.007f;
        b.ribbon({{-.032f,y,z},{0,y+.007f,z+.023f},{.032f,y,z}},.005f,{0,1,0},Energy);
    }
    sight(b);
    auto asset=b.finish();
    asset.muzzle={0,-.004f,-.359f};
    return asset;
}

WeaponAsset railFork() {
    Builder b;
    b.parts[Energy].baseColorFactor={.36f,.60f,1.f,1};
    b.parts[Core].baseColorFactor={.80f,.95f,1.f,1};
    b.plate({{-.62f,-.014f},{-.32f,.02f},{.018f,.052f},{.183f,.019f},
             {.316f,-.027f},{.310f,-.106f},{.08f,-.07f},{-.49f,-.045f}},.019f,.004f,Armor,.003f);
    // A narrow floating spine with negative space between two long tines.
    // The bright channel remains visible from above and between their tips.
    blade(b,1,{{-.80f,0,.015f,.003f,.003f},{-.56f,0,.019f,.011f,.009f},
               {-.17f,0,.031f,.012f,.016f},{.046f,0,.025f,.016f,.01f}},.006f);
    for(float k:{-1.f,1.f}) {
        b.joint={k,1};
        blade(b,k,{{-.87f,.032f,.035f,.003f,.003f},{-.72f,.046f,.027f,.011f,.014f},
                   {-.47f,.055f,.015f,.015f,.022f},{-.22f,.054f,.024f,.015f,.029f},
                   {-.02f,.036f,.008f,.015f,.031f},{.075f,.021f,-.017f,.009f,.014f}},.0052f);
        for(int i=0;i<4;++i) {
            const float z=-.52f+i*.112f;
            blade(b,k,{{z-.075f,.052f,.027f,.003f,.004f},
                       {z-.019f,.055f,.032f,.018f,.017f},
                       {z+.033f,.049f,.008f,.015f,.024f},
                       {z+.076f,.038f,-.033f,.008f,.009f}},.0038f);
        }
        b.joint={0,1};
        blade(b,k,{{-.18f,.026f,.037f,.004f,.005f},{-.028f,.034f,.031f,.018f,.021f},
                   {.094f,.031f,.014f,.013f,.031f},{.169f,.021f,-.012f,.012f,.016f}},.004f);
        // Thin, swept rear prongs beside an exposed cooling channel.
        blade(b,k,{{.077f,.016f,.022f,.007f,.014f},{.134f,.020f,.047f,.012f,.013f},
                   {.218f,.026f,.051f,.016f,.017f},{.297f,.025f,.024f,.013f,.024f},
                   {.345f,.016f,-.053f,.010f,.026f}},.0045f);
        b.ribbon({{k*.049f,.010f,-.065f},{k*.048f,-.012f,.015f},{k*.041f,.011f,.12f},
                  {k*.042f,.028f,.215f},{k*.038f,.002f,.312f}},.005f,{k,0,0},Energy);
        // A floating pair of swept vanes slides into the existing forward
        // grooves before discharge. Silhouette and reflected light only.
        b.joint={k,2};
        blade(b,k,{{-.084f,.075f,-.012f,.003f,.004f},
                   {.026f,.086f,.009f,.010f,.012f},
                   {.128f,.106f,.034f,.013f,.015f},
                   {.194f,.098f,.032f,.009f,.012f},
                   {.235f,.076f,.003f,.003f,.004f}},0);
        b.ribbon({{k*.075f,-.007f,-.084f},{k*.086f,.022f,.026f},{k*.106f,.050f,.128f},
                  {k*.098f,.045f,.194f},{k*.076f,.008f,.235f}},.0056f,{0,1,0},Edge);
    }
    b.joint={0,1};
    for(int i=0;i<6;++i) {
        const float z=.136f+i*.027f, y=.038f-.005f*std::max(0,i-2);
        b.ribbon({{-.014f,y,z},{0,y+.006f,z-.008f},{.014f,y,z}},.004f,{0,1,0},Energy);
    }
    sight(b);
    auto asset=b.finish();
    asset.muzzle={0,.021f,-.832f};
    return asset;
}
}

WeaponAsset buildAscensionEmitter(Loadout loadout) {
    if(loadout==Loadout::ScatterCannon) return scatterCrown();
    if(loadout==Loadout::RailLance) return railFork();
    return buildProceduralRifle();
}
