#version 330 core
in vec3 worldRay;
out vec4 FragColor;
uniform float phase;
uniform float time;
uniform float eclipse;
const float PI=3.14159265359;
float hash(vec3 p){return fract(sin(dot(p,vec3(127.1,311.7,74.7)))*43758.5453);}
float noise(vec3 p){vec3 a=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(mix(hash(a),hash(a+vec3(1,0,0)),f.x),mix(hash(a+vec3(0,1,0)),hash(a+vec3(1,1,0)),f.x),f.y),mix(mix(hash(a+vec3(0,0,1)),hash(a+vec3(1,0,1)),f.x),mix(hash(a+vec3(0,1,1)),hash(a+vec3(1,1,1)),f.x),f.y),f.z);}
float fbm(vec3 p){return .55*noise(p)+.28*noise(p*2.03)+.12*noise(p*4.13);}

// Mountain ridges close at north. Linear interpolation leaves angular cuts.
float ridge(float turn,float count,float seed){
 float u=turn*count;
 vec2 key=mod(floor(u)+vec2(0.,1.),count)+seed;
 vec2 samples=fract(sin(key*43.73)*1732.41);
 return mix(samples.x,samples.y,fract(u));
}

// Offset, height, half-width and rake for each eighth of the horizon, clockwise
// from north. Keep the north-east clear below the eye. The west has a broken
// fan, the south a pair of leaning peaks, and the east a broad tilted shelf.
const vec4 peaks[8]=vec4[8](
 vec4( .245,.092,.070,-.032), vec4(-.091,.156,.185, .074),
 vec4( .083,.263,.086,-.122), vec4(-.075,.096,.112,-.065),
 vec4(-.149,.193,.072, .105), vec4( .116,.128,.151,-.042),
 vec4(-.056,.202,.106, .132), vec4( .048,.228,.079,-.092));
const vec4 splinters[8]=vec4[8](
 vec4( .137,.052,.047, .024), vec4( .173,.113,.043,-.059),
 vec4(-.031,.128,.091,-.016), vec4( .229,.173,.060,-.057),
 vec4(-.013,.123,.059, .095), vec4(-.120,.066,.055,-.040),
 vec4(-.156,.149,.048,-.022), vec4(-.205,.124,.047, .066));

// A sheared prism with an uneven broken crown, a dark back, and a sliver of
// light on one edge. All distances are angular, independent of camera motion.
vec3 outcrop(vec3 behind,vec4 shape,vec2 p,float chips,float aa,vec3 light){
 float y=p.y/shape.y;
 if(y>1.08)return behind;
 float x=(p.x-shape.x-shape.w*y)*sign(shape.w)/shape.z;
 float slender=smoothstep(1.,3.,shape.y/shape.z);
 float side=(1.-(.13+.21*slender)*y-abs(x))*shape.z;
 float cut=(1.-y-max(.43*(x-.28),-(.17+.15*slender)*(x-.28)))*shape.y;
 float edge=min(cut,side)+chips*.005;
 if(edge< -aa)return behind;
 float seam=x-.20-.095*y+chips*.07;
 float cap=step(cut,shape.y*(.17-.12*x));
 // The lower face is fractured obliquely across the long crystal grain.
 float fracture=y+.23*x-.48+.10*chips;
 float plane=.11+.20*step(0.,seam)+.27*cap;
 plane+=.09*step(x,-.54-.14*y)+.07*step(fracture,0.);
 float bevel=1.-smoothstep(.001,.0045+aa,edge);
 float glint=1.-smoothstep(.0005,.002+aa,abs(seam)*shape.z);
 float facets=plane+.11*chips+(glint+bevel)*(.44+.58*chips);
 facets*=.56+.44*smoothstep(.0,.065,abs(fracture));
 vec3 stone=vec3(.007,.015,.030)+light*clamp(facets,0.,.95)*smoothstep(.0,.64,y);
 return mix(behind,stone,smoothstep(-aa,aa,edge));
}

vec3 horizonMist(vec3 sky,vec3 d,float aa){
 float h=d.y;
 if(h<-.05 || h>.38)return sky;
 float turn=fract(atan(d.x,-d.z)/(2.*PI)+1.);
 float mass=ridge(turn,19.,3.);
 float ledge=ridge(turn,75.,32.);
 float chips=ridge(turn,311.,121.)+.42*ridge(turn,685.,13.)-.71;
 float farEdge=.015+.068*mass+.048*ledge+.023*chips;
 float nearEdge=.014+.050*ridge(turn,43.,7.)+.026*chips;
 float uneven=.026*(mass-.5)+.012*(ledge-.5);
 // A single cold front travels up through the haze and settles to indigo.
 float sweep=smoothstep(-.073,.073,phase*.49-.10-h+uneven);
 float crest=4.*sweep*(1.-sweep);
 vec3 mist=mix(vec3(.035,.090,.156),vec3(.088,.085,.232),sweep);
 mist+=vec3(.022,.077,.103)*crest;
 float veil=1.-smoothstep(.018,.225+.080*sweep+uneven,h);
 vec3 color=sky+mist*(.28+.38*mass+.14*ledge)*veil*veil;
 // Behind the larger outcrops, two strata recede into mist and occlude stars.
 vec3 farStone=mist*(.15+.10*ledge+.04*chips);
 color=mix(color,farStone,smoothstep(-aa,aa,farEdge-h));
 color+=mist*(.38+.22*mass)*(1.-smoothstep(.006,.114,h-uneven));
 int sector=int(floor(turn*8.));
 vec2 p=vec2((fract(turn*8.)-.5)*(.25*PI),h);
 vec3 light=mix(vec3(.054,.166,.280),vec3(.098,.171,.325),sweep);
 light+=crest*vec3(.056,.136,.141);
 color=outcrop(color,peaks[sector],p,chips,aa,light);
 color=outcrop(color,splinters[sector],p,chips,aa,light*.78);
 if(sector==7)color=outcrop(color,vec4(.064,.107,.045,.028),p,chips,aa,light*.82);
 vec3 rock=vec3(.006,.012,.024)+mist*(.065+.09*ledge+.07*chips);
 color=mix(color,rock,smoothstep(-aa,aa,nearEdge-h));
 color+=mist*(.33+.16*ledge)*(1.-smoothstep(.0,.076,h));
 return mix(sky,color,smoothstep(-.05,-.01,h));
}

vec3 northernEye(vec3 color,vec2 q){
 // Slow and soften the eye motion independently of stars and clouds.
 float eyeTime=time*.20;
 const float eyeAmplitude=.66;
 vec2 tremble=eyeAmplitude*vec2(.0043*sin(eyeTime*4.3)+.0025*sin(eyeTime*8.7),
                               .0032*sin(eyeTime*5.7)+.0019*sin(eyeTime*11.3));
 vec2 contraction=vec2(.012*sin(eyeTime*4.4),.009*sin(eyeTime*3.5))
                  +vec2(.006,-.005)*sin(eyeTime*7.6);
 vec2 eyeScale=.85*(vec2(1.)+eyeAmplitude*contraction);
 vec2 eyeP=(q-tremble)/eyeScale;
 float r=length(eyeP),a=atan(eyeP.y,eyeP.x),radius=.255;
 float eye=1.-smoothstep(radius-.003,radius+.003,r);
 float normalized=r/radius;
 float pupil=1.-smoothstep(.27,.285,normalized);
 // Soft radial colour gradient, with irregular filaments rather than gear rings.
 float cloudSeed=fbm(vec3(eyeP*19.,2.1));
 float warpedAngle=a+.11*sin(normalized*9.+cloudSeed*5.);
 vec3 strandDomain=vec3(cos(warpedAngle)*41.,sin(warpedAngle)*41.,normalized*4.6);
 float strands=pow(1.-abs(noise(strandDomain)*2.-1.),2.4);
 float veil=fbm(vec3(eyeP*32.,4.));
 float gradient=clamp(normalized+(cloudSeed-.5)*.12,0.,1.);
 vec3 ice=vec3(.29,.57,.84),cobalt=vec3(.048,.23,.61),sapphire=vec3(.018,.062,.23);
 vec3 iris=mix(ice,cobalt,smoothstep(.32,.71,gradient));
 iris=mix(iris,sapphire,smoothstep(.68,.99,gradient));
 iris=mix(iris,vec3(.035,.20,.41),smoothstep(.60,.88,gradient)*smoothstep(.54,.78,veil)*.6);
 float cyanRibbon=exp(-pow((normalized-(.70+.09*sin(a*2.+1.)))/.13,2.));
 cyanRibbon*=smoothstep(.42,.69,fbm(vec3(eyeP*13.+5.,6.)));
 iris=mix(iris,vec3(.065,.34,.57),cyanRibbon*.42);
 iris*=.61+.39*strands;
 iris+=exp(-abs(normalized-.335)*21.)*vec3(.052,.085,.105);
 iris*=1.-smoothstep(.88,1.06,normalized);
 // Compress iris highlights without clipping their hue or lifting the pupil.
 float irisPeak=max(iris.r,max(iris.g,iris.b));
 iris*=.95/(1.+.80*irisPeak);
 iris=mix(iris,vec3(.002,.003,.01)*.24,pupil);
 color=mix(color,iris,eye);
 // Turbulent domain-warped clouds; broad, uneven ribbons, no repeated circular rails.
 float drift=time*.0015;
 float cloudR=length(q),cloudA=atan(q.y,q.x);
 float swirlAngle=cloudA+.55*sin(cloudR*7.);
 vec2 swirl=vec2(cos(swirlAngle),sin(swirlAngle));
 vec2 warp=vec2(fbm(vec3(q*9.,2.+drift)),fbm(vec3(q*9.+13.,6.-drift)))-.45;
 vec2 cloudP=q+warp*.15+swirl*.035;
 float rolling=fbm(vec3(cloudP*12.,3.));
 float depth=fbm(vec3(cloudP*27.+warp*2.,7.));
 float filament=1.-abs(2.*fbm(vec3(cloudP*39.,4.))-1.);
 float envelope=exp(-pow((cloudR-.335)/.17,2.));
 // Fit the veil to the smaller eye's edge without following its tremor.
 float frontVeil=smoothstep(.222*.85,.277*.85,cloudR);
 float folds=smoothstep(.30,.64,rolling)*envelope*frontVeil;
 folds=max(folds,filament*.22*envelope*frontVeil);
 vec3 vapor=mix(vec3(.012,.024,.055),vec3(.048,.14,.30),smoothstep(.29,.65,depth));
 vapor=mix(vapor,vec3(.055,.22,.35),smoothstep(.59,.80,rolling)*.65);
 vapor+=pow(max(filament-.55,0.)*2.2,2.)*vec3(.027,.085,.15)*envelope;
 return mix(color,vapor*.34,clamp(folds*.91,0.,.90));
}
void main(){
 vec3 d=normalize(worldRay);
 // Keep the broad sky dim; expose the stars and iris independently.
 float horizon=pow(1.-abs(d.y),4.);
 vec3 color=mix(vec3(.008,.014,.036),vec3(.022,.008,.046),phase);
 color+=horizon*mix(vec3(.025,.034,.057),vec3(.042,.019,.06),phase);
 float ribbon=exp(-15.*abs(d.y-.22-.17*sin(d.x*4.+d.z*3.)));
 float cloud=.5+.5*sin(d.x*18.+sin(d.z*13.)*2.+d.y*23.);
 color+=ribbon*(.35+.65*cloud)*mix(vec3(.015,.014,.043),vec3(.033,.01,.049),phase);
 color*=.24;
 vec3 cell=floor(d*190.);
 if(hash(cell)>=.994){
  // Fixed star cells, with independent phase and speed for their twinkle.
  float rate=mix(.33,.80,hash(cell+73.));
  float twinkle=1.+.44*sin(2.*PI*(time*rate+hash(cell+113.)));
  color+=twinkle*(.17+.30*hash(cell+31.))*vec3(.73,.83,1.);
 }
 color=horizonMist(color,d,max(.0004,length(fwidth(d))*.33));
 // Lower the distant haze rather than dimming the player's view. Apply
 // before the eye to keep its blue iris and dark pupil intact at all times.
 if(eclipse>0.){
  float shelter=1.-smoothstep(.04,.4,d.y);
  color*=mix(vec3(1.),vec3(.67,.44,.78),shelter*eclipse);
  color+=vec3(.013,.002,.026)*eclipse*shelter*smoothstep(.0,.14,d.y);
 }
 // Offset the northern eye from the spire so its pupil reads at player height.
 vec3 axis=normalize(vec3(.36,.25,-1.));
 vec3 right=normalize(cross(axis,vec3(0,1,0))),up=cross(axis,right);
 float front=dot(d,axis);vec2 q=vec2(dot(d,right),dot(d,up))/max(front,.1);
 // Scale the entire eye, including its stationary vapor, about the sky anchor.
 q /= 0.85;
 // The vapor envelope is below 1e-8 outside this cone.
 if(front>0. && dot(q,q)<1.21)color=northernEye(color,q);
 color*=mix(vec3(1.),vec3(1.05,.91,1.12),phase);
 FragColor=vec4(clamp(color,0.,1.),1.);
}
