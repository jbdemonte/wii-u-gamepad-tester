#include "display.hpp"
#include <algorithm>
#include <cmath>
namespace testpad {
namespace {
using namespace ui;
constexpr XY PRO_HULL[]={{0,157},{60,152},{101,143},{135,130},{162,119},{188,114},{218,118},{244,128},{257,142},{271,162},{290,198},{307,245},{323,301},{334,349},{343,410},{347.5,477},{347.5,550},{343,574},{332,591},{314,603},{296,605.5},{280,602},{262,591},{187,520},{153,495},{132,485},{110,477},{75,470},{28,467},{0,467}};
constexpr XY PRO_FACE[]={{0,207},{38,203},{68,195},{98,185},{125,176},{151,167},{171,163},{191,162},{211,163},{234,172},{254,183},{271,199},{284,220},{292,247},{300,272},{309,300},{322,350},{331,410},{336,477},{336,545},{331,572},{315,588},{296,590},{276,581},{248,556},{200,508},{164,481},{128,462},{95,448},{55,439},{0,437}};
constexpr XY CLS_HULL[]={{0,10},{57,7},{106,1.5},{152,1},{181,4},{197,8},{219,14.5},{239,24},{267,45},{282,62},{291,75},{302,97},{311,128},{312,161},{307,193},{299,220},{290,237},{283,247},{267,265},{238,286},{215,296},{192,304},{149,310.5},{60,305},{0,303}};
constexpr XY PAD_HULL[]={{0,228},{120,228},{225,228.5},{262,232},{290,242},{311,260},{323,286},{328.5,330},{330,401},{327.5,470},{319,520},{301,551},{274,568},{235,575},{120,576},{0,576}};
// Intersect the sampled Catmull-Rom outline with each grid column.
struct Shell {
    Vertex grid[2][21][13]{};
    // A separate 96-segment silhouette, including the curved ends beyond
    // the last column of the lighting grid.
    XY outline[49]{};
    float top(float x) const {
        for(int i=1;i<=20;i++) if(x<=outline[i].x) {
            auto a=outline[i-1],b=outline[i];
            return a.y+(b.y-a.y)*(x-a.x)/(b.x-a.x);
        }
        return outline[20].y;
    }
    template<size_t N> Shell(const XY (&half)[N],float width) {
        XY contour[N*8]{};
        int count=0;
        for(int i=0;i<int(N)-1;i++) {
            XY a=half[std::max(i-1,0)],b=half[i],c=half[i+1],d=half[std::min(i+2,int(N)-1)];
            for(int j=0;j<8;j++) {
                float t=j/8.f;
                auto cubic=[&](float a,float b,float c,float d) {
                    return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
                };
                contour[count++]={cubic(a.x,b.x,c.x,d.x),cubic(a.y,b.y,c.y,d.y)};
            }
        }
        contour[count++]=half[N-1];
        float limit=width*.974f;
        int first=0,last=count-1;
        while(contour[first].x<limit) ++first;
        while(contour[last].x<limit) --last;
        // A straight run needs few points. Give bends a larger share of
        // the fixed outline budget, proportional to their change of tangent.
        auto sample=[&](int from,int to,int base,int spans) {
            float weight[N*8]{};
            for(int i=from+1;i<=to;i++) {
                XY a=contour[i-1],b=contour[i],c=contour[std::min(i+1,count-1)];
                float dx=b.x-a.x,dy=b.y-a.y,u=c.x-b.x,v=c.y-b.y;
                float angle=std::abs(std::atan2(dx*v-dy*u,dx*u+dy*v));
                weight[i]=weight[i-1]+std::hypot(dx,dy)+110*angle;
            }
            int next=from+1;
            outline[base]=contour[from];
            for(int j=1;j<spans;j++) {
                float target=weight[to]*j/spans;
                while(next<to && weight[next]<target) ++next;
                float t=(target-weight[next-1])/(weight[next]-weight[next-1]);
                auto a=contour[next-1],b=contour[next];
                outline[base+j]={a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};
            }
            outline[base+spans]=contour[to];
        };
        sample(0,first,0,20);
        sample(first,last,20,8);
        sample(last,count-1,28,20);
        // Fit the lighting grid to the silhouette, not the other way round.
        for(int i=0;i<=20;i++) {
            for(int j=0;j<=12;j++) {
                float t=j/12.f;
                float x=(1-t)*outline[i].x+t*outline[48-i].x;
                float top=1000,bottom=-1000;
                for(int n=1;n<count;n++) {
                    XY a=contour[n-1],b=contour[n];
                    if((x-a.x)*(x-b.x)>0 || a.x==b.x) continue;
                    float y=a.y+(b.y-a.y)*(x-a.x)/(b.x-a.x);
                    top=std::min(top,y); bottom=std::max(bottom,y);
                }
                float y=top+t*(bottom-top);
                auto gs=[](float d,float w){return std::exp(-d*d/(w*w));};
                float h=bottom-top,e=width-x;
                float white=240+10*gs(y-top-12,24)-34*gs(bottom-y,11)-25*gs(e,12)-16*t-8*gs(y-top,3);
                float light=17+40*gs(t-.02f,.12f)+44*gs(e-7,h*.13f)*std::min(1.f,2*(1-t))
                    +14*gs(bottom-y-7,10)+12*gs(x-y*.5f-h*.1f,h*.2f)*(1-t);
                grid[0][i][j]={{x,y},unsigned(white)*0x010101-0x030003};
                grid[1][i][j]={{x,y},unsigned(light)*0x010101+0x0102};
            }
        }
    }
    void paint(float x,float y,float k,bool black,bool shadow=true) const {
        // Six lighting intervals are enough on the reduced menu models.
        int stride=k<.4f?2:1;
        for(int side:{-1,1}) {
            auto v=[&](int i,int j) {
                Vertex a=grid[black][i][j];
                a.p={x+side*a.p.x*k,y+a.p.y*k};
                return a;
            };
            for(int i=1;i<=20;i++) for(int j=stride;j<=12;j+=stride)
                canvas.quadrangle(v(i-1,j-stride),v(i,j-stride),v(i,j),v(i-1,j));
            // The two halves meet on the centre line. Walk only the exterior.
            auto edge=[&](int i) {
                auto p=outline[i];
                return Vertex{{x+side*p.x*k,y+p.y*k},black?0x767d79u:0x939e98u};
            };
            // Join the eight curved outer spans to all twelve grid rows.
            for(int j=0;j<4;j++) {
                auto a=edge(20+j*2),b=edge(21+j*2),c=edge(22+j*2);
                auto u=v(20,3*j),w=v(20,3*j+1),q=v(20,3*j+2),r=v(20,3*j+3);
                a.rgb=u.rgb; b.rgb=w.rgb; c.rgb=r.rgb;
                canvas.quadrangle(u,a,b,w);
                canvas.tri(w,b,q);
                canvas.quadrangle(q,b,c,r);
            }
            auto band=[&](int i,float distance,unsigned rgb,uint8_t alpha) {
                XY a=edge(std::max(0,i-1)).p,b=edge(std::min(48,i+1)).p;
                float f=distance*side/std::max(.001f,std::hypot(b.x-a.x,b.y-a.y));
                XY q=edge(i).p;
                return Vertex{{q.x+(b.y-a.y)*f,q.y-(b.x-a.x)*f},rgb,alpha};
            };
            for(int i=0;i<48;i++) {
                int j=i+1;
                if(shadow) {
                    canvas.quadrangle(band(i,0,0,135),band(j,0,0,135),band(j,2,0,60),band(i,2,0,60));
                    canvas.quadrangle(band(i,2,0,60),band(j,2,0,60),band(j,5,0,0),band(i,5,0,0));
                }
                canvas.quadrangle(band(i,-1,edge(i).rgb,255),band(j,-1,edge(j).rgb,255),edge(j),edge(i));
                canvas.quadrangle(edge(i),edge(j),band(j,canvas.pixel,edge(j).rgb,0),band(i,canvas.pixel,edge(i).rgb,0));
            }
        }
    }
};
const Shell padShell(PAD_HULL,330),proShell(PRO_HULL,347.5),face(PRO_FACE,336),classic(CLS_HULL,312);
}
void Display::body(const Sample& p,int channel,float cx,float cy,float zoom,const diag::ButtonTracker* marks) {
    bool pad=p.kind==Kind::GamePad,cls=p.kind==Kind::Classic,gc=channel>=5;
    bool black=gc || (cls?wiiBlack:wiiuBlack);
    float k=zoom*(pad?.84f:cls?.64f:.58f);
    float y0=cy+(cls?-156*k:157*zoom-(pad?576:605.5f)*k);
    unsigned buttons=cls?p.extra:p.buttons;
    auto tested=[&](Button id){return marks && marks->countOf(id);};
    auto at=[&](float x,float y){return XY{cx+k*x,y0+k*y};};
    auto rect=[&](float x,float y,float w,float h,float r,unsigned c) {
        auto q=at(x,y);
        canvas.rect(q.x,q.y,w*k,h*k,r*k,c);
    };
    unsigned key=black?0x515854:0xf7fbf8;
    auto labelKey=[&](XY q,const char* s,bool on) {
        if(zoom>.5) renderText(std::round(q.x),std::round(q.y),s,13,on||!black?ink:paper);
    };
    const Shell& shell=pad?padShell:cls?classic:proShell;
    auto shoulder=[&](int m,Button id,const char* s,float a,float b,float rise) {
        bool front=rise==0,done=tested(id),on=buttons&id;
        const int n=zoom<=.5f?6:14;
        float start=shell.top(a),end=shell.top(b);
        auto point=[&](int i,bool lower) {
            float t=float(i)/n,x=a+(b-a)*t;
            float y=shell.top(x);
            float corner=i==0 || i==n?7:i==1 || i==n-1?1:0;
            if(front) y+=lower?31-corner:-3+corner;
            else if(lower) y+=26;
            else y=start+(end-start)*t-rise-12*t*(1-t)+corner;
            return at(m*x,y);
        };
        unsigned light=on?0x9dffb6:black?0x777e81:0xfafdfb;
        unsigned dark=on?0x00d637:black?0x191c1e:0xa7b0aa;
        unsigned border=done?gold:on?0xd2ffdc:black?0x989d9a:0x8f9993;
        float w=done?2.4f:1;
        for(int i=0;i<n;i++)
            canvas.quadrangle({point(i,false),light},{point(i+1,false),light},
                              {point(i+1,true),dark},{point(i,true),dark});
        auto line=[&](XY a,XY b) {
            float dx=b.x-a.x,dy=b.y-a.y;
            float f=w*.5f/std::max(.01f,std::hypot(dx,dy));
            XY p[]={{a.x-dy*f,a.y+dx*f},{b.x-dy*f,b.y+dx*f},
                    {b.x+dy*f,b.y-dx*f},{a.x+dy*f,a.y-dx*f}};
            canvas.polygon(p,4,border,border);
        };
        for(int i=0;i<n;i++) {
            line(point(i,false),point(i+1,false));
            if(front) line(point(i,true),point(i+1,true));
        }
        for(int i:{0,n}) {
            XY bottom=point(i,true);
            if(!front && !pad && !cls) bottom.y-=30*k+2*w;
            line(point(i,false),bottom);
        }
        labelKey(at(m*(a+b)/2,front?131.5f:std::min(start,end)-rise*(pad||cls?.5f:.58f)+1),s,on);
    };
    for(int m:{-1,1}) {
        if(!gc) shoulder(m,m<0?ZL:ZR,m<0?"ZL":"ZR",pad?92:cls?26:150,pad?176:cls?100:232,pad?27:cls?35:46);
        if(cls || pad) shoulder(m,m<0?L:R,m<0?"L":"R",pad?186:112,pad?284:236,pad?27:35);
    }
    shell.paint(cx,y0,k,black);
    if(!pad && !cls) {
        face.paint(cx,y0,k,black,false);
        for(int m:{-1,1}) shoulder(m,m<0?L:R,m<0?"L":"R",136,262,0);
        if(!gc) {
            rect(-15,161,30,8,3,0x08090a);
            rect(-4,191,8,7,1,0x0a0b0c);
            for(int i=1;i<=4;i++) rect(i*29-77,451,8,8,4,channel==i?0x1d9bff:0x626963);
        }
    }
    auto disc=[&](XY q,float r,unsigned c){canvas.ellipse(q,k*r,k*r,c);};
    auto gradient=[&](XY q,float r,unsigned light,unsigned dark,int sides=20) {
        XY points[32];
        if(zoom<=.5f) sides=std::min(sides,12);
        for(int i=0;i<sides;i++) {
            float a=(i+.5f)*6.2831853f/sides;
            points[i]={q.x+r*k*std::cos(a),q.y+r*k*std::sin(a)};
        }
        canvas.polygon(points,sides,light,dark);
    };
    auto keyDisc=[&](XY q,float r,bool on,bool dish=false) {
        disc({q.x,q.y+1.4f*k},r+2,black?0x060707:0x79837c);
        if(zoom>.5f) disc(q,r+1,on?0xd2ffdc:black?0x909897:0x8b958f);
        gradient(q,r,on?0x9dffb6:black?(dish?0x282b2d:0x777c80):(dish?0xb9c2bc:0xffffff),
                     on?0x00d637:black?(dish?0x55585b:0x202325):(dish?0xeef3ef:0xdde4df));
    };
    auto home=[&](float y,float r) {
        auto q=at(0,y);
        keyDisc(q,r,false);
        if(pad) canvas.arc(q,(r+1.6f)*k,(r+1.6f)*k,3*k,0x1d9bff);
        unsigned color=cls?0x2a9be0:black?paper:ink;
        XY roof[]={at(-.59f*r,y),at(0,y-.57f*r),at(.59f*r,y)};
        canvas.polygon(roof,3,color,color);
        rect(-.37f*r,y-.05f*r,.74f*r,.52f*r,0,color);
    };
    auto power=[&](float x,float y,float r) {
        auto q=at(x,y);
        keyDisc(q,r,false);
        canvas.arc(q,.46f*r*k,.46f*r*k,1.5f,0xff4848,-.91f,4.05f);
        canvas.line(at(x,y-.65f*r),q,1.5f,0xff4848);
    };
    auto button=[&](Button id,const char* name,float x,float y,float r) {
        XY q=at(x,y);
        keyDisc(q,r,buttons&id,cls && (id==A || id==B));
        if(tested(id)) canvas.arc(q,k*r+1.5f,k*r+1.5f,2.4,gold);
        labelKey(q,name,buttons&id);
    };
    if(pad) {
        rect(-189,287,378,230,10,0x39403c);
        rect(-181,294,362,216,4,0x040806);
        rect(-78,244,156,25,11,0x212624);
        disc(at(0,256),6,0x86a5b5);
        home(543,14);
        power(174,543,8);
        rect(133,536,15,14,3,key);
        rect(137,540,7,2,0,0x2a9be0);
        rect(140,541,2,6,0,0x2a9be0);
        rect(-259,456,32,32,5,0x899190);
        button(Plus,"+",218,456,11); button(Minus,"-",218,490,11);
    } else if(gc) {
        if(tested(Plus)) rect(-54,271,108,62,28,gold);
        rect(-50,275,100,54,24,buttons&Plus?hot:key);
        labelKey(at(0,302),"START",buttons&Plus);
        button(Z,"Z",205,92,22);
    } else {
        button(Minus,"-",cls?-47:-58,cls?119:286,cls?14:17);
        button(Plus,"+",cls?45:58,cls?119:286,cls?14:17);
        home(cls?119:285,cls?14:17);
        if(!cls) power(0,369,17);
    }
    for(int m:{-1,1}) {
        float x=m*(pad?274:cls?85:205.5f),y=pad?308:cls?222:261,r=pad?34:50;
        Button id=m<0?LS:RS;
        Stick stick=m<0?p.left:p.right;
        XY q=at(x,y);
        if(cls) {
            gradient(q,54,black?0x656c69:0xffffff,black?0x34383b:0x9aa49f,8);
            gradient(q,50,black?0x0a0b0b:0x39413c,black?0x1b1e1d:0x69736d,8);
        } else {
            gradient(q,r+3,0x9ba19e,black?0x363a39:0xf7faf8,32);
            gradient(q,r,0x080a09,black?0x141716:0x59625c,32);
        }
        float reach=pad?6.5f:cls?11:12;
        XY cap=at(x+stick.x*reach,y-stick.y*reach-(cls?3:0));
        bool on=buttons&id,yellow=gc && m>0;
        float size=pad?26.5f:cls?39:41;
        disc(cap,size+1,on?0xd2ffdc:black?0x727978:0xa6b0aa);
        gradient(cap,size,on?0x9dffb6:yellow?0xffec6c:black?0x75797c:0xffffff,
                 on?0x00d637:yellow?0xe4ac17:black?0x1d1f20:0xb6bfb9,28);
        disc(cap,size*.69f+1,on?0xeafff0:yellow?gold:0xaeb4b1);
        gradient(cap,size*.69f,on?0x00c234:yellow?0xe4ad19:black?0x232527:0xdde3df,
                 on?0x7dff9c:yellow?0xffec6c:black?0x4c4f52:0xfdfefd);
        if(tested(id)) canvas.arc(q,r*k,r*k,2.4,gold);
    }
    float dx=pad?-244:cls?-190:-130,dy=pad?386:cls?119:369,b=pad?11.5f:17;
    for(int inset:{6,4,0}) for(bool horizontal:{false,true}) {
        float a=(horizontal?3*b:b)+inset,h=(horizontal?b:3*b)+inset;
        auto q=at(dx-a,dy-h);
        unsigned c=inset==6?(black?0x050606:0x848d87):(black?0x0d0e0f:0x59625c);
        canvas.rect(q.x,q.y,2*a*k,2*h*k,5*k,inset?c:black?0x7d8184:0xffffff,
                    inset?c:black?0x2d2f31:0xe2e8e4);
    }
    int index=0;
    for(Button id:{Right,Up,Left,Down}) {
        float a=index++*1.57079633f,u=std::cos(a),v=-std::sin(a);
        if(buttons&id) rect(dx+2*b*u-b,dy+2*b*v-b,2*b,2*b,3,hot);
        canvas.line(at(dx+1.32f*b*u,dy+1.32f*b*v),at(dx+2.34f*b*u,dy+2.34f*b*v),
                    .174f*b*k,(buttons&id)||!black?ink:paper);
        if(tested(id)) {
            auto q=[&](float t,float n){return at(dx+t*u-n*v,dy+t*v+n*u);};
            for(float n:{-b,b}) canvas.line(q(b+3.6f/k,n),q(3*b,n),2.4,gold);
            canvas.line(q(3*b,-b),q(3*b,b),2.4,gold);
        }
    }
    float x=pad?248:cls?190:132,y=pad?387:cls?120:372,r=pad?14:cls?23:24,step=pad?30:cls?60:49;
    button(X,cls?"x":"X",x,y-(pad?30:46),r);
    button(Y,cls?"y":"Y",x-step,y,r);
    button(B,cls?"b":"B",x,y+(pad?30:46),r);
    button(A,cls?"a":"A",x+step,y,gc?32:r);
}
}
