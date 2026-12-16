#include "language.hpp"
#include "words.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
using namespace testpad;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(0)

namespace {
uint32_t nextCodepoint(const char*& pointer) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(pointer);
    unsigned char first = *bytes;
    if(first < 0x80) {
        pointer++;
        return first;
    }
    int extra = 0;
    uint32_t value = 0;
    if((first & 0xE0) == 0xC0) {
        extra = 1;
        value = first & 0x1F;
    } else if((first & 0xF0) == 0xE0) {
        extra = 2;
        value = first & 0x0F;
    } else {
        extra = 3;
        value = first & 0x07;
    }
    pointer++;
    for(int i = 0; i < extra; i++) value = (value << 6) | (static_cast<unsigned char>(*pointer++) & 0x3F);
    return value;
}

int codepointCount(const char* string) {
    int count = 0;
    while(*string) {
        nextCodepoint(string);
        count++;
    }
    return count;
}

bool containsRange(const char* string, uint32_t low, uint32_t high) {
    while(*string) {
        uint32_t codepoint = nextCodepoint(string);
        if(codepoint >= low && codepoint <= high) return true;
    }
    return false;
}

bool containsCodepoint(const std::vector<uint32_t>& glyphs, uint32_t codepoint) {
    return std::binary_search(glyphs.begin(), glyphs.end(), codepoint);
}

int lengthMeasure(void*, int size, const char* text) {
    return static_cast<int>(std::strlen(text)) * size;
}

struct CountingMetric {
    int minSize = 100;
    int calls = 0;
};

int countingMeasure(void* context, int size, const char* text) {
    auto* metric = static_cast<CountingMetric*>(context);
    metric->calls++;
    if(size < metric->minSize) metric->minSize = size;
    return static_cast<int>(std::strlen(text)) * size;
}

int wideUnits(uint32_t codepoint) {
    if(codepoint == 0x20) return 28;
    if((codepoint >= 0x1100 && codepoint <= 0x11FF) ||
       (codepoint >= 0x2E80 && codepoint <= 0x9FFF) ||
       (codepoint >= 0xAC00 && codepoint <= 0xD7AF) ||
       (codepoint >= 0xF900 && codepoint <= 0xFAFF) ||
       (codepoint >= 0xFF00 && codepoint <= 0xFFEF)) return 100;
    if(codepoint >= 0x0400 && codepoint <= 0x04FF) return 62;
    return 56;
}

int simulatedMeasure(void*, int size, const char* text) {
    int units = 0;
    while(*text) units += wideUnits(nextCodepoint(text));
    return (units * size + 99) / 100;
}

struct FakeFonts {
    bool loadable[4] = {true, true, true, true};
    bool glyphs[4][languageCount][2];
    int loadCalls[4] = {0, 0, 0, 0};
    FakeFonts() {
        for(auto& face: glyphs)
            for(auto& language: face)
                for(auto& variant: language) variant = true;
    }
};

bool fakeCanLoad(void* context, FontFace face) {
    auto* fonts = static_cast<FakeFonts*>(context);
    fonts->loadCalls[static_cast<int>(face)]++;
    return fonts->loadable[static_cast<int>(face)];
}

bool fakeHasGlyphs(void* context, FontFace face, Language language, bool asciiSymbols) {
    auto* fonts = static_cast<FakeFonts*>(context);
    return fonts->glyphs[static_cast<int>(face)][static_cast<int>(language)][asciiSymbols ? 1 : 0];
}

struct Slot {
    TextId id;
    int baseSize;
    int maxWidth;
};
}

int main() {
    // Les douze codes système, dans l'ordre imposé.
    CHECK(languageFromCode(0) == Language::Japanese);
    CHECK(languageFromCode(1) == Language::English);
    CHECK(languageFromCode(2) == Language::French);
    CHECK(languageFromCode(3) == Language::German);
    CHECK(languageFromCode(4) == Language::Italian);
    CHECK(languageFromCode(5) == Language::Spanish);
    CHECK(languageFromCode(6) == Language::ChineseSimplified);
    CHECK(languageFromCode(7) == Language::Korean);
    CHECK(languageFromCode(8) == Language::Dutch);
    CHECK(languageFromCode(9) == Language::Portuguese);
    CHECK(languageFromCode(10) == Language::Russian);
    CHECK(languageFromCode(11) == Language::ChineseTraditional);
    CHECK(languageCount == 12);
    CHECK(languageFromCode(12) == Language::English);
    CHECK(languageFromCode(99) == Language::English);
    CHECK(languageFromCode(UINT32_MAX) == Language::English);

    // Retours et erreurs de lecture: toujours l'anglais par défaut.
    CHECK(resolveSystemLanguage(true, 0, 0, 0) == Language::Japanese);
    CHECK(resolveSystemLanguage(true, 0, 0, 2) == Language::French);
    CHECK(resolveSystemLanguage(true, 0, 0, 11) == Language::ChineseTraditional);
    CHECK(resolveSystemLanguage(false, 0, 0, 2) == Language::English);
    CHECK(resolveSystemLanguage(true, -1, 0, 2) == Language::English);
    CHECK(resolveSystemLanguage(true, 0, 1, 2) == Language::English);
    CHECK(resolveSystemLanguage(true, 0, 0, 42) == Language::English);
    CHECK(resolveSystemLanguage(true, -5, 3, UINT32_MAX) == Language::English);

    // Catalogue complet, UTF-8 valide, marques et nombres stables.
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        for(int idIndex = 0; idIndex < textIdCount; idIndex++) {
            const auto id = static_cast<TextId>(idIndex);
            const char* value = text(language, id);
            CHECK(value && *value);
            CHECK(isValidUtf8(value));
            const char* fallback = shortEnglish(id);
            CHECK(fallback && *fallback);
            CHECK(isValidUtf8(fallback));
            if(const char* shortForm = abbreviated(language, id)) {
                CHECK(*shortForm);
                CHECK(isValidUtf8(shortForm));
                CHECK(codepointCount(shortForm) <= codepointCount(value));
            }
        }
        CHECK(std::strcmp(text(language, TextId::TabGamePad), "GamePad") == 0);
        CHECK(std::strcmp(text(language, TextId::KindGamePad), "GamePad") == 0);
        CHECK(std::strcmp(text(language, TextId::KindPro), "Pro Wii U") == 0);
        CHECK(std::strcmp(text(language, TextId::KindRemote), "Wiimote") == 0);
        CHECK(std::strcmp(text(language, TextId::KindNunchuk), "Nunchuk") == 0);
        CHECK(std::strcmp(text(language, TextId::Auto), "Auto") == 0);
        CHECK(std::strstr(text(language, TextId::CloseHint), "HOME") != nullptr);
        CHECK(std::strstr(text(language, TextId::LockedHint), "Auto") != nullptr);
        const TextId channels[] = {TextId::TabChannel1, TextId::TabChannel2,
                                   TextId::TabChannel3, TextId::TabChannel4};
        for(int i = 0; i < 4; i++) {
            const char expected = static_cast<char>('1' + i);
            CHECK(std::strchr(text(language, channels[i]), expected) != nullptr);
        }
    }

    // Accents, écritures asiatiques et cyrillique réellement présents.
    CHECK(containsRange(text(Language::French, TextId::Connected), 0x00C0, 0x00FF));
    CHECK(containsRange(text(Language::French, TextId::PressPairedButton), 0x00C0, 0x00FF));
    CHECK(containsRange(text(Language::German, TextId::KindUnsupported), 0x00C0, 0x00FF));
    CHECK(containsRange(text(Language::Spanish, TextId::KindClassic), 0x00C0, 0x00FF));
    CHECK(containsRange(text(Language::Portuguese, TextId::KindUnsupported), 0x00C0, 0x00FF));
    CHECK(containsRange(text(Language::Russian, TextId::TabChannel1), 0x0400, 0x04FF));
    CHECK(containsRange(text(Language::Japanese, TextId::TabChannel1), 0x3040, 0x30FF));
    CHECK(containsRange(text(Language::Korean, TextId::TabChannel1), 0xAC00, 0xD7AF));
    CHECK(containsRange(text(Language::ChineseSimplified, TextId::TabChannel1), 0x4E00, 0x9FFF));
    CHECK(containsRange(text(Language::ChineseTraditional, TextId::TabChannel1), 0x4E00, 0x9FFF));

    // Symboles ASCII de secours.
    CHECK(applyAsciiSymbols("A   •   B − C") == "A   -   B - C");
    CHECK(applyAsciiSymbols("HOME   •   Close") == "HOME   -   Close");
    CHECK(isValidUtf8(applyAsciiSymbols("Texte • déjà − vérifié")));
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        for(int idIndex = 0; idIndex < textIdCount; idIndex++) {
            const auto id = static_cast<TextId>(idIndex);
            const std::string converted = applyAsciiSymbols(text(language, id));
            CHECK(isValidUtf8(converted));
            const char* pointer = converted.c_str();
            while(*pointer) {
                const uint32_t codepoint = nextCodepoint(pointer);
                CHECK(codepoint != 0x2022 && codepoint != 0x2212);
            }
        }
    }

    // Choix de police par langue.
    CHECK(fontFaceFor(Language::Japanese) == FontFace::Standard);
    CHECK(fontFaceFor(Language::English) == FontFace::Standard);
    CHECK(fontFaceFor(Language::French) == FontFace::Standard);
    CHECK(fontFaceFor(Language::German) == FontFace::Standard);
    CHECK(fontFaceFor(Language::Italian) == FontFace::Standard);
    CHECK(fontFaceFor(Language::Spanish) == FontFace::Standard);
    CHECK(fontFaceFor(Language::ChineseSimplified) == FontFace::Chinese);
    CHECK(fontFaceFor(Language::Korean) == FontFace::Korean);
    CHECK(fontFaceFor(Language::Dutch) == FontFace::Standard);
    CHECK(fontFaceFor(Language::Portuguese) == FontFace::Standard);
    CHECK(fontFaceFor(Language::Russian) == FontFace::Standard);
    CHECK(fontFaceFor(Language::ChineseTraditional) == FontFace::Taiwanese);

    // Glyphes requis: textes, abrégés, replis anglais, commandes et version.
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        for(bool asciiSymbols: {false, true}) {
            const auto glyphs = requiredGlyphs(language, "1.0.0", asciiSymbols);
            CHECK(!glyphs.empty());
            CHECK(std::is_sorted(glyphs.begin(), glyphs.end()));
            CHECK(std::adjacent_find(glyphs.begin(), glyphs.end()) == glyphs.end());
            CHECK(containsCodepoint(glyphs, '1'));
            CHECK(containsCodepoint(glyphs, '0'));
            CHECK(containsCodepoint(glyphs, '.'));
            CHECK(containsCodepoint(glyphs, '+'));
            CHECK(containsCodepoint(glyphs, '-'));
            CHECK(containsCodepoint(glyphs, 'A'));
            CHECK(containsCodepoint(glyphs, 'B'));
            CHECK(containsCodepoint(glyphs, 'X'));
            CHECK(containsCodepoint(glyphs, 'Y'));
            CHECK(containsCodepoint(glyphs, 'Z'));
            CHECK(containsCodepoint(glyphs, '<'));
            CHECK(containsCodepoint(glyphs, 'v'));
            if(asciiSymbols) {
                CHECK(!containsCodepoint(glyphs, 0x2022));
                CHECK(!containsCodepoint(glyphs, 0x2212));
            } else {
                CHECK(containsCodepoint(glyphs, 0x2022));
                CHECK(containsCodepoint(glyphs, 0x2212));
            }
            auto verifyText = [&](const char* value) {
                const std::string converted = asciiSymbols ? applyAsciiSymbols(value) : std::string(value);
                const char* pointer = converted.c_str();
                while(*pointer) {
                    const uint32_t codepoint = nextCodepoint(pointer);
                    if(codepoint > 0x20) CHECK(containsCodepoint(glyphs, codepoint));
                }
            };
            for(int idIndex = 0; idIndex < textIdCount; idIndex++) {
                const auto id = static_cast<TextId>(idIndex);
                verifyText(text(language, id));
                if(const char* shortForm = abbreviated(language, id)) verifyText(shortForm);
                verifyText(shortEnglish(id));
            }
            for(int wordIndex = 0; wordIndex < wordCount; wordIndex++) {
                const auto id = static_cast<Word>(wordIndex);
                verifyText(word(id, language));
                if(const char* shortForm = shortWord(id, language)) verifyText(shortForm);
                verifyText(word(id, Language::English));
            }
            verifyText("1.0.0");
        }
    }

    // Sélection de police et replis simulés, y compris glyphes manquants.
    {
        FakeFonts fonts;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto english = selectFont(Language::English, environment);
        CHECK(english.usable && english.language == Language::English &&
              english.face == FontFace::Standard && !english.asciiSymbols);
        CHECK(fonts.loadCalls[static_cast<int>(FontFace::Standard)] >= 1);

        FakeFonts local;
        const FontEnvironment localEnvironment{&local, &fakeCanLoad, &fakeHasGlyphs};
        const auto french = selectFont(Language::French, localEnvironment);
        CHECK(french.usable && french.language == Language::French &&
              french.face == FontFace::Standard && !french.asciiSymbols);
    }
    {
        FakeFonts fonts;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto chinese = selectFont(Language::ChineseSimplified, environment);
        CHECK(chinese.usable && chinese.language == Language::ChineseSimplified &&
              chinese.face == FontFace::Chinese && !chinese.asciiSymbols);
        CHECK(fonts.loadCalls[static_cast<int>(FontFace::Chinese)] >= 1);
        CHECK(fonts.loadCalls[static_cast<int>(FontFace::Standard)] == 0);
    }
    {
        FakeFonts fonts;
        fonts.glyphs[static_cast<int>(FontFace::Chinese)][static_cast<int>(Language::ChineseSimplified)][0] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto chinese = selectFont(Language::ChineseSimplified, environment);
        CHECK(chinese.usable && chinese.language == Language::ChineseSimplified &&
              chinese.face == FontFace::Chinese && chinese.asciiSymbols);
    }
    {
        FakeFonts fonts;
        fonts.loadable[static_cast<int>(FontFace::Chinese)] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto fallback = selectFont(Language::ChineseSimplified, environment);
        CHECK(fallback.usable && fallback.language == Language::English &&
              fallback.face == FontFace::Standard);
        CHECK(fonts.loadCalls[static_cast<int>(FontFace::Chinese)] == 1);
        CHECK(fonts.loadCalls[static_cast<int>(FontFace::Standard)] >= 1);
    }
    {
        FakeFonts fonts;
        fonts.loadable[static_cast<int>(FontFace::Korean)] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto fallback = selectFont(Language::Korean, environment);
        CHECK(fallback.usable && fallback.language == Language::English &&
              fallback.face == FontFace::Standard);
    }
    {
        FakeFonts fonts;
        fonts.loadable[static_cast<int>(FontFace::Taiwanese)] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto fallback = selectFont(Language::ChineseTraditional, environment);
        CHECK(fallback.usable && fallback.language == Language::English &&
              fallback.face == FontFace::Standard);
    }
    {
        FakeFonts fonts;
        fonts.glyphs[static_cast<int>(FontFace::Chinese)][static_cast<int>(Language::ChineseSimplified)][0] = false;
        fonts.glyphs[static_cast<int>(FontFace::Chinese)][static_cast<int>(Language::ChineseSimplified)][1] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto fallback = selectFont(Language::ChineseSimplified, environment);
        CHECK(fallback.usable && fallback.language == Language::English &&
              fallback.face == FontFace::Standard);
    }
    {
        FakeFonts fonts;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::Russian)][0] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto russian = selectFont(Language::Russian, environment);
        CHECK(russian.usable && russian.language == Language::Russian &&
              russian.face == FontFace::Standard && russian.asciiSymbols);
    }
    {
        FakeFonts fonts;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::Russian)][0] = false;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::Russian)][1] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto fallback = selectFont(Language::Russian, environment);
        CHECK(fallback.usable && fallback.language == Language::English &&
              fallback.face == FontFace::Standard);
    }
    {
        FakeFonts fonts;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::English)][0] = false;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::English)][1] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto unusable = selectFont(Language::English, environment);
        CHECK(!unusable.usable && unusable.language == Language::English &&
              unusable.face == FontFace::Standard);
    }
    {
        FakeFonts fonts;
        fonts.glyphs[static_cast<int>(FontFace::Chinese)][static_cast<int>(Language::ChineseSimplified)][0] = false;
        fonts.glyphs[static_cast<int>(FontFace::Chinese)][static_cast<int>(Language::ChineseSimplified)][1] = false;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::English)][0] = false;
        fonts.glyphs[static_cast<int>(FontFace::Standard)][static_cast<int>(Language::English)][1] = false;
        const FontEnvironment environment{&fonts, &fakeCanLoad, &fakeHasGlyphs};
        const auto unusable = selectFont(Language::ChineseSimplified, environment);
        CHECK(!unusable.usable && unusable.language == Language::English &&
              unusable.face == FontFace::Standard);
    }
    {
        const FontEnvironment missing;
        const auto unusable = selectFont(Language::French, missing);
        CHECK(!unusable.usable && unusable.language == Language::English);
    }

    // Ajustement: taille réduite, abrégé, repli anglais, seuil de 13 pixels.
    {
        const auto fit = fitText("Hello", nullptr, "Hello", smallFontSize, 70, &lengthMeasure, nullptr);
        CHECK(fit.fits && fit.size == 14 && std::strcmp(fit.text, "Hello") == 0);
    }
    {
        const auto fit = fitText("abcdef", "ab", "ab", smallFontSize, 80, &lengthMeasure, nullptr);
        CHECK(fit.fits && fit.size == 13 && std::strcmp(fit.text, "abcdef") == 0);
    }
    {
        const auto fit = fitText("Long label", "AK", "Go", smallFontSize, 50, &lengthMeasure, nullptr);
        CHECK(fit.fits && fit.size == 15 && std::strcmp(fit.text, "AK") == 0);
    }
    {
        const auto fit = fitText("Long label", "Tiny", "Go", smallFontSize, 50, &lengthMeasure, nullptr);
        CHECK(fit.fits && fit.size == 15 && std::strcmp(fit.text, "Go") == 0);
    }
    {
        CountingMetric metric;
        const auto fit = fitText("TooLongPrimary", nullptr, "NoFit", smallFontSize, 60,
                                 &countingMeasure, &metric);
        CHECK(!fit.fits && fit.size == minFontSize && std::strcmp(fit.text, "NoFit") == 0);
        CHECK(metric.minSize >= minFontSize && metric.minSize <= smallFontSize);
    }
    {
        const auto fit = fitText("日本語", nullptr, "日本語", smallFontSize, 10, &lengthMeasure, nullptr);
        CHECK(!fit.fits && fit.size == minFontSize);
        CHECK(std::strcmp(fit.text, "日本語") == 0);
        CHECK(isValidUtf8(fit.text));
    }
    {
        const char* primary = "Texte accentué très long";
        const auto fit = fitText(primary, nullptr, "Short", normalFontSize, 80, &lengthMeasure, nullptr);
        CHECK(fit.fits && fit.size <= normalFontSize && fit.size >= minFontSize);
        CHECK(isValidUtf8(fit.text));
    }

    // Limites de rendu simulées, y compris les replis anglais.
    const Slot slots[] = {
        {TextId::TabGamePad, smallFontSize, layout::tabMaxWidth},
        {TextId::TabChannel1, smallFontSize, layout::tabMaxWidth},
        {TextId::TabChannel2, smallFontSize, layout::tabMaxWidth},
        {TextId::TabChannel3, smallFontSize, layout::tabMaxWidth},
        {TextId::TabChannel4, smallFontSize, layout::tabMaxWidth},
        {TextId::Auto, normalFontSize, layout::tabMaxWidth},
        {TextId::FollowActive, smallFontSize, layout::tabMaxWidth},
        {TextId::Resume, smallFontSize, layout::tabMaxWidth},
        {TextId::Connected, smallFontSize, layout::tabMaxWidth},
        {TextId::KindGamePad, smallFontSize, layout::tabMaxWidth},
        {TextId::KindPro, smallFontSize, layout::tabMaxWidth},
        {TextId::KindRemote, smallFontSize, layout::tabMaxWidth},
        {TextId::KindClassic, smallFontSize, layout::tabMaxWidth},
        {TextId::KindNunchuk, smallFontSize, layout::tabMaxWidth},
        {TextId::KindUnsupported, normalFontSize, layout::stateMaxWidth},
        {TextId::KindNoSignal, smallFontSize, layout::tabMaxWidth},
        {TextId::UnsupportedLine1, smallFontSize, layout::tabMaxWidth},
        {TextId::UnsupportedLine2, smallFontSize, layout::tabMaxWidth},
        {TextId::NoController, normalFontSize, layout::stateMaxWidth},
        {TextId::PressPairedButton, normalFontSize, layout::helpMaxWidth},
        {TextId::Back, smallFontSize, layout::backMaxWidth},
        {TextId::Left, smallFontSize, layout::sideMaxWidth},
        {TextId::Right, smallFontSize, layout::sideMaxWidth},
        {TextId::ClickLeft, smallFontSize, layout::keyMaxWidth(84)},
        {TextId::ClickRight, smallFontSize, layout::keyMaxWidth(84)},
        {TextId::LockedHint, smallFontSize, layout::bottomHintMaxWidth},
        {TextId::UnlockHint, smallFontSize, layout::bottomHintMaxWidth},
        {TextId::CloseHint, smallFontSize, layout::closeHintMaxWidth},
    };
    CHECK(sizeof(slots) / sizeof(slots[0]) == static_cast<size_t>(textIdCount));
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        for(const auto& slot: slots) {
            const auto fit = fitText(text(language, slot.id), abbreviated(language, slot.id),
                                     shortEnglish(slot.id), slot.baseSize, slot.maxWidth,
                                     &simulatedMeasure, nullptr);
            CHECK(fit.fits);
            CHECK(fit.size >= minFontSize && fit.size <= slot.baseSize);
            CHECK(isValidUtf8(fit.text));
            const auto fallbackFit = fitText(shortEnglish(slot.id), nullptr, shortEnglish(slot.id),
                                             slot.baseSize, slot.maxWidth,
                                             &simulatedMeasure, nullptr);
            CHECK(fallbackFit.fits);
            CHECK(fallbackFit.size >= minFontSize && fallbackFit.size <= slot.baseSize);
        }
    }
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        const char* primary = word(Word::TiltPoint, language);
        const char* shortForm = shortWord(Word::TiltPoint, language);
        const auto fit = fitText(primary, shortForm, word(Word::TiltPoint, Language::English),
                                 smallFontSize, 160, &simulatedMeasure, nullptr);
        CHECK(fit.fits);
        CHECK(fit.size >= minFontSize && fit.size <= smallFontSize);
        CHECK(isValidUtf8(fit.text));
    }
    {
        char coordinates[40];
        std::snprintf(coordinates, sizeof coordinates, "X %3d   Y %3d", 853, 479);
        const int length = static_cast<int>(std::strlen(coordinates));
        CHECK(length == 13);
        CHECK((length - 1) * 10 + 10 <= layout::touchCoordMaxWidth);
        CHECK(simulatedMeasure(nullptr, smallFontSize, coordinates) <= layout::touchCoordMaxWidth);
    }
}
