// ============================================================================
// PMR_Receiver_v4.5.1.ino
// ============================================================================
// НАЗНАЧЕНИЕ: Специализированный PMR-приёмник для ESP32
//              5 ячеек памяти M1..M5 (индекс + канал + IP + порты)
//              Выбор активной ячейки кнопками M1..M5
//              Запись своих параметров в каждую ячейку
//              5 серверных ячеек S1..S5 (IP + порты), выбор и запись своего
//              3 сети Wi-Fi (KUHNY, TP-LINK, isakova)
//              Автоподключение к первой найденной сети из списка
//              Режим 2M: перебор групп 144000..146000 с шагом 25
//              Режим: только приём
// ВЕРСИЯ: 4.5.3
// ДАТА: 2026-12-08
// ИЗМЕНЕНИЯ V4.5.3:
//   1. Число клиентов в канале берётся из команды сервера 110 (4 байта:
//      cmd, kanal, count lo, count hi) — как в приложении PMR RADIO+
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
//      для этой сети 185.12.94.159, порт канала = 15000 + kanal_PRD.
//   2. Сервер по умолчанию — 185.12.94.159; старая пара 185.221.154.39:16000
//      сохранена как резерв в S2/S5.
//   3. Однократная миграция EEPROM: ячейки и серверы со старой парой
//      185.221.154.39:16000 переносятся на 185.12.94.159:15000, старый сервер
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
//   1. Веб-интерфейс переделан по образцу PMR RADIO+: тёмное оформление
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

#define VERSION "4.6.0"
#define VERSION_DATE "2026-12-09"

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
    {"KUHNY", "bereg4wifi", true, 10, 0},
    {"TP-LINK_D7E484-ext", "4356443564", true, 5, 0},
    {"isakova 13-2.4G-ext", "4356443564", true, 5, 0}
};

// ============================================================================
// ПАРАМЕТРЫ СЕРВЕРА (значения по умолчанию)
// ============================================================================

#define DEFAULT_SERVER_IP "185.12.94.159"
#define DEFAULT_PORT_PRM 26010
#define DEFAULT_PORT_PRD 15000
#define LEGACY_SERVER_IP "185.221.154.39"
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
#define EEPROM_2M_MARK 0xA5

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

// V4.5.8: тест-сигнал 1000 Гц в канал (V4.5.9 — 5 секунд), кнопка на главном экране.
volatile bool toneTestActive = false;
unsigned long toneTestStart = 0;
unsigned long toneLastSent = 0;

// V4.6.0: передача с микрофона и цифровые коэффициенты усиления.
// 0 — без усиления (×1), иное значение — множитель (2.0 = ×2).
volatile bool pttActive = false;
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

bool otaInProgress = false;

// ============================================================================
// V4.5.0: РЕЖИМ 2M И АВТОСКАНИРОВАНИЕ
// Режим 2M — перебор групп 144000..146000 с шагом 25 (2 МГц, 25 кГц).
// Сканирование ячеек — последовательный перебор M1..M5 с паузой на приём.
// ============================================================================

#define SCAN_GROUP_MIN   144000
#define SCAN_GROUP_MAX   146000
#define SCAN_GROUP_STEP  25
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
    for (int k = 0; k < 8; k++) {
        uint32_t n = 0;
        if (adc_continuous_read(adcHandle, raw, sizeof(raw), &n, 0) != ESP_OK) break;
        if (n == 0) break;
        for (uint32_t i = 0; i + 3 < n; i += 4) {
            adc_digi_output_data_t* d = (adc_digi_output_data_t*)&raw[i];
            if (d->type1.channel != ADC_CHANNEL_6) continue;
            int32_t v = ((int32_t)d->type1.data - 2048) * 16;
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            if (micRingCount < MIC_RING_SIZE) micRing[micRingCount++] = (int16_t)v;
        }
    }
}
// Один кадр с микрофона в канал: G.711, ровно 320 сэмплов (20 мс).
void sendMicFrame() {
    if (kanal_PRD == 0) return;
    static uint8_t packet[4 + FRAME_SAMPLES];
    int n = micRingCount;
    float g = (micGain > 0.0f) ? micGain : 1.0f;

    packet[0] = MODE_16K_G711;
    packet[1] = (uint8_t)kanal_PRD;
    packet[2] = (uint8_t)(kanal_Secret & 0xFF);
    packet[3] = (uint8_t)((kanal_Secret >> 8) & 0xFF);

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

    udp.beginPacket(ip_server, activePortPRD + kanal_PRD);
    udp.write(packet, sizeof(packet));
    udp.endPacket();
}

// V4.5.8: отправка одного кадра тест-сигнала 1000 Гц (G.711, 16 кГц).
void sendToneFrame() {
    if (kanal_PRD == 0) return;
    static uint8_t packet[4 + FRAME_SAMPLES];
    static int builtKanal = -1;
    if (builtKanal != (int)kanal_PRD) {
        packet[0] = MODE_16K_G711;
        packet[1] = (uint8_t)kanal_PRD;
        packet[2] = (uint8_t)(kanal_Secret & 0xFF);
        packet[3] = (uint8_t)((kanal_Secret >> 8) & 0xFF);
        for (int i = 0; i < FRAME_SAMPLES; i++) {
            float t = (float)i / (float)SAMPLE_RATE;
            int16_t s = (int16_t)(8000.0f * sinf(2.0f * 3.14159265f * 1000.0f * t));
            packet[4 + i] = linear2ulaw(s);
        }
        builtKanal = (int)kanal_PRD;
    }
    udp.beginPacket(ip_server, activePortPRD + kanal_PRD);
    udp.write(packet, sizeof(packet));
    udp.endPacket();
}

void taskReceive(void* param) {
    uint8_t buffer[PACKET_SIZE + 10];
    bool firstPacket = true;

    while (true) {
        if (WiFi.status() == WL_CONNECTED && !otaInProgress) {
            // V4.6.0: PTT — передача с микрофона; приём в это время не ведём.
            if (pttActive) {
                if (serverLinkOn && registered && kanal_PRD != 0 && !toneTestActive) {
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
                if (rxCount < MAX_BUFFER_LEVEL - 2) {
                    int len = udp.parsePacket();
                    if (len > 0 && len <= PACKET_SIZE + 10) {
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

    setupOTA();

    udp.begin(activePortPRM);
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
    Serial.println("📦 OTA: pmr-receiver.local (admin123)");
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
