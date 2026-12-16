#version 330 core
// A cut, six-sided seed. Crystal instances supply pose and light only.
layout(location=0) in vec4 center;
layout(location=1) in vec4 face;
uniform mat4 viewProjection;
out vec3 facetColor;

const vec2 rim[6]=vec2[6](
    vec2(1,0),vec2(.5,.8660254),vec2(-.5,.8660254),
    vec2(-1,0),vec2(-.5,-.8660254),vec2(.5,-.8660254));
const ivec3 cut[4]=ivec3[4](
    ivec3(0,2,1),ivec3(1,2,4),ivec3(1,4,3),ivec3(5,3,4));

void main(){
    int side=gl_VertexID/12;
    int triangle=(gl_VertexID/3)%4;
    mat2 rotation=mat2(face.xy,vec2(-face.y,face.x));
    vec2 a=rotation*rim[side], b=rotation*rim[(side+1)%6];
    vec3 points[6]=vec3[6](
        vec3(0,1,0),vec3(a.x*.82,.34,a.y*.82),vec3(b.x*.82,.34,b.y*.82),
        vec3(a.x,.12,a.y),vec3(b.x,.12,b.y),vec3(0,-1,0));
    vec3 p=points[cut[triangle][gl_VertexID%3]];
    gl_Position=viewProjection*vec4(center.xyz+vec3(p.x,p.y*center.w,p.z),1);

    // Hard facets around a mint core keep the pickup distinct from blue fire.
    vec2 n=normalize(a+b);
    float sun=.5+.5*dot(n,vec2(.6,-.8));
    float shard=mix(.45,.97,sun);
    vec3 body=mix(vec3(.028,.28,.62),vec3(.012,.94,.78),smoothstep(-1.,.20,p.y));
    vec3 bevel=vec3(.42,.92,.95);
    vec3 stone=triangle==3 ? body*shard : triangle==0 ? mix(body,bevel,.57)*shard : bevel;
    float flash=pow(max(dot(n,vec2(-.8,-.6)),0.),12.);
    // Lift the crown and central facets against the bright spire. Let the
    // lower tip and expiration pulse keep their original dark contrast.
    vec3 tone=mix(stone,vec3(.78,.99,1.),.18*face.w+.50*flash);
    tone*=1.+vec3(.20,.25,.28)*smoothstep(-1.,.12,p.y);
    facetColor=face.z*min(tone,vec3(.78,.975,.99));
}
