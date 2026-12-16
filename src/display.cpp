#include "display.hpp"
#include "session.hpp"
#include "hardware.hpp"
#include "words.hpp"
#ifndef PREVIEW
#include <coreinit/memory.h>
#include <coreinit/userconfig.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace testpad {
namespace {
using namespace ui;
void send(void* target,const Vertex* v,int n) {
    auto& d=*static_cast<Display*>(target);
    static SDL_Vertex out[8190];
    for(int i=0;i<n;i++) {
        unsigned c=v[i].rgb;
        out[i]={{v[i].p.x*output.width/854,v[i].p.y*output.height/480},
                {Uint8(c>>16),Uint8(c>>8),Uint8(c),v[i].alpha},{0,0}};
    }
    SDL_SetRenderDrawBlendMode(d.renderer,SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(d.renderer,nullptr,out,n,nullptr,0);
    d.vertices+=n;
    d.batches++;
}
}
void box(SDL_Renderer*,int x,int y,int w,int h,unsigned c,int radius) {
    canvas.rect(x,y,w,h,radius,c);
}
namespace {
TextId kindText(Kind k) {
    switch(k) {
    case Kind::GamePad: return TextId::KindGamePad;
    case Kind::Pro: return TextId::KindPro;
    case Kind::Remote: return TextId::KindRemote;
    case Kind::Classic: return TextId::KindClassic;
    case Kind::Nunchuk: return TextId::KindNunchuk;
    case Kind::Unknown: return TextId::KindUnsupported;
    default: return TextId::KindNoSignal;
    }
}

#ifdef PREVIEW
bool loadFacePair(FontFace,TTF_Font*& normalFont,TTF_Font*& smallFont) {
    const char* path="/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc";
    normalFont=TTF_OpenFont(path,normalFontSize);
    smallFont=TTF_OpenFont(path,smallFontSize);
    return normalFont && smallFont;
}
#else
Language systemLanguage() {
    auto handle=UCOpen();
    if(handle<0) return Language::English;
    alignas(64) uint32_t language=UINT32_MAX;
    alignas(64) UCSysConfig setting{};
    std::strcpy(setting.name,"cafe.language");
    setting.dataType=UC_DATATYPE_UNSIGNED_INT;
    setting.dataSize=sizeof(language);
    setting.data=&language;
    auto rc=UCReadSysConfig(handle,1,&setting);
    UCClose(handle);
    return resolveSystemLanguage(true,rc,setting.error,language);
}
auto sharedDataType(FontFace face) {
    switch(face) {
    case FontFace::Chinese: return OS_SHAREDDATATYPE_FONT_CHINESE;
    case FontFace::Korean: return OS_SHAREDDATATYPE_FONT_KOREAN;
    case FontFace::Taiwanese: return OS_SHAREDDATATYPE_FONT_TAIWANESE;
    default: return OS_SHAREDDATATYPE_FONT_STANDARD;
    }
}
bool loadFacePair(FontFace face,TTF_Font*& normalFont,TTF_Font*& smallFont) {
    void* bytes=nullptr;
    uint32_t length=0;
    if(!OSGetSharedData(sharedDataType(face),0,&bytes,&length) || !bytes || !length) return false;
    auto open=[&](int size) {
        auto stream=SDL_RWFromConstMem(bytes,length);
        return stream ? TTF_OpenFontRW(stream,1,size) : nullptr;
    };
    normalFont=open(normalFontSize);
    if(!normalFont) return false;
    smallFont=open(smallFontSize);
    if(!smallFont) {
        TTF_CloseFont(normalFont);
        normalFont=nullptr;
        return false;
    }
    return true;
}
#endif
struct LoadedFace {
    FontFace face=FontFace::Standard;
    bool loaded=false;
    TTF_Font* normal=nullptr;
    TTF_Font* small=nullptr;
};
struct FontLoadContext {
    const char* version=nullptr;
    std::vector<LoadedFace> faces;
};
bool canLoadFace(void* context,FontFace face) {
    auto& load=*static_cast<FontLoadContext*>(context);
    for(const auto& item: load.faces)
        if(item.face==face) return item.loaded;
    LoadedFace item;
    item.face=face;
    item.loaded=loadFacePair(face,item.normal,item.small);
    load.faces.push_back(item);
    return item.loaded;
}
bool hasFaceGlyphs(void* context,FontFace face,Language language,bool asciiSymbols) {
    auto& load=*static_cast<FontLoadContext*>(context);
    LoadedFace* item=nullptr;
    for(auto& candidate: load.faces)
        if(candidate.face==face) { item=&candidate; break; }
    if(!item || !item->loaded || !item->normal || !item->small) return false;
    for(uint32_t codepoint: requiredGlyphs(language,load.version,asciiSymbols)) {
        const auto glyph=static_cast<Uint32>(codepoint);
        if(!TTF_GlyphIsProvided32(item->normal,glyph) ||
           !TTF_GlyphIsProvided32(item->small,glyph)) return false;
    }
    return true;
}
int measureCallback(void* context,int size,const char* string) {
    return static_cast<Display*>(context)->measureText(size,string);
}
}

bool Display::open() {
    if(SDL_Init(SDL_INIT_VIDEO)<0 || TTF_Init()<0) return false;
#ifdef PREVIEW
    surface=SDL_CreateRGBSurfaceWithFormat(0,output.width,output.height,32,SDL_PIXELFORMAT_RGBA32);
    if(!surface || !(renderer=SDL_CreateSoftwareRenderer(surface))) return false;
#else
    // Display 0 is the TV. GX2 also presents this frame to the 854x480 DRC.
    SDL_DisplayMode mode{};
    SDL_GetCurrentDisplayMode(0,&mode);
    auto create=[this](Resolution target) {
        window=SDL_CreateWindow("Gamepad Tester for Wii U",0,0,target.width,target.height,0);
        if(!window) return false;
        renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
        if(renderer) return true;
        SDL_DestroyWindow(window);
        window=nullptr;
        return false;
    };
    const auto target=Resolution::tv(mode.w,mode.h);
    if(!create(target) && (target.height!=1080 || !create({1280,720}))) return false;
#endif
    if(SDL_GetRendererOutputSize(renderer,&output.width,&output.height)<0 ||
       output.width<=0 || output.height<=0) return false;
#ifdef PREVIEW
    const Language requested=previewLanguage;
#else
    const Language requested=systemLanguage();
#endif
    FontLoadContext loadContext;
    loadContext.version=APP_VERSION;
    FontEnvironment environment;
    environment.context=&loadContext;
    environment.canLoad=&canLoadFace;
    environment.hasGlyphs=&hasFaceGlyphs;
    const FontSelection selection=selectFont(requested,environment);
    if(!selection.usable) {
        for(auto& item: loadContext.faces) {
            if(item.normal) TTF_CloseFont(item.normal);
            if(item.small) TTF_CloseFont(item.small);
        }
        return false;
    }
    for(auto& item: loadContext.faces) {
        if(item.loaded && item.face==selection.face && !normal) {
            normal=item.normal;
            small=item.small;
            item.normal=nullptr;
            item.small=nullptr;
        } else {
            if(item.normal) TTF_CloseFont(item.normal);
            if(item.small) TTF_CloseFont(item.small);
        }
    }
    if(!normal || !small) return false;
    language=selection.language;
    fontFace=selection.face;
    asciiSymbols=selection.asciiSymbols;
    auto convert=[&](const char* value) {
        return asciiSymbols ? applyAsciiSymbols(value) : std::string(value);
    };
    for(int i=0;i<textIdCount;i++) {
        const auto id=static_cast<TextId>(i);
        const auto index=static_cast<size_t>(i);
        localizedTexts[index]=convert(testpad::text(language,id));
        const char* shortForm=abbreviated(language,id);
        abbreviatedTexts[index]=shortForm ? convert(shortForm) : std::string();
        englishTexts[index]=convert(shortEnglish(id));
    }
    canvas.target=this;
    canvas.sink=send;
    canvas.pixel=480.f/output.height;
    return true;
}
Display::~Display() {
    for(auto& item:labels) SDL_DestroyTexture(item.second.texture);

    if(normal) TTF_CloseFont(normal);
    if(small) TTF_CloseFont(small);
    if(TTF_WasInit()) TTF_Quit();
    if(renderer) SDL_DestroyRenderer(renderer);
    if(window) SDL_DestroyWindow(window);
    SDL_FreeSurface(surface);
    SDL_Quit();
}

int Display::measureText(int size,const char* string) {
    lookup.first=string;
    lookup.second=size;
    auto cached=widths.find(lookup);
    if(cached!=widths.end()) return cached->second;
#ifdef PREVIEW
    ++measurements;
#endif
    TTF_Font* font=size>smallFontSize?normal:small;
    if(!font || TTF_SetFontSize(font,output.y(size))<0) return 1<<30;
    int width=0,height=0;
    if(TTF_SizeUTF8(font,string,&width,&height)<0) return 1<<30;
    if(widths.size()>=1024) widths.clear();
    return widths.emplace(lookup,output.logicalWidth(width)).first->second;
}

void Display::renderText(int x,int y,const char* string,int size,unsigned c,bool alignInk) {
    if(!string || !*string) return;
    std::string fallback;
    if(asciiSymbols && (std::strstr(string,"−") || std::strstr(string,"°"))) {
        fallback=applyAsciiSymbols(string);
        string=fallback.c_str();
    }
    canvas.flush();
    lookup.first=string;
    lookup.second=size;
    auto it=labels.find(lookup);
    if(it==labels.end()) {
        if(labels.size()>=1024) {
            SDL_DestroyTexture(labels.begin()->second.texture);
            labels.erase(labels.begin());
        }
        it=labels.try_emplace(lookup).first;
    }
    copies++;
    auto& run=it->second;
    auto& texture=run.texture;
    if(!texture) {
        TTF_Font* font=size>smallFontSize?normal:small;
        if(!font || TTF_SetFontSize(font,output.y(size))<0) return;
        auto surface=TTF_RenderUTF8_Blended(font,string,{255,255,255,255});
        if(!surface) return;
        // Measure the visible ink once. TTF blended surfaces are 32-bit ARGB.
        run.ink={0,0,surface->w,surface->h};
        if(surface->format->BytesPerPixel==4 && SDL_LockSurface(surface)==0) {
            int l=surface->w,t=surface->h,r=-1,b=-1;
            for(int j=0;j<surface->h;j++) {
                auto row=reinterpret_cast<const Uint32*>(static_cast<Uint8*>(surface->pixels)+j*surface->pitch);
                for(int i=0;i<surface->w;i++) if(row[i]&surface->format->Amask) {
                    l=std::min(l,i); t=std::min(t,j);
                    r=std::max(r,i); b=j;
                }
            }
            SDL_UnlockSurface(surface);
            if(r>=l) run.ink={l,t,r-l+1,b-t+1};
        }
        // Keep a common baseline for words. Individual keys use their own ink.
        int top=0,bottom=0;
        if(*string && string[1] && TTF_GlyphMetrics32(font,'H',nullptr,nullptr,&bottom,&top,nullptr)==0)
            run.baselineOffset=run.ink.y+run.ink.h/2-TTF_FontAscent(font)+(top+bottom)/2;
        texture=SDL_CreateTextureFromSurface(renderer,surface);
        SDL_FreeSurface(surface);
        if(!texture) return;
    }
    SDL_SetTextureColorMod(texture,c>>16,(c>>8)&255,c&255);
    SDL_Rect dst=run.ink;
    if(!alignInk) SDL_QueryTexture(texture,nullptr,nullptr,&dst.w,&dst.h);
    dst.x=output.x(x)-dst.w/2;
    dst.y=output.y(y)-dst.h/2+(alignInk?run.baselineOffset:0);
#ifdef PREVIEW
    SDL_Rect bounds=dst;
    if(!alignInk) {
        bounds.x+=run.ink.x; bounds.y+=run.ink.y;
        bounds.w=run.ink.w; bounds.h=run.ink.h;
    }
    auto report=[&](const char* reason) {
        if(++overlaps<=12) std::fprintf(stderr,"%s %d %s %s @%d,%d\n",scenario,int(language),reason,string,x,y);
    };
    if(size<13 || bounds.x<output.x(24) || bounds.y<output.y(16) ||
        bounds.x+bounds.w>output.x(830) || bounds.y+bounds.h>output.y(464)) report("bounds");
    // Sample the composited backing at the centre of each run, before
    // drawing its ink. This includes translucent decoration.
    SDL_RenderFlush(renderer);
    int px=bounds.x+bounds.w/2,py=bounds.y+bounds.h/2;
    if(px>=0 && py>=0 && px<surface->w && py<surface->h) {
        auto pixel=static_cast<Uint8*>(surface->pixels)+py*surface->pitch+4*px;
        auto luminance=[](int r,int g,int b) {
            auto linear=[](int v) {
                double x=v/255.;
                return x<.04045?x/12.92:std::pow((x+.055)/1.055,2.4);
            };
            return .05+.2126*linear(r)+.7152*linear(g)+.0722*linear(b);
        };
        double fg=luminance(c>>16,c>>8&255,c&255),bg=luminance(pixel[0],pixel[1],pixel[2]);
        if(std::max(fg,bg)<4.5*std::min(fg,bg)) report("contrast");
    }
    if(copies>512) std::abort();
    for(int i=0;i<copies-1;i++) if(SDL_HasIntersection(&bounds,&textBounds[i])) report("overlap");
    textBounds[copies-1]=bounds;
#endif
    SDL_RenderCopy(renderer,texture,alignInk?&run.ink:nullptr,&dst);
}

void Display::text(int x,int y,const char* str,unsigned c,bool compact,bool dynamic) {
    // Keep digits stationary, even with a proportional font. Cache only glyphs
    // for changing measurements so that memory use stays bounded.
    if(dynamic) {
        int count=0;
        for(auto p=str;*p;p++) if((*p&0xc0)!=0x80) ++count;
        int start=x-(count-1)*5;
        while(*str) {
            char glyph[5]{};
            int n=0;
            do glyph[n++]=*str++; while((*str&0xc0)==0x80 && n<4);
            if(glyph[0]!=' ') renderText(start,y,glyph,compact?(glyph[0]=='W'?13:smallFontSize):normalFontSize,c,false);
            start+=10;
        }
        return;
    }
    renderText(x,y,str,compact?smallFontSize:normalFontSize,c);
}

void Display::label(int x,int y,TextId id,unsigned c,bool compact,int maxWidth) {
    const int baseSize=compact?smallFontSize:normalFontSize;
    const FitKey key{static_cast<int>(id),baseSize,maxWidth};
    auto it=fitCache.find(key);
    if(it==fitCache.end()) {
        const auto index=static_cast<size_t>(id);
        const auto& primary=localizedTexts[index];
        const auto& shortForm=abbreviatedTexts[index];
        const auto& english=englishTexts[index];
        const FittedText fit=fitText(primary.c_str(),
            shortForm.empty()?nullptr:shortForm.c_str(),english.c_str(),
            baseSize,maxWidth,&measureCallback,this);
        it=fitCache.emplace(key,FitValue{fit.text?fit.text:"",fit.size}).first;
    }
    renderText(x,y,it->second.text.c_str(),it->second.size,c);
}

void Display::begin(const diag::Session& s) {
    current=&s;
#ifdef PREVIEW
    displayedNumbers.clear();
#endif
    vertices=batches=copies=0;
    SDL_SetRenderDrawColor(renderer,0,5,1,255);
    SDL_RenderClear(renderer);
}
void Display::clip(int x,int y,int w,int h) {
    canvas.flush();
    SDL_Rect rect{output.x(x),output.y(y),output.x(x+w)-output.x(x),output.y(y+h)-output.y(y)};
    SDL_RenderSetClipRect(renderer,w?&rect:nullptr);
}
void Display::fit(int x,int y,int w,const char* s,int size,unsigned c,int align) {
    while(size>13 && measureText(size,s)>w) --size;
    int width=measureText(size,s);
#ifdef PREVIEW
    if(width>w && ++overlaps<=12) std::fprintf(stderr,"%s %d fit %s %d > %d\n",scenario,int(language),s,width,w);
#endif
    renderText(x+align*(w-width)/2,y,s,size,c);
}
void Display::number(int x,int y,float value,const char* format,unsigned c) {
    char buf[40]="--";
    if(value==0) value=0;
    if(std::isfinite(value)) std::snprintf(buf,sizeof buf,format,value);
    int width=0;
    for(auto p=buf;*p;p++) if((*p&0xc0)!=0x80) width+=10;
#ifdef PREVIEW
    displayedNumbers[{x,y}]=buf;
#endif
    text(x-width/2,y,buf,c,true,true);
}
bool Display::pressed(int x,int y,int w,int h) const {
    return current && current->contact.over(x,y,w,h);
}
void Display::panel(int x,int y,int w,int h,bool active,unsigned fill,bool down) {
    canvas.rect(x,y,w,h,6,active?hot:line);
    int d=active?2:1;
    canvas.rect(x+d,y+d,w-d*2,h-d*2,5,down?0x000200:active?tint:fill);
}
void Display::icon(std::string_view id,float x,float y,float size,unsigned col) {
    float k=size/24;
    auto stroke=[&](char t,float a,float b,float d,float e=0,float f=0,float g=0) {
        auto p=[&](float u,float v){return XY{x+(u-12)*k,y+(v-12)*k};};
        XY o=p(a,b);
        constexpr float rad=.017453293f;
        if(t=='l') canvas.line(o,p(d,e),2*k,col);
        if(t=='d') canvas.ellipse(o,k*d,k*d,col);
        if(t=='c') canvas.arc(o,k*d,k*d,2*k,col);
        if(t=='a') canvas.arc(o,k*d,k*d,2*k,col,e*rad,f*rad);
        if(t=='e') canvas.arc(o,k*d,k*e,2*k,col,0,6.283185f,f*rad);
        if(t=='r') {
            auto center=p(a+d/2,b+e/2);
            auto corner=[&](int i) {
                float u=(i==0||i==3?-d:d)*k/2,v=(i<2?-e:e)*k/2;
                return XY{center.x+u*std::cos(g*rad)-v*std::sin(g*rad),center.y+v*std::cos(g*rad)+u*std::sin(g*rad)};
            };
            for(int i=0;i<4;i++) canvas.line(corner(i),corner((i+1)%4),2*k,col);
        }
    };
#include "icons.inc"
}
void Display::action(int slot,Word id,const char* key,bool enabled,bool swatch) {
    int x=slot==0?24:slot==1?216:610,w=slot==0?180:slot==1?186:220;
    bool primary=slot==2 && enabled;
    if(primary) for(int r:{6,3}) canvas.rect(x-r,416-r,w+2*r,48+2*r,6+r,hot,hot,r==6?18:30);
    panel(x,416,w,48,primary,card,enabled && pressed(slot?x:0,410,slot==0?204:slot==1?186:244,70));
    int extra=(key?34:0)+(swatch?32:0);
    int size=17;
    auto s=tr(id);
    while(size>13 && measureText(size,s)>w-16-extra) size--;
    if(measureText(size,s)>w-16-extra) {
        auto shortText=shortWord(id,language);
        s=shortText && measureText(size,shortText)<=w-16-extra?shortText:word(id,Language::English);
    }
    int start=x+(w-extra-measureText(size,s))/2;
    if(key) {
        canvas.ellipse({float(start+12),440},12,12,enabled?paper:dim);
        renderText(start+12,440,key,14,ink);
        start+=34;
    }
    renderText(start+measureText(size,s)/2,440,s,size,!enabled?dim:primary?hot:paper);
    if(swatch) {
        float cx=start+measureText(size,s)+18;
        canvas.ellipse({cx,440},11,11,ice);
        canvas.ellipse({cx,440},9,9,(current->source==0 || current->accessory==Kind::Pro?wiiuBlack:wiiBlack)?0x202323:paper);
    }
}
void Display::room(int x,int y,int w,int h,int tw) {
    int cx=x+w/2;
    clip(x+8,y+8,w-16,h-16);
    canvas.rect(x,y,w,h,0,0x000904,0x000502,100);
    for(int i=-9;i<=9;i++) canvas.line({cx+i*tw/13.f,float(y+68)},{float(cx+i*118),float(y+h)},1,0x073017);
    for(int i=1;i<=8;i++) {
        float yy=y+68+(h-68)*std::pow(i/8.4f,2.1f);
        canvas.rect(x,yy,w,1,0,0x073017);
    }
    canvas.ellipse({float(cx),y+37.f},tw*.85f,75,0x005a18,0,true);
    clip();
    canvas.rect(cx-tw/2,y+12,tw,50,8,0x1f7a3d);
    canvas.rect(cx-tw/2+2,y+14,tw-4,46,6,0x000301);
    canvas.rect(cx-26,y+65,52,4,2,0x4f9a68);
}
void Display::hands(const Sample& p,int channel,const diag::Session& s,Scene scene,float gap,bool gyro) {
    bool pair=p.kind==Kind::Nunchuk && !gyro;
    if(!pair) gap=0;
    scene.black=wiiBlack;
    auto left=diag::wiimoteMultiply(diag::yawWorld(-9),s.nunPose.pose);
    auto right=diag::wiimoteMultiply(diag::yawWorld(pair?9:0),s.remotePose.pose);
    if(gyro && s.gyro.centered) right=s.gyro.pose;
    if(pair) {
        scene.cable(canvas,scene.point(left,{-gap,0,0},{0,-.073,-.63}),scene.point(right,{gap,0,0},{0,-.02,-.83}),s.page==diag::Page::Menu?304:404);
        scene.draw(canvas,Kind::Nunchuk,left,{-gap,0,0},p,channel,false,!s.nunPose.visible());
    }
    scene.draw(canvas,Kind::Remote,right,{gap,0,0},p,channel,pair||(!gyro&&p.kind==Kind::Classic),gyro && s.gyro.centered?!s.gyro.valid:!s.remotePose.visible());
}
void Display::power(int x,int y,const Hardware& hw,int source) {
    auto b=hw.battery(source);
    if(!source) {
        panel(x,y-10,38,20);
        number(x+34,y,b.levelValid?float(b.level):NAN,"%.0f",ice);
        return;
    }
    unsigned col=!b.levelValid?dim:b.level<=1?gold:hot;
    canvas.rect(x,y-7,28,14,3,col);
    canvas.rect(x+2,y-5,24,10,2,night);
    canvas.rect(x+30,y-3,3,6,1,col);
    if(!b.levelValid) renderText(x+14,y,"?",13,col);
    else for(int i=0;i<b.level && i<4;i++) canvas.rect(x+4+i*5.5f,y-4,4,8,0,col);
    if(b.wired || b.charging) renderText(x+43,y,b.charging?"+":"U",13,col);
}
void Display::draw(const Monitor& m,const diag::Session& s,const Hardware& hw) {
    begin(s);
    for(int i=0;i<5;i++) {
        int x=tabStart+tabStep*i;
        const auto& p=m.pads[i];
        bool active=m.selected==i,on=p.buttons||p.extra;
        panel(x,16,131,48,active && p.supported(),p.supported()?card:0x000401,p.supported() && pressed(x,16,131,48));
        if(p.supported()) {
            icon(!i?"pad":p.kind==Kind::Pro?"pro":"wiimote",x+21,40,25,!i&&on?gold:active?hot:ice);
            fit(x+73,30,68,!i?"GamePad":p.kind==Kind::Pro?"Pro":"Wiimote",14,active?paper:ice);
            power(x+40,50,hw,i);
        } else label(x+53,40,TextId::KindNoSignal,dim,true,94);
        if(i) {
            canvas.ellipse({float(x+114),40},10,10,on?gold:active?hot:0x0d3a1d);
            char digit[]={char('0'+i),0};
            renderText(x+114,40,digit,13,on||active?ink:ice);
        }
    }
    panel(699,16,131,48,false,card,pressed(699,16,131,48));
    label(739,40,TextId::Auto,ice,true,70);
    canvas.rect(782,30,34,20,10,m.locked?line:hot);
    canvas.ellipse({m.locked?792.f:806.f,40},7,7,m.locked?ice:ink);
    Sample empty;
    const auto& p=m.selected<0?empty:m.pads[m.selected];
    bool cls=p.kind==Kind::Classic;
    char ports[32]="GC ";
    bool any=false;
    for(int i=0;i<4;i++) if(s.ports[i].present) {
        any=true;
        char digit[]={char('1'+i),' ',0};
        std::strcat(ports,digit);
    }
    std::strcat(ports," START 1 s");
    if(!p.supported()) {
        room(24,76,806,328,540);
        if(any && !m.locked) text(427,113,ports,ice);
        else label(427,113,m.locked?kindText(p.kind):TextId::NoController,paper,false,486);
        if(m.locked) number(682,113,m.selected,"%.0f");
        label(427,242,TextId::PressPairedButton,paper,false,560);
    } else if(diag::wiimoteMenuFamily(p.kind)) {
        room(24,76,cls?230:806,328,cls?190:260);
        if(p.kind==Kind::Nunchuk) renderText(427,113,"Wiimote + Nunchuk",19,paper);
        else label(cls?139:427,113,kindText(Kind::Remote),paper,false,cls?184:250);
        Scene scene=cls?Scene{139,266,110}:Scene{427,272,150};
        if(cls) {
            scene.black=wiiBlack;
            scene.cable(canvas,{506,310},scene.point(s.remotePose.pose,{},{0,-.02,-.83}),404);
        }
        clip(24,76,cls?230:806,328);
        hands(p,m.selected,s,scene,.74);
        clip();
        auto cardFor=[&](bool nun) {
            int x=nun?36:656;
            panel(x,88,162,304);
            icon(nun?"nunchuk":"wiimote",x+20,110,22,hot);
            text(x+91,110,nun?"Nunchuk":"Wiimote",paper,true);
            auto& g=nun?s.nunPose:s.remotePose;
            icon("roll",x+23,144,18,ice); icon("pitch",x+23,172,18,ice);
            number(x+146,144,g.visible()?g.roll:NAN,asciiSymbols?"%+.0f":"%+.0f°");
            number(x+146,172,g.visible()?g.pitch:NAN,asciiSymbols?"%+.0f":"%+.0f°");
            auto pill=[&](int xx,int w,const char* name,bool on) {
                canvas.rect(xx,213,w,26,13,on?hot:tint);
                renderText(xx+w/2,226,name,15,on?ink:paper);
            };
            if(nun) {
                pill(x+14,62,"C",p.extra&C); pill(x+86,62,"Z",p.extra&Z);
                renderText(x+35,262,"Stick",13,ice);
                number(x+148,262,p.left.x); number(x+148,281,p.left.y);
            } else pill(x+14,134,"B",p.buttons&B);
            auto data=hw.pad(m.selected);
            auto acc=nun?data.nunchukAcc:data.acc;
            renderText(x+45,312,"ACC (g)",13,ice);
            int y=312;
            for(float v:{acc.x,acc.y,acc.z}) {
                number(x+148,y,g.fresh||g.visible()?v:NAN,"%+.3f",ice);
                y+=19;
            }
        };
        if(!cls) cardFor(false);
        if(p.kind==Kind::Nunchuk) cardFor(true);
    }
    if(cls || p.kind==Kind::GamePad || p.kind==Kind::Pro) {
        if(!cls) panel(24,76,806,328);
        else panel(475,326,355,78);
        body(p,m.selected,cls?540:427,cls?221:240,1);
        for(int i=0;i<2;i++) {
            auto stick=i?p.right:p.left;
            int x=cls?566+168*i:p.kind==Kind::Pro?95+664*i:356+142*i,y=cls?354:p.kind==Kind::GamePad?201:158;
            label(x,y-(cls?16:26),i?TextId::Right:TextId::Left,ice,true,100);
            number(x+38,y,stick.x,"X %+.3f"); number(x+38,y+20,stick.y,"Y %+.3f");
        }
        if(p.kind==Kind::GamePad) {
            auto gp=hw.gamePad();
            auto xyz=[&](int y,const char* name,Vec3f v) {
                renderText(316,y,name,13,ice);
                int x=421;
                for(float a:{v.x,v.y,v.z}) {
                    number(x,y,gp.valid?a:NAN,"%+.2f");
                    x+=70;
                }
            };
            xyz(244,"Gyro XYZ",gp.gyro);
            xyz(267,"ACC (g)",gp.acc);
            fit(355,300,120,tr(Word::MenuTouch),14,ice,-1);
            auto t=s.rawTouch;
            number(481,300,t.valid?t.x:NAN,"X %.0f",gold);
            number(559,300,t.valid?t.y:NAN,"Y %.0f",gold);
        }
        if(cls) { number(710,392,p.l,"L %.3f"); number(800,392,p.r,"R %.3f"); }
    }
    if(s.motionAvailable(p.kind)) action(0,Word::MenuMotion);
    if(any || s.gcHolding) renderText(407,429,ports,15,ice);
    else if(!m.locked && diag::wiimoteMenuFamily(p.kind)) fit(407,429,390,tr(Word::RemoteTestsHint),15,ice);
    else label(407,429,m.locked?TextId::LockedHint:TextId::UnlockHint,ice,true,390);
    label(372,451,TextId::CloseHint,paper,true,280);
    renderText(554,451,APP_VERSION,13,ice);
    panel(610,416,220,48,p.supported(),card,p.supported() && pressed(610,410,244,70));
    fit(720,431,202,tr(Word::AllTests),17,p.supported()?hot:dim);
    fit(720,451,206,tr(Word::HoldPair),13,ice);
    if(s.progress) canvas.rect(s.gcHolding?280:620,458,(s.gcHolding?250:200)*s.progress/1000.f,3,1,gold);
    auto t=s.rawTouch;
    if(t.down && t.valid) canvas.ellipse({float(t.x),float(t.y)},7,7,gold);
    canvas.flush();
}
}
