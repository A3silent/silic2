#version 330 core
layout(location = 0) in vec3 vertex;
layout(location = 1) in vec3 facetNormal;
layout(location = 2) in vec3 albedo;
layout(location = 3) in float joint;
layout(location = 4) in float channel;
uniform mat4 projectionView;
uniform mat4 root;
uniform mat4 pose[32];
uniform vec2 attackLight; // organ heat, wing gathering progress or foreleg lock
uniform float hit;
uniform int coreHits;
out vec3 normal, pigment, restPosition;
flat out float pulse, shellFlash;
void main() {
    mat4 transform = root * pose[int(joint)];
    normal = transpose(inverse(mat3(transform))) * facetNormal;
    restPosition = vertex;
    pigment = albedo;
    int organ = int(channel);
    // Match the sculpt channels. The three apertures are shielded from the
    // cold hit flash, so even consecutive hits cannot relight a spent mark.
    pulse = 0.;
    if (organ == 1) pulse = attackLight.x;
    if (organ >= 2 && organ <= 4 && organ-2 >= coreHits)
        pulse = .98 * step(.01,attackLight.x);
    if (organ == 5) {
        float wave = attackLight.y + abs(vertex.x) * .44;
        pulse = attackLight.x * (.33 + .67 * smoothstep(.56,.93,wave));
    }
    if (organ == 6) pulse = attackLight.y;
    shellFlash = organ == 0 ? hit * .68 : 0.;
    gl_Position = projectionView * transform * vec4(vertex, 1.0);
}
