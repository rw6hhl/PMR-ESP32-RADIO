// ============================================================================
// PMR_Receiver_V4.7.3.ino
// ============================================================================
// НАЗНАЧЕНИЕ: Специализированный PMR-приёмник для ESP32
//              5 ячеек памяти M1..M5 (индекс + канал + IP + порты)
//              Выбор активной ячейки кнопками M1..M5
//              Запись своих параметров в каждую ячейку
//              5 серверных ячеек S1..S5 (IP + порты), выбор и запись своего
//              3 сети Wi-Fi (MyWiFi, MyWiFi2, MyWiFi3)
//              Автоподключение к первой найденной сети из списка
//              Режим 2M: перебор групп 144000..146000 с шагом 25
//              Режим: только приём
// ВЕРСИЯ: 4.7.3
// ДАТА: 2026-12-28
// ИЗМЕНЕНИЯ V4.7.3:
//   1. Мобильная веб-страница: автоматическая подгонка под окно телефона
//      (100dvh и масштабирование), полноэкранный режим по кнопке и при
//      первом касании, кнопка «Во весь экран».
//   2. Раздел «РЕГИСТРАЦИЯ» в «Вход на сервер»: ручная регистрация
//      администратором — заявка (имя, e-mail, город, позывной, код из письма)
//      открывается письмом на rw6hhl@mail.ru и сохраняется в EEPROM.
//   3. Физическая кнопка PTT на GPIO27, микрофон на GPIO34, тест 1k.
//   4. Окно «КТО В КАНАЛЕ» (cmd=234) и раздел «Вход на сервер».
//   5. Двухцветный светодиод индикации: зелёный — приём, красный — передача
//      (GPIO4 — зелёный анод, GPIO32 — красный анод, общий катод — GND).
// ИЗМЕНЕНИЯ V4.7.2:
//   1. Возвращён круговой регулятор громкости как в первой версии веб-страницы
//      (v4.6.0, скриншот): вокруг ручки — круговая шкала из 33 делений,
//      внутренний ободок и указатель. Громкость меняется поворотом ручки —
//      перетаскиванием по кругу (угол указателя -135°..+135° = 0..100 %),
//      колесом мыши (шаг 2 %) и ползунком в настройках.
// ИЗМЕНЕНИЯ V4.7.1:
//   1. Светлая тема: активные кнопки (2M, 1k, питание, SCAN, M1..M5, EQ,
//      мини-кнопки, PTT) снова видны — правила body.light .tbtn/.cellbtn/...
//      больше не перекрывают .active/.on. Добавлена подсветка :active при
//      нажатии любой кнопки (в тёмной и светлой теме).
// ИЗМЕНЕНИЯ V4.7.0:
//   1. При передаче (PTT или тест 1k) красным подсвечивается ТОЛЬКО карточка
//      статуса (.status: «● ОЖИДАНИЕ / В КАНАЛЕ / CH .. PMR / ГРУППА / ВЫ /
//      MIC»), фон всего экрана больше не меняется.
// ИЗМЕНЕНИЯ V4.6.9:
//   1. При нажатии 1k (тест 1000 Гц) экран ведёт себя как при PTT:
//      в карточке статуса показывается «● ПЕРЕДАЧА», фон экрана и рамка
//      карточки окрашиваются в красный (класс body.tx), индикатор TX горит.
//      После окончания теста (tone=false) экран возвращается в обычный вид.
//   2. Разрешена группа 0145000 (MyMailIndex сервера example.com) во всех
//      проверках групп: normalizeGroup(), loadSettings(), handleCellSet(),
//      handleCellSave(), applyGroup() не сбрасывают и не ограничивают её
//      (в том числе в режиме 2M); поле «Группа» принимает 0145000.
// ИЗМЕНЕНИЯ V4.6.8:
//   1. При выключенном режиме 2M кнопки − / + переключают канал активной
//      ячейки по кругу: R (0) -> 1 -> 2 -> ... -> 8 -> R (0). Канал
//      сохраняется в ячейке и EEPROM, связь перерегистрируется.
//      В режиме 2M кнопки − / + по-прежнему меняют группу с шагом 25 кГц.
//   2. Кнопка 1k при нажатии подсвечивается (класс active) на время теста
//      1000 Гц (пока tone=true в /status) и гаснет после его окончания.
// ИЗМЕНЕНИЯ V4.6.7:
//   1. Исправлен сброс ячеек M1..M5 после выхода из 2M: isBackupValid()
//      больше не требует группы 144000..146000 с шагом 25 — допускается
//      любой рабочий индекс 0..999999 (например 0145000 для example.com)
//      и канал R = 0. При отсутствии/повреждении резерва restoreCellsFromBackup()
//      не переписывает ячейки на 145000, а оставляет текущие данные.
//   2. Регулятор громкости (колесо): изменение от начальной точки захвата
//      (0.5 % на пиксель), локальная блокировка опроса на время перетаскивания
//      (значение не откатывается назад), отправка на устройство не чаще раза
//      в 90 мс, сохранение в EEPROM при отпускании (save=1).
// ИЗМЕНЕНИЯ V4.6.6:
//   1. Возвращена прежняя компоновка веб-интерфейса: панель настроек
//      закреплена справа (видна сразу на широком экране), основная колонка
//      (шапка, статус, ручка, SCAN, M1..M5, PTT) — по центру слева от неё,
//      как в исходном интерфейсе v4.6.0. На узких экранах — выдвижная.
//   2. Кнопки M1..M5: карточки создаются один раз и обновляются на месте
//      (раньше пересоздавались через innerHTML каждые 0,5 с — клики терялись
//      между mousedown и mouseup). Добавлены мгновенная подсветка и
//      всплывающее сообщение с группой и каналом выбранной ячейки.
// ИЗМЕНЕНИЯ V4.6.5:
//   1. Новый сервер example.com отвечает на ping пакетом cmd=60
//      (проверено: 3C 00 01 00). Ответ cmd=60 засчитывается как
//      подтверждение связи (registered=true).
// ИЗМЕНЕНИЯ V4.6.4:
//   1. Регистрация на сервере засчитывается по команде 110 (число клиентов) —
//      новый сервер example.com отвечает 110, а не cmd 0/7.
//   2. Регистрация засчитывается и при приёме любого аудиокадра (22/26).
//   3. Порог переподключения Wi-Fi увеличен с 10 до 30 попыток (новый сервер
//      может отвечать реже).
//   4. В /status реально добавлены kanal_prd, kanal_secret, priznak.
// ИЗМЕНЕНИЯ V4.6.3 (работа с новым сервером и каналом R):
//   1. Сервер задаётся IPv4-адресом ИЛИ доменным именем (например,
//      example.com): isValidHost(), разрешение DNS один раз через
//      WiFi.hostByName() (resolveServerHost), отправка UDP на serverAddress().
//   2. Канал R = номер канала 0. При канале 0 updateChannelParams() ставит
//      kanal_PRD = 0 (как в Android Admin PMR: if (myPChannel == 0) kanal_PRD = 0),
//      порт передачи = port_prd + 0. Канал 0 разрешён в ячейках, API и UI,
//      отображается как «R».
//   3. Голосовой/тестовый пакет (cmd 22) формируется с заголовком
//      [22, 0, Priznak_pmr lo, hi] — как в Android-приложениях PMR.
//   4. Разрешена передача на канале R (сняты проверки kanal_PRD != 0).
//   5. Ping keepalive каждые 2 с (как в Admin PMR V9) — стабильнее NAT.
//   6. В /status добавлены kanal_prd, kanal_secret, priznak.
// ИЗМЕНЕНИЯ V4.6.2 (исправления по результатам проверки всех режимов):
//   1. Резерв ячеек M1..M5 для выхода из 2M проверяется (isBackupValid):
//      группа 144000..146000 с шагом 25, канал 1..8, IP, порты. Повреждённый
//      резерв (мусор от прежних версий) автоматически пересоздаётся как
//      145000 с сохранением канала, IP и портов ячеек. Выход из 2M больше
//      не восстанавливает мусорные частоты.
//   2. Веб-интерфейс: кнопки слота S1..S5 теперь применяют слот
//      (/server_set), а не только выбирают его для редактирования.
//   3. applyActiveServer() применяет и IP, и порты слота (port_prm/port_prd);
//      добавлена синхронизация activeServer по IP+порту активной ячейки
//      (syncActiveServerByIP).
//   4. processReceivedPacket(): lastPacketTime и totalPacketsReceived
//      обновляются только для аудиопакетов (команды 22 и 26) — индикатор
//      RX/MIC не срабатывает от служебных пакетов.
//   5. pumpMic(): чтение ADC увеличено до 16 блоков и добавлено прореживание
//      32 кГц -> 16 кГц усреднением пар отсчётов (как заявлено в V4.6.0).
//   6. UI: выбор M1..M5 на главном экране синхронизирует редактируемую
//      ячейку в настройках.
// ИЗМЕНЕНИЯ V4.6.1:
//   1. Режим 2M: ячейки M1..M5 привязаны к группам 144000, 144500, 145000,
//      145500, 146000. При нажатии M1..M5 активная ячейка и группа берутся
//      из её собственного значения (раньше значение затиралось текущей
//      группой, и ячейка возвращала чужую частоту). Проверка корректности
//      групп выполняется при входе в 2M и при загрузке из EEPROM.
//   2. Режим 2M: кнопки − / + меняют группу активной ячейки на ±25 кГц
//      строго в пределах её поддиапазона: M1 144000..144475, M2 144500..144975,
//      M3 145000..145475, M4 145500..145975, M5 146000. За пределы ячейки
//      переключение не выходит.
//   3. Серверные слоты S1..S5: IP сохраняется в слот EEPROM (912) и
//      применяется к активной ячейке при выборе слота; добавлена проверка IP.
//      Исправлено чтение/запись структуры ServerCell с портами.
//   4. Индикатор MIC обновляется по уровню принимаемого звука: /status
//      отдаёт peak, dB и число сегментов mic (0..12), которые гаснут через
//      1.5 с после последнего пакета.
//   5. Восстановлена недостающая вторая половина скетча (в репозитории
//      файл был загружен обрезанным): EEPROM, серверы, режим 2M, сканирование,
//      PTT/микрофон, тест 1000 Гц, веб-сервер и страница.
// ИЗМЕНЕНИЯ V4.5.3:
//   1. Число клиентов в канале берётся из команды сервера 110 (4 байта:
//      cmd, kanal, count lo, count hi) — как в приложении-образце
//      (PmrSocket.java). Раньше пакет терялся в ветке len==4, и в интерфейсе
//      стоял прочерк. Теперь «КЛИЕНТОВ» показывает реальное значение.
//   2. Звук: полосовой фильтр 200..3400 Гц (ФВЧ убирает гул и низкочастотный
//      рокот, ФНЧ оставлен), мягкий шумодав с гистерезисом по измеренному
//      уровню шума, медленная АРУ (только усиление тихой речи, до +9 дБ),
//      мягкий лимитер без expf (дешевле для CPU), подавление щелчков на
//      пропусках кадров (повтор последнего кадра с затуханием).
//   3. Приём G.711 8 кГц (команда 26) с линейным апсэмплингом до 16 кГц —
//      раньше такие пакеты игнорировались.
// ИЗМЕНЕНИЯ V4.5.2:
//   1. Возврат из 2M в обычный режим M1..M5 работает: при входе в 2M ячейки
//      M1..M5 копируются в резерв (EEPROM), при выходе — восстанавливаются.
//      Резерв переживает перезагрузку: если выключить питание в режиме 2M,
//      при старте ячейки M1..M5 возвращаются к обычным значениям.
//   2. Кнопки − / + в режиме 2M переключают группу на шаг 25 (работали и
//      раньше, но не обновляли подпись на экране — теперь показывают новую
//      группу сразу, ответ сервера возвращает значение группы).
//   3. Кнопка питания работает как переключатель: первое нажатие отключает
//      связь с сервером (UDP закрывается, keepalive не шлётся), повторное —
//      подключает заново. Состояние видно по цвету кнопки.
// ИЗМЕНЕНИЯ V4.5.1:
//   1. Круглая ручка возвращена и работает как круговой регулятор громкости:
//      поворот указателя 0..100 % (перетаскивание мышью/пальцем, колесо),
//      значение показывается в центре ручки.
//   2. При включении режима 2M в ячейки M1..M5 записываются группы:
//      M1=144000, M2=144500, M3=145000, M4=145500, M5=146000
//      (сохраняется в EEPROM, канал и сервер ячеек не меняются).
// ИЗМЕНЕНИЯ V4.6.0:
//   1. На главный экран возвращена кнопка PTT: удержание — передача,
//      двойной тап — постоянная передача до следующего нажатия.
//   2. Микрофонный вход: GPIO34 (ADC1_CHANNEL_6), оцифровка 16 кГц, 12 бит,
//      затухание 11 дБ, DC-фильтр. Модуль: OUT → GPIO34, VCC → 3V3, GND → GND.
//   3. Цифровые коэффициенты усиления: микрофон и выход УНЧ. 0 — без усиления
//      (×1), значение 2.0 — усиление в 2 раза. Сохраняются в EEPROM.
//   4. Исправлена карта EEPROM: структура Wi-Fi (3×108 байт от адреса 16)
//      перекрывала ячейки M1..M2 по адресу 200. Ячейки перенесены на 400,
//      старые значения копируются один раз при первом запуске.
// ИЗМЕНЕНИЯ V4.5.9:
//   1. Кнопка тест-сигнала вынесена на главный экран рядом с кнопкой 2M
//      (круглая метка «1k»), блок «Тест канала» из настроек убран.
//   2. Длительность сигнала 1000 Гц — 5 секунд (было 10).
// ИЗМЕНЕНИЯ V4.5.8:
//   1. В настройках появился блок «Тест канала» с кнопкой «Сигнал 1000 Гц · 10 с»:
//      приёмник отправляет в текущий канал тон 1000 Гц (G.711, 16 кГц, кадр
//      20 мс, амплитуда 8000) в течение 10 секунд — для проверки тракта.
//   2. Отправка идёт из задачи приёма тем же UDP-сокетом, что и keepalive.
// ИЗМЕНЕНИЯ V4.5.7:
//   1. Подпись в карточке канала: «КЛИЕНТОВ:» → «В КАНАЛЕ:».
//   2. Значение из команды 110 снова выводится (прочерк только если сервер
//      ещё не прислал число).
// ИЗМЕНЕНИЯ V4.5.6:
//   1. В карточке канала поле «КЛИЕНТОВ» всегда показывает прочерк «—»:
//      значение из команды 110 остаётся в /status, но в интерфейсе не выводится.
// ИЗМЕНЕНИЯ V4.5.5:
//   1. Wi-Fi без энергосбережения (WiFi.setSleep(false)): меньше пачек и
//      провалов в приёме UDP, стабильнее буфер.
//   2. Буфер: целевой уровень 14 (было 12), максимум 24 (было 20),
//      предбуфер 8 кадров (было 6) — запас на джиттер 160–480 мс.
//   3. Сглаживание буфера режет кадры только при избытке над целевым
//      уровнем, а не относительно медианы: пачки после паузы больше не
//      дают щелчков.
// ИЗМЕНЕНИЯ V4.5.4:
//   1. База портов передачи по умолчанию — 15000 (было 16000): рабочий сервер
//      для этой сети 192.0.2.10, порт канала = 15000 + kanal_PRD.
//   2. Сервер по умолчанию — 192.0.2.10; старая пара 192.0.2.20:16000
//      сохранена как резерв в S2/S5.
//   3. Однократная миграция EEPROM: ячейки и серверы со старой парой
//      192.0.2.20:16000 переносятся на 192.0.2.10:15000, старый сервер
//      остаётся доступным в S5 (метка EEPROM_ADDR_PORTFLAG).
// ИЗМЕНЕНИЯ V4.5.0:
//   1. Название интерфейса — PMR ESP32.
//   2. Кнопка 2M включает режим перебора групп: кнопки − / + меняют группу
//      от 144000 до 146000 с шагом 25 (81 значение), при каждом шаге приёмник
//      заново регистрируется на сервере с новым индексом.
//   3. Кнопка питания и пункт в меню теперь не перезагружают устройство, а
//      отключают связь с сервером и подключаются заново (/reconnect).
//   4. Кнопка SCAN запускает автосканирование: в обычном режиме — ячейки
//      M1..M5, в режиме 2M — группы 144000..146000. При появлении звука
//      перебор останавливается, после минуты тишины продолжается.
//   5. В карточке вместо числа пакетов показывается число клиентов в канале
//      (сервер его не передаёт — отображается прочерк).
//   6. Индикатор RX подсвечивается только во время приёма.
//   7. Круглый переключатель канала заменён регулятором громкости 0..100%.
//   8. Кнопка PTT удалена — устройство только принимает.
//   9. Светлая/тёмная тема, меню настроек и обработка звука — из V4.4.0.
// ИЗМЕНЕНИЯ V4.4.0:
//   1. Веб-интерфейс переделан по образцу мобильного макета: тёмное оформление
//      по умолчанию, крупная карточка статуса (состояние, пакеты, CH, группа,
//      свой ID, индикатор MIC), круглая ручка «КАНАЛ» с указателем,
//      кнопки M1..M5 и кнопка SCAN.
//   2. Все настройки убраны с главного экрана в выдвижное меню по кнопке
//      «три чёрточки» в правом верхнем углу: тема, громкость, эквалайзер,
//      запись ячейки M, серверный слот S, Wi-Fi сети, диагностика, OTA,
//      сброс и перезагрузка.
//   3. Добавлена кнопка питания — перезагрузка устройства с подтверждением.
//   4. Светлая тема сохранена и переключается из меню (по умолчанию тёмная,
//      как на образце).
//   5. Кнопка PTT намеренно показана неактивной: передача в этой прошивке
//      отсутствует, устройство работает только на приём.
//   6. SCAN запускает поиск Wi-Fi и подключение к лучшей из сохранённых сетей
//      (сканирование радиоканалов PMR в прошивке не реализовано).
// ИЗМЕНЕНИЯ V4.3.0:
//   1. Убран «металлический» призвук: после декодирования G.711 включён
//      ФНЧ 3400 Гц (2-й порядок, Баттерворт). Измерено на записи эфира:
//      шум в полосе 3.4–6.5 кГц падает на 12–14 дБ, потери в речевой
//      полосе 300–3400 Гц — 0.07 дБ. Причина «металла» — шум квантования
//      G.711 (8 бит) выше речевой полосы.
//   2. Убрано подмешивание копии предыдущего кадра при переполнении
//      буфера (давало периодический дребезжащий призвук) — кадр
//      отбрасывается, как и положено.
//   3. Сглаживание джиттера сбрасывает не более одного кадра за такт
//      (пачки пропусков давали щелчки).
//   4. Веб-интерфейс: светлая тема по умолчанию + кнопка переключения
//      светлая/тёмная (сохраняется в браузере).
//   5. Эквалайзер — настоящие биквад-фильтры, по умолчанию NORMAL
//      (перенесено из V4.2.0).
// ============================================================================

#include <WiFi.h>
#include <WiFiUdp.h>
#include <driver/i2s.h>
#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>
#include <EEPROM.h>
#include <math.h>
#include <stdlib.h>
#include <pgmspace.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <esp_adc/adc_continuous.h>

// ============================================================================
// ВЕРСИЯ
// ============================================================================

#define VERSION "4.7.3"
#define VERSION_DATE "2026-12-28"

// ============================================================================
// НАСТРОЙКИ Wi-Fi - 3 СЕТИ
// ============================================================================

#define MAX_WIFI_NETWORKS 3

struct WiFiNetwork {
    char ssid[32];
    char password[64];
    bool enabled;
    int priority;
    int lastRssi;
};

WiFiNetwork wifiNetworks[MAX_WIFI_NETWORKS] = {
    {"MyWiFi", "your-password", true, 10, 0},
    {"MyWiFi2", "your-password", true, 5, 0},
    {"MyWiFi3", "your-password", true, 5, 0}
};

// ============================================================================
// ПАРАМЕТРЫ СЕРВЕРА (значения по умолчанию)
// ============================================================================

#define DEFAULT_SERVER_IP "192.0.2.10"
#define DEFAULT_PORT_PRM 26010
#define DEFAULT_PORT_PRD 15000
#define LEGACY_SERVER_IP "192.0.2.20"
#define LEGACY_PORT_PRD 16000

// ============================================================================
// ЯЧЕЙКИ ПАМЯТИ M1..M5
// ============================================================================

#define MAX_CELLS 5

struct MemoryCell {
    int    index;          // ID (напр. 145500)
    int    channel;        // CH 1..8
    char   ip[32];         // IP сервера
    unsigned short port_prm; // приём
    unsigned short port_prd; // передача
    bool   enabled;
};

MemoryCell cells[MAX_CELLS];
int activeCell = 0;        // выбранная ячейка 0..4

// ============================================================================
// ЯЧЕЙКИ СЕРВЕРОВ S1..S5
// ============================================================================

#define MAX_SERVERS 5

struct ServerCell {
    char   ip[32];           // IP сервера
    unsigned short port_prm; // приём
    unsigned short port_prd; // передача
    bool   enabled;
};

ServerCell servers[MAX_SERVERS];
int activeServer = 0;        // выбранный сервер 0..4

// ============================================================================
// ПАРАМЕТРЫ PMR
// ============================================================================

int currentChannel = 5;
int currentMailIndex = 0;
int currentVolume = 50;
int currentEqMode = 0;     // V4.2.0: по умолчанию NORMAL (чистый тракт)

unsigned short kanal_PRD;
unsigned short kanal_Secret;
unsigned short Priznak_pmr = 26010;

// Активные значения (берутся из активной ячейки)
int    activeIndex = 0;
int    activeChannel = 5;
char   activeIP[32] = DEFAULT_SERVER_IP;
unsigned short activePortPRM = DEFAULT_PORT_PRM;
unsigned short activePortPRD = DEFAULT_PORT_PRD;

// Глобальная переменная сервера (используется в sendKeepalive и диагностике).
char ip_server[32] = DEFAULT_SERVER_IP;

// ============================================================================
// АУДИОПАРАМЕТРЫ
// ============================================================================

#define SAMPLE_RATE 16000
#define FRAME_SAMPLES 320
#define PACKET_SIZE (4 + FRAME_SAMPLES)
#define VOLUME_DEFAULT 50
#define EQ_BANDS 5
#define MODE_16K_G711 22

// ============================================================================
// БУФЕР ПРИЁМА
// ============================================================================

#define RX_BUFFER_SIZE 48
#define TARGET_BUFFER_LEVEL 14
#define MIN_BUFFER_LEVEL 8
#define MAX_BUFFER_LEVEL 24

#define JITTER_THRESHOLD 40
#define JITTER_LOG_EVERY 20

volatile int adaptiveTargetLevel = TARGET_BUFFER_LEVEL;
volatile int consecutiveOverflows = 0;
volatile unsigned long lastOverflowTime = 0;

volatile int bufferUnderflowCount = 0;
volatile int bufferOverflowCount = 0;
volatile int bufferDropCount = 0;
volatile int bufferJitterCount = 0;
volatile int bufferJitterLogCounter = 0;

volatile int smoothedRxCount = 0;
volatile int jitterHistory[10] = {0};
volatile int jitterHistoryIndex = 0;

// ============================================================================
// НАСТРОЙКИ EEPROM
// V4.2.0: исправлено перекрытие адресов. Громкость (int) занимает 4..7,
// EQ (int) — 8..11, флаг миграции EQ — 12. Раньше EQ был на 5 и затирал
// громкость, из-за чего громкость не восстанавливалась после перезагрузки.
// ============================================================================

#define EEPROM_SIZE 4096
#define EEPROM_MAGIC 0xB6C5
#define EEPROM_ADDR_MAGIC 0
#define EEPROM_ADDR_VOLUME 4
#define EEPROM_ADDR_EQ 8
#define EEPROM_ADDR_EQFLAG 12
#define EEPROM_ADDR_WIFI 16
#define EEPROM_ADDR_CELLS 400
#define EEPROM_ADDR_CELLS_OLD 200
#define EEPROM_ADDR_ACTIVE 900
#define EEPROM_ADDR_SERVERS 912
#define EEPROM_ADDR_ACTIVE_SERVER 1900
#define EEPROM_ADDR_MICGAIN 1904
#define EEPROM_ADDR_UMZGAIN 1908
#define EEPROM_ADDR_2MFLAG 1990
#define EEPROM_ADDR_PORTFLAG 1991
#define EEPROM_ADDR_CELLMOVE 1992
#define EEPROM_ADDR_CELLS_BAK 2000
#define EEPROM_ADDR_AUTH 2400
#define EEPROM_ADDR_REG 2560
#define EEPROM_2M_MARK 0xA5

struct AuthCreds {
    char login[33];
    char password[65];
    char host[64];
};
AuthCreds authCreds;

// V4.7.2: заявка на самостоятельную регистрацию на сервере PMR Radio+.
struct RegRequest {
    char name[64];
    char email[97];
    char city[49];
    char callsign[21];
    char code[17];
};
RegRequest regReq;

#define EQ_MIGRATION_MARK 0xA5
#define PORT_MIGRATION_MARK 0xA5
#define CELLMOVE_MARK 0xA5

// ============================================================================
// ПИНЫ
// ============================================================================

#define I2S_BCK_PIN 26
#define I2S_WS_PIN 25
#define I2S_DOUT_PIN 33

// Синий светодиод индикации Wi-Fi (встроенный на GPIO2, активный LOW).
#define LED_WIFI_PIN 2

// Физическая кнопка PTT: GPIO27 → кнопка → GND, внутренняя подтяжка INPUT_PULLUP.
#define PTT_BUTTON_PIN 27
#define PTT_BUTTON_DEBOUNCE_MS 35

// V4.7.3: двухцветный светодиод индикации (3 вывода, общий катод на GND).
// Аноды через резисторы 220–330 Ом; активный уровень HIGH.
#define LED_RX_PIN 4    // зелёный анод — приём (RX)
#define LED_TX_PIN 32   // красный анод — передача (TX)

// ============================================================================
// ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ
// ============================================================================

int totalPacketsReceived = 0;
int totalPacketsLost = 0;
float lostPercent = 0;
int lastRssi = 0;
float currentSNR = 0;
float currentRMS = 0;
float peakLevel = 0;
float noiseFloor = 0;

// V4.5.3: число клиентов в канале из команды сервера 110.
volatile int clientsInChannel = -1;
volatile unsigned long lastClientsUpdate = 0;

// V4.7.2: список участников канала (ответ сервера cmd=234, запись 13 байт).
#define MAX_WHO_ENTRIES 64
struct WhoEntry {
    uint16_t number;
    uint16_t cod;
    uint16_t id;
    uint16_t port;
    uint8_t ip0, ip1, ip2, ip3;
    bool ban;
};
WhoEntry whoEntries[MAX_WHO_ENTRIES];
volatile int whoCount = 0;
volatile unsigned long lastWhoUpdate = 0;
volatile bool whoRequestPending = false;
unsigned long lastWhoRequest = 0;
int whoReqCount = 0;
int whoRespCount = 0;

// V4.5.8: тест-сигнал 1000 Гц в канал (V4.5.9 — 5 секунд), кнопка на главном экране.
volatile bool toneTestActive = false;
unsigned long toneTestStart = 0;
unsigned long toneLastSent = 0;

// V4.6.0: передача с микрофона и цифровые коэффициенты усиления.
// 0 — без усиления (×1), иное значение — множитель (2.0 = ×2).
volatile bool pttActive = false;
volatile bool uiPttActive = false;
volatile bool physPttActive = false;
bool pttBtnRawLast = false;
bool pttBtnStable = false;
unsigned long pttBtnRawAt = 0;
unsigned long micLastSent = 0;
float micGain = 0.0f;
float umzGain = 0.0f;

adc_continuous_handle_t adcHandle = NULL;
bool adcReady = false;
static float micPrevX = 0.0f;
static float micPrevY = 0.0f;

WiFiUDP udp;
WebServer server(80);
TaskHandle_t taskReceiveHandle = NULL;
TaskHandle_t taskPlaybackHandle = NULL;
TaskHandle_t taskStatsHandle = NULL;
TaskHandle_t taskDiagHandle = NULL;

int16_t* rxAudioBuffers[RX_BUFFER_SIZE];
volatile int rxWriteIdx = 0;
volatile int rxReadIdx = 0;
volatile int rxCount = 0;
volatile int lostPackets = 0;

bool apMode = false;
bool registered = false;
unsigned long lastKeepalive = 0;
unsigned long lastRegistrationAttempt = 0;
int registrationAttempts = 0;
unsigned long lastStatsUpdate = 0;
unsigned long lastKeepaliveResponse = 0;

// Индикация Wi-Fi синим LED (GPIO2, активный LOW).
unsigned long lastLedToggle = 0;
bool ledOn = false;
bool keepalivePending = false;

unsigned long lastPacketTime = 0;

// V4.7.3: состояние двухцветного светодиода индикации RX/TX.
volatile bool colorLedRx = false;
volatile bool colorLedTx = false;

bool otaInProgress = false;

// ============================================================================
// V4.5.0: РЕЖИМ 2M И АВТОСКАНИРОВАНИЕ
// Режим 2M — перебор групп 144000..146000 с шагом 25 (2 МГц, 25 кГц).
// Сканирование ячеек — последовательный перебор M1..M5 с паузой на приём.
// ============================================================================

#define SCAN_GROUP_MIN   144000
#define SCAN_GROUP_MAX   146000
#define SCAN_GROUP_STEP  25
#define GROUP_ALT     145000   // V4.6.9: разрешённая группа 0145000 (example.com)
#define GROUP2M_DEFAULT  145000

#define SCAN_SETTLE_MS   1300UL    // ожидание регистрации и первого пакета
#define SCAN_RESUME_MS   60000UL   // тишина, после которой сканирование продолжится
#define RX_ACTIVE_MS     1500UL    // «идёт приём», если пакет был не позже этого срока

bool mode2m = false;          // включён режим 2M (перебор групп)
int  group2m = GROUP2M_DEFAULT; // текущая группа в режиме 2M
bool serverLinkOn = true;     // V4.5.2: связь с сервером включена (кнопка питания)

// V4.5.2: резерв ячеек M1..M5 на время режима 2M.
MemoryCell cellsBackup[MAX_CELLS];
bool cellsBackupValid = false;

bool scanActive = false;      // сканирование запущено
int  scanKind = 0;            // 0 = ячейки M1..M5, 1 = группы 2M
bool scanFound = false;       // сигнал найден, слушаем
int  scanPos = 0;             // позиция перебора
unsigned long scanStepAt = 0; // начало текущего шага
unsigned long scanSilenceAt = 0; // время последнего пакета на найденной частоте
int  scanLastPackets = 0;     // счётчик пакетов на предыдущей проверке

// Прототипы (функции определены ниже по файлу).
void sendKeepalive();
void applyGroup(int idx);
void restartServerLink();
void write2MCells();
void restoreCellsFromBackup();
void saveSettings();
void loadSettings();
void refreshPttActive();
void updatePhysicalPTT();
void applyActiveCell();
void applyActiveServer();
void updateChannelParams();
void processReceivedPacket(uint8_t* data, int len);
void smoothBuffer();
void checkConnection();
void scanTick();
void connectToWiFi();
void setupOTA();
void setupWebServer();
void handleRoot();
void initDefaultCells();
void initDefaultServers();
bool isValidIP(const char* s);
bool isValidHost(const char* s);
void resolveServerHost();
const char* serverAddress();
void sendWhoRequest();
String jsonEsc(const char* s);
bool isBackupValid();
void syncActiveServerByIP();

// V4.6.1: локальный порт UDP (для переоткрытия при смене порта приёма)
// и уровень сигнала для индикатора MIC.
unsigned short udpLocalPort = 0;
int signalLevel = 0;

// V4.6.3: разрезолвленный IPv4 адрес сервера (если задано доменное имя).
char resolvedServerIP[32] = "";

// V4.6.1: группы режима 2M по ячейкам M1..M5.
static const int GROUP2M_TABLE[MAX_CELLS] = {144000, 144500, 145000, 145500, 146000};

// ============================================================================
// ЭКВАЛАЙЗЕР (V4.2.0) — 5 полос, биквад-фильтры (RBJ Audio EQ Cookbook)
// ============================================================================

const char* eqModes[] = {"NORMAL", "BASS", "TREBLE", "VOCAL", "LOUD"};

// Центральные частоты полос (Гц) для частоты дискретизации 16 кГц.
static const float EQ_FREQ[EQ_BANDS] = {100.0f, 300.0f, 1000.0f, 3000.0f, 6000.0f};
static const float EQ_Q[EQ_BANDS]    = {0.90f, 1.00f, 1.00f, 1.00f, 0.90f};

// Пресеты в децибелах (0 дБ = полоса не изменяется).
// NORMAL — все нули: полосы выключены, тракт чистый.
const float eqPresetDb[5][EQ_BANDS] = {
    { 0.0f,  0.0f, 0.0f,  0.0f,  0.0f},   // NORMAL
    { 8.0f,  5.0f, 0.0f, -2.0f, -3.0f},   // BASS
    {-3.0f, -2.0f, 0.0f,  5.0f,  7.0f},   // TREBLE
    {-2.0f,  2.0f, 5.0f,  3.0f, -2.0f},   // VOCAL
    { 6.0f,  4.0f, 2.0f,  3.0f,  4.0f}    // LOUD
};

// Одна секция биквада (Direct Form II Transposed).
struct Biquad {
    float b0, b1, b2, a1, a2;
    float z1, z2;
};

Biquad eqBiquads[EQ_BANDS];

// Пересчёт коэффициентов под текущий режим. Вызывается только при смене
// режима (редко), поэтому cosf/sinf/powf не влияют на производительность.
void computeEqCoefficients() {
    const float fs = (float)SAMPLE_RATE;

    for (int i = 0; i < EQ_BANDS; i++) {
        float gainDb = eqPresetDb[currentEqMode][i];
        float A      = powf(10.0f, gainDb / 40.0f);
        float w0     = 6.28318530718f * EQ_FREQ[i] / fs;
        float cw     = cosf(w0);
        float sw     = sinf(w0);
        float alpha  = sw / (2.0f * EQ_Q[i]);

        float b0 = 1.0f + alpha * A;
        float b1 = -2.0f * cw;
        float b2 = 1.0f - alpha * A;
        float a0 = 1.0f + alpha / A;
        float a1 = -2.0f * cw;
        float a2 = 1.0f - alpha / A;

        eqBiquads[i].b0 = b0 / a0;
        eqBiquads[i].b1 = b1 / a0;
        eqBiquads[i].b2 = b2 / a0;
        eqBiquads[i].a1 = a1 / a0;
        eqBiquads[i].a2 = a2 / a0;
        // Состояние (z1, z2) намеренно не сбрасываем — иначе будет щелчок.
    }

    Serial.printf("🎚️ EQ set: %s\n", eqModes[currentEqMode]);
}

// ============================================================================
// ФИЛЬТР НИЖНИХ ЧАСТОТ (V4.3.0)
// G.711 — 8-битное кодирование, шум квантования распределён до 8 кГц.
// Речевой канал PMR занимает 300..3000 Гц, поэтому всё выше 3.4 кГц —
// это шум, который и слышен как «металлическая» зернистость.
// ФНЧ 2-го порядка (Баттерворт, Q=0.707) на 3400 Гц убирает его,
// почти не затрагивая речь (потеря 0.07 дБ).
// ============================================================================

Biquad lpfAudio;
Biquad hpfAudio;   // V4.5.3: ФВЧ 200 Гц — убирает гул и низкочастотный рокот.

void initAudioFilter() {
    const float fs = (float)SAMPLE_RATE;
    const float f0 = 3400.0f;
    const float Q  = 0.70710678f;

    float w0 = 6.28318530718f * f0 / fs;
    float cw = cosf(w0);
    float sw = sinf(w0);
    float al = sw / (2.0f * Q);

    float b0 = (1.0f - cw) * 0.5f;
    float b1 = 1.0f - cw;
    float b2 = (1.0f - cw) * 0.5f;
    float a0 = 1.0f + al;
    float a1 = -2.0f * cw;
    float a2 = 1.0f - al;

    lpfAudio.b0 = b0 / a0;
    lpfAudio.b1 = b1 / a0;
    lpfAudio.b2 = b2 / a0;
    lpfAudio.a1 = a1 / a0;
    lpfAudio.a2 = a2 / a0;
    lpfAudio.z1 = 0.0f;
    lpfAudio.z2 = 0.0f;

    // ФВЧ 2-го порядка (Баттерворт) на 200 Гц.
    const float fh = 200.0f;
    float wh = 6.28318530718f * fh / fs;
    float chw = cosf(wh);
    float shw = sinf(wh);
    float alh = shw / (2.0f * Q);

    float hb0 = (1.0f + chw) * 0.5f;
    float hb1 = -(1.0f + chw);
    float hb2 = (1.0f + chw) * 0.5f;
    float ha0 = 1.0f + alh;
    float ha1 = -2.0f * chw;
    float ha2 = 1.0f - alh;

    hpfAudio.b0 = hb0 / ha0;
    hpfAudio.b1 = hb1 / ha0;
    hpfAudio.b2 = hb2 / ha0;
    hpfAudio.a1 = ha1 / ha0;
    hpfAudio.a2 = ha2 / ha0;
    hpfAudio.z1 = 0.0f;
    hpfAudio.z2 = 0.0f;

    Serial.printf("🔇 Anti-alias LPF: %.0f Hz (Q=%.3f), HPF: %.0f Hz\n", f0, Q, fh);
}

// ============================================================================
// СТРУКТУРА ЗАГОЛОВКА
// ============================================================================

#pragma pack(push, 1)
struct ZAGOLOWOK {
    unsigned char command;
    unsigned char kanal;
    unsigned short client;
};
#pragma pack(pop)

// ============================================================================
// G.711 (u-law) ТАБЛИЦА
// ============================================================================

static const short b711[0x100] PROGMEM = {
    -32124, -31100, -30076, -29052, -28028, -27004, -25980, -24956,
    -23932, -22908, -21884, -20860, -19836, -18812, -17788, -16764,
    -15996, -15484, -14972, -14460, -13948, -13436, -12924, -12412,
    -11900, -11388, -10876, -10364, -9852,  -9340,  -8828,  -8316,
    -7932,  -7676,  -7420,  -7164,  -6908,  -6652,  -6396,  -6140,
    -5884,  -5628,  -5372,  -5116,  -4860,  -4604,  -4348,  -4092,
    -3900,  -3772,  -3644,  -3516,  -3388,  -3260,  -3132,  -3004,
    -2876,  -2748,  -2620,  -2492,  -2364,  -2236,  -2108,  -1980,
    -1884,  -1820,  -1756,  -1692,  -1628,  -1564,  -1500,  -1436,
    -1372,  -1308,  -1244,  -1180,  -1116,  -1052,  -988,   -924,
    -876,   -844,   -812,   -780,   -748,   -716,   -684,   -652,
    -620,   -588,   -556,   -524,   -492,   -460,   -428,   -396,
    -372,   -356,   -340,   -324,   -308,   -292,   -276,   -260,
    -244,   -228,   -212,   -196,   -180,   -164,   -148,   -132,
    -120,   -112,   -104,   -96,    -88,    -80,    -72,    -64,
    -56,    -48,    -40,    -32,    -24,    -16,    -8,     0,
    32124,  31100,  30076,  29052,  28028,  27004,  25980,  24956,
    23932,  22908,  21884,  20860,  19836,  18812,  17788,  16764,
    15996,  15484,  14972,  14460,  13948,  13436,  12924,  12412,
    11900,  11388,  10876,  10364,  9852,   9340,   8828,   8316,
    7932,   7676,   7420,   7164,   6908,   6652,   6396,   6140,
    5884,   5628,   5372,   5116,   4860,   4604,   4348,   4092,
    3900,   3772,   3644,   3516,   3388,   3260,   3132,   3004,
    2876,   2748,   2620,   2492,   2364,   2236,   2108,   1980,
    1884,   1820,   1756,   1692,   1628,   1564,   1500,   1436,
    1372,   1308,   1244,   1180,   1116,   1052,   988,    924,
    876,    844,    812,    780,    748,    716,    684,    652,
    620,    588,    556,    524,    492,    460,    428,    396,
    372,    356,    340,    324,    308,    292,    276,    260,
    244,    228,    212,    196,    180,    164,    148,    132,
    120,    112,    104,    96,     88,     80,     72,     64,
    56,     48,     40,     32,     24,     16,     8,      0
};

inline short ulaw2linear(unsigned char ulaw) {
    return (short)pgm_read_word(&b711[ulaw]);
}

// V4.5.8: кодирование PCM16 в G.711 u-law (для тест-сигнала 1000 Гц).
inline uint8_t linear2ulaw(int16_t sample) {
    const int BIAS = 0x84;
    const int CLIP = 32635;
    int sign = (sample >> 8) & 0x80;
    if (sign != 0) sample = -sample;
    if (sample > CLIP) sample = CLIP;
    sample += BIAS;
    int exponent = 7;
    for (int mask = 0x4000; (sample & mask) == 0 && exponent > 0; mask >>= 1) {
        exponent--;
    }
    int mantissa = (sample >> (exponent + 3)) & 0x0F;
    return (uint8_t)(~(sign | (exponent << 4) | mantissa));
}

// ============================================================================
// ИЗМЕРЕНИЯ
// ============================================================================

float calculateRMS(int16_t* samples, int count) {
    double sum = 0;
    for (int i = 0; i < count; i++) {
        sum += (double)samples[i] * (double)samples[i];
    }
    return sqrt(sum / count);
}

float calculateSNR(int16_t* samples, int count) {
    float signalPower = 0;
    float noisePower = 0;
    int signalCount = 0;
    int noiseCount = 0;

    float avg = 0;
    for (int i = 0; i < count; i++) {
        avg += abs(samples[i]);
    }
    avg /= count;

    float threshold = avg * 0.3f + 50;

    for (int i = 0; i < count; i++) {
        if (abs(samples[i]) > threshold) {
            signalPower += (float)samples[i] * samples[i];
            signalCount++;
        } else {
            noisePower += (float)samples[i] * samples[i];
            noiseCount++;
        }
    }

    if (noiseCount > 5 && signalCount > 5) {
        signalPower /= signalCount;
        noisePower /= noiseCount;
        if (noisePower > 0) {
            return 10 * log10(signalPower / noisePower);
        }
    }
    return 0;
}

// ============================================================================
// ВОСПРОИЗВЕДЕНИЕ (V4.5.3)
// Цепочка: G.711 -> ФВЧ 200 Гц -> ФНЧ 3400 Гц -> шумодав -> EQ ->
// АРУ -> громкость -> мягкий лимитер -> I2S.
// ============================================================================

// V4.5.3: мягкое ограничение без expf. Линейно до LIM, дальше плавно
// приближается к 32767 по y = LIM + R*t/(t+R), наклон на стыке равен 1,
// поэтому перехода не слышно. Дешевле двух expf на каждый сэмпл.
static inline float softClip(float s) {
    const float LIM   = 28000.0f;
    const float RANGE = 32767.0f - LIM;

    if (s > LIM) {
        float t = s - LIM;
        return LIM + RANGE * t / (t + RANGE);
    }
    if (s < -LIM) {
        float t = -s - LIM;
        return -LIM - RANGE * t / (t + RANGE);
    }
    return s;
}

void playAudioI2S(int16_t* samples, int count) {
    static float work[FRAME_SAMPLES];
    int16_t out[FRAME_SAMPLES];

    static float gateEnv  = 0.0f;    // огибающая для шумодава
    static float gateGain = 1.0f;    // текущее усиление шумодава
    static bool  gateOpen = false;   // состояние с гистерезисом
    static float agcGain  = 1.0f;    // текущее усиление АРУ
    static float prevAgc  = 1.0f;

    float gain = currentVolume / 100.0f;
    // V4.6.0: коэффициент усиления УНЧ (0 — без усиления, 2.0 — вдвое).
    if (umzGain > 0.0f) gain *= umzGain;

    // Порог шумодава следует за измеренным уровнем шума: тише эфир —
    // ниже порог, громче помеха — выше, но в разумных пределах.
    float thr = noiseFloor * 2.0f;
    if (thr < 400.0f)  thr = 400.0f;
    if (thr > 6000.0f) thr = 6000.0f;

    // 1) Полосовой фильтр 200..3400 Гц и шумодав.
    for (int i = 0; i < count; i++) {
        float x = (float)samples[i];

        float h = hpfAudio.b0 * x + hpfAudio.z1;
        hpfAudio.z1 = hpfAudio.b1 * x - hpfAudio.a1 * h + hpfAudio.z2;
        hpfAudio.z2 = hpfAudio.b2 * x - hpfAudio.a2 * h;
        x = h;

        float y = lpfAudio.b0 * x + lpfAudio.z1;
        lpfAudio.z1 = lpfAudio.b1 * x - lpfAudio.a1 * y + lpfAudio.z2;
        lpfAudio.z2 = lpfAudio.b2 * x - lpfAudio.a2 * y;

        // Огибающая: быстрая атака, медленный спад.
        float a = fabsf(y);
        gateEnv += (a - gateEnv) * (a > gateEnv ? 0.35f : 0.0015f);

        // Гистерезис: открываемся на пороге, закрываемся ниже 60% порога.
        if (gateEnv > thr) gateOpen = true;
        else if (gateEnv < thr * 0.6f) gateOpen = false;

        float target = gateOpen ? 1.0f : 0.12f;   // закрыт — минус 18 дБ
        gateGain += (target - gateGain) * (target > gateGain ? 0.30f : 0.0008f);

        work[i] = y * gateGain;
    }

    // 2) Эквалайзер — только если режим не NORMAL.
    if (currentEqMode != 0) {
        for (int i = 0; i < count; i++) {
            float x = work[i];
            for (int b = 0; b < EQ_BANDS; b++) {
                Biquad* f = &eqBiquads[b];
                float y = f->b0 * x + f->z1;
                f->z1 = f->b1 * x - f->a1 * y + f->z2;
                f->z2 = f->b2 * x - f->a2 * y;
                x = y;
            }
            work[i] = x;
        }
    }

    // 3) АРУ: медленно подтягиваем тихую речь к уровню ~2600 RMS.
    // Только усиление (не более +9 дБ), чтобы не «качать» громкость.
    float energy = 0.0f;
    for (int i = 0; i < count; i++) energy += work[i] * work[i];
    float rms = sqrtf(energy / (float)count);

    float desired = 1.0f;
    if (rms > 40.0f) desired = 2600.0f / rms;
    if (desired < 1.0f) desired = 1.0f;
    if (desired > 2.8f) desired = 2.8f;
    agcGain += (desired - agcGain) * (desired < agcGain ? 0.25f : 0.03f);

    float stepGain = (agcGain - prevAgc) / (float)count;
    float g = prevAgc;

    // 4) Громкость и мягкое ограничение.
    for (int i = 0; i < count; i++) {
        out[i] = (int16_t)softClip(work[i] * g * gain);
        g += stepGain;
    }
    prevAgc = agcGain;

    size_t bytesWritten;
    i2s_write(I2S_NUM_1, out, count * sizeof(int16_t), &bytesWritten, portMAX_DELAY);
}

// ============================================================================
// I2S
// ============================================================================

void setupI2S() {
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_STAND_I2S),
        .intr_alloc_flags = ESP_INTR_FLAG_IRAM,
        // V4.2.0: буфер DMA 4 x 320 сэмплов = 1280 сэмплов (80 мс).
        // Раньше было 4 x 64 = 256 сэмплов (16 мс) — меньше одного кадра,
        // из-за чего возникали недоборы и треск.
        .dma_buf_count = 4,
        .dma_buf_len = 320,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_BCK_PIN,
        .ws_io_num = I2S_WS_PIN,
        .data_out_num = I2S_DOUT_PIN,
        .data_in_num = I2S_PIN_NO_CHANGE
    };

    i2s_driver_install(I2S_NUM_1, &i2s_config, 0, NULL);
    i2s_set_pin(I2S_NUM_1, &pin_config);
    i2s_set_sample_rates(I2S_NUM_1, SAMPLE_RATE);

    Serial.printf("I2S initialized at %d Hz\n", SAMPLE_RATE);
}

// ============================================================================
// МИКРОФОН (ADC1_CH6 / GPIO34)
// ============================================================================
// V4.6.0: модуль микрофона подключается: OUT → GPIO34, VCC → 3V3, GND → GND.
// ADC непрерывно сэмплирует 32 кГц, каждый второй отсчёт усредняется —
// на выходе ровно 16 кГц, 12 бит, затухание 11 дБ (диапазон ~0..3.1 В).

void setupADC() {
    adc_continuous_handle_cfg_t adc_cfg = {};
    adc_cfg.max_store_buf_size = 8192;
    adc_cfg.conv_frame_size = FRAME_SAMPLES * 4;
    if (adc_continuous_new_handle(&adc_cfg, &adcHandle) != ESP_OK) {
        Serial.println("🎤 ADC: не удалось создать handle");
        return;
    }

    adc_digi_pattern_config_t pattern = {};
    pattern.atten = ADC_ATTEN_DB_11;
    pattern.channel = ADC_CHANNEL_6;
    pattern.unit = ADC_UNIT_1;
    pattern.bit_width = ADC_BITWIDTH_12;

    adc_continuous_config_t cfg = {};
    cfg.sample_freq_hz = SAMPLE_RATE * 2;
    cfg.conv_mode = ADC_CONV_SINGLE_UNIT_1;
    cfg.format = ADC_DIGI_OUTPUT_FORMAT_TYPE1;
    cfg.pattern_num = 1;
    cfg.adc_pattern = &pattern;

    if (adc_continuous_config(adcHandle, &cfg) != ESP_OK) {
        Serial.println("🎤 ADC: не удалось настроить");
        return;
    }
    adc_continuous_start(adcHandle);
    adcReady = true;
    Serial.println("🎤 ADC: GPIO34 (ADC1_CH6), 16 kHz, 12 bit, atten 11 dB");
}

// Читает один кадр 320 сэмплов, убирает постоянную составляющую (DC-фильтр)
// и применяет цифровое усиление микрофона.
// V4.6.0: неблокирующий сбор отсчётов ADC в кольцевой буфер.
#define MIC_RING_SIZE 1024
static int16_t micRing[MIC_RING_SIZE];
static volatile int micRingCount = 0;

void pumpMic() {
    if (!adcReady) return;
    static uint8_t raw[256];
    static int16_t micPairFirst = 0;
    static bool micPairHave = false;
    // V4.6.2: читаем до 16 блоков за вызов (1024 отсчёта 32 кГц = 32 мс)
    // и прореживаем 32 кГц -> 16 кГц усреднением пар отсчётов.
    for (int k = 0; k < 16; k++) {
        uint32_t n = 0;
        if (adc_continuous_read(adcHandle, raw, sizeof(raw), &n, 0) != ESP_OK) break;
        if (n == 0) break;
        for (uint32_t i = 0; i + 3 < n; i += 4) {
            adc_digi_output_data_t* d = (adc_digi_output_data_t*)&raw[i];
            if (d->type1.channel != ADC_CHANNEL_6) continue;
            int32_t v = ((int32_t)d->type1.data - 2048) * 16;
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            if (!micPairHave) {
                micPairFirst = (int16_t)v;
                micPairHave = true;
            } else {
                int32_t avg = ((int32_t)micPairFirst + v) / 2;
                micPairHave = false;
                if (micRingCount < MIC_RING_SIZE) micRing[micRingCount++] = (int16_t)avg;
            }
        }
    }
}
// Один кадр с микрофона в канал: G.711, ровно 320 сэмплов (20 мс).
void sendMicFrame() {
    if (activePortPRD == 0) return;
    static uint8_t packet[4 + FRAME_SAMPLES];
    int n = micRingCount;
    float g = (micGain > 0.0f) ? micGain : 1.0f;

    // V4.6.3: заголовок как в Android-приложении PMR: [22, 0, Priznak_pmr].
    packet[0] = MODE_16K_G711;
    packet[1] = 0;
    packet[2] = (uint8_t)(Priznak_pmr & 0xFF);
    packet[3] = (uint8_t)((Priznak_pmr >> 8) & 0xFF);

    for (int i = 0; i < FRAME_SAMPLES; i++) {
        float x = 0.0f;
        if (n > 0) {
            float pos = (n > 1) ? ((float)i * (float)(n - 1) / (float)(FRAME_SAMPLES - 1)) : 0.0f;
            int i0 = (int)pos;
            int i1 = (i0 + 1 < n) ? (i0 + 1) : i0;
            float frac = pos - (float)i0;
            x = (float)micRing[i0] + ((float)micRing[i1] - (float)micRing[i0]) * frac;
        }
        float y = x - micPrevX + 0.995f * micPrevY;
        micPrevX = x;
        micPrevY = y;
        y *= g;
        if (y > 32767.0f) y = 32767.0f;
        if (y < -32768.0f) y = -32768.0f;
        packet[4 + i] = linear2ulaw((int16_t)y);
    }
    micRingCount = 0;

    udp.beginPacket(serverAddress(), activePortPRD + kanal_PRD);
    udp.write(packet, sizeof(packet));
    udp.endPacket();
}

// V4.5.8: отправка одного кадра тест-сигнала 1000 Гц (G.711, 16 кГц).
void sendToneFrame() {
    if (activePortPRD == 0) return;
    static uint8_t packet[4 + FRAME_SAMPLES];
    static bool tonePacketBuilt = false;
    if (!tonePacketBuilt) {
        packet[0] = MODE_16K_G711;
        packet[1] = 0;
        packet[2] = (uint8_t)(Priznak_pmr & 0xFF);
        packet[3] = (uint8_t)((Priznak_pmr >> 8) & 0xFF);
        for (int i = 0; i < FRAME_SAMPLES; i++) {
            float t = (float)i / (float)SAMPLE_RATE;
            int16_t s = (int16_t)(8000.0f * sinf(2.0f * 3.14159265f * 1000.0f * t));
            packet[4 + i] = linear2ulaw(s);
        }
        tonePacketBuilt = true;
    }
    udp.beginPacket(serverAddress(), activePortPRD + kanal_PRD);
    udp.write(packet, sizeof(packet));
    udp.endPacket();
}

void taskReceive(void* param) {
    uint8_t buffer[1500];
    bool firstPacket = true;

    while (true) {
        if (WiFi.status() == WL_CONNECTED && !otaInProgress) {
            if (whoRequestPending) {
                whoRequestPending = false;
                if (serverLinkOn) sendWhoRequest();
            }
            // V4.6.0: PTT — передача с микрофона; приём в это время не ведём.
            if (pttActive) {
                if (serverLinkOn && registered && !toneTestActive) {
                    pumpMic();
                    unsigned long nowMic = millis();
                    if (nowMic - micLastSent >= 20) {
                        micLastSent = nowMic;
                        sendMicFrame();
                    }
                }
                udp.flush();
            } else {
                // V4.5.9: тест-сигнал 1000 Гц — 5 секунд, кадр каждые 20 мс.
                if (toneTestActive) {
                    unsigned long nowMs = millis();
                    if (nowMs - toneLastSent >= 20) {
                        toneLastSent = nowMs;
                        if (!serverLinkOn) {
                            toneTestActive = false;
                        } else {
                            sendToneFrame();
                            if (nowMs - toneTestStart >= 5000) {
                                toneTestActive = false;
                                Serial.println("🔊 Tone test finished: 1000 Hz, 5 s");
                            }
                        }
                    }
                }
                if (serverLinkOn && rxCount < MAX_BUFFER_LEVEL - 2) {
                    int len = udp.parsePacket();
                    if (len > 0 && len <= (int)sizeof(buffer)) {
                        int readLen = udp.read(buffer, len);
                        if (readLen > 0) {
                            processReceivedPacket(buffer, readLen);

                            if (firstPacket && rxCount > 0) {
                                firstPacket = false;
                                Serial.println("🎵 First packet - starting playback!");
                            }
                        }
                    } else if (len > 0) {
                        udp.flush();
                    }
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

// ============================================================================
// ЗАДАЧА ВОСПРОИЗВЕДЕНИЯ
// ============================================================================

void taskPlayback(void* param) {
    const TickType_t xFrequency = pdMS_TO_TICKS(20);
    TickType_t xLastWakeTime = xTaskGetTickCount();
    unsigned long lastBufferLog = 0;

    static int localConsecutiveOverflows = 0;
    static int localAdaptiveTarget = TARGET_BUFFER_LEVEL;

    // V4.5.3: последний кадр для маскировки одиночных пропусков.
    static int16_t plcFrame[FRAME_SAMPLES];
    int plcFramesLeft = 0;

    // V4.5.3: предбуферизация. Пока не набралось 6 кадров (120 мс),
    // выводим тишину — иначе каждый первый кадр играет сразу и любой
    // джиттер даёт провал. После опустошения буфера снова набираем.
    static bool prebuffering = true;
    const int PREBUFFER_FRAMES = 8;

    while (true) {
        vTaskDelayUntil(&xLastWakeTime, xFrequency);

        smoothBuffer();

        if (rxCount > MAX_BUFFER_LEVEL) {
            localConsecutiveOverflows++;
            lastOverflowTime = millis();

            if (localConsecutiveOverflows > 2 && localAdaptiveTarget < MAX_BUFFER_LEVEL) {
                localAdaptiveTarget += 1;
                localConsecutiveOverflows = 0;
                adaptiveTargetLevel = localAdaptiveTarget;
                Serial.printf("📈 Adaptive target: %d → %d\n", localAdaptiveTarget - 1, localAdaptiveTarget);
            }
        } else {
            localConsecutiveOverflows = max(0, localConsecutiveOverflows - 1);
        }

        if (rxCount < localAdaptiveTarget - 3 && rxCount > 3) {
            if (localAdaptiveTarget > TARGET_BUFFER_LEVEL) {
                localAdaptiveTarget -= 1;
                adaptiveTargetLevel = localAdaptiveTarget;
                Serial.printf("📉 Adaptive target: %d → %d\n", localAdaptiveTarget + 1, localAdaptiveTarget);
            }
        }

        if (rxCount > MAX_BUFFER_LEVEL) {
            int dropCount = rxCount - (localAdaptiveTarget + 2);
            if (dropCount > 0) {
                for (int i = 0; i < dropCount; i++) {
                    rxReadIdx = (rxReadIdx + 1) % RX_BUFFER_SIZE;
                    rxCount--;
                    bufferOverflowCount++;
                    bufferDropCount++;
                }
                if (dropCount > 3) {
                    Serial.printf("⚠️ Buffer overflow: dropped %d frames (target: %d)\n",
                                 dropCount, localAdaptiveTarget);
                }
            }
        }

        if (prebuffering && rxCount >= PREBUFFER_FRAMES) prebuffering = false;
        if (rxCount == 0) prebuffering = true;

        if (!otaInProgress && !prebuffering && rxCount > 0) {
            int16_t* buffer = rxAudioBuffers[rxReadIdx];
            if (buffer != NULL) {
                playAudioI2S(buffer, FRAME_SAMPLES);
                // V4.5.3: запоминаем кадр для маскировки одиночных пропусков.
                memcpy(plcFrame, buffer, FRAME_SAMPLES * sizeof(int16_t));
                plcFramesLeft = 2;
            }
            rxReadIdx = (rxReadIdx + 1) % RX_BUFFER_SIZE;
            rxCount--;
        } else if (!otaInProgress) {
            if (plcFramesLeft > 0) {
                // Дотягиваем последний кадр с затуханием — без щелчка на стыке.
                float fade = (plcFramesLeft == 2) ? 0.5f : 0.22f;
                for (int i = 0; i < FRAME_SAMPLES; i++) {
                    plcFrame[i] = (int16_t)(plcFrame[i] * fade);
                }
                playAudioI2S(plcFrame, FRAME_SAMPLES);
                plcFramesLeft--;
            } else {
                static int16_t silence[FRAME_SAMPLES] = {0};
                playAudioI2S(silence, FRAME_SAMPLES);
            }
        }

        if (millis() - lastBufferLog > 5000) {
            lastBufferLog = millis();
            int latency = rxCount * 20;
            Serial.printf("📊 Buffer: %d/%d | Target: %d | Latency: %d ms | Jitter: %d | Drops: %d\n",
                         rxCount, RX_BUFFER_SIZE, localAdaptiveTarget,
                         latency, bufferJitterCount, bufferDropCount);
        }
    }
}

void taskStats(void* param) {
    while (true) {
        lastRssi = WiFi.RSSI();
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void taskDiagnostics(void* param) {
    char logBuffer[256];
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(15000));
        if (!otaInProgress) {
            int latency = rxCount * 20;
            snprintf(logBuffer, sizeof(logBuffer),
                "\n========== DIAGNOSTICS v" VERSION " ==========\n"
                "📊 BUFFER: %d/%d (target: %d)\n"
                "⏱️ LATENCY: %d ms\n"
                "📊 JITTER: %d events\n"
                "💾 Heap: %d bytes\n"
                "📡 WiFi: %s (%d dBm, CH %d)\n"
                "📦 Packets: %d | Lost: %d | Drops: %d\n"
                "🎚️ Noise: %.1f | Vol: %d%%\n"
                "📊 SNR: %.1f dB, RMS: %.1f\n"
                "📈 Peak: %.1f\n"
                "🔢 Cell: M%d (Index %d, CH %d, %s:%d/%d)\n"
                "📡 Registered: %s\n"
                "🌐 Server: %s\n"
                "============================================\n",
                rxCount, RX_BUFFER_SIZE, adaptiveTargetLevel,
                latency,
                bufferJitterCount,
                ESP.getFreeHeap(),
                WiFi.SSID().c_str(), WiFi.RSSI(), WiFi.channel(),
                totalPacketsReceived, totalPacketsLost, bufferDropCount,
                noiseFloor, currentVolume,
                currentSNR, currentRMS,
                peakLevel,
                activeCell + 1, activeIndex, activeChannel, activeIP, activePortPRD, activePortPRM,
                registered ? "YES" : "NO",
                ip_server,
                otaInProgress ? "IN PROGRESS" : "READY"
            );
            Serial.print(logBuffer);
        }
    }
}

// ============================================================================
// SETUP
// ============================================================================

// V4.7.3: индикация состояния двухцветным светодиодом.
// Передача (PTT или тест 1k) — красный, приём — зелёный, ожидание — оба погашены.
void updateColorLed() {
    bool txNow = pttActive || toneTestActive;
    bool rxNow = !txNow && (lastPacketTime > 0) && ((millis() - lastPacketTime) < RX_ACTIVE_MS);
    if (colorLedTx != txNow) {
        colorLedTx = txNow;
        digitalWrite(LED_TX_PIN, txNow ? HIGH : LOW);
    }
    if (colorLedRx != rxNow) {
        colorLedRx = rxNow;
        digitalWrite(LED_RX_PIN, rxNow ? HIGH : LOW);
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n\n=== PMR RECEIVER v" VERSION " ===");
    Serial.println("=========================================");
    Serial.printf("📊 Sample rate: %d Hz\n", SAMPLE_RATE);
    Serial.printf("💾 Free heap: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("📦 Buffer size: %d frames (target: %d)\n", RX_BUFFER_SIZE, TARGET_BUFFER_LEVEL);
    Serial.printf("🌐 Networks: %d\n", MAX_WIFI_NETWORKS);
    Serial.printf("💾 Cells: %d\n", MAX_CELLS);
    Serial.printf("🖥 Servers: %d\n", MAX_SERVERS);
    Serial.println("=========================================");

    // Синий LED индикации Wi-Fi: активный LOW, на старте погашен (HIGH = выкл).
    pinMode(LED_WIFI_PIN, OUTPUT);
    digitalWrite(LED_WIFI_PIN, HIGH);

    // Физическая кнопка PTT: замыкает GPIO27 на GND, внутренняя подтяжка.
    pinMode(PTT_BUTTON_PIN, INPUT_PULLUP);

    // Двухцветный светодиод индикации: оба анода на LOW (погашен).
    pinMode(LED_RX_PIN, OUTPUT);
    digitalWrite(LED_RX_PIN, LOW);
    pinMode(LED_TX_PIN, OUTPUT);
    digitalWrite(LED_TX_PIN, LOW);

    loadSettings();

    applyActiveCell();

    Serial.printf("🔧 Active cell M%d: Index=%d, CH=%d, IP=%s, Ports %d/%d\n",
                  activeCell + 1, activeIndex, activeChannel, activeIP,
                  activePortPRM, activePortPRD);

    setupI2S();
    setupADC();

    initAudioFilter();
    computeEqCoefficients();
    updateChannelParams();
    // V4.5.5: отключаем энергосбережение Wi-Fi — меньше пачек и провалов в UDP-приёме.
    WiFi.setSleep(false);
    connectToWiFi();
    resolveServerHost();

    setupOTA();

    udp.begin(activePortPRM);
    udpLocalPort = activePortPRM;
    Serial.println("UDP started on port " + String(activePortPRM));

    setupWebServer();
    MDNS.begin("pmr-receiver");

    for (int i = 0; i < RX_BUFFER_SIZE; i++) {
        rxAudioBuffers[i] = (int16_t*)malloc(FRAME_SAMPLES * sizeof(int16_t));
        if (rxAudioBuffers[i] == NULL) {
            Serial.println("Memory allocation failed!");
            while (1) delay(10);
        }
        memset(rxAudioBuffers[i], 0, FRAME_SAMPLES * sizeof(int16_t));
    }

    for (int i = 0; i < 10; i++) {
        jitterHistory[i] = 0;
    }
    jitterHistoryIndex = 0;

    xTaskCreatePinnedToCore(taskReceive, "Receive", 16384, NULL, configMAX_PRIORITIES - 2, &taskReceiveHandle, 0);
    xTaskCreatePinnedToCore(taskPlayback, "Playback", 8192, NULL, configMAX_PRIORITIES - 1, &taskPlaybackHandle, 1);
    xTaskCreatePinnedToCore(taskStats, "Stats", 4096, NULL, 0, &taskStatsHandle, 1);
    xTaskCreatePinnedToCore(taskDiagnostics, "Diag", 4096, NULL, 0, &taskDiagHandle, 1);

    delay(2000);
    Serial.println("📤 Sending initial keepalive...");
    sendKeepalive();

    Serial.println("=========================================");
    Serial.printf("💾 Free heap after setup: %d bytes\n", ESP.getFreeHeap());
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("🌐 Web: http://" + WiFi.localIP().toString());
        Serial.println("🌐 Web: http://pmr-receiver.local");
    }
    Serial.printf("📡 UDP listen: %d\n", activePortPRM);
    Serial.printf("📡 Target: %s:%d\n", ip_server, activePortPRD + kanal_PRD);
    Serial.println("📦 OTA: pmr-receiver.local (change-me-ota)");
    Serial.println("=========================================");
}

// ============================================================================
// LOOP
// ============================================================================

void loop() {
    server.handleClient();
    ArduinoOTA.handle();
    checkConnection();
    scanTick();
    updatePhysicalPTT();
    updateColorLed();

    // Индикация Wi-Fi синим LED: подключён — мигает каждые 300 мс; не подключён — погашен.
    unsigned long now = millis();
    if (WiFi.status() == WL_CONNECTED) {
        if (now - lastLedToggle >= 300) {
            lastLedToggle = now;
            ledOn = !ledOn;
            digitalWrite(LED_WIFI_PIN, ledOn ? LOW : HIGH);   // активный LOW
        }
    } else {
        digitalWrite(LED_WIFI_PIN, HIGH);                     // погашен
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}

// ============================================================================
// V4.6.1: ЯЧЕЙКИ ПАМЯТИ, СЕРВЕРЫ S1..S5, EEPROM
// Вторая половина скетча, отсутствовавшая в файле из репозитория.
// ============================================================================

// Проверка IPv4-адреса: ровно 4 числа 0..255, разделённые точками.
bool isValidIP(const char* s) {
    if (s == NULL || *s == '\0') return false;
    int parts = 0;
    const char* p = s;
    while (*p) {
        if (*p < '0' || *p > '9') return false;
        int val = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9') {
            val = val * 10 + (*p - '0');
            digits++;
            if (val > 255) return false;
            p++;
        }
        if (digits == 0 || digits > 3) return false;
        parts++;
        if (*p == '.') {
            p++;
            if (*p == '\0') return false;
        } else if (*p != '\0') {
            return false;
        }
    }
    return parts == 4;
}

// V4.6.3: проверка адреса сервера — IPv4 или доменное имя (например,
// example.com). Длина до 31 символа.
bool isValidHost(const char* s) {
    if (s == NULL || *s == '\0') return false;
    size_t len = strlen(s);
    if (len > 31) return false;
    if (isValidIP(s)) return true;
    bool labelOk = false;
    int labels = 0;
    for (size_t i = 0; i < len; i++) {
        char ch = s[i];
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-') {
            labelOk = true;
        } else if (ch == '.') {
            if (!labelOk) return false;
            labels++;
            labelOk = false;
        } else {
            return false;
        }
    }
    if (!labelOk) return false;
    labels++;
    return labels >= 2;
}

// V4.6.3: резолвинг доменного имени сервера в IPv4 один раз (чтобы не делать
// DNS-запрос на каждый UDP-пакет). Если сервер задан IP — просто копируем.
void resolveServerHost() {
    if (WiFi.status() != WL_CONNECTED) {
        resolvedServerIP[0] = '\0';
        return;
    }
    if (isValidIP(ip_server)) {
        strncpy(resolvedServerIP, ip_server, 31);
        resolvedServerIP[31] = '\0';
        return;
    }
    IPAddress addr;
    if (WiFi.hostByName(ip_server, addr)) {
        String s = addr.toString();
        strncpy(resolvedServerIP, s.c_str(), 31);
        resolvedServerIP[31] = '\0';
        Serial.printf("DNS: %s -> %s\n", ip_server, resolvedServerIP);
    } else {
        resolvedServerIP[0] = '\0';
        Serial.printf("DNS: failed to resolve %s\n", ip_server);
    }
}

// V4.6.3: адрес для отправки UDP (разрезолвленный IPv4 или исходная строка).
const char* serverAddress() {
    if (resolvedServerIP[0] != '\0') return resolvedServerIP;
    return ip_server;
}

// V4.6.7: проверка резерва обычных ячеек M1..M5 (для выхода из 2M).
// Резерв может содержать ЛЮБЫЕ рабочие группы (в т.ч. 0145000 для сервера
// example.com) и канал R = 0, поэтому проверяются только общие
// признаки корректности: канал 0..8, адрес сервера, порты, индекс 0..999999.
bool isBackupValid() {
    for (int i = 0; i < MAX_CELLS; i++) {
        MemoryCell* c = &cellsBackup[i];
        if (c->channel < 0 || c->channel > 8) return false;
        if (!isValidHost(c->ip)) return false;
        if (c->port_prm == 0 || c->port_prm > 65500) return false;
        if (c->port_prd == 0 || c->port_prd > 65500) return false;
        if (c->index < 0 || c->index > 999999) return false;
    }
    return true;
}

// V4.6.1: поддиапазоны режима 2M для ячеек M1..M5.
// M1: 144000..144475, M2: 144500..144975, M3: 145000..145475,
// M4: 145500..145975, M5: 146000.
int group2mBase(int cell) {
    if (cell < 0) cell = 0;
    if (cell >= MAX_CELLS) cell = MAX_CELLS - 1;
    return SCAN_GROUP_MIN + cell * 500;
}

int group2mMax(int cell) {
    if (cell >= MAX_CELLS - 1) return SCAN_GROUP_MAX;
    return group2mBase(cell) + 475;
}

// Приведение группы к шагу 25 кГц внутри общего диапазона 144000..146000.
int normalizeGroup(int g) {
    if (g == GROUP_ALT) return GROUP_ALT;   // V4.6.9: группа 0145000 разрешена
    if (g < SCAN_GROUP_MIN) return SCAN_GROUP_MIN;
    if (g > SCAN_GROUP_MAX) return SCAN_GROUP_MAX;
    int k = (g - SCAN_GROUP_MIN + SCAN_GROUP_STEP / 2) / SCAN_GROUP_STEP;
    return SCAN_GROUP_MIN + k * SCAN_GROUP_STEP;
}

static bool eepromBegun = false;

static void ensureEEPROM() {
    if (!eepromBegun) {
        EEPROM.begin(EEPROM_SIZE);
        eepromBegun = true;
    }
}

void initDefaultCells() {
    for (int i = 0; i < MAX_CELLS; i++) {
        cells[i].index = GROUP2M_DEFAULT;
        cells[i].channel = 5;
        strncpy(cells[i].ip, DEFAULT_SERVER_IP, 31);
        cells[i].ip[31] = '\0';
        cells[i].port_prm = DEFAULT_PORT_PRM;
        cells[i].port_prd = DEFAULT_PORT_PRD;
        cells[i].enabled = true;
    }
}

void initDefaultServers() {
    for (int i = 0; i < MAX_SERVERS; i++) {
        // S2 и S5 — резерв со старым сервером 192.0.2.20:16000.
        bool legacy = (i == 1 || i == 4);
        strncpy(servers[i].ip, legacy ? LEGACY_SERVER_IP : DEFAULT_SERVER_IP, 31);
        servers[i].ip[31] = '\0';
        servers[i].port_prm = DEFAULT_PORT_PRM;
        servers[i].port_prd = legacy ? LEGACY_PORT_PRD : DEFAULT_PORT_PRD;
        servers[i].enabled = true;
    }
}

void saveSettings() {
    ensureEEPROM();
    uint16_t magic = EEPROM_MAGIC;
    EEPROM.put(EEPROM_ADDR_MAGIC, magic);
    EEPROM.put(EEPROM_ADDR_VOLUME, currentVolume);
    EEPROM.put(EEPROM_ADDR_EQ, currentEqMode);

    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        EEPROM.put(EEPROM_ADDR_WIFI + i * (int)sizeof(WiFiNetwork), wifiNetworks[i]);
    }
    for (int i = 0; i < MAX_CELLS; i++) {
        EEPROM.put(EEPROM_ADDR_CELLS + i * (int)sizeof(MemoryCell), cells[i]);
        EEPROM.put(EEPROM_ADDR_CELLS_BAK + i * (int)sizeof(MemoryCell), cellsBackup[i]);
    }
    EEPROM.put(EEPROM_ADDR_ACTIVE, activeCell);

    for (int i = 0; i < MAX_SERVERS; i++) {
        EEPROM.put(EEPROM_ADDR_SERVERS + i * (int)sizeof(ServerCell), servers[i]);
    }
    EEPROM.put(EEPROM_ADDR_ACTIVE_SERVER, activeServer);

    EEPROM.put(EEPROM_ADDR_MICGAIN, micGain);
    EEPROM.put(EEPROM_ADDR_UMZGAIN, umzGain);

    uint8_t flag2m = cellsBackupValid ? EEPROM_2M_MARK : 0;
    EEPROM.put(EEPROM_ADDR_2MFLAG, flag2m);
    uint8_t portFlag = PORT_MIGRATION_MARK;
    EEPROM.put(EEPROM_ADDR_PORTFLAG, portFlag);
    uint8_t cellMove = CELLMOVE_MARK;
    EEPROM.put(EEPROM_ADDR_CELLMOVE, cellMove);

    EEPROM.put(EEPROM_ADDR_AUTH, authCreds);
    EEPROM.put(EEPROM_ADDR_REG, regReq);

    EEPROM.commit();
}

void loadSettings() {
    ensureEEPROM();
    memset(&authCreds, 0, sizeof(authCreds));
    memset(&regReq, 0, sizeof(regReq));
    uint16_t magic = 0;
    EEPROM.get(EEPROM_ADDR_MAGIC, magic);

    // V4.6.0: однократное копирование старых ячеек (адрес 200) на новый адрес 400.
    uint8_t cellMove = 0;
    EEPROM.get(EEPROM_ADDR_CELLMOVE, cellMove);
    bool oldCellsValid = false;
    MemoryCell oldCells[MAX_CELLS];
    if (cellMove != CELLMOVE_MARK) {
        EEPROM.get(EEPROM_ADDR_CELLS_OLD, oldCells);
        oldCellsValid = true;
        for (int i = 0; i < MAX_CELLS; i++) {
            if (oldCells[i].channel < 1 || oldCells[i].channel > 8) { oldCellsValid = false; break; }
            if (oldCells[i].port_prm == 0 || oldCells[i].port_prd == 0) { oldCellsValid = false; break; }
            if (!isValidIP(oldCells[i].ip)) { oldCellsValid = false; break; }
        }
    }

    if (magic == EEPROM_MAGIC) {
        EEPROM.get(EEPROM_ADDR_VOLUME, currentVolume);
        EEPROM.get(EEPROM_ADDR_EQ, currentEqMode);

        for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
            EEPROM.get(EEPROM_ADDR_WIFI + i * (int)sizeof(WiFiNetwork), wifiNetworks[i]);
        }
        for (int i = 0; i < MAX_CELLS; i++) {
            EEPROM.get(EEPROM_ADDR_CELLS + i * (int)sizeof(MemoryCell), cells[i]);
        }
        EEPROM.get(EEPROM_ADDR_ACTIVE, activeCell);

        for (int i = 0; i < MAX_SERVERS; i++) {
            EEPROM.get(EEPROM_ADDR_SERVERS + i * (int)sizeof(ServerCell), servers[i]);
        }
        EEPROM.get(EEPROM_ADDR_ACTIVE_SERVER, activeServer);

        EEPROM.get(EEPROM_ADDR_MICGAIN, micGain);
        EEPROM.get(EEPROM_ADDR_UMZGAIN, umzGain);

        EEPROM.get(EEPROM_ADDR_AUTH, authCreds);
        authCreds.login[32] = '\0';
        authCreds.password[64] = '\0';
        authCreds.host[63] = '\0';
        bool authOk = true;
        for (int i = 0; authCreds.login[i]; i++) {
            unsigned char c = (unsigned char)authCreds.login[i];
            if (c < 0x20 || c == 0x7F || c == 0xFF) { authOk = false; break; }
        }
        for (int i = 0; authCreds.password[i]; i++) {
            unsigned char c = (unsigned char)authCreds.password[i];
            if (c < 0x20 || c == 0x7F || c == 0xFF) { authOk = false; break; }
        }
        if (!authOk) memset(&authCreds, 0, sizeof(authCreds));

        EEPROM.get(EEPROM_ADDR_REG, regReq);
        regReq.name[63] = '\0';
        regReq.email[96] = '\0';
        regReq.city[48] = '\0';
        regReq.callsign[20] = '\0';
        regReq.code[16] = '\0';
        bool regOk = strlen(regReq.name) <= 60 && strlen(regReq.email) <= 95 &&
                     strlen(regReq.city) <= 48 && strlen(regReq.callsign) <= 19 &&
                     strlen(regReq.code) <= 16;
        for (int i = 0; regOk && regReq.email[i]; i++) {
            unsigned char c = (unsigned char)regReq.email[i];
            if (c < 0x20 || c > 0x7E) regOk = false;
        }
        for (int i = 0; regOk && regReq.callsign[i]; i++) {
            unsigned char c = (unsigned char)regReq.callsign[i];
            if (c < 0x20 || c > 0x7E) regOk = false;
        }
        for (int i = 0; regOk && regReq.code[i]; i++) {
            unsigned char c = (unsigned char)regReq.code[i];
            if (c < 0x20 || c > 0x7E) regOk = false;
        }
        if (!regOk) memset(&regReq, 0, sizeof(regReq));

        uint8_t flag2m = 0;
        EEPROM.get(EEPROM_ADDR_2MFLAG, flag2m);
        if (flag2m == EEPROM_2M_MARK) {
            mode2m = true;
            cellsBackupValid = true;
            for (int i = 0; i < MAX_CELLS; i++) {
                EEPROM.get(EEPROM_ADDR_CELLS_BAK + i * (int)sizeof(MemoryCell), cellsBackup[i]);
            }
            // V4.6.2: повреждённый резерв пересоздаём как обычные ячейки
            // 145000 с сохранением канала, IP и портов текущих (2M) ячеек.
            if (!isBackupValid()) {
                for (int i = 0; i < MAX_CELLS; i++) {
                    cellsBackup[i] = cells[i];
                    cellsBackup[i].index = GROUP2M_DEFAULT;
                    cellsBackup[i].enabled = true;
                }
                Serial.println("EEPROM: cells backup repaired (145000)");
            }
        } else {
            mode2m = false;
            cellsBackupValid = false;
        }

        // Если старые ячейки валидны и режим 2M не активен — переносим их.
        if (oldCellsValid && cellMove != CELLMOVE_MARK && !mode2m) {
            memcpy(cells, oldCells, sizeof(cells));
            Serial.println("EEPROM: cells copied from old address 200 -> 400");
        }
    } else {
        Serial.println("EEPROM: no saved settings, defaults created");
        initDefaultCells();
        initDefaultServers();
        activeCell = 0;
        activeServer = 0;
        currentVolume = VOLUME_DEFAULT;
        currentEqMode = 0;
        micGain = 0.0f;
        umzGain = 0.0f;
        mode2m = false;
        cellsBackupValid = false;
    }

    // Валидация ячеек M1..M5.
    for (int i = 0; i < MAX_CELLS; i++) {
        if (cells[i].channel < 0 || cells[i].channel > 8) cells[i].channel = 5;
        if (!isValidHost(cells[i].ip)) {
            strncpy(cells[i].ip, DEFAULT_SERVER_IP, 31);
            cells[i].ip[31] = '\0';
        }
        if (cells[i].port_prm == 0 || cells[i].port_prm > 65500) cells[i].port_prm = DEFAULT_PORT_PRM;
        if (cells[i].port_prd == 0 || cells[i].port_prd > 65500) cells[i].port_prd = DEFAULT_PORT_PRD;
        cells[i].enabled = true;
        if (mode2m) {
            int g = cells[i].index;
            int base = group2mBase(i);
            int mx = group2mMax(i);
            if (g != GROUP_ALT && (g < base || g > mx || ((g - SCAN_GROUP_MIN) % SCAN_GROUP_STEP) != 0)) {
                cells[i].index = GROUP2M_TABLE[i];
            }
        }
    }

    // Валидация серверных слотов S1..S5.
    for (int i = 0; i < MAX_SERVERS; i++) {
        if (!isValidHost(servers[i].ip)) {
            strncpy(servers[i].ip, DEFAULT_SERVER_IP, 31);
            servers[i].ip[31] = '\0';
        }
        if (servers[i].port_prm == 0 || servers[i].port_prm > 65500) servers[i].port_prm = DEFAULT_PORT_PRM;
        if (servers[i].port_prd == 0 || servers[i].port_prd > 65500) servers[i].port_prd = DEFAULT_PORT_PRD;
        servers[i].enabled = true;
    }

    if (activeCell < 0 || activeCell >= MAX_CELLS) activeCell = 0;
    if (activeServer < 0 || activeServer >= MAX_SERVERS) activeServer = 0;
    if (currentVolume < 0 || currentVolume > 100) currentVolume = VOLUME_DEFAULT;
    if (currentEqMode < 0 || currentEqMode > 4) currentEqMode = 0;
    if (isnan(micGain) || micGain < 0.0f || micGain > 10.0f) micGain = 0.0f;
    if (isnan(umzGain) || umzGain < 0.0f || umzGain > 10.0f) umzGain = 0.0f;

    saveSettings();
    Serial.printf("Settings loaded: M%d, S%d, 2M=%s, cellsBackup=%s\n",
                  activeCell + 1, activeServer + 1, mode2m ? "ON" : "OFF",
                  cellsBackupValid ? "YES" : "NO");
}

// Применяет активную ячейку M к рабочим параметрам приёмника.
// V4.6.1: в режиме 2M группа ячейки и есть её группа — ничего не затираем.
void applyActiveCell() {
    if (activeCell < 0 || activeCell >= MAX_CELLS) activeCell = 0;
    MemoryCell* c = &cells[activeCell];

    if (c->channel < 0 || c->channel > 8) c->channel = 5;
    if (!isValidHost(c->ip)) {
        strncpy(c->ip, DEFAULT_SERVER_IP, 31);
        c->ip[31] = '\0';
    }
    if (c->port_prm == 0) c->port_prm = DEFAULT_PORT_PRM;
    if (c->port_prd == 0) c->port_prd = DEFAULT_PORT_PRD;

    activeIndex = c->index;
    activeChannel = c->channel;
    strncpy(activeIP, c->ip, 31);
    activeIP[31] = '\0';
    activePortPRM = c->port_prm;
    activePortPRD = c->port_prd;

    currentMailIndex = activeIndex;
    currentChannel = activeChannel;
    strncpy(ip_server, activeIP, 31);
    ip_server[31] = '\0';

    if (mode2m) group2m = activeIndex;

    // V4.6.2: активный серверный слот подбирается по IP и порту ячейки.
    syncActiveServerByIP();

    // V4.6.3: если сервер задан доменным именем — резолвим его в IPv4.
    resolveServerHost();

    updateChannelParams();
    registered = false;
    Serial.printf("ACTIVE CELL M%d: Index=%d, CH=%d, IP=%s, Ports %d/%d\n",
                  activeCell + 1, activeIndex, activeChannel, activeIP,
                  activePortPRM, activePortPRD);
}

// V4.6.2: синхронизация номера активного серверного слота с IP и портом
// активной ячейки (чтобы /status и интерфейс не показывали чужой слот).
void syncActiveServerByIP() {
    for (int i = 0; i < MAX_SERVERS; i++) {
        if (!servers[i].enabled) continue;
        if (strcmp(servers[i].ip, activeIP) == 0 && servers[i].port_prd == activePortPRD) {
            activeServer = i;
            return;
        }
    }
    for (int i = 0; i < MAX_SERVERS; i++) {
        if (!servers[i].enabled) continue;
        if (strcmp(servers[i].ip, activeIP) == 0) {
            activeServer = i;
            return;
        }
    }
}

// V4.6.1: выбор серверного слота S1..S5.
// V4.6.2: слот несёт IP и пару портов — применяем их к активной ячейке M,
// сохраняем в EEPROM и перезапускаем связь (при смене порта — UDP заново).
void applyActiveServer() {
    if (activeServer < 0 || activeServer >= MAX_SERVERS) activeServer = 0;
    ServerCell* s = &servers[activeServer];
    const char* ip = (s->enabled && isValidHost(s->ip)) ? s->ip : DEFAULT_SERVER_IP;

    if (activeCell < 0 || activeCell >= MAX_CELLS) activeCell = 0;
    strncpy(cells[activeCell].ip, ip, 31);
    cells[activeCell].ip[31] = '\0';
    if (s->port_prm > 0 && s->port_prm <= 65500) cells[activeCell].port_prm = s->port_prm;
    if (s->port_prd > 0 && s->port_prd <= 65500) cells[activeCell].port_prd = s->port_prd;

    strncpy(activeIP, ip, 31);
    activeIP[31] = '\0';
    strncpy(ip_server, ip, 31);
    ip_server[31] = '\0';
    activePortPRM = cells[activeCell].port_prm;
    activePortPRD = cells[activeCell].port_prd;

    registered = false;
    keepalivePending = false;
    lastRegistrationAttempt = 0;
    resolveServerHost();
    saveSettings();
    // Переоткрываем UDP при смене порта приёма и отправляем keepalive.
    restartServerLink();
    Serial.printf("ACTIVE SERVER S%d: IP=%s, ports %d/%d (applied to M%d)\n",
                  activeServer + 1, activeIP, activePortPRM, activePortPRD, activeCell + 1);
}

void updateChannelParams() {
    if (currentMailIndex == 0) {
        kanal_PRD = (currentChannel == 0) ? 0 : currentChannel;
        kanal_Secret = 0;
    } else {
        // V4.6.3: канал R (номер 0) — kanal_PRD = 0, как в Android Admin PMR.
        if (currentChannel == 0) kanal_PRD = 0;
        else kanal_PRD = ((currentMailIndex & 0xF) * 8) + currentChannel;
        kanal_Secret = (currentMailIndex & 0xFFFFFFF0) >> 4;
    }
    Serial.printf("Channel: PRD=%d, Port=%d, Secret=%d\n",
                  kanal_PRD, activePortPRD + kanal_PRD, kanal_Secret);
}

// V4.6.1: применение группы (частоты) к активной ячейке.
void applyGroup(int idx) {
    // V4.6.9: группа 0145000 принимается без ограничения диапазоном 2M.
    if (idx != GROUP_ALT) {
        idx = normalizeGroup(idx);
        if (mode2m) {
            int base = group2mBase(activeCell);
            int mx = group2mMax(activeCell);
            if (idx < base) idx = base;
            if (idx > mx) idx = mx;
        }
    }
    if (mode2m) {
        group2m = idx;
        cells[activeCell].index = idx;
    }
    activeIndex = idx;
    currentMailIndex = idx;
    updateChannelParams();
    registered = false;
    keepalivePending = false;
    lastRegistrationAttempt = millis();
    sendKeepalive();
    Serial.printf("GROUP SET: %d (M%d)\n", activeIndex, activeCell + 1);
}

// V4.6.1: вход в режим 2M.
// 1) Обычные ячейки M1..M5 копируются в резерв (EEPROM).
// 2) В ячейки записываются группы: 144000, 144500, 145000, 145500, 146000.
// 3) Канал, IP и порты ячеек не меняются.
void write2MCells() {
    if (!cellsBackupValid) {
        memcpy(cellsBackup, cells, sizeof(cellsBackup));
        cellsBackupValid = true;
    }
    for (int i = 0; i < MAX_CELLS; i++) {
        cells[i].index = GROUP2M_TABLE[i];
    }
    mode2m = true;
    group2m = GROUP2M_TABLE[activeCell];
    saveSettings();
    applyActiveCell();
    lastRegistrationAttempt = 0;
    Serial.printf("2M ON: M1=%d M2=%d M3=%d M4=%d M5=%d\n",
                  cells[0].index, cells[1].index, cells[2].index,
                  cells[3].index, cells[4].index);
}

// V4.6.1: выход из режима 2M — восстановление обычных ячеек из резерва.
void restoreCellsFromBackup() {
    if (cellsBackupValid && isBackupValid()) {
        memcpy(cells, cellsBackup, sizeof(cells));
        Serial.println("2M OFF: cells restored from backup");
    } else {
        // V4.6.7: если резерв отсутствует/повреждён — НЕ сбрасываем данные
        // пользователя: оставляем текущие значения ячеек как есть.
        Serial.println("2M OFF: backup missing/invalid, cells kept unchanged");
    }
    cellsBackupValid = false;
    mode2m = false;
    group2m = GROUP2M_DEFAULT;
    saveSettings();
    applyActiveCell();
    lastRegistrationAttempt = 0;
}

// V4.5.2: перезапуск связи с сервером (кнопка питания / смена настроек).
void restartServerLink() {
    if (!serverLinkOn) return;
    registered = false;
    keepalivePending = false;
    registrationAttempts = 0;
    lastRegistrationAttempt = 0;
    lastKeepalive = 0;
    if (WiFi.status() == WL_CONNECTED) {
        if (udpLocalPort != activePortPRM) {
            udp.stop();
            udp.begin(activePortPRM);
            udpLocalPort = activePortPRM;
        }
        resolveServerHost();
        sendKeepalive();
    }
}

void sendKeepalive() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (!serverLinkOn) return;

    ZAGOLOWOK zag;
    if (kanal_Secret == 0) {
        zag.command = 0;
        zag.kanal = 0;
        zag.client = 0;
    } else {
        zag.command = 7;
        zag.kanal = 0;
        zag.client = kanal_Secret;
    }

    if (resolvedServerIP[0] == '\0') resolveServerHost();

    int destPort = activePortPRD + kanal_PRD;
    udp.beginPacket(serverAddress(), destPort);
    udp.write((uint8_t*)&zag, 4);
    udp.endPacket();

    keepalivePending = true;
    lastKeepaliveResponse = millis();
}

// V4.7.2: запрос списка участников канала (cmd=234) на порт portPrd + kanalPrd.
void sendWhoRequest() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (!serverLinkOn || activePortPRD == 0 || kanal_PRD == 0) return;
    unsigned long now = millis();
    if (lastWhoRequest != 0 && now - lastWhoRequest < 500) return;
    lastWhoRequest = now;
    if (resolvedServerIP[0] == '\0') resolveServerHost();
    uint8_t cmd[4] = {234, (uint8_t)(kanal_PRD & 0xFF), 0, 0};
    udp.beginPacket(serverAddress(), activePortPRD + kanal_PRD);
    udp.write(cmd, 4);
    udp.endPacket();
    whoReqCount++;
    Serial.printf("WHO: request sent to port %d\n", activePortPRD + kanal_PRD);
}

// V4.5.5/V4.5.3: сглаживание буфера — не более одного кадра за такт
// и только при избытке над целевым уровнем.
void smoothBuffer() {
    jitterHistory[jitterHistoryIndex] = rxCount;
    jitterHistoryIndex = (jitterHistoryIndex + 1) % 10;
    smoothedRxCount = rxCount;
    if (rxCount > adaptiveTargetLevel + 3 && rxCount < MAX_BUFFER_LEVEL) {
        rxReadIdx = (rxReadIdx + 1) % RX_BUFFER_SIZE;
        rxCount--;
        bufferJitterCount++;
        bufferDropCount++;
    }
}

// Приём UDP-пакетов: регистрация, число клиентов (110), G.711 16 кГц (22)
// и G.711 8 кГц (26) с линейным апсэмплингом до 16 кГц.
void processReceivedPacket(uint8_t* data, int len) {
    if (len < 4) return;
    ZAGOLOWOK* zag = (ZAGOLOWOK*)data;

    // V4.5.3: команда 110 — число клиентов в канале (4 байта).
    if (len == 4 && zag->command == 110) {
        int count = (int)data[2] | ((int)data[3] << 8);
        if (data[1] == 0 || data[1] == kanal_PRD) {
            if (clientsInChannel != count) whoRequestPending = true;
            clientsInChannel = count;
            lastClientsUpdate = millis();
            // V4.6.4: сервер подтвердил нас (число клиентов) — регистрация есть.
            if (!registered) {
                registered = true;
                keepalivePending = false;
                registrationAttempts = 0;
                Serial.printf("Registered on server! (cmd=110, clients=%d)\n", count);
            }
        }
        return;
    }

    // V4.7.2: cmd 234 — список участников канала (заголовок 4 байта + записи 13 байт).
    if (zag->command == 234 && len >= 4) {
        if (data[1] == 0 || data[1] == kanal_PRD) {
            int cnt = (len - 4) / 13;
            if (cnt > MAX_WHO_ENTRIES) cnt = MAX_WHO_ENTRIES;
            WhoEntry tmp[MAX_WHO_ENTRIES];
            for (int i = 0; i < cnt; i++) {
                int off = 4 + i * 13;
                tmp[i].number = (uint16_t)(data[off] | ((uint16_t)data[off + 1] << 8));
                tmp[i].cod = (uint16_t)(data[off + 2] | ((uint16_t)data[off + 3] << 8));
                tmp[i].id = (uint16_t)(data[off + 4] | ((uint16_t)data[off + 5] << 8));
                tmp[i].port = (uint16_t)(data[off + 6] | ((uint16_t)data[off + 7] << 8));
                tmp[i].ip0 = data[off + 8];
                tmp[i].ip1 = data[off + 9];
                tmp[i].ip2 = data[off + 10];
                tmp[i].ip3 = data[off + 11];
                tmp[i].ban = (data[off + 12] != 0);
            }
            for (int i = 0; i < cnt; i++) whoEntries[i] = tmp[i];
            whoCount = cnt;
            lastWhoUpdate = millis();
            whoRespCount++;
            Serial.printf("WHO: list received, entries=%d\n", cnt);
        }
        return;
    }

    static int debugCount = 0;
    if (debugCount < 5) {
        Serial.printf("Packet: cmd=%d, kanal=%d, client=%d, len=%d\n",
                      zag->command, zag->kanal, zag->client, len);
        debugCount++;
    }

    if (len == 4) {
        // V4.6.5: cmd 60 — ответ нового сервера (example.com) на ping.
        if (zag->command == 0 || zag->command == 7 || zag->command == 60) {
            if (!registered) {
                registered = true;
                keepalivePending = false;
                registrationAttempts = 0;
                Serial.printf("Registered on server! (cmd=%d, client=%d)\n",
                              zag->command, zag->client);
            } else {
                keepalivePending = false;
                lastKeepaliveResponse = millis();
            }
        }
        return;
    }

    if (kanal_PRD != 0 && zag->kanal != kanal_PRD) return;

    bool is16k = (zag->command == MODE_16K_G711 && len >= 4 + FRAME_SAMPLES);
    bool is8k = (zag->command == 26 && len >= 4 + 160);
    if (!is16k && !is8k) return;

    // V4.6.2: время последнего пакета и счётчик — только для аудиокадров.
    unsigned long now = millis();
    lastPacketTime = now;
    totalPacketsReceived++;

    if (!registered) {
        registered = true;
        keepalivePending = false;
        registrationAttempts = 0;
        Serial.println("Registered on server! (audio)");
    }

    int16_t pcm[FRAME_SAMPLES];
    if (is16k) {
        uint8_t* g711Data = data + 4;
        for (int i = 0; i < FRAME_SAMPLES; i++) {
            pcm[i] = ulaw2linear(g711Data[i]);
        }
    } else {
        // V4.5.3: 160 отсчётов 8 кГц -> 320 отсчётов 16 кГц.
        uint8_t* g711Data = data + 4;
        for (int i = 0; i < 160; i++) {
            int16_t cur = ulaw2linear(g711Data[i]);
            int16_t nxt = (i + 1 < 160) ? ulaw2linear(g711Data[i + 1]) : cur;
            pcm[i * 2] = cur;
            pcm[i * 2 + 1] = (int16_t)(((int)cur + (int)nxt) / 2);
        }
    }

    int maxSample = 0;
    for (int i = 0; i < FRAME_SAMPLES; i++) {
        int amp = abs((int)pcm[i]);
        if (amp > maxSample) maxSample = amp;
    }
    peakLevel = (float)maxSample;
    signalLevel = (maxSample * 100) / 32768;
    if (signalLevel > 100) signalLevel = 100;
    currentRMS = calculateRMS(pcm, FRAME_SAMPLES);
    currentSNR = calculateSNR(pcm, FRAME_SAMPLES);

    int next = (rxWriteIdx + 1) % RX_BUFFER_SIZE;
    if (next != rxReadIdx) {
        memcpy(rxAudioBuffers[rxWriteIdx], pcm, FRAME_SAMPLES * sizeof(int16_t));
        rxWriteIdx = next;
        rxCount++;
    } else {
        // Буфер полон: PLC уже выполняется в taskPlayback, кадр отбрасываем.
        lostPackets++;
        totalPacketsLost++;
        bufferDropCount++;
    }
}

void checkConnection() {
    if (WiFi.status() != WL_CONNECTED && !apMode) {
        Serial.println("WiFi disconnected! Reconnecting...");
        connectToBestNetwork();
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("Failed to reconnect, starting AP mode...");
            WiFi.softAP("PMR_RX_Config", "change-me-8");
            apMode = true;
        }
        return;
    }

    if (!serverLinkOn) return;
    if (WiFi.status() != WL_CONNECTED) return;

    if (resolvedServerIP[0] == '\0') resolveServerHost();

    unsigned long now = millis();
    if (!registered) {
        if (lastRegistrationAttempt == 0 || (now - lastRegistrationAttempt > 2000)) {
            lastRegistrationAttempt = now;
            registrationAttempts++;
            if (registrationAttempts > 30) {
                Serial.println("Too many registration attempts, reconnecting WiFi...");
                WiFi.disconnect();
                delay(500);
                connectToBestNetwork();
                registrationAttempts = 0;
                delay(500);
                resolveServerHost();
            }
            sendKeepalive();
        }
    } else if (now - lastKeepalive > 2000) {
        sendKeepalive();
        lastKeepalive = now;
    }

    if (keepalivePending && (now - lastKeepaliveResponse > 5000)) {
        keepalivePending = false;
        if (!registered) sendKeepalive();
    }
}

// ============================================================================
// V4.5.0: АВТОСКАНИРОВАНИЕ (SCAN)
// Обычный режим — перебор ячеек M1..M5, режим 2M — групп 144000..146000
// с шагом 25. После появления звука перебор ждёт минуту тишины.
// ============================================================================

void applyScanStep() {
    scanStepAt = millis();
    scanLastPackets = totalPacketsReceived;
    if (scanKind == 1) {
        int g = SCAN_GROUP_MIN + scanPos * SCAN_GROUP_STEP;
        int cell = (g - SCAN_GROUP_MIN) / 500;
        if (cell < 0) cell = 0;
        if (cell >= MAX_CELLS) cell = MAX_CELLS - 1;
        activeCell = cell;
        cells[activeCell].index = g;
        group2m = g;
        applyActiveCell();
    } else {
        if (scanPos < 0 || scanPos >= MAX_CELLS) scanPos = 0;
        activeCell = scanPos;
        applyActiveCell();
    }
    saveSettings();
    lastRegistrationAttempt = millis();
    sendKeepalive();
}

void startScan() {
    scanActive = true;
    scanFound = false;
    scanStepAt = millis();
    scanLastPackets = totalPacketsReceived;
    if (mode2m) {
        scanKind = 1;
        int cur = normalizeGroup(cells[activeCell].index);
        int pos = (cur - SCAN_GROUP_MIN) / SCAN_GROUP_STEP;
        int maxPos = (SCAN_GROUP_MAX - SCAN_GROUP_MIN) / SCAN_GROUP_STEP;
        if (pos < 0 || pos > maxPos) pos = 0;
        scanPos = pos;
    } else {
        scanKind = 0;
        scanPos = activeCell;
    }
    applyScanStep();
    Serial.printf("SCAN started (kind=%d, pos=%d)\n", scanKind, scanPos);
}

void stopScan() {
    scanActive = false;
    scanFound = false;
    Serial.println("SCAN stopped");
}

void scanTick() {
    if (!scanActive) return;
    unsigned long now = millis();

    if (scanFound) {
        if (totalPacketsReceived > scanLastPackets) {
            scanLastPackets = totalPacketsReceived;
            scanSilenceAt = now;
        }
        if (now - scanSilenceAt > SCAN_RESUME_MS) {
            scanFound = false;
            scanStepAt = now;
            scanLastPackets = totalPacketsReceived;
            scanPos++;
            if (scanKind == 1) {
                int maxPos = (SCAN_GROUP_MAX - SCAN_GROUP_MIN) / SCAN_GROUP_STEP;
                if (scanPos > maxPos) scanPos = 0;
            } else {
                if (scanPos >= MAX_CELLS) scanPos = 0;
            }
            applyScanStep();
        }
        return;
    }

    if (now - scanStepAt >= SCAN_SETTLE_MS) {
        if (totalPacketsReceived > scanLastPackets) {
            scanFound = true;
            scanSilenceAt = now;
            scanLastPackets = totalPacketsReceived;
            Serial.printf("SCAN: signal found (kind=%d, pos=%d)\n", scanKind, scanPos);
        } else {
            scanStepAt = now;
            scanLastPackets = totalPacketsReceived;
            scanPos++;
            if (scanKind == 1) {
                int maxPos = (SCAN_GROUP_MAX - SCAN_GROUP_MIN) / SCAN_GROUP_STEP;
                if (scanPos > maxPos) scanPos = 0;
            } else {
                if (scanPos >= MAX_CELLS) scanPos = 0;
            }
            applyScanStep();
        }
    }
}

// ============================================================================
// WIFI (3 СЕТИ, АВТОВЫБОР)
// ============================================================================

int findBestNetwork() {
    int bestIndex = -1;
    int bestScore = -9999;

    Serial.println("Scanning for Wi-Fi networks...");
    int n = WiFi.scanNetworks();
    if (n == 0) {
        Serial.println("No networks found");
        return -1;
    }
    Serial.printf("Found %d networks\n", n);

    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        if (!wifiNetworks[i].enabled || strlen(wifiNetworks[i].ssid) == 0) continue;
        int score = -9999;
        int rssi = -999;
        for (int j = 0; j < n; j++) {
            if (WiFi.SSID(j) == String(wifiNetworks[i].ssid)) {
                rssi = WiFi.RSSI(j);
                score = (wifiNetworks[i].priority * 10) + (rssi + 100);
                wifiNetworks[i].lastRssi = rssi;
                Serial.printf("  %s: RSSI=%d dBm, Priority=%d, Score=%d\n",
                              wifiNetworks[i].ssid, rssi, wifiNetworks[i].priority, score);
                break;
            }
        }
        if (score > bestScore) {
            bestScore = score;
            bestIndex = i;
        }
    }
    if (bestIndex >= 0) {
        Serial.printf("Best network: %s (Score: %d, RSSI: %d dBm)\n",
                      wifiNetworks[bestIndex].ssid, bestScore, wifiNetworks[bestIndex].lastRssi);
    }
    WiFi.scanDelete();
    return bestIndex;
}

bool connectToBestNetwork() {
    int bestIndex = findBestNetwork();
    if (bestIndex < 0) {
        Serial.println("No suitable network found");
        return false;
    }
    WiFiNetwork* net = &wifiNetworks[bestIndex];
    Serial.printf("Connecting to %s...\n", net->ssid);
    WiFi.begin(net->ssid, net->password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 30) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nConnected to " + String(net->ssid));
        Serial.print("IP address: ");
        Serial.println(WiFi.localIP());
        Serial.printf("RSSI: %d dBm\n", WiFi.RSSI());
        return true;
    }
    Serial.println("\nFailed to connect to " + String(net->ssid));
    return false;
}

void connectToWiFi() {
    Serial.println("Connecting to WiFi with auto-selection...");
    apMode = false;

    if (connectToBestNetwork()) return;

    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        if (!wifiNetworks[i].enabled || strlen(wifiNetworks[i].ssid) == 0) continue;
        Serial.printf("\nTrying: %s\n", wifiNetworks[i].ssid);
        WiFi.begin(wifiNetworks[i].ssid, wifiNetworks[i].password);
        int attempts = 0;
        while (WiFi.status() != WL_CONNECTED && attempts < 20) {
            delay(500);
            Serial.print(".");
            attempts++;
        }
        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\nConnected to " + String(wifiNetworks[i].ssid));
            Serial.print("IP address: ");
            Serial.println(WiFi.localIP());
            return;
        }
    }

    Serial.println("\nFailed to connect to any WiFi network");
    WiFi.softAP("PMR_RX_Config", "change-me-8");
    apMode = true;
    Serial.print("AP IP address: ");
    Serial.println(WiFi.softAPIP());
}

// ============================================================================
// OTA
// ============================================================================

void setupOTA() {
    ArduinoOTA.setHostname("pmr-receiver");
    ArduinoOTA.setPassword("change-me-ota");

    ArduinoOTA.onStart([]() {
        String type;
        if (ArduinoOTA.getCommand() == U_FLASH) {
            type = "sketch";
        } else {
            type = "filesystem";
        }
        otaInProgress = true;
        Serial.println("Start updating " + type);
    });

    ArduinoOTA.onEnd([]() {
        Serial.println("\nUpdate complete! Rebooting...");
        otaInProgress = false;
    });

    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    });

    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("Error[%u]: ", error);
        if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
        else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
        else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
        else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
        else if (error == OTA_END_ERROR) Serial.println("End Failed");
        otaInProgress = false;
    });

    ArduinoOTA.begin();
    Serial.println("OTA ready! Hostname: pmr-receiver, password: change-me-ota");
}

// ============================================================================
// V4.6.1: ВЕБ-ОБРАБОТЧИКИ
// ============================================================================

// Выбор активной ячейки M1..M5: /cell_set?set=N
// V4.6.1: в режиме 2M каждая ячейка хранит свою группу (144000, 144500,
// 145000, 145500, 146000); при нажатии применяется именно её значение.
void handleCellSet() {
    if (server.hasArg("set")) {
        int pos = constrain(server.arg("set").toInt(), 0, MAX_CELLS - 1);
        if (scanActive) stopScan();
        activeCell = pos;
        if (mode2m) {
            int base = group2mBase(pos);
            int mx = group2mMax(pos);
            int g = cells[pos].index;
            if (g != GROUP_ALT && (g < base || g > mx || ((g - SCAN_GROUP_MIN) % SCAN_GROUP_STEP) != 0)) {
                cells[pos].index = GROUP2M_TABLE[pos];
            }
            group2m = cells[pos].index;
        }
        applyActiveCell();
        saveSettings();
        lastRegistrationAttempt = 0;
        Serial.printf("CELL SET M%d: group=%d, CH=%d\n", activeCell + 1, activeIndex, activeChannel);
    }
    server.send(200, "text/plain", "OK");
}

// Запись параметров в выбранную ячейку:
// POST /cell JSON {cell, ip, index, channel, port_prm, port_prd}
void handleCellSave() {
    if (!server.hasArg("plain")) {
        server.send(400, "text/plain", "ERROR");
        return;
    }
    DynamicJsonDocument doc(512);
    if (deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "text/plain", "BAD_JSON");
        return;
    }
    int pos = doc["cell"] | -1;
    if (pos < 0 || pos >= MAX_CELLS) {
        server.send(400, "text/plain", "BAD_CELL");
        return;
    }

    int idx = doc.containsKey("index") ? doc["index"].as<int>() : cells[pos].index;
    int ch = doc.containsKey("channel") ? doc["channel"].as<int>() : cells[pos].channel;
    String ip = doc.containsKey("ip") ? doc["ip"].as<String>() : String(cells[pos].ip);
    int pp = doc.containsKey("port_prm") ? doc["port_prm"].as<int>() : (int)cells[pos].port_prm;
    int pd = doc.containsKey("port_prd") ? doc["port_prd"].as<int>() : (int)cells[pos].port_prd;

    ip.trim();
    if (!isValidHost(ip.c_str())) {
        server.send(400, "text/plain", "BAD_IP");
        return;
    }
    if (ch < 0 || ch > 8) ch = cells[pos].channel;
    if (pp < 1 || pp > 65535) pp = cells[pos].port_prm;
    if (pd < 1 || pd > 65535) pd = cells[pos].port_prd;

    if (mode2m) {
        // V4.6.9: группа 0145000 разрешена в режиме 2M без ограничения диапазоном.
        if (idx != GROUP_ALT) {
            int base = group2mBase(pos);
            int mx = group2mMax(pos);
            if (idx < base || idx > mx) idx = cells[pos].index;
            if (idx != GROUP_ALT) {
                idx = normalizeGroup(idx);
                if (idx < base) idx = base;
                if (idx > mx) idx = mx;
                if (((idx - SCAN_GROUP_MIN) % SCAN_GROUP_STEP) != 0) idx = GROUP2M_TABLE[pos];
            }
        }
    } else {
        if (idx < 0 || idx > 999999) idx = cells[pos].index;
    }

    cells[pos].index = idx;
    cells[pos].channel = ch;
    strncpy(cells[pos].ip, ip.c_str(), 31);
    cells[pos].ip[31] = '\0';
    cells[pos].port_prm = (unsigned short)pp;
    cells[pos].port_prd = (unsigned short)pd;
    cells[pos].enabled = true;

    saveSettings();
    if (pos == activeCell) {
        if (mode2m) group2m = cells[pos].index;
        applyActiveCell();
        lastRegistrationAttempt = 0;
    }
    Serial.printf("CELL SAVED M%d: %s, group=%d, CH=%d, ports %d/%d\n",
                  pos + 1, cells[pos].ip, cells[pos].index, cells[pos].channel, pp, pd);
    server.send(200, "text/plain", "OK");
}

// Выбор активного серверного слота S1..S5: /server_set?set=N
void handleServerSet() {
    if (server.hasArg("set")) {
        int pos = constrain(server.arg("set").toInt(), 0, MAX_SERVERS - 1);
        activeServer = pos;
        applyActiveServer();
        lastRegistrationAttempt = 0;
    }
    server.send(200, "text/plain", "OK");
}

// Запись IP (и портов) в слот сервера:
// POST /server JSON {server, ip, port_prm, port_prd}
void handleServerSave() {
    if (!server.hasArg("plain")) {
        server.send(400, "text/plain", "ERROR");
        return;
    }
    DynamicJsonDocument doc(512);
    if (deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "text/plain", "BAD_JSON");
        return;
    }
    int pos = doc["server"] | -1;
    String ip = doc["ip"].as<String>();
    ip.trim();

    if (pos < 0 || pos >= MAX_SERVERS) {
        server.send(400, "text/plain", "BAD_SERVER");
        return;
    }
    if (!isValidHost(ip.c_str())) {
        server.send(400, "text/plain", "BAD_IP");
        return;
    }

    int pp = doc.containsKey("port_prm") ? doc["port_prm"].as<int>() : (int)servers[pos].port_prm;
    int pd = doc.containsKey("port_prd") ? doc["port_prd"].as<int>() : (int)servers[pos].port_prd;
    if (pp < 1 || pp > 65535) pp = DEFAULT_PORT_PRM;
    if (pd < 1 || pd > 65535) pd = DEFAULT_PORT_PRD;

    strncpy(servers[pos].ip, ip.c_str(), 31);
    servers[pos].ip[31] = '\0';
    servers[pos].port_prm = (unsigned short)pp;
    servers[pos].port_prd = (unsigned short)pd;
    servers[pos].enabled = true;

    saveSettings();
    if (pos == activeServer) {
        applyActiveServer();
        lastRegistrationAttempt = 0;
    }
    Serial.printf("SERVER SAVED S%d: %s, ports %d/%d\n", pos + 1, servers[pos].ip, pp, pd);
    server.send(200, "text/plain", "OK");
}

// V4.6.1: кнопки − / + в режиме 2M.
// Шаг 25 кГц строго в пределах поддиапазона активной ячейки M1..M5.
void handleGroup() {
    if (!mode2m) {
        // V4.6.8: в обычном режиме (2M выключен) кнопки − / + переключают
        // канал активной ячейки по кругу: R(0) -> 1 -> 2 -> ... -> 8 -> R(0).
        if (server.hasArg("step")) {
            int step = server.arg("step").toInt();
            if (step > 0) step = 1;
            else if (step < 0) step = -1;
            else step = 0;
            if (step != 0) {
                if (scanActive) stopScan();
                int ch = cells[activeCell].channel;
                if (ch < 0 || ch > 8) ch = 0;
                ch = (ch + step + 9) % 9;
                cells[activeCell].channel = ch;
                applyActiveCell();
                saveSettings();
                lastRegistrationAttempt = millis();
                sendKeepalive();
                Serial.printf("CHANNEL STEP: %d (M%d)\n", ch, activeCell + 1);
            }
            int chNow = cells[activeCell].channel;
            String lbl = (chNow == 0) ? String("R") : String(chNow);
            String json = "{\"ok\":true,\"channel\":" + String(chNow) +
                          ",\"label\":\"" + lbl + "\"}";
            server.send(200, "application/json", json);
            return;
        }
        server.send(200, "application/json", "{\"ok\":false,\"reason\":\"2m_off\"}");
        return;
    }
    if (scanActive) stopScan();

    int g = normalizeGroup(cells[activeCell].index);
    if (server.hasArg("set")) {
        g = server.arg("set").toInt();
    } else if (server.hasArg("step")) {
        int step = server.arg("step").toInt();
        if (step > 0) step = 1;
        else if (step < 0) step = -1;
        else step = 0;
        int base = group2mBase(activeCell);
        int mx = group2mMax(activeCell);
        g = g + step * SCAN_GROUP_STEP;
        if (g < base) g = base;
        if (g > mx) g = mx;
    }

    applyGroup(g);
    saveSettings();
    String json = "{\"ok\":true,\"group\":" + String(activeIndex) +
                  ",\"cell\":" + String(activeCell + 1) + "}";
    server.send(200, "application/json", json);
}

// Включение/выключение режима 2M: /mode2m?toggle=1 или ?on=1|0
void handleMode2M() {
    bool turnOn;
    if (server.hasArg("on")) turnOn = (server.arg("on").toInt() != 0);
    else turnOn = !mode2m;

    if (scanActive) stopScan();
    if (turnOn && !mode2m) {
        write2MCells();
    } else if (!turnOn && mode2m) {
        restoreCellsFromBackup();
    }
    server.send(200, "text/plain", mode2m ? "ON" : "OFF");
}

// Кнопка SCAN: запуск/остановка автосканирования.
void handleScanToggle() {
    if (scanActive) stopScan();
    else startScan();
    server.send(200, "text/plain", scanActive ? "ON" : "OFF");
}

// V4.7.2: общий флаг передачи — веб-PTT или физическая кнопка на GPIO27.
void refreshPttActive() {
    bool on = uiPttActive || physPttActive;
    if (on == pttActive) return;
    pttActive = on;
    if (on) {
        toneTestActive = false;
        micRingCount = 0;
        micPrevX = 0.0f;
        micPrevY = 0.0f;
        micLastSent = 0;
        Serial.println("PTT ON");
    } else {
        Serial.println("PTT OFF");
    }
}

void updatePhysicalPTT() {
    bool raw = (digitalRead(PTT_BUTTON_PIN) == LOW);
    unsigned long now = millis();
    if (raw != pttBtnRawLast) {
        pttBtnRawLast = raw;
        pttBtnRawAt = now;
    }
    if (raw != pttBtnStable && (now - pttBtnRawAt) >= PTT_BUTTON_DEBOUNCE_MS) {
        pttBtnStable = raw;
        physPttActive = raw;
        Serial.println(raw ? "Physical PTT ON" : "Physical PTT OFF");
        refreshPttActive();
    }
}

// Кнопка PTT (микрофон): /ptt?state=1|0
void handlePTT() {
    if (server.hasArg("state")) {
        int st = server.arg("state").toInt();
        uiPttActive = (st != 0);
        refreshPttActive();
    }
    server.send(200, "text/plain", pttActive ? "ON" : "OFF");
}

// Тест-сигнал 1000 Гц · 5 с (кнопка 1k).
void handleTone() {
    if (!serverLinkOn) {
        server.send(200, "text/plain", "LINK_OFF");
        return;
    }
    toneTestActive = true;
    toneTestStart = millis();
    toneLastSent = 0;
    Serial.println("Tone test: 1000 Hz, 5 s");
    server.send(200, "text/plain", "OK");
}

// V4.5.2: кнопка питания — включение/выключение связи с сервером.
void handlePower() {
    serverLinkOn = !serverLinkOn;
    if (serverLinkOn) {
        restartServerLink();
    } else {
        uiPttActive = false;
        physPttActive = false;
        refreshPttActive();
        toneTestActive = false;
        udp.stop();
        udpLocalPort = 0;
        registered = false;
        keepalivePending = false;
    }
    Serial.printf("SERVER LINK: %s\n", serverLinkOn ? "ON" : "OFF");
    server.send(200, "text/plain", serverLinkOn ? "ON" : "OFF");
}

// Громкость, канал, эквалайзер, усиление: /control?volume=..&eq=..&...
void handleControl() {
    bool changed = false;

    if (server.hasArg("volume")) {
        currentVolume = constrain(server.arg("volume").toInt(), 0, 100);
        changed = true;
    }
    if (server.hasArg("channel")) {
        int ch = constrain(server.arg("channel").toInt(), 0, 8);
        cells[activeCell].channel = ch;
        applyActiveCell();
        changed = true;
    }
    if (server.hasArg("eq")) {
        currentEqMode = constrain(server.arg("eq").toInt(), 0, 4);
        computeEqCoefficients();
        changed = true;
    }
    if (server.hasArg("micgain")) {
        micGain = server.arg("micgain").toFloat();
        if (isnan(micGain) || micGain < 0.0f) micGain = 0.0f;
        if (micGain > 10.0f) micGain = 10.0f;
        changed = true;
    }
    if (server.hasArg("umzgain")) {
        umzGain = server.arg("umzgain").toFloat();
        if (isnan(umzGain) || umzGain < 0.0f) umzGain = 0.0f;
        if (umzGain > 10.0f) umzGain = 10.0f;
        changed = true;
    }

    if (changed && server.hasArg("save")) {
        saveSettings();
    }
    server.send(200, "text/plain", "OK");
}

// Wi-Fi: POST /wifi JSON {ssid1..3, pass1..3, prio1..3}
void handleWiFi() {
    if (server.hasArg("plain")) {
        DynamicJsonDocument doc(700);
        if (deserializeJson(doc, server.arg("plain"))) {
            server.send(400, "text/plain", "BAD_JSON");
            return;
        }
        if (doc.containsKey("ssid1")) { strncpy(wifiNetworks[0].ssid, doc["ssid1"], 31); wifiNetworks[0].ssid[31] = '\0'; wifiNetworks[0].enabled = strlen(wifiNetworks[0].ssid) > 0; if (doc.containsKey("prio1")) wifiNetworks[0].priority = doc["prio1"].as<int>(); }
        if (doc.containsKey("pass1")) { strncpy(wifiNetworks[0].password, doc["pass1"], 63); wifiNetworks[0].password[63] = '\0'; }
        if (doc.containsKey("ssid2")) { strncpy(wifiNetworks[1].ssid, doc["ssid2"], 31); wifiNetworks[1].ssid[31] = '\0'; wifiNetworks[1].enabled = strlen(wifiNetworks[1].ssid) > 0; if (doc.containsKey("prio2")) wifiNetworks[1].priority = doc["prio2"].as<int>(); }
        if (doc.containsKey("pass2")) { strncpy(wifiNetworks[1].password, doc["pass2"], 63); wifiNetworks[1].password[63] = '\0'; }
        if (doc.containsKey("ssid3")) { strncpy(wifiNetworks[2].ssid, doc["ssid3"], 31); wifiNetworks[2].ssid[31] = '\0'; wifiNetworks[2].enabled = strlen(wifiNetworks[2].ssid) > 0; if (doc.containsKey("prio3")) wifiNetworks[2].priority = doc["prio3"].as<int>(); }
        if (doc.containsKey("pass3")) { strncpy(wifiNetworks[2].password, doc["pass3"], 63); wifiNetworks[2].password[63] = '\0'; }

        saveSettings();
        server.send(200, "text/plain", "OK");
        connectToWiFi();
        return;
    }
    server.send(400, "text/plain", "ERROR");
}

void handleScanConnect() {
    server.send(200, "text/plain", "OK");
    connectToBestNetwork();
}

void handleScan() {
    int n = WiFi.scanComplete();
    if (n == -2) {
        WiFi.scanNetworks(true);
        server.send(200, "application/json", "[]");
        return;
    }
    if (n == -1) {
        server.send(200, "application/json", "[]");
        return;
    }
    String json = "[";
    for (int i = 0; i < n; i++) {
        if (i > 0) json += ",";
        json += "{\"ssid\":\"" + String(WiFi.SSID(i)) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
                ",\"secured\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") + "}";
    }
    json += "]";
    WiFi.scanDelete();
    server.send(200, "application/json", json);
}

// Состояние для веб-интерфейса (обновляется каждые 0.5 с).
void handleStatus() {
    bool rxActiveNow = (lastPacketTime > 0) && (millis() - lastPacketTime < RX_ACTIVE_MS);
    float peak = rxActiveNow ? peakLevel : 0.0f;
    float db = -40.0f;
    if (peak > 1.0f) {
        db = 20.0f * log10f(peak / 32768.0f);
        if (db < -40.0f) db = -40.0f;
        if (db > 0.0f) db = 0.0f;
    }
    int micSeg = (int)roundf((db + 40.0f) / 40.0f * 20.0f);
    if (micSeg < 0) micSeg = 0;
    if (micSeg > 20) micSeg = 20;
    if (!rxActiveNow) micSeg = 0;

    String ipStr = "---";
    if (WiFi.status() == WL_CONNECTED) ipStr = WiFi.localIP().toString();
    else if (apMode) ipStr = WiFi.softAPIP().toString();

    String json = "{";
    json += "\"cell\":" + String(activeCell + 1) + ",";
    json += "\"channel\":" + String(activeChannel) + ",";
    json += "\"index\":" + String(activeIndex) + ",";
    json += "\"group\":" + String(mode2m ? group2m : activeIndex) + ",";
    json += "\"mode2m\":" + String(mode2m ? "true" : "false") + ",";
    json += "\"scan\":" + String(scanActive ? "true" : "false") + ",";
    json += "\"scanFound\":" + String(scanFound ? "true" : "false") + ",";
    json += "\"link\":" + String(serverLinkOn ? "true" : "false") + ",";
    json += "\"ptt\":" + String(pttActive ? "true" : "false") + ",";
    json += "\"tone\":" + String(toneTestActive ? "true" : "false") + ",";
    json += "\"mic\":" + String(micSeg) + ",";
    json += "\"db\":" + String(db, 1) + ",";
    json += "\"peak\":" + String(peak, 0) + ",";
    json += "\"rms\":" + String(currentRMS, 1) + ",";
    json += "\"rxActive\":" + String(rxActiveNow ? "true" : "false") + ",";
    json += "\"ledRx\":" + String(colorLedRx ? "true" : "false") + ",";
    json += "\"ledTx\":" + String(colorLedTx ? "true" : "false") + ",";
    json += "\"server\":" + String(activeServer + 1) + ",";
    json += "\"serverIp\":\"" + String(activeIP) + "\",";
    json += "\"port_prm\":" + String(activePortPRM) + ",";
    json += "\"port_prd\":" + String(activePortPRD) + ",";
    json += "\"clients\":" + String(clientsInChannel) + ",";
    json += "\"volume\":" + String(currentVolume) + ",";
    json += "\"eq\":" + String(currentEqMode) + ",";
    json += "\"micGain\":" + String(micGain, 2) + ",";
    json += "\"umzGain\":" + String(umzGain, 2) + ",";
    json += "\"registered\":" + String(registered ? "true" : "false") + ",";
    json += "\"wifiConnected\":" + String(WiFi.status() == WL_CONNECTED ? "true" : "false") + ",";
    json += "\"ssid\":\"" + String(WiFi.SSID()) + "\",";
    json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
    json += "\"ip\":\"" + ipStr + "\",";
    json += "\"packets\":" + String(totalPacketsReceived) + ",";
    json += "\"bufferLevel\":" + String(rxCount) + ",";
    json += "\"bufferMax\":" + String(RX_BUFFER_SIZE) + ",";
    json += "\"kanal_prd\":" + String(kanal_PRD) + ",";
    json += "\"kanal_secret\":" + String(kanal_Secret) + ",";
    json += "\"priznak\":" + String(Priznak_pmr) + ",";
    json += "\"version\":\"" + String(VERSION) + "\",";
    json += "\"authLogin\":\"" + jsonEsc(authCreds.login) + "\",";
    json += "\"authSaved\":" + String(strlen(authCreds.login) > 0 ? "true" : "false") + ",";
    json += "\"authHasPass\":" + String(strlen(authCreds.password) > 0 ? "true" : "false") + ",";
    json += "\"authHost\":\"" + jsonEsc(authCreds.host) + "\",";
    json += "\"regName\":\"" + jsonEsc(regReq.name) + "\",";
    json += "\"regEmail\":\"" + jsonEsc(regReq.email) + "\",";
    json += "\"regCity\":\"" + jsonEsc(regReq.city) + "\",";
    json += "\"regCallsign\":\"" + jsonEsc(regReq.callsign) + "\",";
    json += "\"regCodeSet\":" + String(strlen(regReq.code) > 0 ? "true" : "false") + ",";
    json += "\"regSaved\":" + String(strlen(regReq.name) > 0 && strlen(regReq.email) > 0 ? "true" : "false") + ",";
    json += "\"cells\":[";
    for (int i = 0; i < MAX_CELLS; i++) {
        if (i > 0) json += ",";
        json += "{\"ch\":" + String(cells[i].channel) +
                ",\"grp\":" + String(cells[i].index) +
                ",\"ip\":\"" + String(cells[i].ip) + "\"" +
                ",\"prm\":" + String(cells[i].port_prm) +
                ",\"prd\":" + String(cells[i].port_prd) + "}";
    }
    json += "],\"servers\":[";
    for (int i = 0; i < MAX_SERVERS; i++) {
        if (i > 0) json += ",";
        json += "{\"ip\":\"" + String(servers[i].ip) + "\"" +
                ",\"prm\":" + String(servers[i].port_prm) +
                ",\"prd\":" + String(servers[i].port_prd) + "}";
    }
    json += "]}";
    server.send(200, "application/json", json);
}

String jsonEsc(const char* s) {
    String r;
    for (int i = 0; s[i]; i++) {
        char c = s[i];
        if (c == '"' || c == '\\') r += '\\';
        r += c;
    }
    return r;
}

// V4.7.2: сохранение логина и пароля для входа на сервер PMR Radio+.
void handleAuthSave() {
    if (!server.hasArg("plain")) { server.send(400, "text/plain", "NO_DATA"); return; }
    DynamicJsonDocument doc(512);
    DeserializationError err = deserializeJson(doc, server.arg("plain"));
    if (err) { server.send(400, "text/plain", "BAD_JSON"); return; }
    String login = doc["login"] | "";
    String pass = doc["password"] | "";
    login.trim();
    if (login.length() == 0 || login.length() > 32) { server.send(400, "text/plain", "BAD_LOGIN"); return; }
    if (pass.length() == 0 || pass.length() > 64) { server.send(400, "text/plain", "BAD_PASSWORD"); return; }
    memset(&authCreds, 0, sizeof(authCreds));
    strncpy(authCreds.login, login.c_str(), 32);
    strncpy(authCreds.password, pass.c_str(), 64);
    strncpy(authCreds.host, activeIP, 63);
    saveSettings();
    Serial.println("AUTH: credentials saved");
    server.send(200, "text/plain", "OK");
}

void handleRegisterSave() {
    if (!server.hasArg("plain")) { server.send(400, "text/plain", "NO_DATA"); return; }
    DynamicJsonDocument doc(768);
    DeserializationError err = deserializeJson(doc, server.arg("plain"));
    if (err) { server.send(400, "text/plain", "BAD_JSON"); return; }
    String name = doc["name"] | "";
    String email = doc["email"] | "";
    String city = doc["city"] | "";
    String callsign = doc["callsign"] | "";
    String code = doc["code"] | "";
    name.trim(); email.trim(); city.trim(); callsign.trim(); code.trim();
    if (name.length() == 0 || name.length() > 60) { server.send(400, "text/plain", "BAD_NAME"); return; }
    if (email.length() == 0 || email.length() > 95) { server.send(400, "text/plain", "BAD_EMAIL"); return; }
    int at = email.indexOf('@');
    int dot = email.indexOf('.', at + 1);
    if (at < 1 || dot < 0 || dot <= at || dot >= (int)email.length() - 1) { server.send(400, "text/plain", "BAD_EMAIL"); return; }
    if (city.length() > 48) { server.send(400, "text/plain", "BAD_CITY"); return; }
    if (callsign.length() == 0 || callsign.length() > 19) { server.send(400, "text/plain", "BAD_CALLSIGN"); return; }
    if (code.length() > 16) { server.send(400, "text/plain", "BAD_CODE"); return; }
    bool asciiOk = true;
    for (int i = 0; i < email.length(); i++) { if (email.charAt(i) < 0x20 || email.charAt(i) > 0x7E) { asciiOk = false; break; } }
    for (int i = 0; asciiOk && i < callsign.length(); i++) { char c = callsign.charAt(i); if (c < 0x20 || c > 0x7E) { asciiOk = false; break; } }
    for (int i = 0; asciiOk && i < code.length(); i++) { char c = code.charAt(i); if (c < 0x20 || c > 0x7E) { asciiOk = false; break; } }
    if (!asciiOk) { server.send(400, "text/plain", "BAD_CHARS"); return; }
    memset(&regReq, 0, sizeof(regReq));
    strncpy(regReq.name, name.c_str(), 63);
    strncpy(regReq.email, email.c_str(), 96);
    strncpy(regReq.city, city.c_str(), 48);
    strncpy(regReq.callsign, callsign.c_str(), 20);
    strncpy(regReq.code, code.c_str(), 16);
    saveSettings();
    Serial.println("REG: request saved locally (server registration not implemented on this firmware)");
    server.send(200, "text/plain", "OK");
}

// V4.7.2: список участников канала для окна «КТО».
void handleWho() {
    if (server.hasArg("req") && server.arg("req") == "1") whoRequestPending = true;
    int cnt = whoCount;
    bool hasData = (lastWhoUpdate > 0);
    unsigned long age = hasData ? (millis() - lastWhoUpdate) : 0;
    String json = "{";
    json += "\"count\":" + String(cnt) + ",";
    json += "\"hasData\":" + String(hasData ? "true" : "false") + ",";
    json += "\"age\":" + String(age) + ",";
    json += "\"reqCount\":" + String(whoReqCount) + ",";
    json += "\"respCount\":" + String(whoRespCount) + ",";
    json += "\"reqAge\":" + String(lastWhoRequest ? (millis() - lastWhoRequest) : 0) + ",";
    json += "\"link\":" + String(serverLinkOn ? "true" : "false") + ",";
    json += "\"registered\":" + String(registered ? "true" : "false") + ",";
    json += "\"clients\":" + String(clientsInChannel) + ",";
    json += "\"entries\":[";
    for (int i = 0; i < cnt; i++) {
        if (i > 0) json += ",";
        WhoEntry &e = whoEntries[i];
        String ip = String(e.ip0) + "." + String(e.ip1) + "." + String(e.ip2) + "." + String(e.ip3);
        json += "{\"n\":" + String(e.number) +
                ",\"cod\":" + String(e.cod) +
                ",\"id\":" + String(e.id) +
                ",\"port\":" + String(e.port) +
                ",\"ip\":\"" + ip + "\"" +
                ",\"ban\":" + String(e.ban ? "true" : "false") +
                ",\"self\":" + String(e.id == Priznak_pmr ? "true" : "false") + "}";
    }
    json += "]}";
    server.send(200, "application/json", json);
}

void handleOTAStatus() {
    String json = "{";
    json += "\"enabled\":true,";
    json += "\"hostname\":\"pmr-receiver\",";
    json += "\"version\":\"" + String(VERSION) + "\",";
    json += "\"inProgress\":" + String(otaInProgress ? "true" : "false");
    json += "}";
    server.send(200, "application/json", json);
}

void handleReset() {
    initDefaultCells();
    initDefaultServers();
    activeCell = 0;
    activeServer = 0;
    mode2m = false;
    cellsBackupValid = false;
    currentVolume = VOLUME_DEFAULT;
    currentEqMode = 0;
    micGain = 0.0f;
    umzGain = 0.0f;
    saveSettings();
    server.send(200, "text/plain", "OK");
    delay(700);
    ESP.restart();
}

void handleReboot() {
    server.send(200, "text/plain", "OK");
    delay(700);
    ESP.restart();
}

void handleNotFound() {
    server.send(404, "text/plain", "Not Found");
}

// ============================================================================
// V4.6.1: ВЕБ-СТРАНИЦА
// Тёмная тема по умолчанию, светлая переключается в настройках.
// Индикатор MIC обновляется по уровню принимаемого звука (12 сегментов).
// ============================================================================

static const char* getPageHtml() {
    static const char PAGE_HTML[] PROGMEM = R"PMR(<!DOCTYPE html><html lang='ru'><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover'><title>PMR ESP32 RADIO</title><style>
*{box-sizing:border-box}
body{margin:0;background:#0b0f10;color:#e8f0ef;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,Arial,sans-serif}
body.light{background:#eef3f2;color:#182221}
.app{display:flex;align-items:flex-start;min-height:100vh}
.mainarea{flex:1;min-width:0}
.topbar{display:flex;justify-content:space-between;align-items:center;padding:12px 18px;max-width:820px;margin:0 auto}
.logo{font-size:22px;font-weight:800;letter-spacing:1px;color:#d4e7e2}
.ver{font-size:11px;color:#6f807d}
.topbtns{display:flex;gap:8px}
.tbtn{width:46px;height:46px;border-radius:13px;background:#161d1e;color:#dce8e6;border:1px solid #263234;font-weight:700;font-size:15px;cursor:pointer}
.tbtn.active{background:#0f5c4f;border-color:#17a58d;color:#bdf5e9}
.main{max-width:820px;margin:0 auto;padding:0 16px 34px}
.indicators{display:flex;justify-content:center;gap:24px;font-size:11px;color:#4d5b59;margin:4px 0 10px;letter-spacing:1px}
.indicators .on{color:#21d4a7}
.status{background:#101717;border:1px solid #1c2a2a;border-radius:16px;padding:14px 16px}
.row1{display:flex;justify-content:space-between;font-size:12px;color:#6f807d}
.state{color:#39c7a5}
body.tx .status{background:#3a1111;border-color:#e04b4b;box-shadow:0 0 0 2px rgba(224,75,75,.35)}
body.tx .status .state{color:#ff8a8a}
body.tx .status .chline{color:#ffb3b3}
body.tx .status .grp{color:#ffd6d6}
body.tx .status .row1,body.tx .status .idline,body.tx .status .micline{color:#e7a9a9}
body.light.tx .status{background:#ffecec;border-color:#e04b4b}
body.light.tx .status .state{color:#c0392b}
body.light.tx .status .chline,body.light.tx .status .grp{color:#8f1f1f}
body.light.tx .status .row1,body.light.tx .status .idline,body.light.tx .status .micline{color:#a04545}
.chline{text-align:center;font-size:27px;font-weight:800;color:#9fe6d6;margin-top:6px;letter-spacing:1px}
.grp{text-align:center;font-size:22px;font-weight:800;letter-spacing:1px;margin-top:4px}
.idline{text-align:center;font-size:12px;color:#93a5a2;margin-top:4px}
.micline{display:flex;align-items:center;gap:8px;margin-top:12px;font-size:10px;color:#7f918e;letter-spacing:1px}
.micbar{flex:1;display:flex;gap:3px;height:10px}
.seg{flex:1;border-radius:2px;background:#1b2a29;transition:background .12s}
.seg.on{background:#27c7a3}
.knobwrap{display:flex;justify-content:center;margin:18px 0 8px}
.knob{position:relative;width:132px;height:132px;border-radius:50%;background:radial-gradient(circle at 50% 45%,#172221,#0b1111 72%);border:1px solid #223231;cursor:grab;user-select:none;touch-action:none}
.knobc{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;font-size:10px;color:#7d908d;letter-spacing:1px;pointer-events:none}
.knobc div:last-child{font-size:19px;font-weight:800;color:#d8b06a;margin-top:4px}
.ptr{position:absolute;left:50%;top:8px;width:4px;height:18px;margin-left:-2px;background:#d8a54a;border-radius:2px;transform-origin:50% 58px;transform:rotate(0deg)}
.knobticks{position:absolute;inset:0;pointer-events:none}
.knobticks i{position:absolute;left:50%;top:5px;width:2px;height:8px;margin-left:-1px;border-radius:1px;background:#3f5250;transform-origin:50% 61px}
.knobin{position:absolute;left:24px;top:24px;right:24px;bottom:24px;border-radius:50%;border:1px solid #223231;pointer-events:none}
.groupctrl{display:flex;align-items:center;justify-content:center;gap:22px;margin:8px 0 12px}
.stepbtn{width:54px;height:54px;border-radius:14px;font-size:28px;line-height:1;background:#141c1c;color:#dbe8e6;border:1px solid #233030;cursor:pointer}
.grpsmall{font-size:13px;font-weight:700;letter-spacing:1px;color:#c9d8d5}
.scanbtn{display:block;width:100%;padding:12px;border-radius:14px;background:#141c1c;border:1px solid #223030;color:#cfe0dd;cursor:pointer}
.scanbtn b{display:block;letter-spacing:3px;font-size:14px}
.scanbtn small{color:#6f817e;font-size:10px}
.scanbtn.active{border-color:#1fbf9f;color:#8ef0dc}
.cellsrow{display:flex;gap:6px;margin-top:12px}
.cellbtn{flex:1;background:#111818;border:1px solid #1e2a2a;border-radius:12px;color:#8fa19f;padding:8px 2px;text-align:center;cursor:pointer}
.cellbtn .m{font-size:14px;font-weight:800}
.cellbtn .g{font-size:9px;color:#6d7f7c;margin-top:2px}
.cellbtn .ch{font-size:9px;color:#5c6d6a;margin-top:1px}
.cellbtn.active{border-color:#c99a45;background:#1a1710;color:#e0b66a}
.pttwrap{display:flex;justify-content:center;margin-top:16px}
.ptt{width:88px;height:88px;border-radius:50%;background:#1b3a35;border:2px solid #2a6b60;color:#8fe3d2;font-weight:800;font-size:16px;cursor:pointer;letter-spacing:1px}
.ptt.on{background:#8f2424;border-color:#ff6b6b;color:#ffd6d6}
.drawer{width:400px;flex:0 0 400px;height:100vh;position:sticky;top:0;overflow-y:auto;background:#0d1313;border-left:1px solid #1d2a2a;padding:14px;box-sizing:border-box}
body.panel-hidden .drawer{display:none}
@media (max-width:1000px){
.drawer{position:fixed;top:0;right:0;width:min(400px,94vw);transform:translateX(105%);transition:transform .2s;display:block;z-index:20}
.drawer.open{transform:translateX(0)}
body.panel-hidden .drawer{display:block}
}
.drawerhead{display:flex;justify-content:space-between;align-items:center;font-size:15px;letter-spacing:1px;color:#bfe9df;margin-bottom:10px}
.closebtn{background:#141d1d;border:1px solid #223131;color:#dce8e6;border-radius:8px;padding:4px 12px;cursor:pointer;font-size:16px}
.sect{background:#101818;border:1px solid #1b2828;border-radius:12px;padding:10px;margin-bottom:10px}
.stitle{font-size:10px;letter-spacing:1px;color:#7e918e;margin-bottom:6px}
.srow{display:flex;justify-content:space-between;font-size:11px;color:#8fa19f;margin-bottom:4px}
input{width:100%;background:#141d1d;border:1px solid #223131;color:#e3efed;border-radius:8px;padding:8px 10px;margin-bottom:6px;font-size:13px}
button.wide{width:100%;background:#141d1d;border:1px solid #223131;color:#e3efed;border-radius:8px;padding:9px 10px;margin-bottom:6px;font-size:13px;cursor:pointer}
.green{width:100%;background:#177f6c;border:1px solid #1fa48c;color:#eafff9;font-weight:700;border-radius:8px;padding:9px 10px;cursor:pointer;margin-top:2px}
.eqrow,.minibtnrow{display:flex;gap:5px;flex-wrap:wrap}
.eqbtn,.minibtn{flex:1;padding:7px 4px;font-size:10px;font-weight:700;border-radius:7px;background:#141d1d;border:1px solid #223131;color:#9fb3af;cursor:pointer}
.eqbtn.active,.minibtn.active{background:#177f6c;border-color:#1fa48c;color:#eafff9}
.two{display:flex;gap:6px}
.toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:#173b34;color:#dffbf3;padding:8px 14px;border-radius:8px;font-size:12px;opacity:0;transition:opacity .2s;pointer-events:none;z-index:30;max-width:90%;text-align:center}
.toast.show{opacity:1}
body.light .status,body.light .sect,body.light .cellbtn,body.light .scanbtn,body.light .stepbtn,body.light .tbtn,body.light .drawer{background:#ffffff;border-color:#cfdbd9;color:#182221}
body.light .logo,body.light .chline,body.light .grp,body.light .grpsmall{color:#123c34}
body.light input,body.light button.wide,body.light .eqbtn,body.light .minibtn{background:#f2f6f5;border-color:#cfdbd9;color:#182221}
body.light .seg{background:#dbe5e3}
body.light .tbtn.active,body.light .scanbtn.active,body.light .eqbtn.active,body.light .minibtn.active{background:#177f6c;border-color:#1fa48c;color:#eafff9}
body.light .cellbtn.active{background:#f6e7c8;border-color:#c99a45;color:#7a5410}
body.light .ptt.on{background:#c0392b;border-color:#e74c3c;color:#ffffff}
body.light .tbtn:active,body.light .stepbtn:active,body.light .scanbtn:active,body.light .cellbtn:active,body.light .eqbtn:active,body.light .minibtn:active,body.light button.wide:active,body.light .green:active,body.light .closebtn:active,body.light .ptt:active{background:#bfe8de;border-color:#177f6c;color:#0d3a31}
.tbtn:active,.stepbtn:active,.scanbtn:active,.cellbtn:active,.eqbtn:active,.minibtn:active,button.wide:active,.green:active,.closebtn:active,.ptt:active{filter:brightness(1.35)}
@media (min-width:1001px){
html{background:#ffffff}
body,body.light{background:#ffffff}
body{padding:20px}
.app{max-width:1180px;margin:0 auto;min-height:calc(100vh - 40px);border:1px solid #223231;border-radius:18px;overflow:hidden;box-shadow:0 12px 36px rgba(0,0,0,.18);background:#0b0f10}
body.light .app{background:#eef3f2;border-color:#cfdbd9}
.drawer{position:static;height:auto;flex:0 0 380px;width:380px}
}
@media (max-width:600px){
.topbar{padding:10px 12px}
.logo{font-size:18px}
.topbtns{gap:6px}
.tbtn{width:42px;height:42px;font-size:14px;border-radius:11px}
.main{padding:0 10px 24px}
.indicators{gap:14px;font-size:10px}
.status{padding:12px 12px}
.chline{font-size:22px}
.grp{font-size:19px}
.knobwrap{margin:12px 0 4px}
.groupctrl{gap:12px}
.stepbtn{width:48px;height:48px;font-size:24px}
.cellsrow{gap:3px}
.cellbtn{padding:6px 1px;border-radius:10px}
.cellbtn .m{font-size:13px}
.cellbtn .g,.cellbtn .ch{font-size:8px}
.ptt{width:82px;height:82px;font-size:15px}
.drawer{padding:10px;box-shadow:-6px 0 24px rgba(0,0,0,.45)}
}
</style><style>
/* V4.7.2 target UI */
html,body{margin:0}
body{background:#20262c;color:#e8eef0;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,Arial,sans-serif;-webkit-tap-highlight-color:transparent}
body.light{background:#eef3f2;color:#182221}
.app{display:flex;align-items:flex-start;min-height:100vh;background:#22282c;background-image:repeating-linear-gradient(90deg,rgba(255,255,255,.02) 0 1px,transparent 1px 4px),linear-gradient(180deg,#272d34,#1b2026)}
.mainarea{flex:1;min-width:0}
.topbar{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;padding:16px 18px 4px;max-width:560px;margin:0 auto}
.logo{display:flex;align-items:center;gap:8px;font-size:25px;font-weight:900;letter-spacing:.4px;color:#f4f8f9;line-height:1.05}
.ver{font-size:12px;color:#93a2ac;margin-top:5px}
.hlock{display:inline-block;position:relative;width:13px;height:10px;border:2px solid #586772;border-radius:2px;margin-left:2px;transition:border-color .2s,background .2s;flex:none}
.hlock::before{content:'';position:absolute;left:1px;top:-8px;width:7px;height:7px;border:2px solid #586772;border-bottom:none;border-radius:5px 5px 0 0;box-sizing:border-box}
.hlock.on{border-color:#3ddba9;background:rgba(61,219,169,.16)}
.hlock.on::before{border-color:#3ddba9}
.topbtns{display:flex;align-items:center;gap:8px;flex-shrink:0}
.tbtn{height:48px;min-width:62px;padding:0 14px;border-radius:24px;background:linear-gradient(180deg,#3d4650,#29313a);color:#f0f5f7;border:1px solid #4d5964;font-weight:800;font-size:15px;cursor:pointer;box-shadow:0 3px 0 rgba(0,0,0,.32),inset 0 1px 0 rgba(255,255,255,.09);letter-spacing:.4px}
.tbtn.small{min-width:42px;padding:0 9px;font-size:11px}
.tbtn.round{width:50px;min-width:50px;height:50px;padding:0;border-radius:50%;font-size:21px;display:flex;align-items:center;justify-content:center}
.tbtn svg{width:22px;height:22px;display:block}
.tbtn.menu{width:46px;min-width:46px;height:48px;padding:0;border-radius:13px;font-size:21px;line-height:1;display:flex;align-items:center;justify-content:center}
.tbtn.active{background:linear-gradient(180deg,#2f958a,#1d615c);border-color:#52d6c8;color:#f4fffc;box-shadow:0 0 0 1px rgba(73,215,196,.3),0 3px 0 rgba(0,0,0,.32)}
.tbtn.power.active{background:linear-gradient(180deg,#2c7b73,#1f5550);border-color:#49e4b6;color:#69f2c6;box-shadow:0 0 12px rgba(62,221,170,.42),0 3px 0 rgba(0,0,0,.32)}
.tbtn.t1k.active{background:linear-gradient(180deg,#cf4141,#932424);border-color:#ff8580;color:#ffe9e9}
.main{max-width:560px;margin:0 auto;padding:0 14px 30px}
.indicators{display:flex;justify-content:center;gap:26px;font-size:13px;font-weight:800;letter-spacing:1.1px;color:#84929b;margin:5px 0 12px}
.ind{display:inline-flex;align-items:center;gap:8px;white-space:nowrap}
.ind i{display:inline-block;width:11px;height:11px;border-radius:50%;background:#4d5861;box-shadow:inset 0 4px 5px rgba(0,0,0,.55)}
#indSRV.on{color:#f2f8f9}#indSRV.on i{background:#38d8a7;box-shadow:0 0 9px rgba(56,216,167,.7)}
#indTX.on{color:#f2f8f9}#indTX.on i{background:#ff5252;box-shadow:0 0 9px rgba(255,82,82,.7)}
#indRX.on{color:#f2f8f9}#indRX.on i{background:#4be08e;box-shadow:0 0 9px rgba(75,224,142,.7)}
#indSCAN.on{color:#f2f8f9}#indSCAN.on i{background:#f0b83f;box-shadow:0 0 9px rgba(240,184,63,.7)}
.status{position:relative;background:linear-gradient(180deg,#126b4e 0%,#0a4432 55%,#0a2a20 100%);border:2px solid #070c0d;border-radius:18px;padding:18px 20px 18px;box-shadow:0 8px 22px rgba(0,0,0,.35),inset 0 1px 0 rgba(255,255,255,.08)}
body.tx .status{background:linear-gradient(180deg,#6b1f1c 0%,#45120f 55%,#2b0c0b 100%);border-color:#1c0807;box-shadow:0 8px 22px rgba(0,0,0,.35),0 0 0 1px rgba(224,75,75,.25),inset 0 1px 0 rgba(255,255,255,.06)}
.status .row1{display:flex;justify-content:space-between;align-items:center;gap:10px;font-size:12px;font-weight:800;letter-spacing:.5px;color:#cdebe2}
.state{color:#d6f1e9}
body.tx .status .row1,body.tx .state{color:#f2cac6}
.status .chbox{display:flex;align-items:center;justify-content:center;gap:18px;margin:22px 0 8px}
.chside{font-size:14px;font-weight:800;color:#d0ede5;width:38px}
.chside:first-child{text-align:right}.chside:last-child{text-align:left}
#chText{font-size:100px;font-weight:900;line-height:.88;color:#f1fcf8;letter-spacing:-2px;min-width:78px;text-align:center}
body.tx .chside,body.tx #chText{color:#ffe3df}
.status .grp{text-align:center;font-size:24px;font-weight:800;letter-spacing:.8px;color:#f1fcf8;margin-top:6px}
body.tx .status .grp{color:#ffe3df}
.lock{display:inline-block;position:relative;width:11px;height:9px;border:2px solid #c6f2e5;border-radius:2px;margin-left:6px;vertical-align:middle;opacity:.45}
.lock::before{content:'';position:absolute;left:1px;top:-7px;width:5px;height:6px;border:2px solid #c6f2e5;border-bottom:none;border-radius:4px 4px 0 0;box-sizing:border-box}
.lock.on{opacity:1}
body.tx .lock,body.tx .lock::before{border-color:#ffd6d2}
.idline{text-align:center;font-size:13px;font-weight:700;letter-spacing:.4px;color:#dbf2ec;margin-top:16px}
.srvline{text-align:center;font-size:13px;font-weight:600;color:#c3e8de;margin-top:8px;word-break:break-all}
.lastline{text-align:center;font-size:13px;font-weight:700;color:#dbf2ec;margin-top:20px;min-height:18px}
body.tx .idline,body.tx .srvline,body.tx .lastline{color:#f4d2ce}
.micline{display:flex;align-items:center;gap:9px;margin-top:18px;font-size:11px;font-weight:700;letter-spacing:.8px;color:#c9ebe1}
body.tx .micline{color:#f2cbc7}
.micbar{flex:1;display:flex;gap:3px;height:14px}
.seg{flex:1;border-radius:2px;background:rgba(0,0,0,.35);transition:background .12s}
.seg.on{background:#9ef1df}
body.tx .seg.on{background:#ffb7b1}
.sidetab{position:absolute;top:108px;width:48px;height:150px;padding:0;border:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:9px;background:linear-gradient(180deg,#38a4a3,#1e7072);color:#f4fffd;font-size:12px;font-weight:800;letter-spacing:.6px;cursor:pointer;touch-action:none;user-select:none;z-index:2;box-shadow:0 3px 10px rgba(0,0,0,.35);font-family:inherit}
.sidetab.left{left:-15px;border-radius:0 30px 30px 0}
.sidetab.right{right:-15px;border-radius:30px 0 0 30px}
.sidetab svg{width:22px;height:22px;display:block}
body.tx .sidetab{background:linear-gradient(180deg,#e45656,#b62f2f)}
.sidetab:active{filter:brightness(1.16)}
.chrow{display:flex;align-items:center;justify-content:center;gap:12px;margin:20px 0 14px}
.chevbtn{flex:1 1 80px;max-width:150px;height:66px;border-radius:14px;background:linear-gradient(180deg,#424c56,#29313a);border:1px solid #4f5a65;color:#f2f6f8;cursor:pointer;display:flex;align-items:center;justify-content:center;box-shadow:0 3px 0 rgba(0,0,0,.32),inset 0 1px 0 rgba(255,255,255,.08)}
.chevbtn svg{width:34px;height:24px;display:block}
.knobwrap{display:flex;justify-content:center;flex:none}
.knob{position:relative;width:172px;height:172px;border-radius:50%;background:radial-gradient(circle at 50% 38%,#535e67 0%,#3a434c 44%,#232b32 78%,#151b20 100%);border:2px solid #5c6873;box-shadow:0 6px 16px rgba(0,0,0,.5),inset 0 3px 8px rgba(255,255,255,.14),inset 0 -5px 10px rgba(0,0,0,.4);cursor:grab;user-select:none;touch-action:none}
.knobc{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;font-size:10px;font-weight:700;color:#c7d4dc;letter-spacing:.5px;pointer-events:none;text-align:center;z-index:2}
.knobc div:last-child{font-size:19px;font-weight:800;color:#f0ba4e;margin-top:4px}
.ptr{position:absolute;left:50%;top:9px;width:6px;height:22px;margin-left:-3px;background:#feba24;border-radius:2px;transform-origin:50% 77px;box-shadow:0 0 6px rgba(254,186,36,.45);z-index:3}
.knobticks{position:absolute;inset:-17px;pointer-events:none}
.knobticks i{position:absolute;left:50%;top:0;width:5px;height:10px;margin-left:-2.5px;border-radius:1px;background:#8b98a2;transform-origin:50% 103px}
.knobin{position:absolute;left:26px;top:26px;right:26px;bottom:26px;border-radius:50%;border:1px solid #5f6b75;background:radial-gradient(circle at 50% 32%,#48535d,#2c343c 72%);pointer-events:none}
.sr{position:absolute;width:1px;height:1px;padding:0;margin:-1px;overflow:hidden;clip:rect(0,0,0,0);white-space:nowrap;border:0}
.btnrow{display:flex;gap:12px;margin:4px 0 12px}
.bigbtn{flex:1;min-height:70px;border-radius:14px;background:linear-gradient(180deg,#434d57,#2a323a);border:1px solid #505b66;color:#f2f6f8;cursor:pointer;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:2px;box-shadow:0 3px 0 rgba(0,0,0,.32),inset 0 1px 0 rgba(255,255,255,.08);font-family:inherit}
.bigbtn b{font-size:16px;font-weight:800;letter-spacing:2px}
.bigbtn small{font-size:9px;color:#99a8b0;font-weight:600;letter-spacing:.2px}
.bigbtn.active{border-color:#39e0c2;color:#eafffb;box-shadow:0 0 0 1px rgba(57,224,194,.45),0 3px 0 rgba(0,0,0,.32)}
.cellsrow{display:flex;gap:7px;margin-top:0}
.cellbtn{flex:1;min-width:0;height:104px;padding:11px 2px 8px;text-align:center;cursor:pointer;border-radius:14px;background:linear-gradient(180deg,#48525d,#2c343c);border:1px solid #57636e;color:#f0f5f7;box-shadow:0 3px 0 rgba(0,0,0,.28),inset 0 1px 0 rgba(255,255,255,.06)}
.cellbtn .m{font-size:17px;font-weight:800;letter-spacing:.3px}
.cellbtn .g{font-size:10px;color:#c1ced4;margin-top:16px;line-height:1.25;word-break:break-word}
.cellbtn .ch{font-size:9px;color:#98a7af;margin-top:2px}
.cellbtn.active{border:2px solid #dca841;background:linear-gradient(180deg,#463823,#211b12);color:#ffd27a}
.cellbtn.active .g{color:#e3c68f}
.cellbtn.active .ch{color:#c0a97a}
.pttwrap{margin-top:14px}
.pttbig{width:100%;min-height:150px;border-radius:22px;padding:18px 14px 14px;background:linear-gradient(180deg,#3aacab 0%,#248a88 45%,#1a6f6e 100%);border:1px solid #4ac9c2;color:#f5fffd;cursor:pointer;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:7px;box-shadow:0 6px 16px rgba(0,0,0,.35),inset 0 1px 0 rgba(255,255,255,.16);touch-action:none;user-select:none;font-family:inherit}
.pttmain{display:flex;align-items:center;justify-content:center;gap:12px;font-size:27px;font-weight:900;letter-spacing:2px}
.pttmain svg{width:30px;height:30px;display:block}
.ptthint{font-size:12px;font-weight:600;color:#d7f4f0;letter-spacing:.2px;text-align:center}
body.tx .pttbig,.pttbig.on{background:linear-gradient(180deg,#ea5858 0%,#d43c3c 50%,#bd2222 100%);border-color:#ff817b;box-shadow:0 6px 16px rgba(0,0,0,.35),0 0 18px rgba(232,80,80,.35),inset 0 1px 0 rgba(255,255,255,.16)}
.pttbig:active{filter:brightness(1.12)}
.drawer{width:400px;flex:0 0 400px;height:100vh;position:sticky;top:0;overflow-y:auto;background:#171d23;border-left:1px solid #2a343d;padding:14px;box-sizing:border-box}
body.panel-hidden .drawer{display:none}
@media (max-width:1000px){
.drawer{position:fixed;top:0;right:0;width:min(400px,94vw);transform:translateX(105%);transition:transform .2s;display:block;z-index:20;box-shadow:-6px 0 24px rgba(0,0,0,.45)}
.drawer.open{transform:translateX(0)}
body.panel-hidden .drawer{display:block}
}
.drawerhead{display:flex;justify-content:space-between;align-items:center;font-size:15px;letter-spacing:1px;color:#d9f1ea;margin-bottom:10px}
.closebtn{background:#1c242b;border:1px solid #2f3b45;color:#dce8e6;border-radius:8px;padding:4px 12px;cursor:pointer;font-size:16px}
.sect{background:#1c232a;border:1px solid #2c3741;border-radius:12px;padding:10px;margin-bottom:10px}
.stitle{font-size:10px;letter-spacing:1px;color:#8ea0ab;margin-bottom:6px}
.srow{display:flex;justify-content:space-between;font-size:11px;color:#a9b8bf;margin-bottom:4px}
input{width:100%;background:#232c34;border:1px solid #34414c;color:#e8f1f3;border-radius:8px;padding:8px 10px;margin-bottom:6px;font-size:13px}
button.wide{width:100%;background:#232c34;border:1px solid #34414c;color:#e8f1f3;border-radius:8px;padding:9px 10px;margin-bottom:6px;font-size:13px;cursor:pointer}
.green{width:100%;background:#177f6c;border:1px solid #1fa48c;color:#eafff9;font-weight:700;border-radius:8px;padding:9px 10px;cursor:pointer;margin-top:2px}
.eqrow,.minibtnrow{display:flex;gap:5px;flex-wrap:wrap}
.eqbtn,.minibtn{flex:1;padding:7px 4px;font-size:10px;font-weight:700;border-radius:7px;background:#232c34;border:1px solid #34414c;color:#a9bcc6;cursor:pointer}
.eqbtn.active,.minibtn.active{background:#177f6c;border-color:#1fa48c;color:#eafff9}
.two{display:flex;gap:6px}
.toast{position:fixed;left:50%;bottom:22px;transform:translateX(-50%);background:#1c4d45;color:#e8fffa;padding:9px 14px;border-radius:9px;font-size:12px;opacity:0;transition:opacity .2s;pointer-events:none;z-index:30;max-width:90%;text-align:center}
.toast.show{opacity:1}
body.light .app{background:#eef3f2;background-image:none}
body.light .logo{color:#182221}
body.light .ver{color:#637571}
body.light .hlock,body.light .hlock::before{border-color:#849792}
body.light .hlock.on{border-color:#118d70}
body.light .hlock.on::before{border-color:#118d70}
body.light .tbtn,body.light .chevbtn,body.light .bigbtn,body.light .cellbtn{background:#ffffff;border-color:#cfdbd9;color:#182221;box-shadow:0 2px 0 rgba(0,0,0,.08)}
body.light .tbtn.active,body.light .bigbtn.active{background:#177f6c;border-color:#1fa48c;color:#eafff9}
body.light .tbtn.power.active{background:#d8f3eb;border-color:#177f6c;color:#0f6f5a;box-shadow:none}
body.light .tbtn.t1k.active{background:#fde2e2;border-color:#d33b3b;color:#a41f1f}
body.light .indicators{color:#7b8b87}
body.light .ind i{background:#c3d1ce}
body.light .ind.on{color:#182221}
body.light .status{background:linear-gradient(180deg,#e8f7f1,#d0ece3);border-color:#a5cbc0;box-shadow:0 6px 18px rgba(0,0,0,.08);color:#123c34}
body.light.tx .status{background:linear-gradient(180deg,#ffe7e5,#fbd2cf);border-color:#e6a4a0}
body.light .status .row1,body.light .state,body.light .idline,body.light .srvline,body.light .lastline,body.light .micline,body.light .chside,body.light .status .grp,body.light #chText{color:#123c34}
body.light.tx .status .row1,body.light.tx .state,body.light.tx .idline,body.light.tx .srvline,body.light.tx .lastline,body.light.tx .micline,body.light.tx .chside,body.light.tx #chText,body.light.tx .status .grp{color:#8f1f1f}
body.light .lock,body.light .lock::before{border-color:#2a6b60}
body.light.tx .lock,body.light.tx .lock::before{border-color:#8f1f1f}
body.light .seg{background:#b9d7ce}
body.light .seg.on{background:#128a6f}
body.light.tx .seg.on{background:#c0392b}
body.light .sidetab{background:linear-gradient(180deg,#3aa6a4,#227c7d)}
body.light.tx .sidetab{background:linear-gradient(180deg,#d94b4b,#b62f2f)}
body.light .cellbtn.active{background:#f6e7c8;border-color:#c99a45;color:#7a5410}
body.light .cellbtn.active .g,body.light .cellbtn.active .ch{color:#7a5410}
body.light .pttbig{background:linear-gradient(180deg,#3cb4b0,#228886);border-color:#177f6c;color:#fff;box-shadow:0 4px 12px rgba(0,0,0,.12)}
body.light.tx .pttbig,body.light .pttbig.on{background:linear-gradient(180deg,#d94b4b,#b62f2f);border-color:#c0392b;color:#fff;box-shadow:0 4px 12px rgba(192,57,43,.25)}
body.light .drawer,body.light .sect{background:#ffffff;border-color:#cfdbd9;color:#182221}
body.light .drawerhead,body.light .stitle,body.light .srow{color:#5b6f6b}
body.light input,body.light button.wide,body.light .eqbtn,body.light .minibtn{background:#f2f6f5;border-color:#cfdbd9;color:#182221}
body.light .eqbtn.active,body.light .minibtn.active{background:#177f6c;border-color:#1fa48c;color:#eafff9}
body.light .closebtn{background:#f2f6f5;border-color:#cfdbd9;color:#182221}
.tbtn:active,.chevbtn:active,.bigbtn:active,.cellbtn:active,.pttbig:active,.sidetab:active,.eqbtn:active,.minibtn:active,button.wide:active,.green:active,.closebtn:active{filter:brightness(1.15)}
body.light .tbtn:active,body.light .chevbtn:active,body.light .bigbtn:active,body.light .cellbtn:active,body.light .pttbig:active,body.light .sidetab:active,body.light .eqbtn:active,body.light .minibtn:active,body.light button.wide:active,body.light .green:active,body.light .closebtn:active{background:#bfe8de;border-color:#177f6c;color:#0d3a31;filter:none}
@media (min-width:1001px){
html{background:#ffffff}
body,body.light{background:#ffffff}
body{padding:20px}
.app{max-width:1020px;margin:0 auto;min-height:calc(100vh - 40px);border:1px solid #223231;border-radius:22px;overflow:hidden;box-shadow:0 12px 36px rgba(0,0,0,.18)}
body.panel-hidden .app{max-width:620px}
body.light .app{background:#eef3f2;border-color:#cfdbd9}
.drawer{position:static;height:auto;flex:0 0 380px;width:380px}
}
@media (max-width:600px){
.topbar{padding:12px 12px 2px}
.logo{font-size:20px;gap:6px}
.ver{font-size:11px}
.topbtns{gap:5px}
.tbtn{height:42px;min-width:52px;padding:0 11px;font-size:13px;border-radius:21px}
.tbtn.small{min-width:36px;padding:0 7px;font-size:10px}
.tbtn.round{width:42px;min-width:42px;height:42px;font-size:18px}
.tbtn.menu{width:38px;min-width:38px;height:42px;font-size:19px;border-radius:11px}
.main{padding:0 10px 24px}
.indicators{gap:14px;font-size:11px;letter-spacing:.7px}
.ind{gap:5px}.ind i{width:9px;height:9px}
.status{padding:16px 14px 14px;border-radius:16px}
.status .row1{font-size:11px}
.status .chbox{gap:12px;margin:16px 0 4px}
#chText{font-size:76px;min-width:60px}
.chside{font-size:12px;width:32px}
.status .grp{font-size:20px}
.idline,.srvline,.lastline{font-size:12px}
.micline{font-size:10px;gap:6px;margin-top:14px}
.micbar{height:12px;gap:2px}
.sidetab{top:90px;width:40px;height:116px;font-size:10px;gap:6px}
.sidetab svg{width:19px;height:19px}
.sidetab.left{left:-10px;border-radius:0 24px 24px 0}
.sidetab.right{right:-10px;border-radius:24px 0 0 24px}
.chrow{gap:8px;margin:16px 0 12px}
.chevbtn{height:56px;border-radius:12px}
.chevbtn svg{width:28px;height:20px}
.btnrow{gap:8px;margin-bottom:10px}
.bigbtn{min-height:62px}.bigbtn b{font-size:14px}
.cellsrow{gap:4px}
.cellbtn{height:92px;padding:9px 1px 6px;border-radius:12px}
.cellbtn .m{font-size:14px}
.cellbtn .g{font-size:8px;margin-top:11px}
.cellbtn .ch{font-size:8px}
.pttwrap{margin-top:12px}
.pttbig{min-height:126px;border-radius:18px;padding:14px 10px 12px}
.pttmain{font-size:23px;gap:10px}
.pttmain svg{width:26px;height:26px}
.ptthint{font-size:10px}
.drawer{padding:10px}
}
.modal{position:fixed;inset:0;background:rgba(0,0,0,.58);display:none;align-items:center;justify-content:center;z-index:50;padding:16px}
.modal.open{display:flex}
.whoWin{width:min(430px,94vw);max-height:80vh;display:flex;flex-direction:column;background:linear-gradient(180deg,#202931,#151b21);border:1px solid #43515e;border-radius:18px;box-shadow:0 16px 42px rgba(0,0,0,.55);padding:14px;color:#eaf1f4}
.whoHead{display:flex;justify-content:space-between;align-items:center;gap:10px;margin-bottom:4px}
.whoTitle{font-size:16px;font-weight:900;letter-spacing:1px;color:#f2f7f9}
.whoSub{font-size:11px;color:#9fb0ba;margin-bottom:10px}
.whoList{overflow-y:auto;display:flex;flex-direction:column;gap:7px;max-height:52vh}
.whoItem{display:flex;align-items:center;gap:10px;background:#1c252d;border:1px solid #303c47;border-radius:11px;padding:9px 10px}
.whoItem.self{border-color:#dca841}
.whoNum{min-width:34px;height:30px;border-radius:8px;display:flex;align-items:center;justify-content:center;background:linear-gradient(180deg,#2f968c,#1d615d);color:#f2fffd;font-size:12px;font-weight:800}
.whoMain{flex:1;min-width:0}
.whoName{font-size:13px;font-weight:800;color:#eef5f7;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.whoMeta{font-size:10px;color:#93a5af;margin-top:2px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.whoBadge{font-size:9px;font-weight:800;color:#ffd6d2;background:rgba(214,68,67,.22);border:1px solid rgba(236,90,88,.55);border-radius:7px;padding:2px 5px}
.whoEmpty{font-size:12px;color:#9fb0ba;text-align:center;padding:16px 6px}
.whoFoot{display:flex;gap:8px;margin-top:12px}
.whoBtn{flex:1;border-radius:10px;padding:9px 10px;font-size:12px;font-weight:700;cursor:pointer;background:linear-gradient(180deg,#394550,#252e37);border:1px solid #4e5f6c;color:#eef5f7;font-family:inherit}
.whoBtn.primary{background:linear-gradient(180deg,#329c90,#1e6a65);border-color:#48c9bd}
body.light .whoWin{background:linear-gradient(180deg,#ffffff,#f1f6f5);border-color:#cfdbd9;color:#182221}
body.light .whoTitle,body.light .whoName{color:#182221}
body.light .whoSub,body.light .whoMeta,body.light .whoEmpty{color:#5b6f6b}
body.light .whoItem{background:#f5f9f8;border-color:#d6e1df}
body.light .whoBtn{background:#f2f6f5;border-color:#cfdbd9;color:#182221}
body.light .whoBtn.primary{background:#177f6c;border-color:#1fa48c;color:#eafff9}
.tbtn.full{width:46px;min-width:46px;height:48px;padding:0;border-radius:13px;display:flex;align-items:center;justify-content:center}
.tbtn.full svg{width:20px;height:20px}
@media (max-width:600px){
 .tbtn.full{width:40px;min-width:40px;height:42px;border-radius:11px}
 .tbtn.full svg{width:17px;height:17px}
}
@media (max-width:400px){
 .topbar{gap:6px;padding:10px 8px 2px}
 .logo{font-size:16px;gap:5px}
 .topbtns{gap:3px}
 .tbtn{height:38px;min-width:40px;padding:0 8px;font-size:12px}
 .tbtn.small{min-width:30px;padding:0 4px;font-size:9px}
 .tbtn.round,.tbtn.full{width:36px;min-width:36px;height:38px}
 .tbtn.full svg{width:16px;height:16px}
 .tbtn.menu{width:34px;min-width:34px;height:38px;font-size:18px}
}
@media (max-width:700px){
 html,body{width:100%;height:100%;overflow:hidden;overscroll-behavior:none}
 body{position:relative}
 .app{position:relative;height:100vh;height:100dvh;min-height:0;align-items:stretch;overflow:hidden}
 .mainarea{width:100%;height:100vh;height:100dvh;display:flex;flex-direction:column;overflow:hidden;transform-origin:top left}
 .topbar{flex:none;width:100%;max-width:none}
 .main{flex:1 1 auto;min-height:0;width:100%;max-width:none;display:flex;flex-direction:column;justify-content:space-between;padding-bottom:8px}
 .drawer{height:100vh;height:100dvh}
 .whoWin{max-height:92dvh}
}
</style></head><body>
<div class="app"><div class="mainarea">
<header class="topbar">
  <div><div class="logo">PMR ESP32 RADIO<span id="lockMark" class="hlock"></span></div><div class="ver" id="ver">v4.7.3</div></div>
  <div class="topbtns">
    <button id="btn2m" class="tbtn" onclick="toggle2M()">2M</button>
    <button id="btn1k" class="tbtn small t1k" onclick="toneTest()">1k</button>
    <button id="btnPower" class="tbtn round power" onclick="togglePower()" aria-label="Питание"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"><path d="M12 3v9"/><path d="M6.2 6.6a8 8 0 1 0 11.6 0"/></svg></button>
    <button id="btnFull" class="tbtn full" type="button" onclick="toggleFull()" aria-label="Во весь экран" title="Во весь экран"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"><path d="M8 3H3v5"/><path d="M3 3l6 6"/><path d="M16 3h5v5"/><path d="M21 3l-6 6"/><path d="M8 21H3v-5"/><path d="M3 21l6-6"/><path d="M16 21h5v-5"/><path d="M21 21l-6-6"/></svg></button>
    <button class="tbtn menu" onclick="toggleSettings()">&#9776;</button>
  </div>
</header>
<main class="main">
  <div class="indicators"><span class="ind" id="indSRV"><i></i>СЕРВЕР</span><span class="ind" id="indTX"><i></i>TX</span><span class="ind" id="indRX"><i></i>RX</span><span class="ind" id="indSCAN"><i></i>SCAN</span></div>
  <section class="status">
    <button class="sidetab left" type="button" onpointerdown="pttDown(event)" onpointerup="pttUp(event)" onpointerleave="pttUp(event)" ondblclick="pttDbl()"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="2" width="6" height="12" rx="3"/><path d="M5 11a7 7 0 0 0 14 0"/><path d="M12 18v3"/><path d="M8 21h8"/></svg><span>PTT</span></button>
    <button class="sidetab right" type="button" onpointerdown="pttDown(event)" onpointerup="pttUp(event)" onpointerleave="pttUp(event)" ondblclick="pttDbl()"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="2" width="6" height="12" rx="3"/><path d="M5 11a7 7 0 0 0 14 0"/><path d="M12 18v3"/><path d="M8 21h8"/></svg><span>PTT</span></button>
    <div class="row1"><span id="stateText" class="state">&#9660; ОЖИДАНИЕ</span><span id="inChannel">В КАНАЛЕ: —</span></div>
    <div class="chbox"><span class="chside">CH</span><span id="chText">5</span><span class="chside">PMR</span></div>
    <div class="grp"><span id="groupBig">ГРУППА 145000</span><span class="lock" id="grpLock"></span></div>
    <div class="idline" id="myId">ВЫ: 26010</div>
    <div class="srvline" id="srvLine">—</div>
    <div class="lastline" id="lastLine">Связь с сервером</div>
    <div class="micline"><span>MIC</span><div id="micBar" class="micbar"></div><span id="dbText">-40dB</span></div>
  </section>
  <div class="chrow">
    <button class="chevbtn" type="button" onclick="stepGroup(-1)" aria-label="Меньше"><svg viewBox="0 0 32 20" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"><path d="M4 5l12 11L28 5"/></svg></button>
    <div class="knobwrap"><div id="knob" class="knob"><div id="knobTicks" class="knobticks"></div><div class="knobin"></div><div id="knobPtr" class="ptr"></div><div class="knobc"><div>ГРОМКОСТЬ</div><div id="volVal">52 %</div></div></div></div>
    <button class="chevbtn" type="button" onclick="stepGroup(1)" aria-label="Больше"><svg viewBox="0 0 32 20" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"><path d="M4 15L16 4l12 11"/></svg></button>
  </div>
  <span id="grpSmall" class="sr">ГРУППА 145000</span>
  <div class="btnrow">
    <button id="scanBtn" class="bigbtn" type="button" onclick="toggleScan()"><b>SCAN</b><small id="scanSub">ячейки M1–M5</small></button>
    <button class="bigbtn" type="button" onclick="showWho()"><b>КТО</b><small id="whoSub">в канале: —</small></button>
  </div>
  <div class="cellsrow" id="cellsRow"></div>
  <div class="pttwrap"><button id="pttBtn" class="pttbig" type="button" onpointerdown="pttDown(event)" onpointerup="pttUp(event)" onpointerleave="pttUp(event)" ondblclick="pttDbl()"><span class="pttmain"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="2" width="6" height="12" rx="3"/><path d="M5 11a7 7 0 0 0 14 0"/><path d="M12 18v3"/><path d="M8 21h8"/></svg><span id="pttLabel">PTT</span></span><span class="ptthint">Удерживайте · двойной тап — постоянно</span></button></div>
</main>
</div>
<aside id="drawer" class="drawer">
<div class="drawerhead"><b>НАСТРОЙКИ</b><button class="closebtn" onclick="toggleSettings()">&#215;</button></div>
<div class="sect" id="authSect"><div class="stitle">ВХОД НА СЕРВЕР</div><div style="font-size:10px;color:#8fa19f;margin-bottom:6px;line-height:1.35">Логин и пароль выдаёт администратор PMR Radio+ (krik@bee-network.ru). Для нового сервера адрес по умолчанию: pmr-1.bee-network.ru (резервный pmr-2.bee-network.ru). В предыдущих материалах встречается example.com.</div><input id="authLogin" type="text" maxlength="32" placeholder="Логин" autocomplete="off"><input id="authPassword" type="password" maxlength="64" placeholder="Пароль" autocomplete="off"><div class="srow"><span>Данные входа</span><span id="authStatus">не введены</span></div><button class="green" type="button" onclick="saveAuth()">Сохранить и выйти</button><div style="font-size:10px;color:#7f918e;margin-top:6px;line-height:1.35">Логин и пароль сохраняются на устройстве; защищённый вход PMR 1.100+ в этой версии пока не выполняется.</div></div>
<div class="sect" id="regSect"><div class="stitle">РЕГИСТРАЦИЯ</div><div style="font-size:10px;color:#8fa19f;margin-bottom:6px;line-height:1.35">Ручная регистрация администратором. Заполните имя, e-mail, город, позывной и код из письма (если есть). Нажмите «Отправить письмо администратору» — откроется почтовый клиент с готовым письмом на rw6hhl@mail.ru. Проверьте данные и отправьте письмо. После решения администратора логин и пароль придут на ваш e-mail.</div><input id="regName" type="text" maxlength="60" placeholder="Имя или ФИО" autocomplete="off"><input id="regEmail" type="email" maxlength="95" placeholder="Адрес электронной почты" autocomplete="off"><input id="regCity" type="text" maxlength="48" placeholder="Город" autocomplete="off"><input id="regCallsign" type="text" maxlength="19" placeholder="Позывной" autocomplete="off"><input id="regCode" type="text" maxlength="16" placeholder="Код из письма (если есть)" autocomplete="off"><div class="srow"><span>Заявка</span><span id="regStatus">не сохранена</span></div><button class="green" type="button" onclick="saveReg()">Отправить письмо администратору</button><div style="font-size:10px;color:#7f918e;margin-top:6px;line-height:1.35">Письмо отправляется из вашего почтового клиента. Заявка также сохраняется на устройстве. Если почтовый клиент не открылся, напишите на rw6hhl@mail.ru с теми же данными.</div></div>
<div class="sect"><div class="stitle">ОФОРМЛЕНИЕ</div><button class="wide" id="btnFull2" type="button" onclick="toggleFull()">Во весь экран</button><button class="wide" id="themeBtn" onclick="toggleTheme()">Тема: тёмная</button></div>
  <div class="sect"><div class="srow"><span>ГРОМКОСТЬ</span><span id="volVal2">50 %</span></div><input id="volSlider" type="range" min="0" max="100" value="50" oninput="setVolume(this.value)" onchange="saveVolume()"></div>
  <div class="sect"><div class="stitle">УСИЛЕНИЕ</div>
    <div style="font-size:11px;color:#7e918e;margin-bottom:4px;">Микрофон, ×</div><input id="micGain" type="number" step="0.1" min="0" max="10" value="0">
    <div style="font-size:11px;color:#7e918e;margin-bottom:4px;">УНЧ, ×</div><input id="umzGain" type="number" step="0.1" min="0" max="10" value="0">
    <div style="font-size:10px;color:#6f817e;margin-bottom:6px;">0 — без усиления, 2.0 — усиление в 2 раза.</div>
    <button class="green" onclick="saveGain()">Сохранить усиление</button></div>
  <div class="sect"><div class="stitle">ЭКВАЛАЙЗЕР</div><div class="eqrow" id="eqRow"></div></div>
  <div class="sect"><div class="stitle">ЗАПИСЬ ЯЧЕЙКИ <span id="editCellLabel">M1</span></div>
    <div class="minibtnrow" id="editCellBtns"></div>
    <input id="eCellIp" placeholder="IP или домен">
    <input id="eCellIndex" type="number" placeholder="Группа (145000 или 0145000)">
    <input id="eCellCh" type="number" min="0" max="8" placeholder="Канал 0–8 (0 = R)">
    <div class="two"><input id="eCellPrm" type="number" placeholder="Порт 26010"><input id="eCellPrd" type="number" placeholder="Порт 15000"></div>
    <button class="green" onclick="saveCell()">Записать в ячейку</button></div>
  <div class="sect"><div class="stitle">СЕРВЕРНЫЙ СЛОТ <span id="editSrvLabel">S1</span></div>
    <div class="minibtnrow" id="editSrvBtns"></div>
    <input id="eSrvIp" placeholder="IP или домен">
    <div class="two"><input id="eSrvPrm" type="number" placeholder="Порт 26010"><input id="eSrvPrd" type="number" placeholder="Порт 15000"></div>
    <button class="green" onclick="saveServer()">Записать сервер</button></div>
  <div class="sect"><div class="stitle">WI-FI</div><div id="wifiInfo" style="font-size:11px;color:#8ea19e;margin-bottom:6px;"></div><button class="wide" onclick="scanAndConnect()">Подключиться к лучшей сети</button></div>
  <div class="sect"><div class="stitle">СЛУЖЕБНОЕ</div><button class="wide" onclick="rebootDevice()">Перезагрузить</button></div>
</aside></div>
<div id="toast" class="toast"></div>
<div id="whoModal" class="modal" onclick="if(event.target===this)closeWho()">
  <div class="whoWin" role="dialog" aria-modal="true" aria-label="Кто в канале">
    <div class="whoHead"><div class="whoTitle">КТО В КАНАЛЕ</div><button class="closebtn" type="button" onclick="closeWho()">&#215;</button></div>
    <div class="whoSub" id="whoSubtitle">Запрос списка участников…</div>
    <div class="whoList" id="whoList"><div class="whoEmpty">Загрузка…</div></div>
    <div class="whoFoot"><button class="whoBtn primary" type="button" onclick="refreshWho(true)">Обновить</button><button class="whoBtn" type="button" onclick="closeWho()">Закрыть</button></div>
  </div>
</div>
<script>
let S=null, editCell=0, editSrv=0, pttLatch=false, knobDrag=false, knobStartY=0, knobStartVol=50, knobLastSend=0, volHoldUntil=0, volLocal=50, authLoaded=false, regLoaded=false;
const EQN=['NORMAL','BASS','TREBLE','VOCAL','LOUD'];
const $=function(id){return document.getElementById(id);};
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');setTimeout(function(){t.classList.remove('show');},1800);}
let fitTimer=null;
function fitScreen(){
  const ma=document.querySelector('.mainarea'), main=document.querySelector('.main'), top=document.querySelector('.topbar');
  if(!ma||!main||!top)return;
  if(window.innerWidth>700){
    ma.style.transform='';ma.style.width='';ma.style.height='';ma.style.position='';ma.style.left='';ma.style.top='';ma.style.transformOrigin='';
    return;
  }
  const vw=window.innerWidth;
  const vv=window.visualViewport;
  const vh=Math.max(200,Math.round(vv?vv.height:window.innerHeight));
  ma.style.transform='none';ma.style.position='relative';ma.style.left='0';ma.style.top='0';
  ma.style.width='100%';ma.style.height='auto';
  const h1=top.offsetHeight+main.scrollHeight;
  if(!h1)return;
  let s=Math.min(1,(vh-2)/h1);
  if(s<0.999){
    ma.style.width=(vw/s)+'px';
    const h2=top.offsetHeight+main.scrollHeight;
    if(h2>0)s=Math.min(s,(vh-2)/h2);
    ma.style.width=(vw/s)+'px';
    ma.style.height=(vh/s)+'px';
    ma.style.position='absolute';
    ma.style.transformOrigin='top left';
    ma.style.transform='scale('+s+')';
  }else{
    ma.style.height=vh+'px';
  }
}
function syncFullBtn(){
  const on=!!(document.fullscreenElement||document.webkitFullscreenElement);
  const b=$('btnFull');if(b)b.classList.toggle('active',on);
  const b2=$('btnFull2');if(b2)b2.textContent=on?'Обычный режим':'Во весь экран';
}
function toggleFull(silent){
  const el=document.documentElement;
  const isFs=!!(document.fullscreenElement||document.webkitFullscreenElement);
  if(!isFs){
    const req=el.requestFullscreen||el.webkitRequestFullscreen;
    if(!req){if(!silent)toast('Браузер не поддерживает полноэкранный режим');return;}
    try{const p=req.call(el);if(p&&p.catch)p.catch(function(){});}catch(e){if(!silent)toast('Не удалось включить полноэкранный режим');}
  }else{
    const ex=document.exitFullscreen||document.webkitExitFullscreen;
    if(ex){try{const p=ex.call(document);if(p&&p.catch)p.catch(function(){});}catch(e){}}
  }
  setTimeout(function(){syncFullBtn();fitScreen();},150);
}
window.addEventListener('resize',function(){clearTimeout(fitTimer);fitTimer=setTimeout(fitScreen,80);});
window.addEventListener('orientationchange',function(){setTimeout(fitScreen,300);});
if(window.visualViewport){window.visualViewport.addEventListener('resize',function(){clearTimeout(fitTimer);fitTimer=setTimeout(fitScreen,80);});}
document.addEventListener('fullscreenchange',function(){syncFullBtn();setTimeout(fitScreen,120);});
document.addEventListener('webkitfullscreenchange',function(){syncFullBtn();setTimeout(fitScreen,120);});
(function(){
  if(window.innerWidth>700)return;
  function firstUp(){
    document.removeEventListener('pointerup',firstUp);
    if(!document.fullscreenElement&&!document.webkitFullscreenElement)toggleFull(true);
  }
  document.addEventListener('pointerup',firstUp);
})();
setTimeout(fitScreen,100);
window.addEventListener('load',fitScreen);
function toggleSettings(){if(window.innerWidth>1000){document.body.classList.toggle('panel-hidden');}else{$('drawer').classList.toggle('open');}}
function toggleTheme(){document.body.classList.toggle('light');const l=document.body.classList.contains('light');$('themeBtn').textContent='Тема: '+(l?'светлая':'тёмная');try{localStorage.setItem('pmrTheme',l?'light':'dark');}catch(e){}}
(function(){try{if(localStorage.getItem('pmrTheme')==='light'){document.body.classList.add('light');$('themeBtn').textContent='Тема: светлая';}}catch(e){}})();
(function(){let h='';for(let i=0;i<20;i++)h+='<span class="seg"></span>';$('micBar').innerHTML=h;})();
(function(){let h='';for(let i=0;i<5;i++)h+='<button class="eqbtn" onclick="setEQ('+i+')">'+EQN[i]+'</button>';$('eqRow').innerHTML=h;})();
(function(){let h='';for(let i=0;i<5;i++)h+='<div class="cellbtn" id="cellb'+i+'" onclick="selectCell('+i+')"><div class="m">M'+(i+1)+'</div><div class="g" id="cellg'+i+'">—</div><div class="ch" id="cellc'+i+'">—</div></div>';$('cellsRow').innerHTML=h;})();
(function(){let h='';for(let i=0;i<5;i++)h+='<button class="minibtn" id="ecb'+i+'" onclick="pickEditCell('+i+')">M'+(i+1)+'</button>';$('editCellBtns').innerHTML=h;h='';for(let i=0;i<5;i++)h+='<button class="minibtn" id="esb'+i+'" onclick="pickEditSrv('+i+')">S'+(i+1)+'</button>';$('editSrvBtns').innerHTML=h;})();
(function(){let h='';for(let i=0;i<33;i++)h+='<i style="transform:rotate('+(-135+i*8.4375)+'deg)"></i>';$('knobTicks').innerHTML=h;})();
function pickEditCell(n){editCell=n;$('editCellLabel').textContent='M'+(n+1);updateStatus();}
function pickEditSrv(n){editSrv=n;$('editSrvLabel').textContent='S'+(n+1);fetchT('/server_set?set='+n).then(function(){toast('Сервер S'+(n+1)+' применён');updateStatus();});}
function fetchT(u){return fetch(u,{cache:'no-store'}).then(function(r){return r.text();});}
function toggle2M(){fetchT('/mode2m?toggle=1').then(function(){updateStatus();});}
function togglePower(){fetchT('/power').then(function(){updateStatus();});}
function toggleScan(){fetchT('/scan_toggle').then(function(){updateStatus();});}
let whoTimer=null, whoReqAt=0, whoOpenAt=0;
function showWho(){openWho();}
function openWho(){
  const m=$('whoModal'); if(!m)return;
  whoOpenAt=Date.now();
  m.classList.add('open');
  $('whoList').innerHTML='<div class="whoEmpty">Запрос списка участников…</div>';
  $('whoSubtitle').textContent='Подключение к серверу…';
  refreshWho(true);
  if(whoTimer)clearInterval(whoTimer);
  whoTimer=setInterval(function(){refreshWho(false);},800);
}
function closeWho(){
  const m=$('whoModal'); if(m)m.classList.remove('open');
  if(whoTimer){clearInterval(whoTimer);whoTimer=null;}
}
function refreshWho(req){
  if(req){const now=Date.now();if(now-whoReqAt<700)return;whoReqAt=now;}
  fetch('/who'+(req?'?req=1':'?req=0'),{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){renderWho(d);}).catch(function(){$('whoSubtitle').textContent='Нет связи с устройством';});
}
function esc(s){return String(s).replace(/[&<>"']/g,function(c){return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c];});}
function renderWho(d){
  const list=$('whoList'); if(!list)return;
  const arr=(d&&d.entries)?d.entries:[];
  const waiting=(!d.hasData&&Date.now()-whoOpenAt<2500);
  let sub='Участников: '+arr.length;
  if(!d.link){sub='Связь с сервером выключена';}
  else if(waiting){sub='Ожидание ответа сервера…';}
  else if(!d.hasData){sub='Список не получен'+(d.clients>=0?' · в канале: '+d.clients:'');}
  else if(d.clients>=0){sub+=' · на сервере: '+d.clients;}
  $('whoSubtitle').textContent=sub;
  if(!arr.length){
    let msg='Список ещё не получен';
    if(d&&d.hasData){msg='В канале никого нет';}
    else if(!waiting){msg='Сервер не прислал список участников'+(d&&d.clients>=0?(' · в канале: '+d.clients):'');}
    list.innerHTML='<div class="whoEmpty">'+msg+'</div>';
    return;
  }
  let h='';
  for(let i=0;i<arr.length;i++){
    const e=arr[i];
    const title=e.self?'Вы (ID '+e.id+')':('ID '+e.id);
    const meta='Номер '+e.n+' · '+e.ip+':'+e.port+(e.cod?' · код '+e.cod:'');
    h+='<div class="whoItem'+(e.self?' self':'')+'"><div class="whoNum">'+(i+1)+'</div><div class="whoMain"><div class="whoName">'+esc(title)+'</div><div class="whoMeta">'+esc(meta)+'</div></div>'+(e.ban?'<span class="whoBadge">бан</span>':'')+'</div>';
  }
  list.innerHTML=h;
}
function toneTest(){fetchT('/tone').then(function(t){if(t==='OK'){$('btn1k').classList.add('active');document.body.classList.add('tx');$('stateText').textContent='▲ ПЕРЕДАЧА';}toast(t==='OK'?'Тест 1000 Гц · 5 с':'Связь с сервером выключена');});}
function applyVolumeLocal(v){v=Math.max(0,Math.min(100,Math.round(v)));volLocal=v;$('volVal').textContent=v+' %';$('volVal2').textContent=v+' %';$('volSlider').value=v;if(S)S.volume=v;drawKnob();}
function setVolume(v){applyVolumeLocal(v);volHoldUntil=Date.now()+900;fetch('/control?volume='+Math.round(v));}
function saveVolume(){volHoldUntil=Date.now()+900;fetch('/control?volume='+$('volSlider').value+'&save=1');}
function stepGroup(d){if(!S)return;fetch('/group?step='+d).then(function(r){return r.json();}).then(function(j){if(j.ok){if(S&&S.mode2m){toast('Группа '+j.group);}else{toast('Канал '+(j.channel===0?'R':j.channel));}updateStatus();}});}
function saveGain(){fetch('/control?save=1&micgain='+encodeURIComponent($('micGain').value)+'&umzgain='+encodeURIComponent($('umzGain').value)).then(function(){toast('Усиление сохранено');});}
function setEQ(e){fetch('/control?eq='+e+'&save=1').then(function(){updateStatus();});}
function saveCell(){const d={cell:editCell,ip:$('eCellIp').value.trim(),index:parseInt($('eCellIndex').value)||0,channel:(isNaN(parseInt($('eCellCh').value))?5:parseInt($('eCellCh').value)),port_prm:parseInt($('eCellPrm').value)||26010,port_prd:parseInt($('eCellPrd').value)||15000};fetch('/cell',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(d)}).then(function(r){return r.text();}).then(function(t){toast(t==='OK'?'Записано в M'+(editCell+1):'Ошибка: '+t);updateStatus();});}
function saveServer(){const d={server:editSrv,ip:$('eSrvIp').value.trim(),port_prm:parseInt($('eSrvPrm').value)||26010,port_prd:parseInt($('eSrvPrd').value)||15000};fetch('/server',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(d)}).then(function(r){return r.text();}).then(function(t){toast(t==='OK'?'Сервер S'+(editSrv+1)+' сохранён':'Ошибка: '+t);updateStatus();});}
function selectCell(n){editCell=n;for(let i=0;i<5;i++){const b=$('cellb'+i);if(b)b.classList.toggle('active',i===n);}fetchT('/cell_set?set='+n).then(function(){updateStatus();setTimeout(function(){if(S&&S.cells&&S.cells[n]){const c=S.cells[n];toast('M'+(n+1)+': группа '+c.grp+', канал '+(c.ch===0?'R':c.ch));}},350);});}
function selectServer(n){editSrv=n;fetchT('/server_set?set='+n).then(function(){updateStatus();});}
function saveAuth(){
  const l=$('authLogin').value.trim();
  const p=$('authPassword').value;
  if(!l){toast('Введите логин');return;}
  if(p.length===0){toast('Введите пароль');return;}
  fetch('/auth',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({login:l,password:p})}).then(function(r){return r.text();}).then(function(t){
    if(t==='OK'){$('authPassword').value='';toast('Логин и пароль сохранены');}
    else{toast('Ошибка: '+t);}
    updateStatus();
  }).catch(function(){toast('Нет связи с устройством');});
}
function saveReg(){
  const n=$('regName').value.trim(), e=$('regEmail').value.trim(), c=$('regCity').value.trim(), cs=$('regCallsign').value.trim(), k=$('regCode').value.trim();
  if(!n){toast('Введите имя');return;}
  if(!e){toast('Введите e-mail');return;}
  if(!cs){toast('Введите позывной');return;}
  const subject='Заявка на регистрацию PMR Radio+ — '+cs;
  let body='Заявка на регистрацию в PMR Radio+\r\n\r\nИмя: '+n+'\r\nE-mail: '+e+'\r\nГород: '+(c||'—')+'\r\nПозывной: '+cs;
  if(k)body+='\r\nКод из письма: '+k;
  body+='\r\n\r\nОтправлено с веб-страницы PMR ESP32.';
  const mailto='mailto:rw6hhl@mail.ru?subject='+encodeURIComponent(subject)+'&body='+encodeURIComponent(body);
  fetch('/register',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name:n,email:e,city:c,callsign:cs,code:k})}).catch(function(){});
  toast('Открывается почтовый клиент...');
  window.location.href=mailto;
}
function pttDown(e){if(pttLatch)return;fetchT('/ptt?state=1').then(function(){updateStatus();});}
function pttUp(e){if(pttLatch)return;fetchT('/ptt?state=0').then(function(){updateStatus();});}
function pttDbl(){pttLatch=!pttLatch;fetchT('/ptt?state='+(pttLatch?1:0)).then(function(){toast(pttLatch?'PTT зафиксирован':'PTT отпущен');updateStatus();});}
function scanAndConnect(){fetchT('/scan_connect').then(function(){toast('Подключение...');});}
function rebootDevice(){if(confirm('Перезагрузить устройство?')){fetch('/reboot',{method:'POST'}).then(function(){toast('Перезагрузка...');});}}
function drawKnob(){const v=S?S.volume:50;const ptr=$('knobPtr');if(ptr)ptr.style.transform='rotate('+(-135+v*2.7)+'deg)';}
const knob=$('knob');
function knobAngle(e){const r=knob.getBoundingClientRect();const cx=r.left+r.width/2,cy=r.top+r.height/2;return Math.atan2(e.clientX-cx,cy-e.clientY)*180/Math.PI;}
function knobVol(e){const a=knobAngle(e);return Math.max(0,Math.min(100,Math.round((a+135)/270*100)));}
knob.addEventListener('pointerdown',function(e){if(e.button!==undefined&&e.button!==0)return;knobDrag=true;knobLastSend=0;if(knob.setPointerCapture)knob.setPointerCapture(e.pointerId);const v=knobVol(e);applyVolumeLocal(v);volHoldUntil=Date.now()+900;fetch('/control?volume='+v);e.preventDefault();});
knob.addEventListener('pointermove',function(e){if(!knobDrag)return;const v=knobVol(e);applyVolumeLocal(v);volHoldUntil=Date.now()+900;const now=Date.now();if(now-knobLastSend>=90){knobLastSend=now;fetch('/control?volume='+v);}});
function knobEnd(e){if(!knobDrag)return;knobDrag=false;const v=volLocal;volHoldUntil=Date.now()+900;fetch('/control?volume='+v+'&save=1');}
knob.addEventListener('pointerup',knobEnd);
knob.addEventListener('pointercancel',knobEnd);
let knobWheelT=null;
knob.addEventListener('wheel',function(e){e.preventDefault();const v=Math.max(0,Math.min(100,Math.round(volLocal+(e.deltaY<0?2:-2))));applyVolumeLocal(v);volHoldUntil=Date.now()+900;fetch('/control?volume='+v);if(knobWheelT)clearTimeout(knobWheelT);knobWheelT=setTimeout(function(){fetch('/control?volume='+volLocal+'&save=1');},400);},{passive:false});
function setVal(id,v){const el=$(id);if(el&&document.activeElement!==el)el.value=v;}
function updateStatus(){fetch('/status',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){
  S=d;
  $('ver').textContent='v'+d.version;
  $('chText').textContent=(d.channel===0?'R':d.channel);
  $('groupBig').textContent='ГРУППА '+d.group;
  $('grpSmall').textContent='ГРУППА '+d.group;
  $('myId').textContent='ВЫ: '+d.port_prm;
  $('inChannel').textContent='В КАНАЛЕ: '+(d.clients>=0?d.clients:'—');
  const tx=d.ptt||d.tone;
  $('stateText').textContent=tx?'▲ ПЕРЕДАЧА':(d.rxActive?'▼ ПРИЁМ':'▼ ОЖИДАНИЕ');
  document.body.classList.toggle('tx',tx);
  $('btn2m').classList.toggle('active',d.mode2m);
  $('btn1k').classList.toggle('active',d.tone);
  $('btnPower').classList.toggle('active',d.link);
  $('pttBtn').classList.toggle('on',d.ptt);
  $('pttLabel').textContent=tx?'ГОВОРИТЕ':'PTT';
  $('indSRV').classList.toggle('on',!!d.registered);
  $('lockMark').classList.toggle('on',!!d.registered);
  $('grpLock').classList.toggle('on',!!d.registered);
  $('indTX').classList.toggle('on',tx);
  $('indRX').classList.toggle('on',d.rxActive);
  $('indSCAN').classList.toggle('on',d.scan);
  $('scanSub').textContent=d.mode2m?'группы 144000–146000':'ячейки M1–M5';
  $('whoSub').textContent='в канале: '+(d.clients>=0?d.clients:'—');
  $('srvLine').textContent=d.serverIp||'—';
  $('lastLine').textContent=d.registered?'Зарегистрирован на сервере':(d.link?'Подключение к серверу…':'Связь с сервером выключена');
  $('scanBtn').classList.toggle('active',d.scan);
  const segs=$('micBar').children;
  for(let i=0;i<segs.length;i++)segs[i].className='seg'+(i<d.mic?' on':'');
  $('dbText').textContent=(d.db<=-39.9?'-40':Math.round(d.db))+'dB';
  for(let i=0;i<d.cells.length;i++){const c=d.cells[i];const b=$('cellb'+i);if(!b)continue;b.classList.toggle('active',i===d.cell-1);$('cellg'+i).textContent='гр. '+c.grp;$('cellc'+i).textContent='канал '+(c.ch===0?'R':c.ch);}
  if(!knobDrag && Date.now()>volHoldUntil){volLocal=d.volume;$('volVal').textContent=d.volume+' %';$('volVal2').textContent=d.volume+' %';if(document.activeElement!==$('volSlider'))$('volSlider').value=d.volume;drawKnob();}
  const eqb=$('eqRow').children;
  for(let i=0;i<eqb.length;i++)eqb[i].classList.toggle('active',i===d.eq);
  if(document.activeElement!==$('micGain'))$('micGain').value=d.micGain;
  if(document.activeElement!==$('umzGain'))$('umzGain').value=d.umzGain;
  const ec=d.cells[editCell];
  if(ec){$('editCellLabel').textContent='M'+(editCell+1);setVal('eCellIp',ec.ip);setVal('eCellIndex',ec.grp);setVal('eCellCh',ec.ch);setVal('eCellPrm',ec.prm);setVal('eCellPrd',ec.prd);}
  for(let i=0;i<5;i++){const b=$('ecb'+i);if(b)b.classList.toggle('active',i===editCell);}
  const es=d.servers[editSrv];
  if(es){$('editSrvLabel').textContent='S'+(editSrv+1);setVal('eSrvIp',es.ip);setVal('eSrvPrm',es.prm);setVal('eSrvPrd',es.prd);}
  for(let i=0;i<5;i++){const b=$('esb'+i);if(b)b.classList.toggle('active',i===editSrv);}
  $('wifiInfo').textContent=(d.wifiConnected?'Wi-Fi: '+d.ssid+' ('+d.rssi+' dBm)':'Wi-Fi отключён')+' · IP: '+d.ip;
  if(!authLoaded){$('authLogin').value=d.authLogin||'';authLoaded=true;}
  const ast=$('authStatus');if(ast)ast.textContent=d.authSaved?'сохранены':'не введены';
  if(!regLoaded){$('regName').value=d.regName||'';$('regEmail').value=d.regEmail||'';$('regCity').value=d.regCity||'';$('regCallsign').value=d.regCallsign||'';regLoaded=true;}
  const rst=$('regStatus');if(rst)rst.textContent=d.regSaved?'сохранена':'не сохранена';
}).catch(function(){});}
updateStatus();
setTimeout(fitScreen,300);
setInterval(updateStatus,500);
</script></body></html>)PMR";
    return PAGE_HTML;
}

void handleRoot() {
    const char* page = getPageHtml();
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "text/html", String());
    const size_t total = strlen_P(page);
    const size_t chunk = 2048;
    for (size_t i = 0; i < total; i += chunk) {
        size_t n = total - i;
        if (n > chunk) n = chunk;
        server.sendContent_P(page + i, n);
        yield();
    }
    server.sendContent(String());
    server.setContentLength(CONTENT_LENGTH_NOT_SET);
}

// ============================================================================
// V4.6.1: ВЕБ-СЕРВЕР
// ============================================================================

void setupWebServer() {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/status", HTTP_GET, handleStatus);
    server.on("/who", HTTP_GET, handleWho);
    server.on("/auth", HTTP_POST, handleAuthSave);
    server.on("/register", HTTP_POST, handleRegisterSave);
    server.on("/control", HTTP_GET, handleControl);
    server.on("/cell_set", HTTP_GET, handleCellSet);
    server.on("/cell", HTTP_POST, handleCellSave);
    server.on("/server_set", HTTP_GET, handleServerSet);
    server.on("/server", HTTP_POST, handleServerSave);
    server.on("/group", HTTP_GET, handleGroup);
    server.on("/mode2m", HTTP_GET, handleMode2M);
    server.on("/scan_toggle", HTTP_GET, handleScanToggle);
    server.on("/ptt", HTTP_GET, handlePTT);
    server.on("/tone", HTTP_GET, handleTone);
    server.on("/power", HTTP_GET, handlePower);
    server.on("/wifi", HTTP_POST, handleWiFi);
    server.on("/scan", HTTP_GET, handleScan);
    server.on("/scan_connect", HTTP_GET, handleScanConnect);
    server.on("/ota_status", HTTP_GET, handleOTAStatus);
    server.on("/reset", HTTP_POST, handleReset);
    server.on("/reboot", HTTP_POST, handleReboot);
    server.onNotFound(handleNotFound);
    server.begin();
    Serial.println("Web server started on port 80");
}
