#pragma once
#include "model.hpp"
#include "scene.hpp"
#include "words.hpp"
#include "resolution.hpp"
#include "language.hpp"
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <map>
#include <string>
#include <utility>
#include <tuple>
namespace testpad {
class Hardware;
namespace diag { class Session; class ButtonTracker; }
// Both views use the same SDL renderer and the same output for its lifetime.
inline Resolution output;
void box(SDL_Renderer*,int x,int y,int w,int h,unsigned color,int radius=0);

inline Canvas canvas;
namespace ui {
constexpr unsigned night=0x000501,card=0x020d06,line=0x12502a,tint=0x052b12,
 paper=0xd6ffe0,ice=0x86d9a0,dim=0x54a06e,hot=0x00ff41,gold=0xffc93c,red=0xff6b6b,ink=0x001a07;
}
struct Display {
#ifdef PREVIEW
    const char* scenario="";
    int overlaps=0,measurements=0;
    std::map<std::pair<int,int>,std::string> displayedNumbers;
    SDL_Rect textBounds[512]{};
#endif
    int vertices=0,batches=0,copies=0;
    bool wiiBlack=false,wiiuBlack=true;
    const diag::Session* current=nullptr;
    void begin(const diag::Session&);
    void panel(int,int,int,int,bool active=false,unsigned fill=ui::card,bool pressed=false);
    bool pressed(int x,int y,int w,int h) const;
    void icon(std::string_view,float,float,float,unsigned);
    void action(int,Word,const char* key=nullptr,bool enabled=true,bool swatch=false);
    void room(int x,int y,int w,int h,int tvWidth);
    void fit(int x,int y,int width,const char*,int size,unsigned,int align=0);
    void hands(const Sample&,int,const diag::Session&,Scene,float gap,bool gyro=false);
    void body(const Sample&,int,float,float,float,const diag::ButtonTracker* marks=nullptr);
    void clip(int x=0,int y=0,int w=0,int h=0);
    void number(int x,int y,float value,const char* format="%+.3f",unsigned c=ui::paper);
    const char* tr(Word w) const { return word(w,language); }
    SDL_Surface* surface=nullptr;
    Language previewLanguage=Language::French;
    SDL_Window* window=nullptr;
    SDL_Renderer* renderer=nullptr;
    TTF_Font* normal=nullptr;
    TTF_Font* small=nullptr;
    struct GlyphRun { SDL_Texture* texture=nullptr; SDL_Rect ink{}; int baselineOffset=0; };
    std::map<std::pair<std::string,int>,GlyphRun> labels;
    std::pair<std::string,int> lookup;
    std::map<std::pair<std::string,int>,int> widths;
    Language language=Language::English;
    FontFace fontFace=FontFace::Standard;
    bool asciiSymbols=false;
    std::array<std::string,textIdCount> localizedTexts{};
    std::array<std::string,textIdCount> abbreviatedTexts{};
    std::array<std::string,textIdCount> englishTexts{};
    struct FitKey {
        int id;
        int baseSize;
        int maxWidth;
        bool operator<(const FitKey& other) const {
            if(id!=other.id) return id<other.id;
            if(baseSize!=other.baseSize) return baseSize<other.baseSize;
            return maxWidth<other.maxWidth;
        }
    };
    struct FitValue {
        std::string text;
        int size=minFontSize;
    };
    std::map<FitKey,FitValue> fitCache;
    std::string exportLine,exportDetail,exportPrefix;
    bool open();
    ~Display();
    void draw(const Monitor&,const diag::Session&,const Hardware&);
    void power(int x,int y,const Hardware&,int source);
    void text(int x,int y,const char*,unsigned color,bool compact=false,bool dynamic=false);
    void label(int x,int y,TextId,unsigned color,bool compact,int maxWidth);
    void renderText(int x,int y,const char*,int size,unsigned color,bool alignInk=true);
    int measureText(int size,const char*);
};
}
