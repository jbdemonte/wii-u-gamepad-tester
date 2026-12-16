#include "words.hpp"
#include "language.hpp"
#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace testpad {
namespace {
using Catalog = std::array<const char*, textIdCount>;

Catalog makeCatalog(std::initializer_list<std::pair<TextId, const char*>> entries) {
    Catalog catalog{};
    for(const auto& entry: entries)
        catalog[static_cast<int>(entry.first)] = entry.second;
    return catalog;
}

const std::array<Catalog, languageCount> catalog = {{
    // Japanese (0)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "チャンネル1"},
        {TextId::TabChannel2, "チャンネル2"},
        {TextId::TabChannel3, "チャンネル3"},
        {TextId::TabChannel4, "チャンネル4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "追従中"},
        {TextId::Resume, "再開"},
        {TextId::Connected, "接続済み"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "クラシック"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "非対応"},
        {TextId::KindNoSignal, "信号なし"},
        {TextId::UnsupportedLine1, "非対応"},
        {TextId::UnsupportedLine2, "機器"},
        {TextId::NoController, "コントローラーなし"},
        {TextId::PressPairedButton, "ペアリング済みコントローラーのボタンを押してください。"},
        {TextId::Back, "背面"},
        {TextId::Left, "左"},
        {TextId::Right, "右"},
        {TextId::ClickLeft, "Lクリック"},
        {TextId::ClickRight, "Rクリック"},
        {TextId::LockedHint, "表示固定   •   押下追従はAutoをタップ"},
        {TextId::UnlockHint, "コントローラーをタップして表示を固定"},
        {TextId::CloseHint, "HOME   •   ソフトを終了"}
    }),
    // English (1)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Channel 1"},
        {TextId::TabChannel2, "Channel 2"},
        {TextId::TabChannel3, "Channel 3"},
        {TextId::TabChannel4, "Channel 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Following"},
        {TextId::Resume, "Resume"},
        {TextId::Connected, "Connected"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Classic"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Not supported"},
        {TextId::KindNoSignal, "No signal"},
        {TextId::UnsupportedLine1, "Not"},
        {TextId::UnsupportedLine2, "supported"},
        {TextId::NoController, "No controller available"},
        {TextId::PressPairedButton, "Press a button on a paired controller."},
        {TextId::Back, "Back"},
        {TextId::Left, "Left"},
        {TextId::Right, "Right"},
        {TextId::ClickLeft, "L Click"},
        {TextId::ClickRight, "R Click"},
        {TextId::LockedHint, "View locked   •   Tap Auto to follow presses"},
        {TextId::UnlockHint, "Tap a controller to lock its view"},
        {TextId::CloseHint, "HOME   •   Close software"}
    }),
    // French (2)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Canal 1"},
        {TextId::TabChannel2, "Canal 2"},
        {TextId::TabChannel3, "Canal 3"},
        {TextId::TabChannel4, "Canal 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Suivi actif"},
        {TextId::Resume, "Reprendre"},
        {TextId::Connected, "Connecté"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Classique"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Non prise en charge"},
        {TextId::KindNoSignal, "Sans signal"},
        {TextId::UnsupportedLine1, "Non prise"},
        {TextId::UnsupportedLine2, "en charge"},
        {TextId::NoController, "Aucune manette disponible"},
        {TextId::PressPairedButton, "Appuyez sur un bouton d'une manette déjà associée."},
        {TextId::Back, "Dos"},
        {TextId::Left, "Gauche"},
        {TextId::Right, "Droite"},
        {TextId::ClickLeft, "Clic G"},
        {TextId::ClickRight, "Clic D"},
        {TextId::LockedHint, "Fiche verrouillée   •   Touchez Auto pour suivre les appuis"},
        {TextId::UnlockHint, "Touchez une manette pour verrouiller sa fiche"},
        {TextId::CloseHint, "HOME   •   Fermer le logiciel"}
    }),
    // German (3)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Kanal 1"},
        {TextId::TabChannel2, "Kanal 2"},
        {TextId::TabChannel3, "Kanal 3"},
        {TextId::TabChannel4, "Kanal 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Aktiv"},
        {TextId::Resume, "Weiter"},
        {TextId::Connected, "Verbunden"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Classic"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Nicht unterstützt"},
        {TextId::KindNoSignal, "Kein Signal"},
        {TextId::UnsupportedLine1, "Nicht"},
        {TextId::UnsupportedLine2, "unterstützt"},
        {TextId::NoController, "Kein Controller verfügbar"},
        {TextId::PressPairedButton, "Drücke eine Taste auf einem gekoppelten Controller."},
        {TextId::Back, "Hinten"},
        {TextId::Left, "Links"},
        {TextId::Right, "Rechts"},
        {TextId::ClickLeft, "L-Klick"},
        {TextId::ClickRight, "R-Klick"},
        {TextId::LockedHint, "Ansicht fixiert   •   Auto tippen zum Folgen"},
        {TextId::UnlockHint, "Controller antippen, um Ansicht zu fixieren"},
        {TextId::CloseHint, "HOME   •   Software beenden"}
    }),
    // Italian (4)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Canale 1"},
        {TextId::TabChannel2, "Canale 2"},
        {TextId::TabChannel3, "Canale 3"},
        {TextId::TabChannel4, "Canale 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Segue"},
        {TextId::Resume, "Riprendi"},
        {TextId::Connected, "Connesso"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Classic"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Non supportato"},
        {TextId::KindNoSignal, "Nessun segnale"},
        {TextId::UnsupportedLine1, "Non"},
        {TextId::UnsupportedLine2, "supportato"},
        {TextId::NoController, "Nessun controller disponibile"},
        {TextId::PressPairedButton, "Premi un pulsante di un controller associato."},
        {TextId::Back, "Dorso"},
        {TextId::Left, "Sinistra"},
        {TextId::Right, "Destra"},
        {TextId::ClickLeft, "Click S"},
        {TextId::ClickRight, "Click D"},
        {TextId::LockedHint, "Vista bloccata   •   Tocca Auto per seguire gli input"},
        {TextId::UnlockHint, "Tocca un controller per bloccare la vista"},
        {TextId::CloseHint, "HOME   •   Chiudi software"}
    }),
    // Spanish (5)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Canal 1"},
        {TextId::TabChannel2, "Canal 2"},
        {TextId::TabChannel3, "Canal 3"},
        {TextId::TabChannel4, "Canal 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Siguiendo"},
        {TextId::Resume, "Reanudar"},
        {TextId::Connected, "Conectado"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Clásico"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "No compatible"},
        {TextId::KindNoSignal, "Sin señal"},
        {TextId::UnsupportedLine1, "No"},
        {TextId::UnsupportedLine2, "compatible"},
        {TextId::NoController, "No hay mando disponible"},
        {TextId::PressPairedButton, "Pulsa un botón de un mando emparejado."},
        {TextId::Back, "Dorso"},
        {TextId::Left, "Izquierda"},
        {TextId::Right, "Derecha"},
        {TextId::ClickLeft, "Clic Izq."},
        {TextId::ClickRight, "Clic Der."},
        {TextId::LockedHint, "Vista fijada   •   Toca Auto para seguir pulsaciones"},
        {TextId::UnlockHint, "Toca un mando para fijar su vista"},
        {TextId::CloseHint, "HOME   •   Cerrar software"}
    }),
    // Simplified Chinese (6)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "频道 1"},
        {TextId::TabChannel2, "频道 2"},
        {TextId::TabChannel3, "频道 3"},
        {TextId::TabChannel4, "频道 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "跟随中"},
        {TextId::Resume, "恢复"},
        {TextId::Connected, "已连接"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "经典"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "不支持"},
        {TextId::KindNoSignal, "无信号"},
        {TextId::UnsupportedLine1, "不支持"},
        {TextId::UnsupportedLine2, "此设备"},
        {TextId::NoController, "没有可用的控制器"},
        {TextId::PressPairedButton, "按下一个已配对控制器上的按钮。"},
        {TextId::Back, "背面"},
        {TextId::Left, "左"},
        {TextId::Right, "右"},
        {TextId::ClickLeft, "左键"},
        {TextId::ClickRight, "右键"},
        {TextId::LockedHint, "视图已锁定   •   点按 Auto 跟随按键"},
        {TextId::UnlockHint, "点按控制器以锁定其视图"},
        {TextId::CloseHint, "HOME   •   关闭软件"}
    }),
    // Korean (7)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "채널 1"},
        {TextId::TabChannel2, "채널 2"},
        {TextId::TabChannel3, "채널 3"},
        {TextId::TabChannel4, "채널 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "추적 중"},
        {TextId::Resume, "재개"},
        {TextId::Connected, "연결됨"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "클래식"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "지원 안 함"},
        {TextId::KindNoSignal, "신호 없음"},
        {TextId::UnsupportedLine1, "미지원"},
        {TextId::UnsupportedLine2, "기기"},
        {TextId::NoController, "사용 가능한 컨트롤러 없음"},
        {TextId::PressPairedButton, "페어링된 컨트롤러의 버튼을 누르세요."},
        {TextId::Back, "뒤면"},
        {TextId::Left, "왼쪽"},
        {TextId::Right, "오른쪽"},
        {TextId::ClickLeft, "왼쪽 클릭"},
        {TextId::ClickRight, "오른쪽 클릭"},
        {TextId::LockedHint, "보기 잠김   •   입력 추적은 Auto 탭"},
        {TextId::UnlockHint, "컨트롤러를 탭하여 보기 잠금"},
        {TextId::CloseHint, "HOME   •   소프트웨어 종료"}
    }),
    // Dutch (8)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Kanaal 1"},
        {TextId::TabChannel2, "Kanaal 2"},
        {TextId::TabChannel3, "Kanaal 3"},
        {TextId::TabChannel4, "Kanaal 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Volgt"},
        {TextId::Resume, "Hervat"},
        {TextId::Connected, "Verbonden"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Classic"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Niet ondersteund"},
        {TextId::KindNoSignal, "Geen signaal"},
        {TextId::UnsupportedLine1, "Niet"},
        {TextId::UnsupportedLine2, "ondersteund"},
        {TextId::NoController, "Geen controller beschikbaar"},
        {TextId::PressPairedButton, "Druk op een knop van een gekoppelde controller."},
        {TextId::Back, "Achter"},
        {TextId::Left, "Links"},
        {TextId::Right, "Rechts"},
        {TextId::ClickLeft, "L-klik"},
        {TextId::ClickRight, "R-klik"},
        {TextId::LockedHint, "Weergave vergrendeld   •   Tik Auto om te volgen"},
        {TextId::UnlockHint, "Tik op een controller om de weergave te vergrendelen"},
        {TextId::CloseHint, "HOME   •   Software sluiten"}
    }),
    // Portuguese (9)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Canal 1"},
        {TextId::TabChannel2, "Canal 2"},
        {TextId::TabChannel3, "Canal 3"},
        {TextId::TabChannel4, "Canal 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Seguindo"},
        {TextId::Resume, "Retomar"},
        {TextId::Connected, "Conectado"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Clássico"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Não suportado"},
        {TextId::KindNoSignal, "Sem sinal"},
        {TextId::UnsupportedLine1, "Não"},
        {TextId::UnsupportedLine2, "suportado"},
        {TextId::NoController, "Nenhum controle disponível"},
        {TextId::PressPairedButton, "Pressione um botão de um controle pareado."},
        {TextId::Back, "Verso"},
        {TextId::Left, "Esquerda"},
        {TextId::Right, "Direita"},
        {TextId::ClickLeft, "Clique E"},
        {TextId::ClickRight, "Clique D"},
        {TextId::LockedHint, "Vista fixada   •   Toque Auto para seguir"},
        {TextId::UnlockHint, "Toque em um controle para fixar a vista"},
        {TextId::CloseHint, "HOME   •   Fechar software"}
    }),
    // Russian (10)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "Канал 1"},
        {TextId::TabChannel2, "Канал 2"},
        {TextId::TabChannel3, "Канал 3"},
        {TextId::TabChannel4, "Канал 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "Слежение"},
        {TextId::Resume, "Продолжить"},
        {TextId::Connected, "Подключено"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "Классик"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "Не поддерживается"},
        {TextId::KindNoSignal, "Нет сигнала"},
        {TextId::UnsupportedLine1, "Нет"},
        {TextId::UnsupportedLine2, "поддержки"},
        {TextId::NoController, "Нет доступного контроллера"},
        {TextId::PressPairedButton, "Нажмите кнопку на сопряжённом контроллере."},
        {TextId::Back, "Сзади"},
        {TextId::Left, "Слева"},
        {TextId::Right, "Справа"},
        {TextId::ClickLeft, "Л клик"},
        {TextId::ClickRight, "П клик"},
        {TextId::LockedHint, "Вид закреплён   •   Нажмите Auto для отслеживания"},
        {TextId::UnlockHint, "Нажмите на контроллер, чтобы закрепить вид"},
        {TextId::CloseHint, "HOME   •   Закрыть программу"}
    }),
    // Traditional Chinese (11)
    makeCatalog({
        {TextId::TabGamePad, "GamePad"},
        {TextId::TabChannel1, "頻道 1"},
        {TextId::TabChannel2, "頻道 2"},
        {TextId::TabChannel3, "頻道 3"},
        {TextId::TabChannel4, "頻道 4"},
        {TextId::Auto, "Auto"},
        {TextId::FollowActive, "跟隨中"},
        {TextId::Resume, "恢復"},
        {TextId::Connected, "已連線"},
        {TextId::KindGamePad, "GamePad"},
        {TextId::KindPro, "Pro Wii U"},
        {TextId::KindRemote, "Wiimote"},
        {TextId::KindClassic, "經典"},
        {TextId::KindNunchuk, "Nunchuk"},
        {TextId::KindUnsupported, "不支援"},
        {TextId::KindNoSignal, "無訊號"},
        {TextId::UnsupportedLine1, "不支援"},
        {TextId::UnsupportedLine2, "裝置"},
        {TextId::NoController, "沒有可用的控制器"},
        {TextId::PressPairedButton, "按下已配對控制器上的按鈕。"},
        {TextId::Back, "背面"},
        {TextId::Left, "左"},
        {TextId::Right, "右"},
        {TextId::ClickLeft, "左鍵"},
        {TextId::ClickRight, "右鍵"},
        {TextId::LockedHint, "檢視已鎖定   •   點按 Auto 跟隨按鍵"},
        {TextId::UnlockHint, "點按控制器以鎖定其檢視"},
        {TextId::CloseHint, "HOME   •   關閉軟體"}
    })
}};

const Catalog shortEnglishCatalog = makeCatalog({
    {TextId::TabGamePad, "GamePad"},
    {TextId::TabChannel1, "Channel 1"},
    {TextId::TabChannel2, "Channel 2"},
    {TextId::TabChannel3, "Channel 3"},
    {TextId::TabChannel4, "Channel 4"},
    {TextId::Auto, "Auto"},
    {TextId::FollowActive, "Following"},
    {TextId::Resume, "Resume"},
    {TextId::Connected, "Connected"},
    {TextId::KindGamePad, "GamePad"},
    {TextId::KindPro, "Pro Wii U"},
    {TextId::KindRemote, "Wiimote"},
    {TextId::KindClassic, "Classic"},
    {TextId::KindNunchuk, "Nunchuk"},
    {TextId::KindUnsupported, "Unsupported"},
    {TextId::KindNoSignal, "No signal"},
    {TextId::UnsupportedLine1, "Not"},
    {TextId::UnsupportedLine2, "supported"},
    {TextId::NoController, "No controller"},
    {TextId::PressPairedButton, "Press a button on a paired controller"},
    {TextId::Back, "Back"},
    {TextId::Left, "Left"},
    {TextId::Right, "Right"},
    {TextId::ClickLeft, "L Click"},
    {TextId::ClickRight, "R Click"},
    {TextId::LockedHint, "View locked   •   Tap Auto to follow"},
    {TextId::UnlockHint, "Tap controller to lock"},
    {TextId::CloseHint, "HOME   •   Close"}
});

bool decodeUtf8(std::string_view source, size_t& position, uint32_t& codepoint) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(source.data());
    const size_t size = source.size();
    if(position >= size) return false;
    unsigned char first = bytes[position++];
    if(first < 0x80) {
        codepoint = first;
        return true;
    }
    int extra = 0;
    uint32_t value = 0;
    uint32_t minimum = 0;
    if(first >= 0xC2 && first <= 0xDF) {
        extra = 1;
        value = first & 0x1F;
        minimum = 0x80;
    } else if(first >= 0xE0 && first <= 0xEF) {
        extra = 2;
        value = first & 0x0F;
        minimum = 0x800;
    } else if(first >= 0xF0 && first <= 0xF4) {
        extra = 3;
        value = first & 0x07;
        minimum = 0x10000;
    } else {
        return false;
    }
    if(position + static_cast<size_t>(extra) > size) return false;
    for(int i = 0; i < extra; i++) {
        unsigned char next = bytes[position++];
        if((next & 0xC0) != 0x80) return false;
        value = (value << 6) | (next & 0x3F);
    }
    if(value < minimum || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return false;
    codepoint = value;
    return true;
}

bool tryFace(const FontEnvironment& environment, FontFace face, Language language, bool& asciiSymbols) {
    if(!environment.canLoad || !environment.hasGlyphs) return false;
    if(!environment.canLoad(environment.context, face)) return false;
    if(environment.hasGlyphs(environment.context, face, language, false)) {
        asciiSymbols = false;
        return true;
    }
    if(environment.hasGlyphs(environment.context, face, language, true)) {
        asciiSymbols = true;
        return true;
    }
    return false;
}
}

Language languageFromCode(uint32_t code) {
    if(code >= static_cast<uint32_t>(languageCount)) return Language::English;
    return static_cast<Language>(code);
}

Language resolveSystemLanguage(bool openOk, int32_t readResult, uint32_t keyError, uint32_t code) {
    if(!openOk || readResult != 0 || keyError != 0) return Language::English;
    return languageFromCode(code);
}

const char* text(Language language, TextId id) {
    const int languageIndex = static_cast<int>(language);
    const int textIndex = static_cast<int>(id);
    if(languageIndex < 0 || languageIndex >= languageCount || textIndex < 0 || textIndex >= textIdCount)
        return "";
    const char* value = catalog[languageIndex][textIndex];
    return value ? value : "";
}

const char* shortEnglish(TextId id) {
    const int index = static_cast<int>(id);
    if(index < 0 || index >= textIdCount) return "";
    const char* value = shortEnglishCatalog[index];
    return value ? value : "";
}

const char* abbreviated(Language language, TextId id) {
    const int index = static_cast<int>(language);
    if(index>=languageCount) return nullptr;
    switch(id) {
    case TextId::NoController: {
        static const std::array<const char*, languageCount> values = {{
            "コントローラーなし", "No controller", "Aucune manette", "Kein Controller",
            "Nessun controller", "Sin mando", "无可用控制器", "컨트롤러 없음",
            "Geen controller", "Sem controle", "Нет контроллера", "沒有控制器"
        }};
        return values[static_cast<size_t>(index)];
    }
    case TextId::PressPairedButton: {
        static const std::array<const char*, languageCount> values = {{
            "ペアリング済みのボタンを押す",
            "Press button on paired controller",
            "Appuyez sur un bouton d'une manette associée",
            "Taste am gekoppelten Controller drücken",
            "Premi un pulsante del controller associato",
            "Pulsa un botón de un mando emparejado",
            "按下已配对控制器的按钮",
            "페어링된 컨트롤러 버튼 누르기",
            "Druk op knop van gekoppelde controller",
            "Pressione um botão do controle pareado",
            "Нажмите кнопку сопряжённого контроллера",
            "按下已配對控制器的按鈕"
        }};
        return values[static_cast<size_t>(index)];
    }
    case TextId::LockedHint: {
        static const std::array<const char*, languageCount> values = {{
            "固定中   •   Autoで押下を追従",
            "View locked   •   Tap Auto to follow",
            "Fiche verrouillée   •   Auto pour suivre",
            "Fixiert   •   Auto tippen zum Folgen",
            "Bloccata   •   Auto per seguire",
            "Fijada   •   Auto para seguir",
            "已锁定   •   点按 Auto 跟随",
            "잠김   •   Auto로 추적",
            "Vast   •   Tik Auto om te volgen",
            "Fixada   •   Toque Auto para seguir",
            "Закреплено   •   Auto для слежения",
            "已鎖定   •   點按 Auto 跟隨"
        }};
        return values[static_cast<size_t>(index)];
    }
    case TextId::UnlockHint: {
        static const std::array<const char*, languageCount> values = {{
            "タップして表示を固定",
            "Tap controller to lock",
            "Touchez une manette pour verrouiller",
            "Controller antippen zum Fixieren",
            "Tocca controller per bloccare",
            "Toca un mando para fijar",
            "点按控制器锁定视图",
            "탭하여 보기 잠금",
            "Tik controller om te vergrendelen",
            "Toque no controle para fixar",
            "Нажмите контроллер для закрепления",
            "點按控制器鎖定檢視"
        }};
        return values[static_cast<size_t>(index)];
    }
    case TextId::CloseHint: {
        static const std::array<const char*, languageCount> values = {{
            "HOME   •   終了", "HOME   •   Close", "HOME   •   Fermer", "HOME   •   Beenden",
            "HOME   •   Chiudi", "HOME   •   Cerrar", "HOME   •   关闭", "HOME   •   종료",
            "HOME   •   Sluiten", "HOME   •   Fechar", "HOME   •   Выход", "HOME   •   關閉"
        }};
        return values[static_cast<size_t>(index)];
    }
    default:
        return nullptr;
    }
}

FontFace fontFaceFor(Language language) {
    switch(language) {
    case Language::ChineseSimplified: return FontFace::Chinese;
    case Language::Korean: return FontFace::Korean;
    case Language::ChineseTraditional: return FontFace::Taiwanese;
    default: return FontFace::Standard;
    }
}

FontSelection selectFont(Language requested, const FontEnvironment& environment) {
    const FontFace preferred = fontFaceFor(requested);
    bool asciiSymbols = false;
    if(preferred != FontFace::Standard) {
        if(tryFace(environment, preferred, requested, asciiSymbols))
            return {requested, preferred, asciiSymbols, true};
        if(tryFace(environment, FontFace::Standard, Language::English, asciiSymbols))
            return {Language::English, FontFace::Standard, asciiSymbols, true};
        return {Language::English, FontFace::Standard, false, false};
    }
    if(tryFace(environment, FontFace::Standard, requested, asciiSymbols))
        return {requested, FontFace::Standard, asciiSymbols, true};
    if(requested != Language::English &&
       tryFace(environment, FontFace::Standard, Language::English, asciiSymbols))
        return {Language::English, FontFace::Standard, asciiSymbols, true};
    return {Language::English, FontFace::Standard, false, false};
}

bool isValidUtf8(std::string_view source) {
    size_t position = 0;
    uint32_t codepoint = 0;
    while(position < source.size()) {
        if(!decodeUtf8(source, position, codepoint)) return false;
    }
    return true;
}

std::string applyAsciiSymbols(std::string_view source) {
    std::string result;
    result.reserve(source.size());
    for(size_t i = 0; i < source.size();) {
        const auto* bytes = reinterpret_cast<const unsigned char*>(source.data() + i);
        const size_t remaining = source.size() - i;
        if(remaining>=2 && bytes[0]==0xc2 && bytes[1]==0xb0) {
            result+="deg";
            i+=2;
        } else if(remaining >= 3 && bytes[0] == 0xE2 && bytes[1] == 0x80 && bytes[2] == 0xA2) {
            result.push_back('-');
            i += 3;
        } else if(remaining >= 3 && bytes[0] == 0xE2 && bytes[1] == 0x88 && bytes[2] == 0x92) {
            result.push_back('-');
            i += 3;
        } else {
            result.push_back(source[i]);
            i++;
        }
    }
    return result;
}

std::vector<uint32_t> requiredGlyphs(Language language, std::string_view version, bool asciiSymbols) {
    std::vector<uint32_t> result;
    auto addUtf8 = [&](std::string_view source) {
        size_t position = 0;
        uint32_t codepoint = 0;
        while(position < source.size()) {
            if(!decodeUtf8(source, position, codepoint)) continue;
            if(codepoint > 0x20) result.push_back(codepoint);
        }
    };
    auto add = [&](std::string_view source) {
        if(asciiSymbols) {
            const std::string converted = applyAsciiSymbols(source);
            addUtf8(converted);
        } else {
            addUtf8(source);
        }
    };
    add("°−");
    for(int i=0; i<wordCount; i++) {
        const auto id=static_cast<Word>(i);
        add(word(id,language));
        if(const char* shortForm=shortWord(id,language)) add(shortForm);
        add(word(id,Language::English));
    }
    for(int i = 0; i < textIdCount; i++) {
        const auto id = static_cast<TextId>(i);
        add(text(language, id));
        if(const char* shortText = abbreviated(language, id)) add(shortText);
        add(shortEnglish(id));
    }
    static const char* const fixed[] = {
        "Gamepad Tester for Wii U ", "GamePad", "Pro Wii U", "Wiimote", "Nunchuk", "HOME", "Auto",
        "X", "Y", "L", "R", "ZL", "ZR", "A", "B", "C", "Z", "1", "2",
        "0", "3", "4", "5", "6", "7", "8", "9",
        "+", "-", ".", "<", ">", "^", "v", ":", "=", "/", "?", ",",
        "ON", "PLAY", "STREAM", "OFF"
    };
    for(const char* item: fixed) add(item);
    add(version);
    add(asciiSymbols ? "-" : "\xE2\x88\x92");
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

FittedText fitText(const char* primary, const char* abbreviatedText, const char* englishShortText,
                   int baseSize, int maxWidth, MeasureText measure, void* context) {
    if(baseSize < minFontSize) baseSize = minFontSize;
    const char* candidates[] = {primary, abbreviatedText, englishShortText};
    for(const char* candidate: candidates) {
        if(!candidate || !*candidate) continue;
        for(int size = baseSize; size >= minFontSize; --size) {
            const int width = measure ? measure(context, size, candidate)
                                      : static_cast<int>(std::strlen(candidate)) * size;
            if(width <= maxWidth) return {candidate, size, true};
        }
    }
    const char* fallback = englishShortText && *englishShortText ? englishShortText :
                           (abbreviatedText && *abbreviatedText ? abbreviatedText :
                            (primary && *primary ? primary : ""));
    return {fallback, minFontSize, false};
}
}
