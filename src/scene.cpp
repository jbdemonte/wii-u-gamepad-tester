#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace testpad {
using namespace diag;
namespace {
constexpr float tau=6.283185307f;
Vec3 add(Vec3 a,Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec3 mul(Vec3 a,float k){return {a.x*k,a.y*k,a.z*k};}
float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 unit(Vec3 a){return mul(a,1/std::sqrt(std::max(1e-14f,dot(a,a))));}
Vec3 cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
constexpr int maxPoints=400,maxFaces=400;
struct Face { int index[28]{},size=0; Vec3 normal{}; int neighbor[28]{}; };
struct Mesh {
    Vec3 v[maxPoints]{},n[maxPoints]{};
    Face faces[maxFaces]{};
    int count=0,total=0;
    template<class F> void build(int rings,int sides,F point) {
        count=rings*sides;
        if(count>maxPoints || count-sides+2>maxFaces || sides>28) std::abort();
        for(int i=0;i<count;i++) v[i]=point(i/sides,i%sides);
        for(int i=0;i<count-sides;i++) {
            int k=(i+1)%sides?i+1:i+1-sides;
            faces[total++]={{i,k,k+sides,i+sides},4};
        }
        for(int i=0;i<sides;i++) {
            faces[total].index[i]=sides-i-1;
            faces[total+1].index[i]=count-sides+i;
        }
        faces[total].size=faces[total+1].size=sides;
        total+=2;
        for(int i=0;i<total;i++) {
            auto& f=faces[i];
            for(int j=0;j<f.size;j++) f.normal=add(f.normal,cross(v[f.index[j]],v[f.index[(j+1)%f.size]]));
            for(int j=0;j<f.size;j++) n[f.index[j]]=add(n[f.index[j]],f.normal);
            f.normal=unit(f.normal);
        }
        for(int i=0;i<count;i++) n[i]=unit(n[i]);
        for(int i=0;i<total-2;i++) {
            int k=i%sides;
            int first=i-k;
            auto& f=faces[i];
            f.neighbor[0]=i<sides?total-2:i-sides;
            f.neighbor[1]=first+(k+1)%sides;
            f.neighbor[2]=i+sides>=total-2?total-1:i+sides;
            f.neighbor[3]=first+(k+sides-1)%sides;
        }
        for(int i=0;i<sides;i++) {
            faces[total-2].neighbor[i]=(2*sides-2-i)%sides;
            faces[total-1].neighbor[i]=total-2-sides+i;
        }
#ifndef CHECK_WUT
        // Every edge has an oppositely wound partner. The boundary of
        // any set of visible faces therefore consists of closed loops.
        for(int i=0;i<total;i++) {
            const auto& f=faces[i];
            for(int j=0;j<f.size;j++) {
                int k=f.neighbor[j];
                if(k<0 || k>=total || k==i) std::abort();
                const auto& other=faces[k];
                int matches=0;
                for(int l=0;l<other.size;l++)
                    if(other.neighbor[l]==i && other.index[l]==f.index[(j+1)%f.size] &&
                       other.index[(l+1)%other.size]==f.index[j]) ++matches;
                if(matches!=1) std::abort();
            }
            // Each section is convex. Compare to its own centre rather
            // than the global centroid of the curved Nunchuk.
            int ring=i<total-2?i/sides:i==total-2?1:rings-2;
            Vec3 centre{};
            for(int j=0;j<sides;j++) centre=add(centre,mul(v[ring*sides+j],1.f/sides));
            if(!(dot(f.normal,add(v[f.index[0]],mul(centre,-1)))>0)) std::abort();
        }
#endif
    }
};
XY rounded(int i,int steps,float w,float top,float bottom,float rt,float rb) {
    int corner=i/(steps+1);
    float t=(corner+float(i%(steps+1))/steps)*tau/4,r=corner<2?rt:rb;
    return {(corner==0||corner==3?w-r:r-w)+r*std::cos(t),
            (corner<2?top-r:bottom+r)+r*std::sin(t)};
}
struct Models {
    Mesh remote,nun,pad;
    Models() {
        remote.build(10,24,[](int i,int j) {
            constexpr float z[]={-.74,-.732,-.714,-.69,-.25,.25,.69,.714,.732,.74};
            constexpr float inset[]={.030,.016,.004,0,0,0,0,.004,.016,.030};
            float e=inset[i];
            XY p=rounded(j,5,.181f-e,.1f-e,-.155f+e*1.2f,.042,.095);
            return Vec3{p.x,p.y,z[i]};
        });
        nun.build(18,22,[](int i,int j) {
            // Samples of nunProfile(h)/200 and nunCurve(h) at the measured rings.
            constexpr float h[]={99.6,98.5,96.5,93,88,80,70,60,50,41,33,26,20,14,9,5,2.2,.6};
            constexpr float w[]={.0186785,.05,.07,.0872908,.103,.1203134,.1376649,.154021,.1691337,.1807799,.19,.1944778,.1923065,.1818497,.1616762,.1323609,.090952,.043056};
            constexpr float r[]={.021,.045,.068,.09,.104,.113,.118,.122,.128,.138,.147,.153,.152,.143,.124,.098,.066,.035};
            float t=std::clamp((h[i]-16)/70,0.f,1.f),a=tau*j/22;
            auto shape=[](float x){return std::copysign(std::pow(std::abs(x),.94f),x);};
            return Vec3{w[i]*shape(std::cos(a)),.062f-.135f*t*t*(3-2*t)+r[i]*shape(std::sin(a)),.565f-.0113f*h[i]};
        });
        pad.build(5,28,[](int i,int j) {
            constexpr float dims[][4]={{1.18,.56,.32,-.14},{1.27,.65,.36,-.085},{1.295,.68,.375,0},{1.283,.668,.37,.08},{1.262,.647,.355,.115}};
            auto d=dims[i];
            auto p=rounded(27-j,6,d[0],d[1],-d[1],d[2],d[2]);
            return Vec3{p.x,d[3],p.y};
        });
    }
};
const Models models;
unsigned shade(Vec3 n,bool black,bool gray) {
    float l=std::max(0.f,dot(n,{-.45,.62,.68}));
    float k=std::min(1.f,.26f+.78f*l);
    float g=78*std::pow(std::max(0.f,dot(n,{-.3,.52,.8})),18)+30*std::pow(std::max(0.f,n.y),2)+105*std::pow(std::max(0.f,1-std::abs(n.z)),2.4f);
    auto component=[&](int a,int b,int c){
        float v=black?a*(.55f+.75f*l)+g:b*(k+(1-k)*c/255*.78f);
        return unsigned(std::clamp(gray?v*.42f+40:v,0.f,255.f));
    };
    return component(29,241,151)<<16 | component(32,246,166)<<8 | component(33,242,156);
}
}
XY Scene::project(Vec3 q) const {
    float k=scale*eye/(eye-q.z);
    return {cx+k*q.x,cy-k*q.y};
}
XY Scene::point(Mat3 pose,Vec3 t,Vec3 v) const { return project(view.transform(add(pose.transform(v),t))); }
float Scene::fitPad(Mat3 pose) const {
    float s=128;
    auto include=[&](Vec3 v) {
        Vec3 q=pose.transform(v);
        float y=q.y*6/(6-q.z);
        if(y!=0) s=std::min(s,(y>0?129.f:-127.f)/y);
    };
    for(int i=0;i<models.pad.count;i++) include(models.pad.v[i]);
    // Bound the entire swept volume of each cap, including stick travel.
    for(float x:{-1.075f,1.075f}) for(float dx:{-.15f,.15f})
        for(float dz:{-.15f,.15f}) for(float y:{.115f,.202f}) include({x+dx,y,.365f+dz});
    return s;
}
void Scene::cable(Canvas& c,XY a,XY b,float bottom) const {
    float low=bottom-8.3f;
    a.y=std::min(low,a.y);
    b.y=std::min(low,b.y);
    float dip=std::min(low,std::max(a.y,b.y)+26);
    for(int i=0;i<2;i++) {
        c.bezier(a,{a.x+6,dip},{b.x-6,dip},b,i?4.2f:6.5f,
                 black?(i?0x26292a:0x6c7570):(i?0xdfe7e2:0x56705f));
        a.y-=.6f; b.y-=.6f; dip-=.6f;
    }
}
void Scene::draw(Canvas& c,Kind kind,Mat3 pose,Vec3 t,const Sample& sample,int channel,bool plug,bool gray,const ButtonTracker* marks) const {
    bool pad=kind==Kind::GamePad,nun=kind==Kind::Nunchuk;
    auto& m=pad?models.pad:nun?models.nun:models.remote;
    Mat3 rot=wiimoteMultiply(view,pose);
    auto origin=view.transform(t);
    auto transform=[&](Vec3 v){return add(rot.transform(v),origin);};
    auto at=[&](Vec3 v){return project(transform(v));};
    auto facing=[&](Vec3 v,Vec3 normal){return dot(rot.transform(normal),add({0,0,eye},mul(transform(v),-1)))>0;};
    static Vertex vertices[maxPoints];
    static float depth[maxPoints];
    struct Visible { int id; float z; };
    static Visible order[maxFaces];
    static bool visible[maxFaces];
    int count=0;
    for(int i=0;i<m.count;i++) {
        Vec3 q=transform(m.v[i]);
        vertices[i]={project(q),shade(rot.transform(m.n[i]),black,gray)};
        depth[i]=q.z;
    }
    for(int i=0;i<m.total;i++) {
        const auto& f=m.faces[i];
        visible[i]=facing(m.v[f.index[0]],f.normal);
        if(!visible[i]) continue;
        float z=0;
        for(int j=0;j<f.size;j++) z+=depth[f.index[j]];
        order[count++]={i,z/f.size};
    }
    if(nun) std::sort(order,order+count,[](Visible a,Visible b){return a.z<b.z;});
    unsigned key=gray?0x76807e:black?0x474c50:0xe9f2ec,ink=black?0xe8f6ec:0x24382c;
    unsigned held=nun?sample.extra:sample.buttons;
    auto color=[&](unsigned id){return (held&id)?0x00ff41u:key;};
    auto patch=[&](Vec3 center,Vec3 u,Vec3 v,unsigned col,int sides=12) {
        XY p[24];
        for(int i=0;i<sides;i++) {
            float a=(i+.5f)*tau/sides;
            p[i]=at(add(center,add(mul(u,std::cos(a)),mul(v,std::sin(a)))));
        }
        c.polygon(p,sides,col,col,255,sides>6);
    };
    auto cylinder=[&](float y,float base,float end,float w,float h,unsigned col) {
        auto rim=[&](int i,float z) {
            float a=(i+.5f)*tau/12;
            return at({w*std::cos(a),y+h*std::sin(a),z});
        };
        unsigned side=black?0x242829:0x9ca9a2;
        for(int i=0;i<12;i++) {
            float a=(i+1)*tau/12;
            Vec3 n{h*std::cos(a),w*std::sin(a),0};
            if(!facing({w*std::cos(a),y+h*std::sin(a),end},n)) continue;
            c.quadrangle({rim(i,base),side},{rim(i+1,base),side},{rim(i+1,end),col},{rim(i,end),col});
        }
        patch({0,y,end},{w,0,0},{0,h,0},col);
    };
    auto disc=[&](float x,float z,float y,float r,unsigned col,int sides=14){
        patch({x,y,z},{r,0,0},{0,0,r},col,sides);
    };
    auto slab=[&](float x,float z,float y,float w,float h,unsigned col) {
        XY p[]={at({x-w,y,z-h}),at({x+w,y,z-h}),at({x+w,y,z+h}),at({x-w,y,z+h})};
        c.polygon(p,4,col,col,255,true);
    };
    auto stroke=[&](Vec3 start,Vec3 end,float thickness,unsigned col) {
        XY a=at(start),b=at(end);
        float dx=b.x-a.x,dy=b.y-a.y;
        float f=std::max(.55f,thickness*scale/2)/std::max(.001f,std::hypot(dx,dy));
        float w=dy*f,h=-dx*f;
        c.quadrangle({{a.x+w,a.y+h},col},{{b.x+w,b.y+h},col},{{b.x-w,b.y-h},col},{{a.x-w,a.y-h},col});
    };
    auto systemKey=[&](float x,float z,float y,float r,bool home) {
        unsigned blue=gray?0x6b7480:0x2a9be0,red=gray?0x6b7480:0xd8404a;
        if(pad && !home) {
            disc(x,z,y,r,black?0x2b2e30:0xc3ccc6);
            disc(x,z,y+.001f,.012f,red);
            return;
        }
        if(pad) {
            disc(x,z,y,r,0x1d9bff);
            r=.046f;
        }
        disc(x,z,y+.001f,r,pad && black?0x1a1c1b:key);
        auto point=[&](float dx,float dz){return Vec3{x+dx*r,y+.002f,z+dz*r};};
        if(home) {
            unsigned glyph=pad?ink:blue;
            XY roof[]={at(point(-.56f,0)),at(point(0,.55f)),at(point(.56f,0))};
            c.polygon(roof,3,glyph,glyph);
            slab(x,z-.2f*r,y+.002f,.36f*r,.24f*r,glyph);
        } else {
            for(int i=0;i<12;i++) {
                float a=2.478f+i*.3723f;
                auto arc=[&](float t){return point(.42f*std::cos(t),.42f*std::sin(t)-.03f);};
                stroke(arc(a),arc(a+.3723f),r*.21f,red);
            }
            stroke(point(0,.58f),point(0,.06f),r*.21f,red);
        }
    };
    auto button=[&](Button id,float x,float z,float r) {
        float y=pad?.115f:.1f;
        disc(x,z,y,r+.008f,black?0x050606:0x8c9690);
        y+=held&id?.013f:.026f;
        disc(x,z,y,r,color(id));
        if(marks && marks->countOf(id)) c.arc(at({x,y,z}),r*scale+1,r*scale+1,2.4,0xffc93c);
        auto glyph=[&](float a,float b,float u,float v) {
            stroke({x+a*r,y+.001f,z+b*r},{x+u*r,y+.001f,z+v*r},.0095f,ink);
        };
        switch(id) {
        case A:
            glyph(-.4,-.44,0,.47); glyph(0,.47,.4,-.44); glyph(-.27,-.12,.27,-.12); break;
        case B:
            glyph(-.25,-.45,-.25,.45);
            for(float b:{0.f,.45f}) {
                glyph(-.25,b,.16,b); glyph(.16,b,.31,b-.23);
                glyph(.31,b-.23,.16,b-.45); glyph(.16,b-.45,-.25,b-.45);
            }
            break;
        case X: glyph(-.34,-.42,.34,.42); glyph(-.34,.42,.34,-.42); break;
        case Y: glyph(-.34,.42,0,0); glyph(.34,.42,0,0); glyph(0,0,0,-.42); break;
        case One: glyph(-.23,.24,.04,.45); glyph(.04,.45,.04,-.45); break;
        case Two:
            glyph(-.28,.24,-.17,.43); glyph(-.17,.43,.17,.43); glyph(.17,.43,.3,.2);
            glyph(.3,.2,-.28,-.43); glyph(-.28,-.43,.31,-.43); break;
        default: break;
        }
        if(id==Plus || id==Minus) {
            slab(x,z,y,.016,.004,ink);
            if(id==Plus) slab(x,z,y,.004,.016,ink);
        }
    };
    auto stick=[&](float x,float z,float y,Stick s,Button id) {
        float f=(pad?.026f:.036f)/std::max(1.f,std::hypot(s.x,s.y));
        disc(x,z,y,pad?.15:.112,0x939e98,8);
        disc(x,z,y+.001f,pad?.138:.093,0x17201c,8);
        x+=s.x*f; z+=s.y*f;
        disc(x,z,y+.062f,pad?.108:.065,color(id));
        disc(x,z,y+.087f,pad?.074:.052,black?0x34383b:0xcfdcd3);
    };
    for(int pass=0;pass<2;pass++) {
        if(pass) for(int i=0;i<count;i++) {
            auto& f=m.faces[order[i].id];
            for(int j=0;j<f.size;j++) if(!visible[f.neighbor[j]]) {
                Vertex a=vertices[f.index[j]],b=vertices[f.index[(j+1)%f.size]];
                float dx=b.p.x-a.p.x,dy=b.p.y-a.p.y;
                float k=c.pixel/std::max(.001f,std::hypot(dx,dy));
                XY u{dy*k,-dx*k};
                c.quadrangle(a,b,{{b.p.x+u.x,b.p.y+u.y},b.rgb,0},{{a.p.x+u.x,a.p.y+u.y},a.rgb,0});
            }
            for(int j=2;j<f.size;j++) c.tri(vertices[f.index[0]],vertices[f.index[j-1]],vertices[f.index[j]]);
        }
        if(!pad && facing({0,0,-.6},{0,0,-1})==pass) {
            if(nun) {
                cylinder(-.073f,-.5f,-.633f,.037f,.037f,key);
                for(int i=0;i<5;i++)
                    patch({0,-.073f,-.535f-i*.024f},{.039,0,0},{0,.039,0},0x838d86);
            }
            else if(plug) cylinder(-.016f,-.728f,-.83f,.09f,.055f,key);
        }
        if(nun && facing({0,.05,.5},{0,0,1})==pass) {
            cylinder(-.035,.39,.556,.072,.058,color(Z));
            cylinder(.075,.48,.571,.052,.03,color(C));
        }
        if(!nun && !pad) {
            if(facing({0,-.155,.36},{0,-1,0})==pass) slab(0,.35,-.205,.09,.14,color(B));
            if(pass && facing({0,0,.741},{0,0,1})) patch({0,0,.741},{.14,0,0},{0,.06,0},0x141c26);
        }
        if(facing({0,.1,0},{0,1,0})!=pass) continue;
        if(nun) { stick(0,.352,.211,sample.left,Button(0)); continue; }
        float x=pad?-.957f:0,z=pad?.059f:.53f,y=pad?.147f:.128f,r=pad?.042f:.032f;
        unsigned rim=black?0x101915:0x78867d;
        slab(x,z,y-.002f,r*3.1f,r*1.12f,rim);
        slab(x,z,y-.002f,r*1.12f,r*3.1f,rim);
        slab(x,z,y,r,r,key);
        int i=0;
        for(auto id:{Right,Up,Left,Down}) {
            float a=tau*i++/4,dx=2*r*std::cos(a),dz=2*r*std::sin(a);
            slab(x+dx,z+dz,y,r,r,color(id));
            stroke({x+.75f*dx,y,z+.75f*dz},{x+1.23f*dx,y,z+1.23f*dz},.006,ink);
            if(marks && marks->countOf(id)) {
                auto edge=[&](float t,float n) {
                    return at({x+t*dx-n*dz,y,z+t*dz+n*dx});
                };
                for(float n:{-.5f,.5f})
                    c.line(edge(.5f+3.6f/(2*r*scale),n),edge(1.5f,n),2.4,0xffc93c);
                c.line(edge(1.5f,-.5f),edge(1.5f,.5f),2.4,0xffc93c);
            }
        }
        if(pad) {
            slab(0,-.014,.117,.726,.437,0x2a2e2c);
            slab(0,-.01,.119,.702,.402,0x040806);
            slab(0,.563,.119,.37,.049,0x3a3f3c);
            disc(0,.563,.12,.022,0x86a5b5);
            systemKey(0,-.557,.12,.058,true);
            systemKey(.683,-.557,.12,.03,false);
            stick(-1.075,.365,.115,sample.left,LS);
            stick(1.075,.365,.115,sample.right,RS);
            button(X,.973,.169,.056); button(A,1.087,.055,.056);
            button(B,.973,-.059,.056); button(Y,.859,.055,.056);
            button(Plus,.86,-.21,.04); button(Minus,.86,-.337,.04);
        } else {
            systemKey(-.094,.702,.11,.031,false);
            button(A,0,.303,.064);
            button(Minus,-.104,.053,.036); button(Plus,.104,.053,.036);
            systemKey(0,.053,.126,.036,true);
            button(One,0,-.337,.046); button(Two,0,-.47,.046);
            for(int j=0;j<7;j++) for(int k=0;k<4;k++)
                disc((k-1.5f)*.0185f,-.068f-j*.0236f,.101,.006,0x1c2420,6);
            for(int k=0;k<4;k++) slab(-.099f+k*.066f,-.575,.101,.012,.012,k+1==channel?0x1d9bff:0x59605c);
        }
    }
}
}
