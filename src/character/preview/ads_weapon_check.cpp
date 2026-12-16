// Current procedural rifle and missing-config fallback: ADS/depth/state regression.
// Run from repo root. argv[1] is an existing output directory for PPM evidence.
#include "character/character_presentation.h"
#include "character/weapon_asset.h"
#include "character/procedural_rifle.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace silic2;
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
namespace silic2 {
struct CharacterGeometryProbe {
    static void cpu(CharacterPresentation& p) {
        const auto rifle=buildProceduralRifle();
        require(rifle.proceduralMaterial&&rifle.localBloom,"new pure procedural material");
        require(rifle.manifestPath.empty(),"no external model manifest");
        for(const auto& part:rifle.model.parts)require(part.texture.empty(),"no external texture");
        FirstPersonView fp;fp.aimBlend=1;p.update(0,fp);
        require(p.playerState.aimBlend==1&&p.time==0,"zero-delta ADS state sync");
        p.reset();require(p.playerState.aimBlend==0,"reset clears sighted state");
    }
    static void recoil(CharacterPresentation& p){p.recoil=1;p.slideBlend=1;}
};
}

static void resizeTarget(GLuint color,GLuint depth,int width,int height) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,color);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
    glBindRenderbuffer(GL_RENDERBUFFER,depth);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,width,height);
    require(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE,"world FBO");
    glViewport(0,0,width,height);
    glScissor(0,0,width,height);
}

// Render both presets at the same pose. Bright blue is the difficult case:
// the original centre can disappear against the luminous Crystal spire.
static void checkCrystalContrast(CharacterPresentation& p,GLuint color,GLuint depth) {
    using RGB=std::array<unsigned char,3>;
    struct View { int width,height; float aspect; };
    struct Pose { float aim; int hz; };
    constexpr View views[]={{640,400,16.f/9.f},{640,400,21.f/9.f},{960,600,1.6f}};
    constexpr Pose poses[]={{0,0},{1,0},{1,30},{1,60},{1,144},{1,240}};
    for(const auto& view:views) {
        const int w=view.width,h=view.height;
        resizeTarget(color,depth,w,h);
        const auto projection=glm::perspective(glm::radians(32.f),view.aspect,.05f,100.f);
        std::vector<float> before(w*h),after(w*h);
        std::vector<RGB> base(w*h),crystal(w*h),repeat(w*h);
        for(float overscan:{1.f,1.08f}) for(const auto& [aim,hz]:poses) {
            p.reset();
            FirstPersonView fp;fp.aimBlend=aim;fp.sliding=hz>0;fp.speed=hz>0?10.f:0.f;
            p.update(.1f,fp);
            // Follow the real frame order, including recoil decay before render.
            if(hz) {p.onPrimaryShot();p.update(1.f/hz,fp);}
            auto capture=[&](bool contrast,std::vector<RGB>& pixels) {
                glDepthMask(GL_TRUE);glClearDepth(.63);glClearColor(.28f,.54f,.76f,1);
                glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glDepthMask(GL_FALSE);
                glReadPixels(0,0,w,h,GL_DEPTH_COMPONENT,GL_FLOAT,before.data());
                p.renderFirstPerson(projection,overscan,contrast);
                glReadPixels(0,0,w,h,GL_DEPTH_COMPONENT,GL_FLOAT,after.data());
                glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
                require(before==after&&glGetError()==GL_NO_ERROR,"contrast depth and GL state");
            };
            capture(false,base);capture(true,crystal);capture(false,repeat);
            require(base==repeat,"switching back changed legacy frame");
            p.update(0,fp);capture(true,repeat);
            require(crystal==repeat,"paused contrast changed");
            if(!aim) {require(base==crystal,"hip frame changed");continue;}

            // Only the four-neighbour perimeter may change. The core and all
            // other pixels, including the rest of the model, must be identical.
            auto blue=[](RGB c){return c[2]>248&&c[1]>175&&c[0]<115;};
            int count=0,dx=0,dy=0;
            for(int i=0;i<w*h;++i) {
                const int x=i%w-w/2,y=i/w-h/2;
                const bool central=x>=-6&&x<6&&y>=-6&&y<6;
                if(central&&blue(base[i])) {++count;dx+=2*x+1;dy+=2*y+1;}
                const bool edge=central&&!blue(base[i])&&(blue(base[i-1])||blue(base[i+1])||
                                                          blue(base[i-w])||blue(base[i+w]));
                if(edge) require(crystal[i][0]<=6&&crystal[i][1]<=11&&crystal[i][2]<=22,"rim gap");
                else require(base[i]==crystal[i],"non-rim pixel changed");
            }
            require(count>=4&&count<=24&&dx==0&&dy==0,"off-centre or missing ADS core");
        }
    }
}

int main(int argc,char** argv) {
    const std::filesystem::path out=argc>1?argv[1]:"/tmp/silic2-ads-art";
    std::filesystem::create_directories(out);
    const auto lens=glm::perspective(glm::radians(70.f),1.6f,.05f,100.f);
    for(int i=0;i<100;++i) {
        const auto root=firstPersonWeaponRoot(i*.3f,10,true,(i%11)/10.f,(i%9)/8.f,1);
        const auto dot=lens*root*glm::vec4(0,.095f,.114f,1);
        require(std::abs(dot.x/dot.w)<1e-6f&&std::abs(dot.y/dot.w)<1e-6f,
                "ADS dot remains on camera forward through bob/slide/recoil");
    }
    require(glfwInit(),"GLFW");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
    glfwWindowHint(GLFW_VISIBLE,GL_FALSE);
    auto* window=glfwCreateWindow(480,300,"KINETIC crystal-dot acceptance",nullptr,nullptr);require(window,"window");
    glfwMakeContextCurrent(window);require(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress),"GLAD");
    GLuint fbo,color,depth;
    glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glGenTextures(1,&color);glBindTexture(GL_TEXTURE_2D,color);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color,0);
    glGenRenderbuffers(1,&depth);glBindRenderbuffer(GL_RENDERBUFFER,depth);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);
    for(int fallback=0;fallback<2;++fallback) {
        resizeTarget(color,depth,480,300);
        CharacterPresentation p;CharacterGeometryProbe::cpu(p);
        require(p.init(fallback?"/missing/handless-fallback.json":"res/config/weapon_presentation.json"),"presentation init");
        for(int frame=0;frame<4;++frame) {
            p.reset();FirstPersonView fp;fp.aimBlend=frame==0?0:frame==1?.5f:1;
            fp.speed=frame==3?10:0;fp.sliding=frame==3;p.update(.1f,fp);
            if(frame==3)CharacterGeometryProbe::recoil(p);
            glDepthMask(GL_TRUE);glClearDepth(.63);glClearColor(.055f,.075f,.10f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            // World fixture: ground checker remains visible through the optic.
            glEnable(GL_SCISSOR_TEST);
            for(int y=0;y<300;y+=30)for(int x=0;x<480;x+=30)if((x/30+y/30)%2){
                glScissor(x,y,30,30);glClearColor(.075f,.105f,.13f,1);glClear(GL_COLOR_BUFFER_BIT);
            }
            glScissor(0,0,480,300);
            glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glEnable(GL_CULL_FACE);glDepthMask(GL_FALSE);glDepthFunc(GL_GEQUAL);
            glBlendFuncSeparate(GL_ONE,GL_ZERO,GL_ZERO,GL_ONE);glBlendEquationSeparate(GL_FUNC_REVERSE_SUBTRACT,GL_FUNC_ADD);
            glActiveTexture(GL_TEXTURE3);
            std::vector<float> before(480*300),after(480*300);glReadPixels(0,0,480,300,GL_DEPTH_COMPONENT,GL_FLOAT,before.data());
            p.renderFirstPerson(glm::perspective(glm::radians(32.f),1.6f,.05f,100.f));
            glReadPixels(0,0,480,300,GL_DEPTH_COMPONENT,GL_FLOAT,after.data());require(before==after,"world depth untouched");
            require(!glIsEnabled(GL_DEPTH_TEST)&&glIsEnabled(GL_BLEND)&&glIsEnabled(GL_CULL_FACE)&&glIsEnabled(GL_SCISSOR_TEST),"enable state restored");
            GLint state;glGetIntegerv(GL_ACTIVE_TEXTURE,&state);require(state==GL_TEXTURE3,"texture state restored");
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&state);require(GLuint(state)==fbo,"FBO restored");
            glGetIntegerv(GL_BLEND_EQUATION_RGB,&state);require(state==GL_FUNC_REVERSE_SUBTRACT,"blend state restored");
            std::vector<unsigned char> image(480*300*3);glReadPixels(0,0,480,300,GL_RGB,GL_UNSIGNED_BYTE,image.data());
            if(frame>=2) {
                int blue=0;double sumX=0,sumY=0;
                for(int y=146;y<154;++y)for(int x=236;x<244;++x){const auto n=(y*480+x)*3;
                    if(image[n+2]>240&&image[n+1]>160&&image[n]<130){++blue;sumX+=x+.5;sumY+=y+.5;}}
                require(blue>=2&&blue<=16,"visible compact emissive crystal-blue dot");
                require(std::abs(sumX/blue-240)<.01&&std::abs(sumY/blue-150)<.01,"rendered crystal-blue dot centered exactly");
                std::cout<<(fallback?"fallback":"actual")<<" frame="<<frame<<" blue="<<blue<<" center="<<sumX/blue<<","<<sumY/blue<<"\n";
            }
            std::ofstream f(out/((fallback?"fallback-":"actual-")+std::to_string(frame)+".ppm"),std::ios::binary);
            f<<"P6\n480 300\n255\n";for(int y=299;y>=0;--y)f.write((char*)image.data()+y*480*3,480*3);
            require(glGetError()==GL_NO_ERROR,"no GL errors");
        }
        checkCrystalContrast(p,color,depth);
        p.shutdown();require(glGetError()==GL_NO_ERROR,"clean shutdown");
    }
    glDeleteRenderbuffers(1,&depth);glDeleteTextures(1,&color);glDeleteFramebuffers(1,&fbo);glfwDestroyWindow(window);glfwTerminate();
    std::cout<<"ADS art: 100 pose alignments, actual/fallback hip-transition-ADS-slide/recoil, state/depth, zero-delta/reset passed.\n";
    std::cout<<"Crystal contrast passed: 72 preset comparisons, stable cores, edges, pause and switch-back.\n";
}
