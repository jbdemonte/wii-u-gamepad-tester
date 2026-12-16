#include "words.hpp"
#include <array>
#include <cstddef>

namespace testpad {
namespace {
using TranslationRow = std::array<const char*, languageCount>;

// One row per Word, indexed in the enum order of words.hpp. Columns follow
// Language in language.hpp: Japanese, English, French, German, Italian,
// Spanish, Chinese Simplified, Korean, Dutch, Portuguese, Russian,
// Chinese Traditional. Entries are kept short for the 854x480 screens.
const std::array<TranslationRow, wordCount> translations = {{
    // MenuButtons
    TranslationRow{{"ボタン", "Buttons", "Boutons", "Tasten", "Pulsanti", "Botones",
                   "按键", "버튼", "Knoppen", "Botões", "Кнопки", "按鍵"}},
    // MenuSticks
    TranslationRow{{"スティック", "Sticks", "Sticks", "Sticks", "Stick", "Sticks",
                   "摇杆", "스틱", "Sticks", "Sticks", "Стики", "搖桿"}},
    // MenuMotion
    TranslationRow{{"モーション", "Motion", "Mouvement", "Bewegung", "Movimento",
                   "Movimiento", "体感", "모션", "Beweging", "Movimento", "Движение",
                   "體感"}},
    // MenuInfrared
    TranslationRow{{"赤外線", "Infrared", "Infrarouge", "Infrarot", "Infrarosso",
                   "Infrarrojo", "红外", "적외선", "Infrarood", "Infravermelho", "ИК",
                   "紅外線"}},
    // MenuLcdIntro
    TranslationRow{{"LCD", "LCD", "LCD", "LCD", "LCD", "LCD", "LCD", "LCD", "LCD", "LCD",
                   "LCD", "LCD"}},
    // MenuTouch
    TranslationRow{{"タッチ", "Touch", "Tactile", "Touch", "Tocco", "Táctil", "触摸",
                   "터치", "Aanraking", "Toque", "Касание", "觸控"}},
    // MenuRumble
    TranslationRow{{"振動", "Rumble", "Vibration", "Vibration", "Vibrazione",
                   "Vibración", "振动", "진동", "Trilling", "Vibração", "Вибрация",
                   "振動"}},
    // MenuSpeaker
    TranslationRow{{"スピーカー", "Speaker", "Haut-parleur", "Lautsprecher",
                   "Altoparlante", "Altavoz", "扬声器", "스피커", "Luidspreker",
                   "Alto-falante", "Динамик", "喇叭"}},
    // MenuPorts
    TranslationRow{{"GameCube", "GameCube", "GameCube", "GameCube", "GameCube", "GameCube",
                   "GameCube", "GameCube", "GameCube", "GameCube", "GameCube", "GameCube"}},
    // MenuLive
    TranslationRow{{"ライブビュー", "Live view", "Vue en direct", "Live-Ansicht",
                   "Vista live", "Vista en vivo", "实时画面",
                   "실시간 보기", "Live-weergave", "Visualização ao vivo",
                   "Живой вид", "即時畫面"}},
    // Source
    TranslationRow{{"ソース", "Source", "Source", "Quelle", "Sorgente", "Fuente",
                   "来源", "소스", "Bron", "Fonte", "Источник", "來源"}},
    // Auto
    TranslationRow{{"Auto", "Auto", "Auto", "Auto", "Auto", "Auto", "Auto", "Auto",
                   "Auto", "Auto", "Auto", "Auto"}},
    // KindGamePad
    TranslationRow{{"GamePad", "GamePad", "GamePad", "GamePad", "GamePad", "GamePad",
                   "GamePad", "GamePad", "GamePad", "GamePad", "GamePad", "GamePad"}},
    // KindPro
    TranslationRow{{"Pro Wii U", "Pro Wii U", "Pro Wii U", "Pro Wii U", "Pro Wii U",
                   "Pro Wii U", "Pro Wii U", "Pro Wii U", "Pro Wii U", "Pro Wii U",
                   "Pro Wii U", "Pro Wii U"}},
    // KindRemote
    TranslationRow{{"Wiimote", "Wiimote", "Wiimote", "Wiimote", "Wiimote", "Wiimote",
                   "Wiimote", "Wiimote", "Wiimote", "Wiimote", "Wiimote", "Wiimote"}},
    // KindNunchuk
    TranslationRow{{"Nunchuk", "Nunchuk", "Nunchuk", "Nunchuk", "Nunchuk", "Nunchuk",
                   "Nunchuk", "Nunchuk", "Nunchuk", "Nunchuk", "Nunchuk", "Nunchuk"}},
    // KindClassic
    TranslationRow{{"クラシック", "Classic", "Classique", "Classic", "Classic", "Clásico",
                   "经典", "클래식", "Classic", "Clássico", "Классик", "經典"}},
    // KindUnknown
    TranslationRow{{"不明", "Unknown", "Inconnu", "Unbekannt", "Sconosciuto",
                   "Desconocido", "未知", "알 수 없음", "Onbekend", "Desconhecido",
                   "Неизвестно", "未知"}},
    // KindNoSignal
    TranslationRow{{"信号なし", "No signal", "Sans signal", "Kein Signal", "Nessun segnale",
                   "Sin señal", "无信号", "신호 없음", "Geen signaal", "Sem sinal",
                   "Нет сигнала", "無訊號"}},
    // Back
    TranslationRow{{"戻る", "Back", "Retour", "Zurück", "Indietro", "Volver", "返回",
                   "뒤로", "Terug", "Voltar", "Назад", "返回"}},
    // ActionStart
    TranslationRow{{"静止測定", "Measure at rest", "Mesurer au repos", "Ruhe messen",
                   "Misura riposo", "Medir reposo", "开始静止测量", "정지 측정",
                   "Rust meten", "Medir parado", "Замер покоя", "開始靜止測量"}},
    // ActionPulse
    TranslationRow{{"振動させる", "Pulse", "Impulsion", "Impuls", "Impulso", "Pulso",
                   "振动", "진동", "Puls", "Pulso", "Импульс", "振動"}},
    // ActionPlay
    TranslationRow{{"再生", "Play", "Jouer", "Abspielen", "Riproduci", "Reproducir",
                   "播放", "재생", "Afspelen", "Tocar", "Играть", "播放"}},
    // ActionRestart
    TranslationRow{{"やり直す", "Restart", "Recommencer", "Neu starten", "Ricomincia",
                   "Reiniciar", "重新开始", "다시 시작", "Opnieuw", "Reiniciar", "Заново",
                   "重新開始"}},
    // ActionLcd
    TranslationRow{{"LCD開始", "Start LCD", "Démarrer LCD", "LCD starten", "Avvia LCD",
                   "Iniciar LCD", "开始 LCD", "LCD 시작", "LCD starten", "Iniciar LCD",
                   "Запустить LCD", "開始 LCD"}},
    // ActionTouch
    TranslationRow{{"タッチ開始", "Start touch", "Lancer tactile", "Touch starten",
                   "Avvia tocco", "Iniciar táctil", "开始触摸", "터치 시작",
                   "Aanraking starten", "Iniciar toque", "Начать касание", "開始觸控"}},
    // DpadMove
    TranslationRow{{"十字: 移動", "D-pad   A  Select    B  Back", "Croix   A  Valider    B  Retour", "Kreuz: bewegen",
                   "Croce: muovi", "Cruz: mover", "十字键：移动", "십자: 이동",
                   "Kruis: verplaatsen", "Cruz: mover", "Крест: движение",
                   "十字鍵：移動"}},
    // ButtonsCycle
    TranslationRow{{"各ボタンを押して離す", "Press/release each button",
                   "Appuyer/relâcher chaque bouton", "Jede Taste drücken/loslassen",
                   "Premi/rilascia ogni pulsante", "Pulsa/suelta cada botón",
                   "按下并松开每个按键", "각 버튼 누르고 떼기",
                   "Elke knop indrukken/loslaten", "Pressione/solte cada botão",
                   "Нажать/отпустить каждую кнопку", "按下並放開每個按鍵"}},
    // ButtonsB
    TranslationRow{{"Bではこのテストを終了しません", "B does not leave this test",
                   "B ne quitte pas ce test", "B verlässt diesen Test nicht",
                   "B non esce da questo test", "B no sale de esta prueba",
                   "B 不退出此测试", "B로는 이 테스트를 나가지 않음",
                   "B verlaat deze test niet", "B não sai deste teste",
                   "B не выходит из теста", "B 不離開此測試"}},
    // ButtonsRestart
    TranslationRow{{"タップで計測をやり直す", "Tap: restart count",
                   "Toucher : relancer le comptage", "Tippen: Zählung neu starten",
                   "Tocca: azzera conteggio", "Toca: reiniciar cuenta",
                   "点按：重新计数", "탭: 계수 다시 시작",
                   "Tik: telling opnieuw", "Toque: reiniciar contagem",
                   "Нажатие: сброс счёта", "點按：重新計數"}},
    // SticksRelease
    TranslationRow{{"スティックから手を離す", "Release sticks to rest",
                   "Relâchez les sticks au repos", "Sticks in Ruhe loslassen",
                   "Rilascia gli stick a riposo", "Suelta los sticks al reposo",
                   "松开摇杆回到中位", "스틱을 놓아 중립으로",
                   "Laat sticks los naar rust", "Solte os sticks em repouso",
                   "Отпустите стики в покой", "放開搖桿回到靜止"}},
    // SticksHold
    TranslationRow{{"測定中は動かさない", "Hold still while measuring",
                   "Immobile pendant la mesure", "Während Messung stillhalten",
                   "Tieni fermo durante la misura", "Mantente quieto al medir",
                   "测量时保持静止", "측정 중 정지 유지", "Stil houden tijdens meting",
                   "Fique imóvel ao medir", "Не двигайте при замере",
                   "測量時保持靜止"}},
    // SticksDone
    TranslationRow{{"静止測定完了", "Rest measurement done",
                   "Mesure au repos terminée", "Ruhemessung fertig",
                   "Misura a riposo finita", "Medición en reposo lista",
                   "静止测量完成", "정지 측정 완료", "Rustmeting klaar",
                   "Medição em repouso concluída", "Замер покоя завершён",
                   "靜止測量完成"}},
    // SticksAnalog
    TranslationRow{{"アナログトリガー検出", "Analog trigger detected",
                   "Gâchette analogique détectée", "Analoger Trigger erkannt",
                   "Trigger analogico rilevato", "Gatillo analógico detectado",
                   "检测到模拟扳机", "아날로그 트리거 감지",
                   "Analoge trekker gedetecteerd", "Gatilho analógico detectado",
                   "Обнаружен аналоговый триггер", "偵測到類比扳機"}},
    // SticksDigital
    TranslationRow{{"デジタルトリガーのみ", "Digital trigger only",
                   "Gâchette numérique seulement", "Nur digitaler Trigger",
                   "Solo trigger digitale", "Solo gatillo digital",
                   "仅数字扳机", "디지털 트리거만", "Alleen digitale trekker",
                   "Somente gatilho digital", "Только цифровой триггер",
                   "僅數位扳機"}},
    // SticksRest
    TranslationRow{{"静止結果", "Rest result", "Résultat au repos", "Ruheergebnis",
                   "Risultato riposo", "Resultado en reposo", "静止结果", "정지 결과",
                   "Rustresultaat", "Resultado em repouso", "Результат покоя",
                   "靜止結果"}},
    // LcdIntroHelp
    TranslationRow{{"TVとGamePadに全画面で色を表示", "Full-screen colours on TV and GamePad",
                   "Couleurs plein écran sur TV et GamePad",
                   "Vollbildfarben auf TV und GamePad",
                   "Colori a schermo intero su TV e GamePad",
                   "Colores a pantalla completa en TV y GamePad",
                   "在电视和 GamePad 上全屏显示颜色", "TV와 GamePad에 전체 화면 색상",
                   "Volledige kleuren op TV en GamePad",
                   "Cores em tela cheia na TV e GamePad",
                   "Цвета во весь экран на ТВ и GamePad",
                   "在電視與 GamePad 上全螢幕顯示顏色"}},
    // LcdIntroTouch
    TranslationRow{{"800 ms未満タップで次へ、長押しで終了",
                   "Tap to advance. Hold for 800 ms to exit.",
                   "Toucher pour avancer. Un maintien de 800 ms quitte le test.",
                   "Tipp < 800 ms: weiter; halten: beenden",
                   "Tocco < 800 ms: avanti; tieni: esci",
                   "Toque < 800 ms: siguiente; mantener: salir",
                   "点按 < 800 ms：下一个；长按：退出",
                   "800 ms 미만 터치: 다음; 길게 누름: 종료",
                   "Tik < 800 ms: verder; vasthouden: stoppen",
                   "Toque < 800 ms: avançar; manter: sair",
                   "Касание < 800 мс: далее; удержание: выход",
                   "點按 < 800 ms：下一個；長按：離開"}},
    // LcdIntroA
    TranslationRow{{"A: 次へ、B: 終了", "A: next, B: exit", "A : suivant, B : quitter",
                   "A: weiter, B: beenden", "A: avanti, B: esci",
                   "A: siguiente, B: salir", "A：下一个，B：退出",
                   "A: 다음, B: 종료", "A: verder, B: stoppen",
                   "A: avançar, B: sair", "A: далее, B: выход",
                   "A：下一個，B：離開"}},
    // SummaryTitle
    TranslationRow{{"タッチ結果", "Touch summary", "Bilan tactile", "Touch-Übersicht",
                   "Riepilogo tocco", "Resumen táctil", "触摸结果", "터치 결과",
                   "Aanraakoverzicht", "Resumo do toque", "Итог касаний",
                   "觸控結果"}},
    // SummaryCells
    TranslationRow{{"チェック済みセル", "Cells checked", "Cases cochées",
                   "Geprüfte Felder", "Celle segnate", "Celdas marcadas",
                   "已勾选格子", "확인한 칸", "Aangevinkte vakken",
                   "Células marcadas", "Отмечено клеток", "已勾選格子"}},
    // SummaryHold
    TranslationRow{{"2秒静止保持で終了", "Hold still for 2 s to exit",
                   "Appui immobile 2 s pour quitter",
                   "2 s ruhig halten zum Beenden",
                   "Tieni fermo 2 s per uscire",
                   "Mantén quieto 2 s para salir",
                   "静止按住 2 秒退出", "2초 정지 유지로 종료",
                   "2 s stil houden om te stoppen",
                   "Segure imóvel 2 s para sair",
                   "Держите неподвижно 2 с для выхода",
                   "靜止按住 2 秒離開"}},
    // SummaryResume
    TranslationRow{{"再開", "Resume", "Reprendre", "Fortsetzen", "Riprendi",
                   "Continuar", "继续", "계속", "Hervatten", "Retomar", "Продолжить", "繼續"}},
    // MotionHelp
    TranslationRow{{"コントローラーを回転すると箱が追従",
                   "Rotate the controller",
                   "Tournez la manette",
                   "Controller drehen: Box folgt",
                   "Ruota il controller: il cubo segue",
                   "Gira el mando: la caja sigue",
                   "旋转控制器，方框跟随", "컨트롤러를 회전하면 상자가 따라감",
                   "Draai controller: doos volgt",
                   "Gire o controle: a caixa segue",
                   "Вращайте контроллер: куб следует",
                   "旋轉控制器，方塊跟隨"}},
    // IrHelp
    TranslationRow{{"センサーバーを照準（点が追従）",
                   "Aim at a powered sensor bar",
                   "Visez la barre de détection allumée",
                   "Auf beleuchtete Leiste zielen: Punkte folgen",
                   "Punta alla barra accesa: i punti seguono",
                   "Apunta a la barra encendida: los puntos siguen",
                   "对准感光条，光点跟随", "센서 바를 향하면 점이 따라감",
                   "Richt op verlichte sensorbar: punten volgen",
                   "Aponte para a barra acesa: pontos seguem",
                   "Наведите на включённую планку: точки следуют",
                   "對準感應條，光點跟隨"}},
    // IrSeen
    TranslationRow{{"ターゲット検出", "Target seen", "Cible vue", "Ziel gesehen",
                   "Bersaglio visto", "Objetivo visto", "已见目标", "대상 감지됨",
                   "Doel gezien", "Alvo visto", "Цель видна", "已見目標"}},
    // IrLost
    TranslationRow{{"ターゲット喪失", "Target lost", "Cible perdue", "Ziel verloren",
                   "Bersaglio perso", "Objetivo perdido", "目标丢失", "대상 상실",
                   "Doel verloren", "Alvo perdido", "Цель потеряна", "目標遺失"}},
    // RumbleHelp
    TranslationRow{{"押した時だけ振動、感じて確認",
                   "Press A and feel for a vibration",
                   "Appuyez sur A pour sentir la vibration",
                   "Impuls auf Anfrage; Vibration spüren",
                   "Impulso su richiesta; senti la vibrazione",
                   "Pulso solo a demanda; siente la vibración",
                   "按需脉冲，请感受振动", "요청 시에만 진동, 느껴서 확인",
                   "Puls op verzoek; voel de trilling",
                   "Pulso só a pedido; sinta a vibração",
                   "Импульс по запросу; почувствуйте вибрацию",
                   "按需脈衝，請感受振動"}},
    // RumbleOn
    TranslationRow{{"モーター振動中", "Motor pulsing", "Moteur en cours",
                   "Motor pulsiert", "Motore in impulso", "Motor pulsando",
                   "电机振动中", "모터 진동 중", "Motor trilt", "Motor pulsando",
                   "Мотор вибрирует", "馬達振動中"}},
    // RumbleNoMotor
    TranslationRow{{"この入力にモーターなし", "No motor on this source",
                   "Pas de moteur sur cette source",
                   "Kein Motor an dieser Quelle",
                   "Nessun motore su questa sorgente",
                   "Sin motor en esta fuente",
                   "此来源无电机", "이 소스에 모터 없음",
                   "Geen motor op deze bron", "Sem motor nesta fonte",
                   "Нет мотора у этого источника", "此來源無馬達"}},
    // SpeakerHelp
    TranslationRow{{"押した時だけ音、聞いて確認",
                   "Press A and listen for a tone",
                   "Appuyez sur A pour écouter la tonalité",
                   "Ton auf Anfrage; hören",
                   "Tono su richiesta; ascolta",
                   "Tono a demanda; escucha",
                   "按需播放音调，请听", "요청 시에만 소리, 들어서 확인",
                   "Toon op verzoek; luister",
                   "Tom só a pedido; ouça",
                   "Тон по запросу; послушайте",
                   "按需播放音調，請聽"}},
    // SpeakerOn
    TranslationRow{{"スピーカー再生中", "Speaker playing", "Haut-parleur en cours",
                   "Lautsprecher spielt", "Altoparlante in riproduzione",
                   "Altavoz reproduciendo", "扬声器播放中", "스피커 재생 중",
                   "Luidspreker speelt", "Alto-falante tocando",
                   "Динамик играет", "喇叭播放中"}},
    // SpeakerBusy
    TranslationRow{{"スピーカー使用中、そのまま",
                   "Speaker busy, left as is",
                   "Haut-parleur occupé, laissé tel quel",
                   "Lautsprecher belegt, unverändert",
                   "Altoparlante occupato, invariato",
                   "Altavoz ocupado, sin cambios",
                   "扬声器占用，保持不变", "스피커 사용 중, 그대로 둠",
                   "Luidspreker bezet, ongewijzigd",
                   "Alto-falante ocupado, mantido",
                   "Динамик занят, не тронут",
                   "喇叭佔用，維持不變"}},
    // PortsHelp
    TranslationRow{{"十字: ポート、A: 決定、B: 戻る",
                   "Cross: port, A: confirm, B: back",
                   "Croix : port, A : valider, B : retour",
                   "Kreuz: Port, A: bestätigen, B: zurück",
                   "Croce: porta, A: conferma, B: indietro",
                   "Cruz: puerto, A: confirmar, B: volver",
                   "十字键：端口，A：确认，B：返回",
                   "십자: 포트, A: 확인, B: 뒤로",
                   "Kruis: poort, A: bevestigen, B: terug",
                   "Cruz: porta, A: confirmar, B: voltar",
                   "Крест: порт, A: выбор, B: назад",
                   "十字鍵：連接埠，A：確認，B：返回"}},
    // PortWired
    TranslationRow{{"有線", "Wired", "Filaire", "Kabel", "Filo", "Cable",
                   "有线", "유선", "Bedraad", "Com fio", "Проводной", "有線"}},
    // PortWaveBird
    TranslationRow{{"WaveBird", "WaveBird", "WaveBird", "WaveBird", "WaveBird", "WaveBird",
                   "WaveBird", "WaveBird", "WaveBird", "WaveBird", "WaveBird", "WaveBird"}},
    // PortNoMotor
    TranslationRow{{"モーターなし", "No motor", "Sans moteur", "Kein Motor",
                   "Nessun motore", "Sin motor", "无电机", "모터 없음", "Geen motor",
                   "Sem motor", "Без мотора", "無馬達"}},
    // PortEmpty
    TranslationRow{{"空き", "Empty", "Vide", "Leer", "Vuoto", "Vacío", "空",
                   "비어 있음", "Leeg", "Vazio", "Пусто", "空"}},
    // Battery
    TranslationRow{{"電池", "Battery", "Batterie", "Batterie", "Batteria", "Batería",
                   "电池", "배터리", "Batterij", "Bateria", "Батарея", "電池"}},
    // Charging
    TranslationRow{{"充電中", "Charging", "En charge", "Lädt", "In carica", "Cargando",
                   "充电中", "충전 중", "Opladen", "Carregando", "Зарядка", "充電中"}},
    // PowerUnknown
    TranslationRow{{"電源不明", "Power unknown", "Alimentation inconnue",
                   "Strom unbekannt", "Alimentazione sconosciuta",
                   "Alimentación desconocida", "电源未知", "전원 알 수 없음",
                   "Voeding onbekend", "Alimentação desconhecida",
                   "Питание неизвестно", "電源未知"}},
    // EffectOn
    TranslationRow{{"この入力で効果実行中", "Effect active", "Effet actif",
                   "Effekt aktiv", "Effetto attivo", "Efecto activo",
                   "效果运行中", "효과 실행 중", "Effect actief", "Efeito ativo",
                   "Эффект активен", "效果執行中"}},
    // ErrorSensor
    TranslationRow{{"センサー有効化失敗", "Sensor activation failed",
                   "Échec activation capteur", "Sensoraktivierung fehlgeschlagen",
                   "Attivazione sensore fallita",
                   "Falló la activación del sensor",
                   "传感器启动失败", "센서 활성화 실패",
                   "Sensor activeren mislukt", "Falha ao ativar sensor",
                   "Ошибка включения датчика", "感應器啟動失敗"}},
    // ErrorSpeaker
    TranslationRow{{"スピーカーテスト失敗", "Speaker test failed",
                   "Échec du test haut-parleur",
                   "Lautsprechertest fehlgeschlagen",
                   "Test altoparlante fallito",
                   "Falló la prueba de altavoz",
                   "扬声器测试失败", "스피커 테스트 실패",
                   "Luidsprekertest mislukt", "Falha no teste do alto-falante",
                   "Тест динамика не удался", "喇叭測試失敗"}},
    // ErrorGc
    TranslationRow{{"アダプターエラー", "Adapter error", "Erreur adaptateur",
                   "Adapterfehler", "Errore adattatore", "Error del adaptador",
                   "适配器错误", "어댑터 오류", "Adapterfout", "Erro do adaptador",
                   "Ошибка адаптера", "轉接器錯誤"}},
    // ErrorSource
    TranslationRow{{"入力喪失または利用不可", "Source lost or unavailable",
                   "Source perdue ou indisponible",
                   "Quelle verloren oder nicht verfügbar",
                   "Sorgente persa o non disponibile",
                   "Fuente perdida o no disponible",
                   "来源丢失或不可用", "소스 상실 또는 사용 불가",
                   "Bron verloren of niet beschikbaar",
                   "Fonte perdida ou indisponível",
                   "Источник потерян или недоступен",
                   "來源遺失或無法使用"}},
    // Wait
    TranslationRow{{"確認待ち", "Waiting for confirmation",
                   "En attente de confirmation", "Warte auf Bestätigung",
                   "Attesa conferma", "Esperando confirmación",
                   "等待确认", "확인 대기 중", "Wachten op bevestiging",
                   "Aguardando confirmação", "Ожидание подтверждения",
                   "等待確認"}},
    // Tests
    TranslationRow{{"テスト", "Tests", "Tests", "Tests", "Test", "Pruebas", "测试",
                   "테스트", "Tests", "Testes", "Тесты", "測試"}},
    // Interrupted
    TranslationRow{{"中断", "Interrupted", "Interrompu", "Unterbrochen", "Interrotto",
                   "Interrumpido", "已中断", "중단됨", "Onderbroken", "Interrompido",
                   "Прервано", "已中斷"}},
    // AdapterAbsent
    TranslationRow{{"アダプターなし", "Adapter absent", "Adaptateur absent",
                   "Adapter fehlt", "Adattatore assente", "Adaptador ausente",
                   "适配器未连接", "어댑터 없음", "Adapter afwezig",
                   "Adaptador ausente", "Адаптер отсутствует", "轉接器未連接"}},
    // UsbPower
    TranslationRow{{"モーター用に2本目のUSBケーブルを接続",
                   "Plug the second USB cable for the motor",
                   "Brancher le second câble USB pour le moteur",
                   "Zweites USB-Kabel für den Motor anschließen",
                   "Collega il secondo cavo USB per il motore",
                   "Conecta el segundo cable USB para el motor",
                   "请连接第二根 USB 线供电给电机",
                   "모터용 두 번째 USB 케이블 연결",
                   "Sluit de tweede USB-kabel aan voor de motor",
                   "Conecte o segundo cabo USB para o motor",
                   "Подключите второй USB-кабель для мотора",
                   "請連接第二條 USB 線供電給馬達"}},
    // Reset
    TranslationRow{{"リセット", "Reset", "Réinitialiser", "Zurücksetzen", "Azzera",
                   "Reiniciar", "重置", "초기화", "Resetten", "Redefinir", "Сброс",
                   "重設"}},
    // Done
    TranslationRow{{"完了", "Done", "Terminé", "Fertig", "Fatto", "Listo", "完成",
                   "완료", "Klaar", "Concluído", "Готово", "完成"}},
    // GyroRequires
    TranslationRow{{"ジャイロにはMotionPlusが必要です", "Gyro requires MotionPlus",
                    "MotionPlus requis pour le gyroscope", "Gyro benötigt MotionPlus",
                    "Giroscopio con MotionPlus", "Giroscopio con MotionPlus",
                    "陀螺仪需要 MotionPlus", "자이로에는 MotionPlus 필요",
                    "Gyro vereist MotionPlus", "Giroscópio requer MotionPlus",
                    "Для гироскопа нужен MotionPlus", "陀螺儀需要 MotionPlus"}},
    // ActionStartSensor
    TranslationRow{{"開始", "Start", "Démarrer", "Starten", "Avvia", "Iniciar",
                    "开始", "시작", "Start", "Iniciar", "Старт", "開始"}},
    // MotionPlusName
    TranslationRow{{"MotionPlus", "MotionPlus", "MotionPlus", "MotionPlus",
                    "MotionPlus", "MotionPlus", "MotionPlus", "MotionPlus",
                    "MotionPlus", "MotionPlus", "MotionPlus", "MotionPlus"}},
    // TiltPoint
    TranslationRow{{"傾き / 照準", "Tilt / Point", "Incliner / Pointer",
                    "Neigen / Zeigen", "Inclina / Punta", "Inclinar / Apuntar",
                    "倾斜 / 指向", "기울기 / 조준", "Kantelen / Richten",
                    "Inclinar / Apontar", "Наклон / Прицел", "傾斜 / 指向"}},
    // Tilt
    TranslationRow{{"傾き", "Tilt", "Incliner", "Neigen", "Inclinazione",
                    "Inclinar", "倾斜", "기울기", "Kantelen", "Inclinar",
                    "Наклон", "傾斜"}},
    // Point
    TranslationRow{{"照準", "Point", "Pointer", "Zeigen", "Puntare", "Apuntar",
                    "指向", "조준", "Richten", "Apontar", "Прицел", "指向"}},
    // TiltLeft
    TranslationRow{{"左に傾ける", "Tilt left", "Inclinez à gauche",
                    "Nach links neigen", "Inclina a sinistra",
                    "Inclina a la izquierda", "向左倾斜", "왼쪽으로 기울이기",
                    "Kantel naar links", "Incline para a esquerda",
                    "Наклоните влево", "向左傾斜"}},
    // TiltRight
    TranslationRow{{"右に傾ける", "Tilt right", "Inclinez à droite",
                    "Nach rechts neigen", "Inclina a destra",
                    "Inclina a la derecha", "向右倾斜", "오른쪽으로 기울이기",
                    "Kantel naar rechts", "Incline para a direita",
                    "Наклоните вправо", "向右傾斜"}},
    // RaiseTip
    TranslationRow{{"先端を上げる", "Raise the tip", "Levez le bout",
                    "Spitze anheben", "Alza la punta", "Levanta la punta",
                    "抬起前端", "끝을 올리기", "Til de punt op",
                    "Levante a ponta", "Поднимите кончик", "抬起前端"}},
    // LowerTip
    TranslationRow{{"先端を下げる", "Lower the tip", "Baissez le bout",
                    "Spitze senken", "Abbassa la punta", "Baja la punta",
                    "放下前端", "끝을 내리기", "Laat de punt zakken",
                    "Abaixe a ponta", "Опустите кончик", "放下前端"}},
    // ReturnCentre
    TranslationRow{{"中央に戻す", "Return to centre", "Revenez au centre",
                    "Zur Mitte zurück", "Torna al centro", "Vuelve al centro",
                    "回到中间", "중앙으로 돌아오기", "Terug naar midden",
                    "Volte ao centro", "Вернитесь в центр", "回到中間"}},
    // TiltDone
    TranslationRow{{"4方向を検出", "4 directions detected",
                    "4 directions détectées", "4 Richtungen erkannt",
                    "4 direzioni rilevate", "4 direcciones detectadas",
                    "已检测 4 个方向", "4개 방향 감지됨",
                    "4 richtingen gedetecteerd", "4 direções detectadas",
                    "Обнаружены 4 направления", "已偵測 4 個方向"}},
    // AimSensor
    TranslationRow{{"センサーバーを狙う", "Aim at the sensor bar",
                    "Visez la barre de capteurs", "Auf die Sensorleiste zielen",
                    "Punta alla barra sensori", "Apunta a la barra de sensores",
                    "对准感应条", "센서 바를 향하기", "Richt op de sensorbalk",
                    "Aponte para a barra de sensores",
                    "Наведите на сенсорную планку", "對準感應條"}},
    // TargetsDone
    TranslationRow{{"4ターゲット達成", "4 targets reached", "4 cibles atteintes",
                    "4 Ziele erreicht", "4 bersagli raggiunti",
                    "4 objetivos alcanzados", "已达成 4 个目标", "4개 목표 달성",
                    "4 doelen bereikt", "4 alvos atingidos",
                    "4 цели достигнуты", "已達成 4 個目標"}},
    // MotionPlusOptional
    TranslationRow{{"MotionPlusは任意", "MotionPlus optional",
                    "MotionPlus facultatif", "MotionPlus optional",
                    "MotionPlus facoltativo", "MotionPlus opcional",
                    "MotionPlus 可选", "MotionPlus 선택 사항",
                    "MotionPlus optioneel", "MotionPlus opcional",
                    "MotionPlus необязателен", "MotionPlus 選用"}},
    // MotionPlusNotDetected
    TranslationRow{{"MotionPlus未検出", "MotionPlus not detected",
                    "MotionPlus non détecté", "MotionPlus nicht erkannt",
                    "MotionPlus non rilevato", "MotionPlus no detectado",
                    "未检测到 MotionPlus", "MotionPlus 감지되지 않음",
                    "MotionPlus niet gedetecteerd", "MotionPlus não detectado",
                    "MotionPlus не обнаружен", "未偵測到 MotionPlus"}},
    // NoSensorData
    TranslationRow{{"センサーデータなし", "No sensor data",
                    "Aucune donnée de capteur", "Keine Sensordaten",
                    "Nessun dato sensore", "Sin datos de sensor",
                    "无传感器数据", "센서 데이터 없음", "Geen sensorgegevens",
                    "Sem dados do sensor", "Нет данных датчика", "無感應器資料"}},
    // HoldStill
    TranslationRow{{"動かさずに保持", "Hold still", "Restez immobile",
                    "Ruhig halten", "Tieni fermo", "Mantente quieto",
                    "保持静止", "정지 유지", "Houd stil", "Fique imóvel",
                    "Не двигайтесь", "保持靜止"}},
    // Details
    TranslationRow{{"詳細", "Details", "Détails", "Details", "Dettagli",
                    "Detalles", "详情", "세부 정보", "Details", "Detalhes",
                    "Подробнее", "詳細"}},
    // TabHint
    TranslationRow{{"左右: タブ", "Left / Right: tabs", "Gauche/Droite : onglets",
                    "Links/Rechts: Tabs", "Sinistra/Destra: schede",
                    "Izq./Der.: pestañas", "左/右：切换标签", "좌/우: 탭 전환",
                    "Links/Rechts: tabbladen", "Esq./Dir.: abas",
                    "Влево/вправо: вкладки", "左/右：切換分頁"}},
    // MenuConnection
    TranslationRow{{"接続", "Connection", "Connexion", "Verbindung", "Connessione",
                    "Conexión", "连接", "연결", "Verbinding", "Conexão", "Связь", "連線"}},
    // StatusReceiving
    TranslationRow{{"受信", "Receiving", "Réception", "Empfang", "Ricezione",
                    "Recepción", "接收中", "수신 중", "Ontvangst", "Recebendo",
                    "Приём", "接收中"}},
    // StatusSilence
    TranslationRow{{"無音", "Silence", "Silence", "Stille", "Silenzio", "Silencio",
                    "静默", "무응답", "Stilte", "Silêncio", "Тишина", "沉默"}},
    // StatusDisconnected
    TranslationRow{{"切断", "Disconnected", "Déconnectée", "Getrennt", "Disconnesso",
                    "Desconectado", "已断开", "연결 끊김", "Verbinding verbroken",
                    "Desconectado", "Отключено", "已中斷連線"}},
    // StatusStopped
    TranslationRow{{"停止", "Stopped", "Arrêté", "Gestoppt", "Fermato", "Detenido",
                    "已停止", "중지됨", "Gestopt", "Parado", "Остановлено", "已停止"}},
    // StatusOtherController
    TranslationRow{{"別のコントローラー", "Other controller", "Autre manette",
                    "Anderer Controller", "Altro controller", "Otro mando",
                    "其他控制器", "다른 컨트롤러", "Andere controller", "Outro controle",
                    "Другой контроллер", "其他控制器"}},
    // ModeObservation
    TranslationRow{{"観察", "Observation", "Observation", "Beobachtung", "Osservazione",
                    "Observación", "观察", "관찰", "Observatie", "Observação",
                    "Наблюдение", "觀察"}},
    // ModeVibration
    TranslationRow{{"振動", "Vibration", "Vibreur", "Vibration", "Vibrazione",
                    "Vibración", "振动", "진동", "Trilling", "Vibração", "Вибрация",
                    "振動"}},
    // ModeSound
    TranslationRow{{"音", "Sound", "Son", "Ton", "Suono", "Sonido", "声音", "소리",
                    "Geluid", "Som", "Звук", "聲音"}},
    // ActionStartPhase
    TranslationRow{{"開始", "Start", "Démarrer", "Starten", "Avvia", "Iniciar",
                    "开始", "시작", "Starten", "Iniciar", "Старт", "開始"}},
    // ActionStopPhase
    TranslationRow{{"停止", "Stop", "Arrêter", "Stoppen", "Ferma", "Detener",
                    "停止", "중지", "Stoppen", "Parar", "Стоп", "停止"}},
    // ActionSummary
    TranslationRow{{"結果", "Summary", "Bilan", "Übersicht", "Riepilogo", "Resumen",
                    "汇总", "요약", "Overzicht", "Resumo", "Итог", "摘要"}},
    // ActionNewSession
    TranslationRow{{"新セッション", "New session", "Nouvelle session", "Neue Sitzung",
                    "Nuova sessione", "Nueva sesión", "新会话", "새 세션",
                    "Nieuwe sessie", "Nova sessão", "Новый сеанс", "新工作階段"}},
    // ActionExport
    TranslationRow{{"書き出し", "Export", "Exporter", "Exportieren", "Esporta",
                    "Exportar", "导出", "내보내기", "Exporteren", "Exportar",
                    "Экспорт", "匯出"}},
    // ActionConfirm
    TranslationRow{{"確認", "Confirm", "Confirmer", "Bestätigen", "Conferma",
                    "Confirmar", "确认", "확인", "Bevestigen", "Confirmar",
                    "Подтвердить", "確認"}},
    // ActionCancel
    TranslationRow{{"中止", "Cancel", "Annuler", "Abbrechen", "Annulla", "Cancelar",
                    "取消", "취소", "Annuleren", "Cancelar", "Отмена", "取消"}},
    // LabelLastGood
    TranslationRow{{"最終受信", "Last reading", "Dernière lecture", "Letzter Empfang",
                    "Ultimo buono", "Último bueno", "上次有效", "마지막 정상",
                    "Laatst goed", "Último bom", "Последний приём", "上次有效"}},
    // LabelLongestGap
    TranslationRow{{"最長間隔", "Longest gap", "Plus long intervalle", "Längste Lücke",
                    "Intervallo max", "Intervalo mayor", "最长间隔", "최장 간격",
                    "Langste gat", "Maior intervalo", "Макс. интервал", "最長間隔"}},
    // LabelBatteryAge
    TranslationRow{{"電池経過", "Level / age", "Piles / délai", "Batteriealter",
                    "Età batteria", "Edad batería", "电池时间", "배터리 경과",
                    "Batterijleeftijd", "Idade bateria", "Возраст батареи", "電池時間"}},
    // LabelInterruptions
    TranslationRow{{"中断", "Gaps", "Interruptions", "Lücken", "Interruzioni",
                    "Cortes", "中断", "중단", "Onderbrekingen", "Interrupções",
                    "Разрывы", "中斷"}},
    // LabelDisconnects
    TranslationRow{{"切断", "Disconnects", "Coupures", "Trennungen", "Disconnessioni",
                    "Desconexiones", "断开", "연결 끊김", "Verbrekingen",
                    "Desconexões", "Отключения", "中斷連線"}},
    // LabelReconnects
    TranslationRow{{"再接続", "Reconnects", "Retours", "Rückkehr", "Riconnessioni",
                    "Reconexiones", "重连", "재연결", "Herverbindingen", "Reconexões",
                    "Переподключения", "重新連線"}},
    // LabelErrors
    TranslationRow{{"エラー", "Errors", "Erreurs", "Fehler", "Errori", "Errores",
                    "错误", "오류", "Fouten", "Erros", "Ошибки", "錯誤"}},
    // LabelWaits
    TranslationRow{{"待機", "Waits", "Attentes", "Warten", "Attese", "Esperas",
                    "等待", "대기", "Wachttijden", "Esperas", "Ожидания", "等待"}},
    // LabelRecentEvents
    TranslationRow{{"最近の事象", "Recent events", "Derniers événements",
                    "Letzte Ereignisse", "Eventi recenti", "Eventos recientes",
                    "最近事件", "최근 이벤트", "Recente gebeurtenissen",
                    "Eventos recentes", "Последние события", "最近事件"}},
    // LabelRawCodes
    TranslationRow{{"生コード", "Raw codes", "Codes bruts", "Rohcodes", "Codici grezzi",
                    "Códigos brutos", "原始代码", "원시 코드", "Ruwe codes",
                    "Códigos brutos", "Коды", "原始代碼"}},
    // LabelPhase
    TranslationRow{{"段階", "Phase", "Phase", "Phase", "Fase", "Fase", "阶段", "단계",
                    "Fase", "Fase", "Фаза", "階段"}},
    // LabelLastEffect
    TranslationRow{{"最終効果", "Last effect", "Dernier effet", "Letzter Effekt",
                    "Ultimo effetto", "Último efecto", "上次效果", "마지막 효과",
                    "Laatst effect", "Último efeito", "Последний эффект", "上次效果"}},
    // LabelDuration
    TranslationRow{{"時間", "Duration", "Durée", "Dauer", "Durata", "Duración",
                    "时长", "시간", "Duur", "Duração", "Длительность", "時長"}},
    // LabelExported
    TranslationRow{{"書き出し済み", "Exported", "Exporté", "Exportiert", "Esportato",
                    "Exportado", "已导出", "내보냄", "Geëxporteerd", "Exportado",
                    "Экспортировано", "已匯出"}},
    // LabelExportFailed
    TranslationRow{{"書き出し失敗", "Export failed", "Échec export",
                    "Export fehlgeschlagen", "Export fallito", "Falló exportar",
                    "导出失败", "내보내기 실패", "Export mislukt", "Falha ao exportar",
                    "Ошибка экспорта", "匯出失敗"}},
    // LabelNeedWiimote
    TranslationRow{{"Wiimoteが必要", "Wiimote required", "Wiimote requise",
                    "Wiimote nötig", "Serve Wiimote", "Wiimote necesaria",
                    "需要Wiimote", "Wiimote 필요", "Wiimote nodig", "Wiimote necessário",
                    "Нужен Wiimote", "需要Wiimote"}},
    // LabelElapsed
    TranslationRow{{"経過", "Elapsed", "Écoulé", "Verstrichen", "Trascorso",
                    "Transcurrido", "已过", "경과", "Verstreken", "Decorrido",
                    "Прошло", "經過"}},
    // LabelSummaryChannel
    TranslationRow{{"結果CH", "Summary CH", "Bilan canal", "Übersicht K",
                    "Riepilogo can.", "Resumen can.", "汇总频道", "요약 채널",
                    "Overzicht kanaal", "Resumo canal", "Итог канал", "摘要頻道"}},
    // LabelNextChannel
    TranslationRow{{"次CH", "Next CH", "Canal suivant", "Nächster K", "Prossimo can.",
                    "Canal siguiente", "下一频道", "다음 채널", "Volgend kanaal",
                    "Próximo canal", "След. канал", "下一頻道"}},
    // SleepHint
    TranslationRow{{"スリープで切断の可能性", "Sleep can explain a dropout at rest",
                    "La veille peut expliquer une coupure au repos",
                    "Ruhezustand kann Trennung erklären",
                    "La sospensione può spiegare una disconnessione a riposo",
                    "La suspensión puede explicar un corte en reposo",
                    "休眠可解释静置时的断开",
                    "절전모드가 대기 중 끊김을 설명할 수 있음",
                    "Slaapstand kan een uitval in rust verklaren",
                    "A suspensão pode explicar uma queda em repouso",
                    "Сон может объяснить обрыв в покое",
                    "休眠可解釋靜置時的斷線"}},
    // ConnectionHelp
    TranslationRow{{"左右:モード A:開始/停止 1/X:結果 B:戻る",
                    "L/R mode  A start/stop  1/X summary  B back",
                    "Gauche / Droite pour choisir le test",
                    "L/R Modus  A Start/Stopp  1/X Übersicht  B zurück",
                    "S/D modo  A avvia/ferma  1/X riepilogo  B indietro",
                    "Izq./Der. modo  A inicio/fin  1/X resumen  B volver",
                    "左/右模式 A 开始/停止 1/X 汇总 B 返回",
                    "좌/우 모드 A 시작/중지 1/X 요약 B 뒤로",
                    "L/R modus  A start/stop  1/X overzicht  B terug",
                    "Esq./Dir. modo  A iniciar/parar  1/X resumo  B voltar",
                    "Влево/вправо режим  A старт/стоп  1/X итог  B назад",
                    "左/右模式 A 開始/停止 1/X 摘要 B 返回"}},
    // ConnectionConfirmPrompt
    TranslationRow{{"パッシブ観察に戻しますか？", "Reset to passive observation?",
                    "Réinitialiser en observation passive ?",
                    "Auf passive Beobachtung zurücksetzen?",
                    "Ripristinare l'osservazione passiva?",
                    "¿Volver a observación pasiva?",
                    "重置为被动观察？", "수동 관찰로 초기화할까요?",
                    "Terugzetten naar passieve observatie?",
                    "Voltar à observação passiva?",
                    "Сбросить в пассивное наблюдение?",
                    "重設為被動觀察？"}},
    // MenuTilt3D
    TranslationRow{{"3D傾斜", "3D tilt", "Inclinaison 3D", "3D-Neigen",
                    "Inclinazione 3D", "Inclinación 3D", "3D 倾斜", "3D 기울기",
                    "3D kantelen", "Inclinação 3D", "3D наклон", "3D 傾斜"}},
    // MenuIrPointer
    TranslationRow{{"IRポインター", "IR pointer", "Pointeur IR", "IR-Zeiger",
                    "Puntatore IR", "Puntero IR", "IR 指针", "IR 포인터",
                    "IR-aanwijzer", "Ponteiro IR", "ИК-указатель", "IR 指標"}},
    // MenuGyroscope
    TranslationRow{{"ジャイロ (MotionPlus)", "Gyroscope (MotionPlus)",
                    "Gyroscope (MotionPlus)", "Gyroskop (MotionPlus)",
                    "Giroscopio (MotionPlus)", "Giroscopio (MotionPlus)",
                    "陀螺仪 (MotionPlus)", "자이로 (MotionPlus)",
                    "Gyroscoop (MotionPlus)", "Giroscópio (MotionPlus)",
                    "Гироскоп (MotionPlus)", "陀螺儀 (MotionPlus)"}},
    // Retry
    TranslationRow{{"再試行", "Retry", "Réessayer", "Erneut", "Riprova",
                    "Reintentar", "重试", "다시 시도", "Opnieuw", "Tentar novamente",
                    "Повторить", "重試"}},
    // SpeakerVolumeHelp
    TranslationRow{{"Wiiリモコンの音量を確認して再試行",
                    "Check Wii Remote volume and try again",
                    "Vérifiez le volume de la Wiimote et réessayez",
                    "Wii-Remote-Lautstärke prüfen und erneut versuchen",
                    "Controlla il volume del Wii Remote e riprova",
                    "Revisa el volumen del Wii Remote e inténtalo de nuevo",
                    "检查 Wii Remote 音量后重试", "Wii Remote 볼륨을 확인하고 다시 시도",
                    "Controleer Wii Remote-volume en probeer opnieuw",
                    "Verifique o volume do Wii Remote e tente novamente",
                    "Проверьте громкость Wii Remote и повторите",
                    "檢查 Wii Remote 音量後重試"}},
    // SpeakerPackets
    TranslationRow{{"送信パケット", "Packets sent", "Paquets envoyés",
                    "Gesendete Pakete", "Pacchetti inviati", "Paquetes enviados",
                    "已发送数据包", "보낸 패킷", "Verzonden pakketten",
                    "Pacotes enviados", "Отправлено пакетов", "已傳送封包"}},
    // SpeakerNoPackets
    TranslationRow{{"送信パケットなし", "No packets sent", "Aucun paquet envoyé",
                    "Keine Pakete gesendet", "Nessun pacchetto inviato",
                    "Sin paquetes enviados", "未发送数据包", "보낸 패킷 없음",
                    "Geen pakketten verzonden", "Nenhum pacote enviado",
                    "Пакеты не отправлены", "未傳送封包"}},
    // AllTests
    TranslationRow{{"すべてのテスト", "All tests", "Tous les tests", "Alle Tests",
                    "Tutti i test", "Todas las pruebas", "所有测试", "모든 테스트",
                    "Alle tests", "Todos os testes", "Все тесты", "所有測試"}},
    // TooTilted
    TranslationRow{{"傾きすぎ", "Too tilted", "Trop inclinée", "Zu stark geneigt",
                    "Troppo inclinata", "Demasiado inclinado", "倾斜过大",
                    "기울기 과다", "Te schuin", "Inclinado demais",
                    "Слишком сильный наклон", "傾斜過大"}},
    // AccelRange
    TranslationRow{{"加速度が範囲外", "Acceleration out of range",
                    "Accélération hors limites",
                    "Beschleunigung außerhalb des Bereichs",
                    "Accelerazione fuori intervallo", "Aceleración fuera de rango",
                    "加速度超出范围", "가속도 범위 밖", "Versnelling buiten bereik",
                    "Aceleração fora da faixa", "Ускорение вне диапазона",
                    "加速度超出範圍"}},
    // RemoteTestsHint
    TranslationRow{{"Wiiリモコンをタップしてテスト", "Tap Wii Remote for tests",
                    "Touchez la Wiimote pour tester", "Wii-FB für Tests antippen",
                    "Tocca il Wii Remote per i test", "Toca el mando Wii para probar",
                    "点按 Wii 遥控器进行测试", "Wii 리모컨을 탭해 테스트",
                    "Tik op Wii-afstandsbediening", "Toque no Wii Remote para testar",
                    "Нажмите Wii Remote для теста", "點按 Wii 遙控器進行測試"}},
    // TestsDone
    TranslationRow{{"実施済み", "Tests done", "Tests faits", "Tests erledigt", "Test fatti", "Pruebas hechas", "已测试", "완료한 테스트", "Tests gedaan", "Testes feitos", "Выполнено", "已測試"}},
    // Open
    TranslationRow{{"開く", "Open", "Ouvrir", "Öffnen", "Apri", "Abrir", "打开", "열기", "Openen", "Abrir", "Открыть", "開啟"}},
    // Colour
    TranslationRow{{"色", "Colour", "Couleur", "Farbe", "Colore", "Color", "颜色", "색상", "Kleur", "Cor", "Цвет", "顏色"}},
    // Centre
    TranslationRow{{"中央に戻す", "Centre", "Centrer", "Zentrieren", "Centra", "Centrar", "居中", "중앙 정렬", "Centreren", "Centrar", "Центрировать", "置中"}},
    // AimTV
    TranslationRow{{"リモコンをテレビに向ける", "Point the Wii Remote at the TV", "Tenez la Wiimote vers la TV", "Wii-FB auf TV richten", "Punta il telecomando verso la TV", "Apunta el mando al televisor", "将遥控器对准电视", "리모컨을 TV로 향하세요", "Richt de Wii-afstandsbediening op de tv", "Aponte o comando à TV", "Направьте Wii Remote на ТВ", "將遙控器對準電視"}},
    // AimA
    TranslationRow{{"テレビに向けてAを押す", "Point at the TV, then press A", "Pointez la TV puis appuyez sur A", "Auf TV richten und A drücken", "Punta la TV e premi A", "Apunta al televisor y pulsa A", "对准电视后按 A", "TV를 향하고 A를 누르세요", "Richt op de tv en druk op A", "Aponte à TV e prima A", "Направьте на ТВ и нажмите A", "對準電視後按 A"}},
    // MovePad
    TranslationRow{{"GamePadを動かす", "Move the GamePad", "Bougez le GamePad", "GamePad bewegen", "Muovi il GamePad", "Mueve el GamePad", "移动 GamePad", "GamePad를 움직이세요", "Beweeg de GamePad", "Mova o GamePad", "Двигайте GamePad", "移動 GamePad"}},
    // Gestures
    TranslationRow{{"ジェスチャー", "Gestures", "Gestes", "Gesten", "Gesti", "Gestos", "动作", "동작", "Gebaren", "Gestos", "Жесты", "動作"}},
    // ReturnStart
    TranslationRow{{"開始位置に戻す", "Return to the starting position", "Revenez à la position de départ", "Zurück zur Startposition", "Torna alla posizione iniziale", "Vuelve a la posición inicial", "回到起始位置", "시작 위치로 돌아가세요", "Terug naar de beginstand", "Volte à posição inicial", "Вернитесь в исходное положение", "回到起始位置"}},
    // AimEach
    TranslationRow{{"各目標を狙う", "Aim at each target", "Visez chaque cible", "Auf jedes Ziel zeigen", "Mira a ogni bersaglio", "Apunta a cada objetivo", "瞄准每个目标", "각 표적을 조준하세요", "Richt op elk doel", "Aponte a cada alvo", "Наведите на каждую цель", "瞄準每個目標"}},
    // Restart
    TranslationRow{{"やり直す", "Restart", "Recommencer", "Neu starten", "Ricomincia", "Reiniciar", "重新开始", "다시 시작", "Opnieuw", "Reiniciar", "Сначала", "重新開始"}},
    // Close
    TranslationRow{{"閉じる", "Close", "Fermer", "Schließen", "Chiudi", "Cerrar", "关闭", "닫기", "Sluiten", "Fechar", "Закрыть", "關閉"}},
    // Pressed
    TranslationRow{{"押下中", "Pressed", "Enfoncé", "Gedrückt", "Premuto", "Pulsado", "按下", "누름", "Ingedrukt", "Premido", "Нажато", "按下"}},
    // Tested
    TranslationRow{{"確認済み", "Tested", "Déjà testé", "Getestet", "Testato", "Probado", "已测试", "테스트됨", "Getest", "Testado", "Проверено", "已測試"}},
    // Reach
    TranslationRow{{"範囲", "Reach", "Amplitude", "Reichweite", "Ampiezza", "Alcance", "幅度", "범위", "Bereik", "Alcance", "Размах", "幅度"}},
    // Trigger
    TranslationRow{{"トリガー", "Trigger", "Gâchette", "Trigger", "Grilletto", "Gatillo", "扳机", "트리거", "Trigger", "Gatilho", "Курок", "扳機"}},
    // RestAverage
    TranslationRow{{"静止時平均", "Rest, average", "Repos, moyenne", "Ruhelage, Mittel", "Riposo, media", "Reposo, media", "静止平均值", "정지 평균", "Rust, gemiddeld", "Repouso, média", "Среднее в покое", "靜止平均值"}},
    // RestOffset
    TranslationRow{{"静止時最大偏差", "Rest, max offset", "Repos, écart max", "Ruhe, max. Abw.", "Riposo, scarto max", "Reposo, desvío máx.", "最大偏差", "최대 오차", "Rust, max. afwijking", "Repouso, desvio máx.", "Макс. отклонение", "最大偏差"}},
    // AdapterReady
    TranslationRow{{"アダプター接続済み", "Adapter ready", "Adaptateur prêt", "Adapter bereit", "Adattatore pronto", "Adaptador listo", "适配器就绪", "어댑터 준비됨", "Adapter klaar", "Adaptador pronto", "Адаптер готов", "轉接器就緒"}},
    // Readings
    TranslationRow{{"測定値", "Readings", "Mesures", "Messwerte", "Misure", "Medidas", "测量值", "측정값", "Metingen", "Medições", "Показания", "測量值"}},
    // Level
    TranslationRow{{"リモコンの傾き", "Wii Remote level", "Niveau de la Wiimote", "Wii-FB-Wasserwaage", "Livella telecomando", "Nivel del mando", "遥控器水平仪", "리모컨 수평계", "Waterpas", "Nível do comando", "Уровень пульта", "遙控器水平儀"}},
    // Choose
    TranslationRow{{"十字ボタンで選択", "Choose with the D-pad", "Choisissez avec la croix", "Mit Steuerkreuz wählen", "Usa la croce", "Usa la cruceta", "用方向键选择", "십자 버튼 선택", "Kies met D-pad", "Use o direcional", "Выбор крестовиной", "用方向鍵選擇"}},
    // Listen
    TranslationRow{{"耳に近づける", "Hold the Wii Remote to your ear", "Approchez la Wiimote de votre oreille", "Wii-FB ans Ohr halten", "Avvicina il telecomando all’orecchio", "Acerca el mando al oído", "将遥控器靠近耳朵", "리모컨을 귀에 가까이 대세요", "Houd de Wii-afstandsbediening bij je oor", "Aproxime o comando do ouvido", "Поднесите пульт к уху", "將遙控器靠近耳朵"}},
    // ExitPair
    TranslationRow{{"終了は＋と－を1秒押す", "Exit: hold + and − for 1 s", "Quitter : maintenir + et − 1 s", "Ende: + und − 1 s halten", "Esci: tieni + e − per 1 s", "Salir: mantén + y − 1 s", "退出：按住 + 和 − 1 秒", "종료: +와 − 1초 누르기", "Stop: houd + en − 1 s vast", "Sair: prima + e − 1 s", "Выход: удерживайте + и − 1 с", "退出：按住 + 和 − 1 秒"}},
    // ExitStart
    TranslationRow{{"終了はSTARTを1秒押す", "Exit: hold START for 1 s", "Quitter : maintenir START 1 s", "Ende: START 1 s halten", "Esci: tieni START per 1 s", "Salir: mantén START 1 s", "退出：按住 START 1 秒", "종료: START 1초 누르기", "Stop: houd START 1 s vast", "Sair: prima START 1 s", "Выход: удерживайте START 1 с", "退出：按住 START 1 秒"}},
    // Release
    TranslationRow{{"スティックを離して待つ", "Release the sticks, then wait", "Lâchez les sticks puis attendez", "Sticks loslassen und warten", "Lascia gli stick e attendi", "Suelta las palancas y espera", "松开摇杆并等待", "스틱을 놓고 기다리세요", "Laat de sticks los en wacht", "Solte os manípulos e aguarde", "Отпустите стики и подождите", "放開搖桿並等待"}},
    // Busy
    TranslationRow{{"使用中", "Adapter busy", "Adaptateur occupé", "Adapter belegt", "Adattatore occupato", "Adaptador ocupado", "适配器忙", "어댑터 사용 중", "Adapter bezet", "Adaptador ocupado", "Адаптер занят", "轉接器忙碌"}},
    // Inaccessible
    TranslationRow{{"アクセス不可", "Adapter inaccessible", "Adaptateur inaccessible", "Adapter nicht erreichbar", "Adattatore inaccessibile", "Adaptador inaccesible", "无法访问适配器", "어댑터 접근 불가", "Adapter niet bereikbaar", "Adaptador inacessível", "Нет доступа к адаптеру", "無法存取轉接器"}},
    // HoldPair
    TranslationRow{{"＋と－を1秒押す", "Hold + and − for 1 s", "Maintenir + et − 1 s", "+ und − 1 s halten", "Tieni + e − per 1 s", "Mantén + y − 1 s", "按住 + 和 − 1 秒", "+와 − 1초 누르기", "Houd + en − 1 s vast", "Prima + e − 1 s", "Удерживайте + и − 1 с", "按住 + 和 − 1 秒"}},
    // SingleStick
    TranslationRow{{"スティック", "Stick", "Stick", "Stick", "Stick", "Stick", "摇杆", "스틱", "Stick", "Stick", "Стик", "搖桿"}},
    // ReleaseStick
    TranslationRow{{"スティックを離して待つ", "Release the stick, then wait", "Lâchez le stick puis attendez", "Stick loslassen und warten", "Lascia lo stick e attendi", "Suelta el stick y espera", "松开摇杆并等待", "스틱을 놓고 기다리세요", "Laat de stick los en wacht", "Solte o manípulo e aguarde", "Отпустите стик и подождите", "放開搖桿並等待"}}
}};

} // namespace

const char* word(Word id, Language language) {
    const int wordIndex = static_cast<int>(id);
    if(wordIndex < 0 || wordIndex >= wordCount) return "";
    int languageIndex = static_cast<int>(language);
    if(languageIndex < 0 || languageIndex >= languageCount)
        languageIndex = static_cast<int>(Language::English);
    const char* value = translations[static_cast<std::size_t>(wordIndex)]
                                    [static_cast<std::size_t>(languageIndex)];
    if(value == nullptr || *value == '\0')
        value = translations[static_cast<std::size_t>(wordIndex)]
                            [static_cast<std::size_t>(Language::English)];
    return value ? value : "";
}

const char* shortWord(Word id, Language language) {
    if(id!=Word::TiltPoint) return nullptr;
    static const std::array<const char*,languageCount> forms={{
        "傾き/照準", "Tilt/Point", "Incliner/Pointer", "Neigen/Zeigen",
        "Inclina/Punta", "Inclinar/Apuntar", "倾斜/指向", "기울기/조준",
        "Kantelen/Richten", "Inclinar/Apontar", "Наклон/Прицел", "傾斜/指向"
    }};
    const int index=static_cast<int>(language);
    if(index<0 || index>=languageCount) return nullptr;
    return forms[static_cast<std::size_t>(index)];
}

} // namespace testpad
