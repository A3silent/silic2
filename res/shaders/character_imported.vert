#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
uniform mat4 model;
uniform mat4 projection;
uniform bool proceduralMaterial;
uniform vec2 leafMotion;
uniform vec4 energy;
out vec3 n;
out vec2 texcoord;
out vec3 localPosition;
out vec3 cameraPosition;
void main() {
    n=transpose(inverse(mat3(model)))*normal;
    texcoord=uv;
    localPosition=position;
    // Signed leaf weights are only present on articulated crystal petals.
    // The common optic, including the dot and dark perimeter, is rigid.
    if(proceduralMaterial && uv.x!=0.) {
        if(uv.y>1.5) {
            float close=smoothstep(.05,.94,energy.x);
            localPosition.xz-=vec2(uv.x*.054,.108)*close;
        } else localPosition.xz+=vec2(uv.x,abs(uv.x))*leafMotion;
    }
    cameraPosition=(model*vec4(localPosition,1)).xyz;
    gl_Position=projection*model*vec4(localPosition,1);
}
