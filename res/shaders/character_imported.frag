#version 330 core
in vec3 n;
in vec2 texcoord;
in vec3 localPosition;
in vec3 cameraPosition;
uniform sampler2D baseTexture;
uniform bool textured;
uniform vec4 baseColor;
uniform bool emissive;
uniform bool bloomSource;
uniform bool proceduralMaterial;
uniform vec4 energy; // windup, heat, surge, remaining special cooldown
out vec4 FragColor;
void main(){
    vec3 albedo=baseColor.rgb*(textured?texture(baseTexture,texcoord).rgb:vec3(1));
    vec3 normal=normalize(n);if(dot(normal,-cameraPosition)<0.0)normal=-normal;
    vec3 key=normalize(vec3(-.45,.86,.28));
    float diffuse=max(dot(normal,key),0.0);
    vec3 lit=albedo*(.40+.60*diffuse);
    if(proceduralMaterial&&!emissive){
        vec3 eye=normalize(-cameraPosition);
        float spec=pow(max(dot(normal,normalize(key+eye)),0.0),42.0);
        float rim=pow(1.0-max(dot(normal,eye),0.0),3.0);
        // Cold facet highlights and local blue spill keep the dark armor
        // legible beside its self-lit energy chambers and dorsal seams.
        float chamber=exp(-abs(localPosition.y+.005)*27.0)*exp(-abs(abs(localPosition.x)-.04)*35.0);
        chamber*=smoothstep(-.46,-.29,localPosition.z)*(1.0-smoothstep(.14,.23,localPosition.z));
        float dorsal=exp(-abs(localPosition.y-.05)*35.0)*exp(-abs(localPosition.x)*45.0);
        lit=albedo*(.48+.72*diffuse)+vec3(.28,.42,.55)*spec*.55+vec3(.035,.07,.10)*rim;
        lit+=vec3(.035,.14,.22)*(chamber*.9+dorsal*.65);
    }
    if(proceduralMaterial && bloomSource && texcoord.y>.5) {
        // The light front travels toward the tips. Keep orange exclusive to
        // enemy tells: overheated veins turn rose, charged veins turn white.
        float along=clamp((.33-localPosition.z)/1.14,0.,1.);
        float front=smoothstep(0.,.14,energy.x-along*.85);
        float cool=energy.w*smoothstep(.04,.21,localPosition.z);
        albedo*=1.-cool*.58;
        albedo=mix(albedo,vec3(.78,.98,1.),front*.96);
        albedo=mix(albedo,vec3(.74,.54,1.),energy.z*.92);
        albedo=mix(albedo,vec3(1.,.135,.35),energy.y*.93);
    }
    // Private target protocol: 0 = empty, .5 = opaque, 1 = opaque glow source.
    // The compositor reconstructs coverage; the reticle never enters bloom.
    FragColor=vec4(emissive?albedo:lit,bloomSource?1.0:.5);
}
