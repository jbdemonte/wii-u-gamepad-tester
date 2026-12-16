// Host tests of the diagnostics word catalog. Pure C++17: no
// WUT, no SDL, no rendering. Checks coverage of every Word in every
// Language, UTF-8 validity, English fallback and the required content of
// the diagnostic messages.
#include "words.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace testpad;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(0)

namespace {
bool contains(const char* value, const char* part) {
    return value && std::strstr(value, part) != nullptr;
}

int codepointCount(const char* value) {
    int count = 0;
    const auto* bytes = reinterpret_cast<const unsigned char*>(value);
    for(; *bytes; bytes++) {
        if((*bytes & 0xC0) != 0x80) count++;
    }
    return count;
}

bool containsByteRange(const char* value, unsigned char first, unsigned char last) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(value);
    for(; *bytes; bytes++) {
        if(*bytes >= first && *bytes <= last) return true;
    }
    return false;
}
}

int main() {
    // Fixed sizes of the enums in words.hpp and language.hpp.
    CHECK(languageCount == 12);
    CHECK(wordCount == 173);

    // Every identifier exists in all twelve languages, non-empty, valid UTF-8
    // and short enough for the diagnostics screens.
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        for(int wordIndex = 0; wordIndex < wordCount; wordIndex++) {
            const auto id = static_cast<Word>(wordIndex);
            const char* value = word(id, language);
            CHECK(value != nullptr);
            CHECK(*value != '\0');
            CHECK(isValidUtf8(value));
            CHECK(codepointCount(value) <= 64);
        }
    }

    // The translations of ordinary words are real translations, not copies of
    // the English text. Device and protocol names stay stable everywhere.
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        if(language != Language::English) {
            CHECK(std::strcmp(word(Word::Back, language), "Back") != 0);
            CHECK(std::strcmp(word(Word::MenuButtons, language), "Buttons") != 0);
        }
        CHECK(std::strcmp(word(Word::Auto, language), "Auto") == 0);
        CHECK(std::strcmp(word(Word::KindGamePad, language), "GamePad") == 0);
        CHECK(std::strcmp(word(Word::KindPro, language), "Pro Wii U") == 0);
        CHECK(std::strcmp(word(Word::KindRemote, language), "Wiimote") == 0);
        CHECK(std::strcmp(word(Word::KindNunchuk, language), "Nunchuk") == 0);
        CHECK(std::strcmp(word(Word::MenuPorts, language), "GameCube") == 0);
        CHECK(std::strcmp(word(Word::MenuLcdIntro, language), "LCD") == 0);
        CHECK(std::strcmp(word(Word::PortWaveBird, language), "WaveBird") == 0);
    }

    // Scripts are really present in the regional translations.
    CHECK(containsByteRange(word(Word::MenuButtons, Language::Japanese), 0xE3, 0xE3));
    CHECK(containsByteRange(word(Word::MenuButtons, Language::Korean), 0xEA, 0xED));
    CHECK(containsByteRange(word(Word::MenuButtons, Language::ChineseSimplified), 0xE4, 0xE9));
    CHECK(containsByteRange(word(Word::MenuButtons, Language::ChineseTraditional), 0xE4, 0xE9));
    CHECK(containsByteRange(word(Word::MenuButtons, Language::Russian), 0xD0, 0xD1));
    CHECK(containsByteRange(word(Word::Back, Language::German), 0xC3, 0xC3));

    // Unknown or out-of-range language ids fall back to the English table.
    for(int wordIndex = 0; wordIndex < wordCount; wordIndex++) {
        const auto id = static_cast<Word>(wordIndex);
        const char* english = word(id, Language::English);
        CHECK(english != nullptr && *english != '\0');
        CHECK(std::strcmp(word(id, static_cast<Language>(languageCount)), english) == 0);
        CHECK(std::strcmp(word(id, static_cast<Language>(200)), english) == 0);
        CHECK(std::strcmp(word(id, static_cast<Language>(255)), english) == 0);
    }
    // Out-of-range word ids never return null and never read outside the table.
    CHECK(word(static_cast<Word>(wordCount), Language::French) != nullptr);
    CHECK(std::strcmp(word(static_cast<Word>(wordCount), Language::French), "") == 0);
    CHECK(word(static_cast<Word>(255), Language::English) != nullptr);
    CHECK(std::strcmp(word(static_cast<Word>(255), Language::English), "") == 0);

    // Task wording: adapter absent and second USB cable for the motor.
    CHECK(std::strcmp(word(Word::AdapterAbsent, Language::French), "Adaptateur absent") == 0);
    CHECK(contains(word(Word::AdapterAbsent, Language::English), "Adapter absent"));
    CHECK(contains(word(Word::UsbPower, Language::French), "second câble USB"));
    CHECK(contains(word(Word::UsbPower, Language::French), "moteur"));
    CHECK(contains(word(Word::UsbPower, Language::English), "second USB cable"));
    CHECK(contains(word(Word::UsbPower, Language::English), "motor"));

    // LCD instructions state 800 ms; the summary states the 2 s still hold.
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        CHECK(contains(word(Word::LcdIntroTouch, language), "800"));
        CHECK(contains(word(Word::SummaryHold, language), "2"));
        CHECK(contains(word(Word::UsbPower, language), "USB"));
        CHECK(contains(word(Word::GyroRequires, language), "MotionPlus"));
    }
    CHECK(contains(word(Word::LcdIntroTouch, Language::French), "800 ms"));
    CHECK(contains(word(Word::LcdIntroTouch, Language::French), "maintien"));
    CHECK(contains(word(Word::SummaryHold, Language::French), "immobile"));
    CHECK(contains(word(Word::SummaryHold, Language::French), "2 s"));
    CHECK(contains(word(Word::SummaryHold, Language::French), "quitter"));

    // Base English wording and short localized fallback.
    CHECK(std::strcmp(word(Word::TiltPoint, Language::English), "Tilt / Point") == 0);
    CHECK(std::strcmp(word(Word::Tilt, Language::English), "Tilt") == 0);
    CHECK(std::strcmp(word(Word::Point, Language::English), "Point") == 0);
    CHECK(std::strcmp(word(Word::TiltLeft, Language::English), "Tilt left") == 0);
    CHECK(std::strcmp(word(Word::TiltRight, Language::English), "Tilt right") == 0);
    CHECK(std::strcmp(word(Word::RaiseTip, Language::English), "Raise the tip") == 0);
    CHECK(std::strcmp(word(Word::LowerTip, Language::English), "Lower the tip") == 0);
    CHECK(std::strcmp(word(Word::ReturnCentre, Language::English), "Return to centre") == 0);
    CHECK(std::strcmp(word(Word::TiltDone, Language::English), "4 directions detected") == 0);
    CHECK(std::strcmp(word(Word::AimSensor, Language::English), "Aim at the sensor bar") == 0);
    CHECK(std::strcmp(word(Word::TargetsDone, Language::English), "4 targets reached") == 0);
    CHECK(std::strcmp(word(Word::MotionPlusOptional, Language::English), "MotionPlus optional") == 0);
    CHECK(std::strcmp(word(Word::MotionPlusNotDetected, Language::English),
                      "MotionPlus not detected") == 0);
    CHECK(std::strcmp(word(Word::NoSensorData, Language::English), "No sensor data") == 0);
    CHECK(std::strcmp(word(Word::HoldStill, Language::English), "Hold still") == 0);
    CHECK(std::strcmp(word(Word::Details, Language::English), "Details") == 0);
    CHECK(std::strcmp(word(Word::TabHint, Language::English), "Left / Right: tabs") == 0);
    CHECK(std::strcmp(word(Word::ActionRestart, Language::English), "Restart") == 0);
    CHECK(std::strcmp(word(Word::ActionRestart, Language::French), "Recommencer") == 0);
    CHECK(std::strcmp(word(Word::Tilt, Language::French), "Incliner") == 0);
    CHECK(std::strcmp(word(Word::Point, Language::French), "Pointer") == 0);
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        const char* shortForm = shortWord(Word::TiltPoint, language);
        CHECK(shortForm && *shortForm && isValidUtf8(shortForm));
    }

    // Connection diagnostic wording and translations.
    CHECK(std::strcmp(word(Word::MenuConnection, Language::English), "Connection") == 0);
    CHECK(std::strcmp(word(Word::MenuConnection, Language::French), "Connexion") == 0);
    CHECK(std::strcmp(word(Word::StatusReceiving, Language::English), "Receiving") == 0);
    CHECK(std::strcmp(word(Word::StatusSilence, Language::English), "Silence") == 0);
    CHECK(std::strcmp(word(Word::StatusDisconnected, Language::French), "Déconnectée") == 0);
    CHECK(std::strcmp(word(Word::StatusStopped, Language::French), "Arrêté") == 0);
    CHECK(std::strcmp(word(Word::StatusOtherController, Language::French), "Autre manette") == 0);
    CHECK(std::strcmp(word(Word::ModeVibration, Language::French), "Vibreur") == 0);
    CHECK(std::strcmp(word(Word::ModeSound, Language::French), "Son") == 0);
    CHECK(std::strcmp(word(Word::ActionStartPhase, Language::French), "Démarrer") == 0);
    CHECK(std::strcmp(word(Word::ActionStopPhase, Language::French), "Arrêter") == 0);
    CHECK(std::strcmp(word(Word::ActionSummary, Language::French), "Bilan") == 0);
    CHECK(std::strcmp(word(Word::ActionNewSession, Language::French), "Nouvelle session") == 0);
    CHECK(std::strcmp(word(Word::ActionExport, Language::French), "Exporter") == 0);
    CHECK(contains(word(Word::SleepHint, Language::English), "Sleep"));
    CHECK(contains(word(Word::SleepHint, Language::French), "veille"));
    CHECK(contains(word(Word::ConnectionHelp, Language::English), "summary"));
    CHECK(contains(word(Word::ConnectionConfirmPrompt, Language::English), "passive"));

    // Direct Wiimote menu, retry and speaker diagnostics wording.
    CHECK(std::strcmp(word(Word::MenuTilt3D, Language::English), "3D tilt") == 0);
    CHECK(std::strcmp(word(Word::MenuIrPointer, Language::English), "IR pointer") == 0);
    CHECK(std::strcmp(word(Word::MenuGyroscope, Language::English),
                      "Gyroscope (MotionPlus)") == 0);
    CHECK(std::strcmp(word(Word::Retry, Language::English), "Retry") == 0);
    CHECK(std::strcmp(word(Word::SpeakerVolumeHelp, Language::English),
                      "Check Wii Remote volume and try again") == 0);
    CHECK(std::strcmp(word(Word::SpeakerPackets, Language::English), "Packets sent") == 0);
    CHECK(std::strcmp(word(Word::SpeakerNoPackets, Language::English),
                      "No packets sent") == 0);
    CHECK(std::strcmp(word(Word::MenuTilt3D, Language::French), "Inclinaison 3D") == 0);
    CHECK(std::strcmp(word(Word::MenuIrPointer, Language::French), "Pointeur IR") == 0);
    CHECK(std::strcmp(word(Word::MenuGyroscope, Language::French),
                      "Gyroscope (MotionPlus)") == 0);
    CHECK(std::strcmp(word(Word::Retry, Language::French), "Réessayer") == 0);

    // Rumble and speaker help ask the user to feel or listen.
    CHECK(contains(word(Word::RumbleHelp, Language::French), "sentir"));
    CHECK(contains(word(Word::RumbleHelp, Language::English), "feel"));
    CHECK(contains(word(Word::SpeakerHelp, Language::French), "écouter"));
    CHECK(contains(word(Word::SpeakerHelp, Language::English), "listen"));
    CHECK(std::strcmp(word(Word::RumbleHelp, Language::French),
                      word(Word::RumbleOn, Language::French)) != 0);
    CHECK(std::strcmp(word(Word::SpeakerHelp, Language::French),
                      word(Word::SpeakerOn, Language::French)) != 0);

    // Physical button labels A and B stay recognizable when a hint names them.
    for(int languageIndex = 0; languageIndex < languageCount; languageIndex++) {
        const auto language = static_cast<Language>(languageIndex);
        CHECK(contains(word(Word::LcdIntroA, language), "A"));
        CHECK(contains(word(Word::LcdIntroA, language), "B"));
        CHECK(contains(word(Word::PortsHelp, language), "A"));
        CHECK(contains(word(Word::PortsHelp, language), "B"));
        CHECK(contains(word(Word::ButtonsB, language), "B"));
    }

    std::printf("Words: tous les tests hôte passent.\n");
    return 0;
}
