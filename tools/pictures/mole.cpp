// Renders the after-hours picture: a mole at its molehill, by moonlight. Usage: mole <width> <height> <samples> <out.ppm>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
struct V { float x, y, z; V operator+(V o) const { return {x+o.x,y+o.y,z+o.z}; } V operator-(V o) const { return {x-o.x,y-o.y,z-o.z}; } V operator*(float k) const { return {x*k,y*k,z*k}; } V operator*(V o) const { return {x*o.x,y*o.y,z*o.z}; } };
static float dot(V a, V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static float len(V a) { return std::sqrt(dot(a,a)); }
static V norm(V a) { return a*(1/(len(a)+1e-9f)); }
static V cross(V a, V b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
static float clamp(float v, float a=0, float b=1) { return std::min(std::max(v,a),b); }
static float mix(float a, float b, float k) { return a+(b-a)*k; }
static V mix(V a, V b, float k) { return a+(b-a)*k; }
static float smooth(float a, float b, float x) { x=clamp((x-a)/(b-a)); return x*x*(3-2*x); }
static float hash(int x, int y, int z) { unsigned h=unsigned(x)*374761393u+unsigned(y)*668265263u+unsigned(z)*2147483647u; h=(h^(h>>13))*1274126177u; return ((h^(h>>16))&0xFFFFFF)/16777216.0f; }
static float noise(V p) { int x=int(std::floor(p.x)),y=int(std::floor(p.y)),z=int(std::floor(p.z)); float fx=p.x-x,fy=p.y-y,fz=p.z-z; fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);fz=fz*fz*(3-2*fz);
  auto l=[&](int j,int k){return mix(hash(x,y+j,z+k),hash(x+1,y+j,z+k),fx);}; return mix(mix(l(0,0),l(1,0),fy),mix(l(0,1),l(1,1),fy),fz); }
static float fbm(V p, int n) { float s=0,a=0.5f; for(int i=0;i<n;++i){ s+=a*noise(p); p=p*2.03f+V{1.7f,9.2f,3.1f}; a*=0.5f; } return s; }
static float smin(float a, float b, float k) { float h=clamp(0.5f+0.5f*(b-a)/k); return mix(b,a,h)-k*h*(1-h); }
static float ball(V p, V c, V r) { V q=p-c; float k0=len({q.x/r.x,q.y/r.y,q.z/r.z}), k1=len({q.x/(r.x*r.x),q.y/(r.y*r.y),q.z/(r.z*r.z)}); return k0*(k0-1)/(k1+1e-6f); }
static float rod(V p, V a, V b, float ra, float rb) { V pa=p-a, ba=b-a; float t=clamp(dot(pa,ba)/dot(ba,ba)); return len(pa-ba*t)-mix(ra,rb,t); }
static float block(V p, V c, V b, float r) { V q=p-c; q={std::fabs(q.x)-b.x+r,std::fabs(q.y)-b.y+r,std::fabs(q.z)-b.z+r}; return len({std::max(q.x,0.f),std::max(q.y,0.f),std::max(q.z,0.f)})+std::min(std::max(q.x,std::max(q.y,q.z)),0.f)-r; }
enum Kind { Grass, Soil, Fur, Skin, Claw, Eye, Wood, Screen, Nose };
struct Hit { float d; Kind k; };
static void put(Hit& h, float d, Kind k) { if (d<h.d) h={d,k}; }
static const V tvAt{-1.62f,0.60f,1.55f};
static V tvLocal(V p) { V q=p-tvAt; const float a=0.42f; return {q.x*std::cos(a)-q.z*std::sin(a), q.y, q.x*std::sin(a)+q.z*std::cos(a)}; }
static bool alone=false;  // the molehill without its mole
static V eyeAt[2]={{9,9,9},{9,9,9}};
static Hit scene(V p, bool fine) {
  Hit h{1e9f,Grass};
  // Lawn, sinking away
  float g=p.y-0.05f*fbm({p.x*0.7f,0,p.z*0.7f},3);
  if (g<0.5f && fine) { const float n=noise({p.x*34,p.y*4,p.z*34}), n2=noise({p.x*70+9,p.y*7,p.z*70}); const float r=std::sqrt(p.x*p.x+p.z*p.z*1.2f); g-=(0.15f*n*n+0.05f*n2)*smooth(0.9f,1.6f,r); }
  put(h,g*0.55f,Grass);
  // The molehill
  { const float r=std::sqrt(p.x*p.x*0.62f+(p.z-0.15f)*(p.z-0.15f)); if (r<3 && p.y<1.4f) { const V raw=p; if (fine) p=p+(V{noise(raw*9),noise(raw*9+V{3,7,1}),noise(raw*9+V{8,2,6})}-V{0.5f,0.5f,0.5f})*0.13f+(V{noise(raw*31),noise(raw*31+V{3,7,1}),noise(raw*31+V{8,2,6})}-V{0.5f,0.5f,0.5f})*0.045f;
      float t=0.62f*std::exp(-r*r*0.95f)-0.05f; if (fine) { t+=0.10f*(fbm(p*3.1f,4)-0.5f)+0.05f*(fbm(p*11,3)-0.45f); }
      float d=(p.y-t)*0.62f;
      if (fine && std::fabs(d)<0.35f) for (int i=0;i<2;++i) { const float s=i?9.f:4.6f; V q=p*s; int ix=int(std::floor(q.x)),iy=int(std::floor(q.y)),iz=int(std::floor(q.z)); float best=9; for(int a=-1;a<2;++a)for(int b=-1;b<2;++b)for(int c=-1;c<2;++c){ int X=ix+a,Y=iy+b,Z=iz+c; V o{X+0.2f+0.6f*hash(X,Y,Z),Y+0.2f+0.6f*hash(Y,Z,X),Z+0.2f+0.6f*hash(Z,X,Y)}; best=std::min(best,len(q-o)-0.18f-0.26f*hash(X+7,Y,Z)); } d=smin(d,std::max(best/s,d-0.075f/(i+1)),0.03f); }
      if (fine) d-=0.012f*(fbm(raw*38,3)-0.4f);
      put(h,d*0.62f,Soil); p=raw; } }
  // The mole
  if (!alone && ball(p,{0,0.75f,0},{1.3f,1.3f,1.2f})<0.3f) {
    float b=ball(p,{0.02f,0.60f,0.12f},{0.43f,0.50f,0.40f});
    b=smin(b,ball(p,{0,0.98f,-0.06f},{0.315f,0.285f,0.33f}),0.16f);
    b=smin(b,rod(p,{-0.05f,0.95f,-0.20f},{-0.215f,0.865f,-0.575f},0.175f,0.056f),0.10f);       // muzzle
    for (float s:{-1.f,1.f}) b=smin(b,rod(p,{s*0.33f,0.60f,-0.05f},{s*0.44f,0.545f,-0.34f},0.13f,0.095f),0.10f); // short arms
    if (fine) { V w=p+V{noise(p*6)-0.5f,0,noise(p*6+V{5,5,5})-0.5f}*0.10f; b-=0.0075f*noise({w.x*95,w.y*17,w.z*95})+0.0045f*noise({w.x*190,w.y*34,w.z*190}); b-=0.022f*fbm(p*5,3); }
    put(h,b*0.75f,Fur);
    float n=ball(p,{-0.235f,0.860f,-0.640f},{0.060f,0.050f,0.050f}); n=smin(n,ball(p,{-0.222f,0.850f,-0.605f},{0.062f,0.052f,0.06f}),0.03f);
    for (float s:{-1.f,1.f}) n=-smin(-n,ball(p,{-0.253f+s*0.021f,0.862f,-0.690f},{0.012f,0.011f,0.016f}),0.008f);
    put(h,n,Nose);
    for (float s:{-1.f,1.f}) {
      put(h,ball(p,eyeAt[s>0],{0.024f,0.023f,0.023f}),Eye);
      // Broad hands with their claws, resting on the soil
      const V w{s*0.46f,0.545f,-0.40f}; V q=p-w; q.x*=s;
      float m=ball(q,{0.01f,0,-0.05f},{0.125f,0.052f,0.12f});
      for (int i=0;i<5;++i) { const float a=-0.75f+i*0.375f; const V r{0.01f+0.095f*std::sin(a),-0.006f,-0.07f-0.085f*std::cos(a)}, t{0.01f+0.175f*std::sin(a),-0.024f,-0.07f-0.165f*std::cos(a)}, e{0.01f+0.225f*std::sin(a*1.02f),-0.066f,-0.07f-0.255f*std::cos(a)};
        m=smin(m,rod(q,r,t,0.036f,0.027f),0.028f); put(h,rod(q,t,e,0.0215f,0.006f),Claw); }
      if (fine) m-=0.004f*noise(p*42);
      put(h,m,Skin);
    }
    // whiskers are drawn afterwards
  }
  // An old television left on in the grass
  { V q=tvLocal(p); float d=block(q,{0,0,0},{0.70f,0.52f,0.42f},0.07f); if (d<0.4f) { d=std::max(d,-block(q,{-0.12f,0.02f,-0.44f},{0.47f,0.39f,0.07f},0.09f)); put(h,d,Wood); put(h,block(q,{-0.12f,0.02f,-0.28f},{0.47f,0.39f,0.10f},0.05f),Screen);
      put(h,ball(q,{0.52f,0.20f,-0.42f},{0.055f,0.055f,0.05f}),Claw); put(h,ball(q,{0.52f,0.02f,-0.42f},{0.055f,0.055f,0.05f}),Claw); } else put(h,d,Wood);
    put(h,rod(q,{0.02f,0.5f,0},{-0.36f,1.22f,0.1f},0.011f,0.007f),Claw); put(h,rod(q,{0.08f,0.5f,0},{0.42f,1.16f,0.1f},0.011f,0.007f),Claw); }
  return h;
}
static float at(V p, bool fine) { return scene(p,fine).d; }
static V normal(V p, float e) { V a{1,-1,-1},b{-1,-1,1},c{-1,1,-1},d{1,1,1}; return norm(a*at(p+a*e,true)+b*at(p+b*e,true)+c*at(p+c*e,true)+d*at(p+d*e,true)); }
static float shade(V p, V l, float far_, float k) { float r=1,t=0.03f; for(int i=0;i<46&&t<far_;++i){ float d=at(p+l*t,false); r=std::min(r,k*d/t+0.15f); if(r<0.01f)return 0; t+=clamp(d,0.02f,0.25f);} return clamp(r); }
static float open(V p, V n) { float o=0,s=1; for(int i=1;i<6;++i){ float t=0.05f*i*i*0.55f+0.02f; o+=(t-std::max(0.f,at(p+n*t,false)))*s; s*=0.62f; } return clamp(1-1.5f*o); }
static const V moonDir=norm({0.62f,0.62f,0.62f});
static V sky(V d) {
  V c=mix(V{0.030f,0.044f,0.085f},V{0.006f,0.010f,0.028f},smooth(-0.02f,0.55f,d.y));
  const V m=norm({0.50f,0.262f,1}); const float a=dot(d,m), r=std::acos(clamp(a,-1,1));
  c=c+V{0.20f,0.24f,0.34f}*std::exp(-r*13)*0.8f+V{0.09f,0.11f,0.17f}*std::exp(-r*4)*0.7f;
  const float cloud=smooth(0.42f,0.78f,fbm({d.x*3.2f,d.y*9,2},5)); c=c+V{0.05f,0.062f,0.092f}*cloud*(0.35f+2.6f*std::exp(-r*4));
  if (r<0.052f) { const float e=smooth(0.052f,0.0495f,r); const V q=(d-m)*22; const float sea=fbm({q.x*1.5f+4,q.y*1.5f,1},4); c=mix(c,V{1.0f,0.95f,0.84f}*(0.62f+0.75f*(1-smooth(0.42f,0.62f,sea)))*0.95f,e*(1-0.35f*cloud)); }
  const V s=d*210; const float st=hash(int(std::floor(s.x)),int(std::floor(s.y)),int(std::floor(s.z))); if (st>0.9986f&&d.y>0.10f) { V f{s.x-std::floor(s.x)-0.5f,s.y-std::floor(s.y)-0.5f,s.z-std::floor(s.z)-0.5f}; c=c+V{0.55f,0.6f,0.7f}*std::exp(-dot(f,f)*22)*(1-cloud); }
  // trees along the edge
  const float ang=std::atan2(d.x,d.z), top=0.045f+0.075f*fbm({ang*5,3,0},2)+0.034f*fbm({ang*34,1,4},4)+0.012f*noise({ang*160,d.y*150,1});
  if (d.y<top) c=mix(c,V{0.0045f,0.007f,0.013f}+V{0.030f,0.040f,0.062f}*smooth(top,0.0f,d.y)*0.55f,smooth(top+0.003f,top-0.003f,d.y));
  return c;
}
static V bars(float u) { static const V c[7]={{.8f,.8f,.8f},{.78f,.76f,.12f},{.12f,.72f,.75f},{.13f,.68f,.16f},{.70f,.13f,.66f},{.72f,.12f,.11f},{.12f,.14f,.72f}}; return c[std::min(6,std::max(0,int(u*7)))]; }
static V light(V o, V d) {
  float t=0; Hit h{0,Grass}; bool hit=false;
  for (int i=0;i<340&&t<26;++i) { V p=o+d*t; h=scene(p,true); if (h.d<0.0007f*(1+t*0.25f)) { hit=true; break; } t+=h.d*0.8f; }
  V c=sky(d);
  const float mist=1-std::exp(-std::max(0.f,(hit?t:26)-4.2f)*0.085f); const V haze{0.040f,0.054f,0.084f};
  if (hit) {
    const V p=o+d*t; V n=normal(p,h.k==Fur?0.0030f:0.002f+0.0004f*t);
    V a; float gloss=0,power=20,sheen=0,through=0;
    switch (h.k) {
      case Grass: { const float v=noise({p.x*34,0,p.z*34}), y=clamp((p.y+0.01f)/0.17f); a=mix(V{0.012f,0.020f,0.009f},mix(V{0.075f,0.125f,0.042f},V{0.14f,0.155f,0.065f},noise(p*3)),y*(0.5f+0.5f*v)); gloss=0.10f; through=0.25f*y; break; }
      case Soil: { const float v=fbm(p*8,4); a=mix(V{0.018f,0.013f,0.010f},V{0.082f,0.060f,0.044f},v*v*1.5f)*(0.75f+0.5f*noise(p*60)); gloss=0.015f; power=8; break; }
      case Fur: { V w=p+V{noise(p*6)-0.5f,0,noise(p*6+V{5,5,5})-0.5f}*0.10f; const float v=noise({w.x*95,w.y*17,w.z*95})*0.6f+noise({w.x*190,w.y*34,w.z*190})*0.4f; a=mix(V{0.008f,0.008f,0.010f},V{0.060f,0.052f,0.052f},v*v); gloss=0.13f*v; power=7; sheen=0.75f; break; }
      case Skin: { const float v=fbm(p*22,3); a=mix(V{0.40f,0.19f,0.16f},V{0.62f,0.36f,0.31f},v*1.3f); a=mix(a,a*V{0.42f,0.34f,0.30f},smooth(0.50f,0.66f,fbm(p*9,3))*0.75f); gloss=0.20f; through=0.20f; break; }
      case Nose: a=mix(V{0.46f,0.20f,0.18f},V{0.58f,0.30f,0.27f},noise(p*50)); gloss=0.7f; power=46; through=0.2f; break;
      case Claw: a={0.36f,0.29f,0.22f}; gloss=0.5f; power=40; break;
      case Eye: a={0.004f,0.004f,0.005f}; gloss=2.4f; power=120; break;
      case Wood: { V q=tvLocal(p); const float v=fbm({q.x*2,q.y*26,q.z*2},4); a=mix(V{0.055f,0.026f,0.013f},V{0.15f,0.075f,0.036f},v); gloss=0.25f; power=30; break; }
      default: a={0,0,0};
    }
    const float occ=open(p,n);
    const auto lamp=[&](V l, V col, float s) { const V v=norm(l-d); const float df=clamp(dot(n,l)); V r=a*col*(mix(df,0.5f+0.5f*dot(n,l),through)*s); r=r+col*(gloss*std::pow(clamp(dot(n,v)),power)*s*0.35f*(df>0)); if (sheen>0) r=r+col*(sheen*0.10f*std::pow(1-clamp(-dot(n,d)),3)*(0.2f+0.8f*clamp(dot(n,l)*0.6f+0.4f))*s); return r; };
    c={0,0,0};
    c=c+lamp(moonDir,V{0.95f,1.2f,1.75f}*1.9f,shade(p,moonDir,6,10));                              // the moon, behind
    { const V q{1.55f,1.75f,-2.3f}; const V l=q-p; const float r=len(l); c=c+lamp(norm(l),V{1.0f,0.60f,0.30f}*(7.5f/(1+r*r)),shade(p,norm(l),r,9)); }  // a lantern beside the camera
    { const V q=tvAt+V{0.05f,0.05f,-0.75f}; const V l=q-p; const float r=len(l); if (h.k!=Wood&&h.k!=Screen) c=c+lamp(norm(l),V{0.55f,0.80f,0.95f}*(2.0f/(0.5f+r*r)),shade(p,norm(l),std::max(0.05f,r-0.5f),8)); }
    c=c+a*V{0.055f,0.078f,0.13f}*(occ*(0.6f+0.4f*n.y)*2.2f);
    c=c*(0.35f+0.65f*occ);
    if (h.k==Screen) { V q=tvLocal(p); const float u=(q.x+0.12f+0.47f)/0.94f, v=(q.y-0.02f+0.39f)/0.78f; V b=bars(u); if (v<0.24f) { const float g=std::floor(u*8)/7; b={g*0.75f,g*0.75f,g*0.8f}; } const float line=0.80f+0.20f*std::sin(q.y*330); const float e=smooth(0.0f,0.10f,std::min(std::min(u,1-u),std::min(v,1-v))); c=(b*0.46f+V{0.012f,0.018f,0.025f})*line*(0.35f+0.65f*e); }
  }
  c=mix(c,haze+V{0.02f,0.026f,0.036f}*std::max(0.f,dot(d,moonDir)),mist*(hit?0.62f:0.10f)*smooth(0.35f,-0.02f,d.y));
  return c;
}
int main(int n, char** v) {
  if (n<5) return 1;
  alone=n>5; const int W=atoi(v[1]),H=atoi(v[2]),S=atoi(v[3]); std::vector<V> im(size_t(W)*H);
  { const V from{-0.06f,0.97f,-0.18f}; const V out[2]={norm({-0.95f,0.42f,-0.62f}),norm({0.30f,0.42f,-1.0f})}; V put_[2]; for (int i=0;i<2;++i) { float t=0; while (t<0.6f && at(from+out[i]*t,false)<-0.004f) t+=0.002f; put_[i]=from+out[i]*(t-0.004f); } eyeAt[0]=put_[0]; eyeAt[1]=put_[1]; }
  const V eye{0.16f,0.98f,-3.9f}, look{-0.22f,0.98f,0}; const V f=norm(look-eye), r=norm(cross({0,1,0},f)), u=cross(f,r); const float zoom=2.55f, focus=3.30f, lens=0.024f;
#pragma omp parallel for schedule(dynamic,4)
  for (int y=0;y<H;++y) for (int x=0;x<W;++x) { V c{0,0,0}; for (int s=0;s<S;++s) {
    const float jx=(s+hash(x,y,s))/S, jy=std::fmod(s*0.618034f+hash(y,x,s+9),1.f), a=6.2832f*std::fmod(s*0.7549f+hash(x+3,y,1),1.f), q=lens*std::sqrt((s+0.5f)/S);
    const float px=((x+jx)*2-W)/H, py=(H-(y+jy)*2)/H-0.03f; V d=norm(f*zoom+r*px+u*py); const V aim=eye+d*(focus/dot(d,f)); const V o=eye+r*(q*std::cos(a))+u*(q*std::sin(a)); V l=light(o,norm(aim-o)); c=c+V{std::min(l.x,3.f),std::min(l.y,3.f),std::min(l.z,3.f)}; }
    im[size_t(y)*W+x]=c*(1.f/S); }
  FILE* o=fopen(v[4],"wb"); fprintf(o,"P6 %d %d 65535\n",W,H); for (V c:im) for (float q:{c.x,c.y,c.z}) { unsigned k=unsigned(clamp(q/4)*65535+0.5f); fputc(k>>8,o); fputc(k&255,o); } fclose(o);
}
