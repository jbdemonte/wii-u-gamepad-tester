#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace testpad {
enum class Language : uint8_t {
    Japanese = 0,
    English,
    French,
    German,
    Italian,
    Spanish,
    ChineseSimplified,
    Korean,
    Dutch,
    Portuguese,
    Russian,
    ChineseTraditional
};
constexpr int languageCount = 12;

Language languageFromCode(uint32_t code);
Language resolveSystemLanguage(bool openOk, int32_t readResult, uint32_t keyError, uint32_t code);

enum class TextId : uint8_t {
    TabGamePad,
    TabChannel1,
    TabChannel2,
    TabChannel3,
    TabChannel4,
    Auto,
    FollowActive,
    Resume,
    Connected,
    KindGamePad,
    KindPro,
    KindRemote,
    KindClassic,
    KindNunchuk,
    KindUnsupported,
    KindNoSignal,
    UnsupportedLine1,
    UnsupportedLine2,
    NoController,
    PressPairedButton,
    Back,
    Left,
    Right,
    ClickLeft,
    ClickRight,
    LockedHint,
    UnlockHint,
    CloseHint,
    Count
};
constexpr int textIdCount = static_cast<int>(TextId::Count);

const char* text(Language language, TextId id);
const char* abbreviated(Language language, TextId id);
const char* shortEnglish(TextId id);

enum class FontFace : uint8_t { Standard, Chinese, Korean, Taiwanese };
FontFace fontFaceFor(Language language);

struct FontEnvironment {
    void* context = nullptr;
    bool (*canLoad)(void*, FontFace) = nullptr;
    bool (*hasGlyphs)(void*, FontFace, Language, bool asciiSymbols) = nullptr;
};
struct FontSelection {
    Language language = Language::English;
    FontFace face = FontFace::Standard;
    bool asciiSymbols = false;
    bool usable = false;
};
FontSelection selectFont(Language requested, const FontEnvironment& environment);

bool isValidUtf8(std::string_view text);
std::string applyAsciiSymbols(std::string_view text);
std::vector<uint32_t> requiredGlyphs(Language language, std::string_view version, bool asciiSymbols);

constexpr int minFontSize = 13;
constexpr int normalFontSize = 19;
constexpr int smallFontSize = 15;

using MeasureText = int (*)(void*, int size, const char* text);
struct FittedText {
    const char* text = nullptr;
    int size = minFontSize;
    bool fits = false;
};
FittedText fitText(const char* primary, const char* abbreviated, const char* englishShort,
                   int baseSize, int maxWidth, MeasureText measure, void* context);

namespace layout {
constexpr int tabMaxWidth = 118;
constexpr int titleMaxWidth = 200;
constexpr int stateMaxWidth = 520;
constexpr int helpMaxWidth = 760;
constexpr int backMaxWidth = 78;
constexpr int sideMaxWidth = 124;
constexpr int bottomHintMaxWidth = 404;
constexpr int closeHintMaxWidth = 380;
constexpr int touchCoordMaxWidth = 150;
constexpr int keyMaxWidth(int width) { return width > 6 ? width - 6 : width; }
}
}
