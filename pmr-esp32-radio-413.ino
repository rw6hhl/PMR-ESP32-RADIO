// ============================================================================
// pmr-esp32-radio-413.ino
// ============================================================================
// НАЗНАЧЕНИЕ: Специализированный PMR-приёмник для ESP32
//              5 ячеек памяти M1..M5 (индекс + канал + порты)
//              5 ячеек серверов S1..S5 (IP сервера)
//              Выбор активной ячейки кнопками M1..M5
//              Выбор IP сервера кнопками S1..S5
//              3 сети Wi-Fi (KUHNY, TP-LINK, isakova)
//              Автоподключение к первой найденной сети из списка
//              Режим: только приём
// ВЕРСИЯ: 4.1.3
// ДАТА: 2026-12-03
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

// ============================================================================
// ВЕРСИЯ
// ============================================================================

#define VERSION "4.1.3"
#define VERSION_DATE "2026-12-03"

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

#define DEFAULT_SERVER_IP "192.154.94.159"
#define DEFAULT_PORT_PRM 26010
#define DEFAULT_PORT_PRD 16000

// ============================================================================
// ЯЧЕЙКИ ПАМЯТИ M1..M5 (v4.0.6)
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
// ЯЧЕЙКИ СЕРВЕРОВ S1..S5 (v4.0.7)
// ============================================================================

#define MAX_SERVERS 5

struct ServerCell {
    char   ip[32];         // IP сервера
    bool   enabled;
};

ServerCell servers[MAX_SERVERS];
int activeServer = 0;      // выбранная ячейка сервера 0..4

// ============================================================================
// ПАРАМЕТРЫ PMR
// ============================================================================

int currentChannel = 5;
int currentIndexPos = 0;   // больше не используется напрямую, оставлен совместимым
int currentMailIndex = 0;
int currentVolume = 50;
int currentEqMode = 2;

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
// v4.0.6: синхронизируется с активной ячейкой через applyActiveCell().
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
// ОПТИМИЗИРОВАННЫЙ БУФЕР (v4.0.3)
// ============================================================================

#define RX_BUFFER_SIZE 48
#define TARGET_BUFFER_LEVEL 12
#define MIN_BUFFER_LEVEL 6
#define MAX_BUFFER_LEVEL 20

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
// ============================================================================

#define EEPROM_SIZE 4096
#define EEPROM_MAGIC 0xB7C6      // изменён, чтобы пересоздать настройки (S1..S5)
#define EEPROM_ADDR_MAGIC 0
#define EEPROM_ADDR_VOLUME 4
#define EEPROM_ADDR_EQ 5
#define EEPROM_ADDR_WIFI 16
#define EEPROM_ADDR_CELLS 200    // блок для 5 ячеек
#define EEPROM_ADDR_ACTIVE 900
#define EEPROM_ADDR_SERVERS 912  // блок для 5 ячеек серверов S1..S5
#define EEPROM_ADDR_SERVER_ACTIVE 1200

// ============================================================================
// ПИНЫ
// ============================================================================

#define I2S_BCK_PIN 26
#define I2S_WS_PIN 25
#define I2S_DOUT_PIN 33

// Синий светодиод (индикация подключения к WiFi), активный LOW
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

// Переменные индикации подключения к WiFi (мигание синим светодиодом)
unsigned long lastLedToggle = 0;
bool ledState = false;
#define LED_BLINK_PERIOD_MS 500   // период мигания при отсутствии WiFi
volatile bool zumerActive = false;
unsigned long zumerStartTime = 0;

unsigned long lastKeepalive = 0;
unsigned long lastRegistrationAttempt = 0;
int registrationAttempts = 0;
unsigned long lastStatsUpdate = 0;
unsigned long lastKeepaliveResponse = 0;
bool keepalivePending = false;

int16_t lastPacketBuffer[FRAME_SAMPLES] = {0};
bool hasLastPacket = false;

unsigned long lastPacketTime = 0;
int signalLevel = 0;

bool otaInProgress = false;

// ============================================================================
// ЭКВАЛАЙЗЕР
// ============================================================================

const char* eqModes[] = {"NORMAL", "BASS", "TREBLE", "VOCAL", "LOUD"};
float eqGains[EQ_BANDS] = {1.0, 1.0, 1.0, 1.0, 1.0};

const float eqPresets[5][EQ_BANDS] = {
    {1.0, 1.0, 1.0, 1.0, 1.0},
    {2.0, 1.8, 1.0, 0.8, 0.5},
    {0.5, 0.8, 1.0, 1.8, 2.0},
    {0.8, 1.0, 1.5, 1.2, 0.8},
    {1.8, 1.5, 1.2, 1.0, 0.8}
};

// ============================================================================
// ПАРАМЕТРЫ ОБРАБОТКИ (v4.0.5 - улучшенная обработка звука)
// ============================================================================

float targetLevel = 25000.0f;
float currentAGC = 1.0f;

#define AGC_ATTACK  0.15f
#define AGC_RELEASE 0.03f
#define AGC_MAX_GAIN 2.5f
#define AGC_MIN_GAIN 0.50f

#define LIMITER_THRESHOLD 31000.0f
#define LIMITER_KNEE 1500.0f

float dcFilterXPrev = 0.0f;
float dcFilterYPrev = 0.0f;
#define DC_RC 0.9998f

#define NOISE_ATTACK_RATE 0.08f
#define NOISE_RELEASE_RATE 0.002f
#define NOISE_FLOOR_MIN 40.0f
#define NOISE_FLOOR_MAX 600.0f
#define NOISE_GATE_HYSTERESIS 1.35f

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
// G.711 ТАБЛИЦЫ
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

// ============================================================================
// ОБРАБОТКА ЗВУКА (v4.0.5)
// ============================================================================

void removeDC(int16_t* samples, int count) {
    for (int i = 0; i < count; i++) {
        float x = samples[i];
        float y = x - dcFilterXPrev + DC_RC * dcFilterYPrev;
        dcFilterXPrev = x;
        dcFilterYPrev = y;
        samples[i] = (int16_t)y;
    }
}

void adaptiveNoiseGate(int16_t* samples, int count) {
    static float noiseEstimate = 200.0f;
    long sum = 0;
    for (int i = 0; i < count; i++) {
        sum += abs(samples[i]);
    }
    float avg = sum / (float)count;

    if (avg > noiseEstimate) {
        noiseEstimate += (avg - noiseEstimate) * NOISE_ATTACK_RATE;
    } else {
        noiseEstimate -= (noiseEstimate - avg) * NOISE_RELEASE_RATE;
    }

    noiseEstimate = constrain(noiseEstimate, NOISE_FLOOR_MIN, NOISE_FLOOR_MAX);
    noiseFloor = noiseEstimate;

    // Плавный шумодав вместо резкого «вырезания»: под уровнем порога сигнал
    // гасится мягким спадом (0.25x), а не срезом в ноль. Это убирает
    // «металлический» щелчковый призвук и сохраняет естественность шума.
    float threshold = noiseEstimate * 2.2f + 30.0f;
    float killThreshold = threshold * NOISE_GATE_HYSTERESIS;

    for (int i = 0; i < count; i++) {
        int amp = abs(samples[i]);
        if (amp < killThreshold) {
            if (amp < threshold) {
                samples[i] = 0;
            } else {
                // Мягкое переходное гашение между threshold и killThreshold
                float ratio = ((float)amp - threshold) / (killThreshold - threshold + 1.0f);
                samples[i] = (int16_t)(samples[i] * (0.25f + 0.75f * ratio));
            }
        }
    }
}

void applyAGC(int16_t* samples, int count) {
    int maxAmp = 0;
    for (int i = 0; i < count; i++) {
        int amp = abs(samples[i]);
        if (amp > maxAmp) maxAmp = amp;
    }

    if (maxAmp > 100) {
        float target = targetLevel / maxAmp;
        target = constrain(target, AGC_MIN_GAIN, AGC_MAX_GAIN);

        if (target > currentAGC) {
            currentAGC += (target - currentAGC) * AGC_ATTACK;
        } else {
            currentAGC -= (currentAGC - target) * AGC_RELEASE;
        }

        float gain = currentAGC;
        for (int i = 0; i < count; i++) {
            float sample = samples[i] * gain;
            samples[i] = constrain(sample, -32768, 32767);
        }
    }
}

void applyLimiter(int16_t* samples, int count) {
    for (int i = 0; i < count; i++) {
        float in = samples[i];
        if (in > 0) {
            if (in > LIMITER_THRESHOLD - LIMITER_KNEE) {
                float over = in - (LIMITER_THRESHOLD - LIMITER_KNEE);
                float comp = LIMITER_THRESHOLD - LIMITER_KNEE + LIMITER_KNEE * (1 - expf(-over / LIMITER_KNEE));
                samples[i] = (int16_t)constrain(comp, -32768, 32767);
            }
        } else if (in < -(LIMITER_THRESHOLD - LIMITER_KNEE)) {
            float over = -(in) - (LIMITER_THRESHOLD - LIMITER_KNEE);
            float comp = -(LIMITER_THRESHOLD - LIMITER_KNEE + LIMITER_KNEE * (1 - expf(-over / LIMITER_KNEE)));
            samples[i] = (int16_t)constrain(comp, -32768, 32767);
        }
    }
}

float calculateRMS(int16_t* samples, int count) {
    double sum = 0;
    for (int i = 0; i < count; i++) {
        sum += samples[i] * samples[i];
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
            signalPower += samples[i] * samples[i];
            signalCount++;
        } else {
            noisePower += samples[i] * samples[i];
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

void applyEqualizer(int16_t* samples, int count) {
    if (currentEqMode == 0) return;

    static float prevSample[5] = {0};

    for (int i = 0; i < count; i++) {
        float input = samples[i];
        float lp = (input + prevSample[0]) * 0.5;
        prevSample[0] = input;

        float mp = (input - prevSample[1]) * 0.5;
        prevSample[1] = input;

        float hp = (input - prevSample[2]) * 0.15;
        prevSample[2] = input;

        // Смягчение: ограничиваем суммарное усиление, чтобы не было «металлического» резонанса
        float output = (lp * eqGains[0]) + (mp * eqGains[2]) + (hp * eqGains[4]);
        output *= 0.85f;

        samples[i] = constrain(output, -32768, 32767);
    }
}

void applyVolume(int16_t* samples, int count) {
    float gain = currentVolume / 100.0;
    for (int i = 0; i < count; i++) {
        float sample = samples[i] * gain;
        samples[i] = constrain(sample, -32768, 32767);
    }
}

// ============================================================================
// ВОСПРОИЗВЕДЕНИЕ (v4.0.5 - улучшенная цепочка обработки)
// ============================================================================

void playAudioI2S(int16_t* samples, int count) {
    int16_t outputBuffer[FRAME_SAMPLES];
    memcpy(outputBuffer, samples, count * sizeof(int16_t));

    removeDC(outputBuffer, count);
    adaptiveNoiseGate(outputBuffer, count);
    applyAGC(outputBuffer, count);
    applyEqualizer(outputBuffer, count);
    applyLimiter(outputBuffer, count);
    applyVolume(outputBuffer, count);

    size_t bytesWritten;
    i2s_write(I2S_NUM_0, outputBuffer, count * sizeof(int16_t), &bytesWritten, portMAX_DELAY);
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
        .dma_buf_count = 4,
        .dma_buf_len = 64,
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

    i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pin_config);
    i2s_set_sample_rates(I2S_NUM_0, SAMPLE_RATE);

    Serial.printf("I2S initialized at %d Hz\n", SAMPLE_RATE);
}

// ============================================================================
// СГЛАЖИВАНИЕ ДЖИТТЕРА
// ============================================================================

void smoothBuffer() {
    jitterHistory[jitterHistoryIndex] = rxCount;
    jitterHistoryIndex = (jitterHistoryIndex + 1) % 10;

    int sorted[10];
    for (int i = 0; i < 10; i++) {
        sorted[i] = jitterHistory[i];
    }
    for (int i = 0; i < 9; i++) {
        for (int j = i + 1; j < 10; j++) {
            if (sorted[i] > sorted[j]) {
                int temp = sorted[i];
                sorted[i] = sorted[j];
                sorted[j] = temp;
            }
        }
    }
    int median = sorted[5];

    if (abs(rxCount - median) > 3 && median > 0) {
        int diff = rxCount - median;
        if (diff > 0) {
            for (int i = 0; i < diff; i++) {
                rxReadIdx = (rxReadIdx + 1) % RX_BUFFER_SIZE;
                rxCount--;
                bufferOverflowCount++;
                bufferDropCount++;
            }
            if (diff > 3) {
                Serial.printf("📉 Jitter smoothing: dropped %d frames (median: %d)\n", diff, median);
            }
        } else if (diff < 0) {
            bufferUnderflowCount++;
        }
    }

    smoothedRxCount = rxCount;
}

// ============================================================================
// ЯЧЕЙКИ ПАМЯТИ: ИНИЦИАЛИЗАЦИЯ И ПРИМЕНЕНИЕ (v4.0.6)
// ============================================================================

void initDefaultCells() {
    int defChannels[5] = {5, 5, 5, 5, 5};
    int defIndexes[5] = {111111, 111111, 111111, 111111, 111111};
    for (int i = 0; i < MAX_CELLS; i++) {
        cells[i].index = defIndexes[i];
        cells[i].channel = defChannels[i];
        strncpy(cells[i].ip, DEFAULT_SERVER_IP, 31);
        cells[i].ip[31] = '\0';
        cells[i].port_prm = DEFAULT_PORT_PRM;
        cells[i].port_prd = DEFAULT_PORT_PRD;
        cells[i].enabled = true;
    }
}

// Инициализация ячеек серверов S1..S5 (v4.0.7)
void initDefaultServers() {
    const char* defIps[5] = {DEFAULT_SERVER_IP, DEFAULT_SERVER_IP, DEFAULT_SERVER_IP,
                             DEFAULT_SERVER_IP, DEFAULT_SERVER_IP};
    for (int i = 0; i < MAX_SERVERS; i++) {
        strncpy(servers[i].ip, defIps[i], 31);
        servers[i].ip[31] = '\0';
        servers[i].enabled = true;
    }
}

// Применяет активный сервер к активному IP приёмника.
void applyActiveServer() {
    if (activeServer < 0 || activeServer >= MAX_SERVERS) activeServer = 0;
    ServerCell* s = &servers[activeServer];
    if (!s->enabled || strlen(s->ip) == 0) {
        strncpy(activeIP, DEFAULT_SERVER_IP, 31);
    } else {
        strncpy(activeIP, s->ip, 31);
    }
    activeIP[31] = '\0';
    strncpy(ip_server, activeIP, 31);
    ip_server[31] = '\0';
    activeCell = 0;
    cells[activeCell].port_prm = DEFAULT_PORT_PRM;
    cells[activeCell].port_prd = DEFAULT_PORT_PRD;
    registered = false;

    applyActiveCell();
    Serial.printf("\n🔢 ACTIVE SERVER S%d: IP=%s (sync M%d)\n",
                  activeServer + 1, activeIP, activeCell + 1);
}

// Применяет активную ячейку к рабочим параметрам приёмника.
void applyActiveCell() {
    if (activeCell < 0 || activeCell >= MAX_CELLS) activeCell = 0;

    MemoryCell* c = &cells[activeCell];
    activeIndex = c->index;
    activeChannel = (c->channel >= 1 && c->channel <= 8) ? c->channel : 5;
    strncpy(activeIP, c->ip, 31);
    activeIP[31] = '\0';
    activePortPRM = c->port_prm;
    activePortPRD = c->port_prd;

    currentMailIndex = activeIndex;
    currentChannel = activeChannel;
    strncpy(ip_server, activeIP, 31);
    ip_server[31] = '\0';

    updateChannelParams();
    registered = false;
    Serial.printf("\n🔢 ACTIVE CELL M%d: Index=%d, CH=%d, IP=%s, P:%d/%d\n",
                  activeCell + 1, activeIndex, activeChannel, activeIP,
                  activePortPRM, activePortPRD);
}

// ============================================================================
// UDP ПРОТОКОЛ
// ============================================================================

void updateChannelParams() {
    if (currentMailIndex == 0) {
        kanal_PRD = currentChannel;
        kanal_Secret = 0;
    } else {
        kanal_PRD = ((currentMailIndex & 0xF) * 8) + currentChannel;
        kanal_Secret = (currentMailIndex & 0xFFFFFFF0) >> 4;
    }
    Serial.printf("Channel: PRD=%d, Port=%d, Secret=%d\n", kanal_PRD, activePortPRD + kanal_PRD, kanal_Secret);
}

void sendKeepalive() {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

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

    int destPort = activePortPRD + kanal_PRD;
    udp.beginPacket(ip_server, destPort);
    udp.write((uint8_t*)&zag, 4);
    udp.endPacket();

    keepalivePending = true;
    lastKeepaliveResponse = millis();
}

// ============================================================================
// АВТОМАТИЧЕСКИЙ ВЫБОР СЕТИ (3 СЕТИ, v4.0.5)
// ============================================================================

int findBestNetwork() {
    int bestIndex = -1;
    int bestScore = -9999;

    Serial.println("🔍 Scanning for Wi-Fi networks...");
    int n = WiFi.scanNetworks();

    if (n == 0) {
        Serial.println("❌ No networks found");
        return -1;
    }

    Serial.printf("✅ Found %d networks\n", n);

    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        if (!wifiNetworks[i].enabled || strlen(wifiNetworks[i].ssid) == 0) continue;

        int score = -9999;
        int rssi = -999;

        for (int j = 0; j < n; j++) {
            if (WiFi.SSID(j) == String(wifiNetworks[i].ssid)) {
                rssi = WiFi.RSSI(j);
                score = (wifiNetworks[i].priority * 10) + (rssi + 100);
                wifiNetworks[i].lastRssi = rssi;
                Serial.printf("  📶 %s: RSSI=%d dBm, Priority=%d, Score=%d\n",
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
        Serial.printf("🏆 Best network: %s (Score: %d, RSSI: %d dBm)\n",
                     wifiNetworks[bestIndex].ssid, bestScore, wifiNetworks[bestIndex].lastRssi);
    }

    WiFi.scanDelete();
    return bestIndex;
}

bool connectToBestNetwork() {
    int bestIndex = findBestNetwork();

    if (bestIndex < 0) {
        Serial.println("❌ No suitable network found");
        return false;
    }

    WiFiNetwork* net = &wifiNetworks[bestIndex];
    Serial.printf("📶 Connecting to %s...\n", net->ssid);

    WiFi.begin(net->ssid, net->password);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 30) {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n✅ Connected to " + String(net->ssid));
        Serial.print("📡 IP address: ");
        Serial.println(WiFi.localIP());
        Serial.printf("📶 RSSI: %d dBm\n", WiFi.RSSI());
        return true;
    } else {
        Serial.println("\n❌ Failed to connect to " + String(net->ssid));
        return false;
    }
}

// ============================================================================
// ПРИЁМ UDP
// ============================================================================

void processReceivedPacket(uint8_t* data, int len) {
    if (len < 4) return;

    ZAGOLOWOK* zag = (ZAGOLOWOK*)data;

    static int debugCount = 0;
    if (debugCount < 5) {
        Serial.printf("📥 Packet: cmd=%d, kanal=%d, client=%d, len=%d\n",
                      zag->command, zag->kanal, zag->client, len);
        debugCount++;
    }

    if (len == 4) {
        if (zag->command == 0 || zag->command == 7) {
            if (!registered) {
                registered = true;
                keepalivePending = false;
                registrationAttempts = 0;
                Serial.printf("✅ Registered on server! (cmd=%d, client=%d)\n", zag->command, zag->client);
            } else {
                keepalivePending = false;
                lastKeepaliveResponse = millis();
            }
        }
        return;
    }

    if (zag->kanal != kanal_PRD && kanal_PRD != 0) {
        return;
    }

    unsigned long now = millis();
    if (lastPacketTime > 0) {
        int delta = now - lastPacketTime;
        if (delta > JITTER_THRESHOLD || delta < 12) {
            bufferJitterCount++;
            bufferJitterLogCounter++;
            if (bufferJitterLogCounter >= JITTER_LOG_EVERY) {
                bufferJitterLogCounter = 0;
                if (delta > 50 || delta < 10) {
                    Serial.printf("⚠️ Jitter: %d ms (expected ~20ms)\n", delta);
                }
            }
        }
    }
    lastPacketTime = now;

    totalPacketsReceived++;

    if (zag->command == MODE_16K_G711) {
        if (len < 4 + FRAME_SAMPLES) return;

        uint8_t* g711Data = data + 4;
        int maxSample = 0;
        int16_t pcm[FRAME_SAMPLES];

        for (int i = 0; i < FRAME_SAMPLES; i++) {
            pcm[i] = ulaw2linear(g711Data[i]);
            int amp = abs(pcm[i]);
            if (amp > maxSample) maxSample = amp;
        }

        if (totalPacketsReceived == 1) {
            Serial.println("🎵 First audio packet received!");
        }

        signalLevel = (maxSample * 100) / 32768;
        if (signalLevel > 100) signalLevel = 100;
        peakLevel = maxSample;
        currentRMS = calculateRMS(pcm, FRAME_SAMPLES);
        currentSNR = calculateSNR(pcm, FRAME_SAMPLES);

        int next = (rxWriteIdx + 1) % RX_BUFFER_SIZE;
        if (next != rxReadIdx) {
            memcpy(rxAudioBuffers[rxWriteIdx], pcm, FRAME_SAMPLES * sizeof(int16_t));
            memcpy(lastPacketBuffer, pcm, FRAME_SAMPLES * sizeof(int16_t));
            hasLastPacket = true;
            rxWriteIdx = next;
            rxCount++;
        } else {
            lostPackets++;
            totalPacketsLost++;
            bufferDropCount++;
            int16_t* current = rxAudioBuffers[rxWriteIdx];
            if (hasLastPacket) {
                for (int i = 0; i < FRAME_SAMPLES; i++) {
                    current[i] = lastPacketBuffer[i] * 0.9f;
                }
            } else {
                memset(current, 0, FRAME_SAMPLES * sizeof(int16_t));
            }
            rxWriteIdx = (rxWriteIdx + 1) % RX_BUFFER_SIZE;
            rxCount++;
        }
    }
}

void checkConnection() {
    if (WiFi.status() != WL_CONNECTED && !apMode) {
        Serial.println("⚠️ WiFi disconnected! Reconnecting...");
        connectToBestNetwork();
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("❌ Failed to reconnect, starting AP mode...");
            WiFi.softAP("PMR_RX_Config", "12345678");
            apMode = true;
        }
        return;
    }

    if (!registered && WiFi.status() == WL_CONNECTED) {
        unsigned long now = millis();
        if (now - lastRegistrationAttempt > 3000) {
            lastRegistrationAttempt = now;
            registrationAttempts++;

            if (registrationAttempts > 10) {
                Serial.println("⚠️ Too many registration attempts, reconnecting WiFi...");
                WiFi.disconnect();
                delay(1000);
                connectToBestNetwork();
                registrationAttempts = 0;
                delay(1000);
                sendKeepalive();
            }
            sendKeepalive();
        }
    } else if (registered) {
        unsigned long now = millis();
        if (now - lastKeepalive > 5000) {
            sendKeepalive();
            lastKeepalive = now;
        }
    }

    if (keepalivePending && (millis() - lastKeepaliveResponse > 5000)) {
        keepalivePending = false;
        if (!registered) {
            sendKeepalive();
        }
    }
}

// ============================================================================
// EEPROM (v4.0.6 - ячейки памяти)
// ============================================================================

void saveSettings() {
    EEPROM.begin(EEPROM_SIZE);
    uint16_t magic = EEPROM_MAGIC;
    EEPROM.put(EEPROM_ADDR_MAGIC, magic);
    EEPROM.put(EEPROM_ADDR_VOLUME, currentVolume);
    EEPROM.put(EEPROM_ADDR_EQ, currentEqMode);

    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        int addr = EEPROM_ADDR_WIFI + i * sizeof(WiFiNetwork);
        EEPROM.put(addr, wifiNetworks[i]);
    }

    for (int i = 0; i < MAX_CELLS; i++) {
        int addr = EEPROM_ADDR_CELLS + i * sizeof(MemoryCell);
        EEPROM.put(addr, cells[i]);
    }
    EEPROM.put(EEPROM_ADDR_ACTIVE, activeCell);

    for (int i = 0; i < MAX_SERVERS; i++) {
        int addr = EEPROM_ADDR_SERVERS + i * sizeof(ServerCell);
        EEPROM.put(addr, servers[i]);
    }
    EEPROM.put(EEPROM_ADDR_SERVER_ACTIVE, activeServer);

    EEPROM.commit();
    EEPROM.end();
}

void loadSettings() {
    EEPROM.begin(EEPROM_SIZE);
    uint16_t magic;
    EEPROM.get(EEPROM_ADDR_MAGIC, magic);

    if (magic == EEPROM_MAGIC) {
        EEPROM.get(EEPROM_ADDR_VOLUME, currentVolume);
        EEPROM.get(EEPROM_ADDR_EQ, currentEqMode);

        for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
            int addr = EEPROM_ADDR_WIFI + i * sizeof(WiFiNetwork);
            EEPROM.get(addr, wifiNetworks[i]);
        }

        int savedActive;
        EEPROM.get(EEPROM_ADDR_ACTIVE, savedActive);
        activeCell = (savedActive >= 0 && savedActive < MAX_CELLS) ? savedActive : 0;

        for (int i = 0; i < MAX_CELLS; i++) {
            int addr = EEPROM_ADDR_CELLS + i * sizeof(MemoryCell);
            EEPROM.get(addr, cells[i]);
            if (!cells[i].enabled) cells[i].enabled = true;
            if (cells[i].channel < 1 || cells[i].channel > 8) cells[i].channel = 5;
            if (strlen(cells[i].ip) == 0) strncpy(cells[i].ip, DEFAULT_SERVER_IP, 31);
            if (cells[i].port_prm == 0) cells[i].port_prm = DEFAULT_PORT_PRM;
            if (cells[i].port_prd == 0) cells[i].port_prd = DEFAULT_PORT_PRD;
        }

        for (int i = 0; i < MAX_SERVERS; i++) {
            int addr = EEPROM_ADDR_SERVERS + i * sizeof(ServerCell);
            EEPROM.get(addr, servers[i]);
            if (!servers[i].enabled) servers[i].enabled = true;
            if (strlen(servers[i].ip) == 0) strncpy(servers[i].ip, DEFAULT_SERVER_IP, 31);
        }
        int savedServer;
        EEPROM.get(EEPROM_ADDR_SERVER_ACTIVE, savedServer);
        activeServer = (savedServer >= 0 && savedServer < MAX_SERVERS) ? savedServer : 0;

        if (currentVolume < 0 || currentVolume > 100) currentVolume = VOLUME_DEFAULT;
        if (currentEqMode < 0 || currentEqMode > 4) currentEqMode = 2;

        Serial.println("📂 Settings loaded from EEPROM (cells)");
    } else {
        Serial.println("🆕 No saved settings, using default cells");
        initDefaultCells();
        initDefaultServers();
        activeCell = 0;
        activeServer = 0;
        currentVolume = VOLUME_DEFAULT;
        currentEqMode = 2;
        saveSettings();
    }
    EEPROM.end();
}

// ============================================================================
// WIFI
// ============================================================================

void connectToWiFi() {
    Serial.println("🔍 Connecting to WiFi with auto-selection...");
    apMode = false;

    if (connectToBestNetwork()) {
        return;
    }

    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        if (!wifiNetworks[i].enabled || strlen(wifiNetworks[i].ssid) == 0) continue;

        Serial.printf("\n📶 Trying: %s\n", wifiNetworks[i].ssid);
        WiFi.begin(wifiNetworks[i].ssid, wifiNetworks[i].password);

        int attempts = 0;
        while (WiFi.status() != WL_CONNECTED && attempts < 20) {
            delay(500);
            Serial.print(".");
            attempts++;
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\n✅ Connected to " + String(wifiNetworks[i].ssid));
            Serial.print("📡 IP address: ");
            Serial.println(WiFi.localIP());
            return;
        }
    }

    Serial.println("\n❌ Failed to connect to any WiFi network");
    WiFi.softAP("PMR_RX_Config", "12345678");
    apMode = true;
    Serial.print("📡 AP IP address: ");
    Serial.println(WiFi.softAPIP());
}

// ============================================================================
// НАСТРОЙКА OTA
// ============================================================================

void setupOTA() {
    ArduinoOTA.setHostname("pmr-receiver");
    ArduinoOTA.setPassword("admin123");

    ArduinoOTA.onStart([]() {
        String type;
        if (ArduinoOTA.getCommand() == U_FLASH) {
            type = "sketch";
        } else {
            type = "filesystem";
        }
        otaInProgress = true;
        Serial.println("🔄 Start updating " + type);
    });

    ArduinoOTA.onEnd([]() {
        Serial.println("\n✅ Update complete! Rebooting...");
        otaInProgress = false;
    });

    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("📦 Progress: %u%%\r", (progress / (total / 100)));
    });

    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("❌ Error[%u]: ", error);
        if (error == OTA_AUTH_ERROR) {
            Serial.println("Auth Failed");
        } else if (error == OTA_BEGIN_ERROR) {
            Serial.println("Begin Failed");
        } else if (error == OTA_CONNECT_ERROR) {
            Serial.println("Connect Failed");
        } else if (error == OTA_RECEIVE_ERROR) {
            Serial.println("Receive Failed");
        } else if (error == OTA_END_ERROR) {
            Serial.println("End Failed");
        }
        otaInProgress = false;
    });

    ArduinoOTA.begin();
    Serial.println("🔄 OTA ready!");
    Serial.println("   Hostname: pmr-receiver");
    Serial.println("   Password: admin123");
}

// ============================================================================
// WEB HANDLERS (v4.0.6)
// ============================================================================

// Выбор активной ячейки: /cell?set=N
void handleCellSet() {
    if (server.hasArg("set")) {
        int pos = constrain(server.arg("set").toInt(), 0, MAX_CELLS - 1);
        if (pos < MAX_CELLS && cells[pos].enabled) {
            activeCell = pos;
            applyActiveCell();
            saveSettings();
        }
    }
    server.send(200, "text/plain", "OK");
}

// Запись параметров в выбранную ячейку: POST /cell JSON {cell, index, channel, ip, port_prm, port_prd}
void handleCellSave() {
    if (server.hasArg("plain")) {
        DynamicJsonDocument doc(400);
        deserializeJson(doc, server.arg("plain"));
        int pos = doc["cell"].as<int>();
        if (pos >= 0 && pos < MAX_CELLS) {
            int idx = doc["index"].as<int>();
            int ch = doc["channel"].as<int>();
            String ip = doc["ip"].as<String>();
            int pp = doc["port_prm"].as<int>();
            int pd = doc["port_prd"].as<int>();

            if (idx >= 0 && idx <= 999999) cells[pos].index = idx;
            if (ch >= 1 && ch <= 8) cells[pos].channel = ch;
            if (ip.length() > 0) { strncpy(cells[pos].ip, ip.c_str(), 31); cells[pos].ip[31] = '\0'; }
            if (pp >= 1 && pp <= 65535) cells[pos].port_prm = (unsigned short)pp;
            if (pd >= 1 && pd <= 65535) cells[pos].port_prd = (unsigned short)pd;
            cells[pos].enabled = true;

            saveSettings();
            if (pos == activeCell) applyActiveCell();
            server.send(200, "text/plain", "OK");
            return;
        }
    }
    server.send(400, "text/plain", "ERROR");
}

// Выбор активного сервера: /server?set=N
void handleServerSet() {
    if (server.hasArg("set")) {
        int pos = constrain(server.arg("set").toInt(), 0, MAX_SERVERS - 1);
        if (pos < MAX_SERVERS && servers[pos].enabled) {
            activeServer = pos;
            applyActiveServer();
            saveSettings();
        }
    }
    server.send(200, "text/plain", "OK");
}

// Запись IP в ячейку сервера: POST /server JSON {server, ip}
void handleServerSave() {
    if (server.hasArg("plain")) {
        DynamicJsonDocument doc(300);
        deserializeJson(doc, server.arg("plain"));
        int pos = doc["server"].as<int>();
        String ip = doc["ip"].as<String>();
        if (pos >= 0 && pos < MAX_SERVERS && ip.length() > 0) {
            strncpy(servers[pos].ip, ip.c_str(), 31);
            servers[pos].ip[31] = '\0';
            servers[pos].enabled = true;
            saveSettings();
            if (pos == activeServer) applyActiveServer();
            server.send(200, "text/plain", "OK");
            return;
        }
    }
    server.send(400, "text/plain", "ERROR");
}

void handleControl() {
    if (server.hasArg("volume")) {
        currentVolume = constrain(server.arg("volume").toInt(), 0, 100);
        saveSettings();
    }
    if (server.hasArg("channel")) {
        int ch = constrain(server.arg("channel").toInt(), 1, 8);
        cells[activeCell].channel = ch;
        applyActiveCell();
        saveSettings();
    }
    if (server.hasArg("eq")) {
        currentEqMode = constrain(server.arg("eq").toInt(), 0, 4);
        for (int i = 0; i < EQ_BANDS; i++) eqGains[i] = eqPresets[currentEqMode][i];
        saveSettings();
    }
    server.send(200, "text/plain", "OK");
}

void handleWiFi() {
    if (server.hasArg("plain")) {
        DynamicJsonDocument doc(700);
        deserializeJson(doc, server.arg("plain"));

        if (doc.containsKey("ssid1")) { strncpy(wifiNetworks[0].ssid, doc["ssid1"], 31); wifiNetworks[0].enabled = strlen(wifiNetworks[0].ssid) > 0; if (doc.containsKey("prio1")) wifiNetworks[0].priority = doc["prio1"].as<int>(); }
        if (doc.containsKey("pass1")) { strncpy(wifiNetworks[0].password, doc["pass1"], 63); }
        if (doc.containsKey("ssid2")) { strncpy(wifiNetworks[1].ssid, doc["ssid2"], 31); wifiNetworks[1].enabled = strlen(wifiNetworks[1].ssid) > 0; if (doc.containsKey("prio2")) wifiNetworks[1].priority = doc["prio2"].as<int>(); }
        if (doc.containsKey("pass2")) { strncpy(wifiNetworks[1].password, doc["pass2"], 63); }
        if (doc.containsKey("ssid3")) { strncpy(wifiNetworks[2].ssid, doc["ssid3"], 31); wifiNetworks[2].enabled = strlen(wifiNetworks[2].ssid) > 0; if (doc.containsKey("prio3")) wifiNetworks[2].priority = doc["prio3"].as<int>(); }
        if (doc.containsKey("pass3")) { strncpy(wifiNetworks[2].password, doc["pass3"], 63); }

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
    if (n == -2) { WiFi.scanNetworks(true); server.send(200, "application/json", "[]"); return; }
    if (n == -1) { server.send(200, "application/json", "[]"); return; }
    String json = "[";
    for (int i = 0; i < n; i++) {
        if (i > 0) json += ",";
        json += "{\"ssid\":\"" + String(WiFi.SSID(i)) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"secured\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") + "}";
    }
    json += "]";
    WiFi.scanDelete();
    server.send(200, "application/json", json);
}

void handleStatus() {
    int latency = rxCount * 20;
    int jitter = bufferJitterCount;

    String json = "{";
    json += "\"cell\":" + String(activeCell + 1) + ",";
    json += "\"channel\":" + String(activeChannel) + ",";
    json += "\"index\":" + String(activeIndex) + ",";
    json += "\"volume\":" + String(currentVolume) + ",";
    json += "\"eq\":" + String(currentEqMode) + ",";
    json += "\"snr\":" + String(currentSNR, 1) + ",";
    json += "\"packets\":" + String(totalPacketsReceived) + ",";
    json += "\"bufferLevel\":" + String(rxCount) + ",";
    json += "\"bufferTarget\":" + String(adaptiveTargetLevel) + ",";
    json += "\"bufferMax\":" + String(RX_BUFFER_SIZE) + ",";
    json += "\"bufferDrops\":" + String(bufferDropCount) + ",";
    json += "\"bufferUnderflow\":" + String(bufferUnderflowCount) + ",";
    json += "\"bufferOverflow\":" + String(bufferOverflowCount) + ",";
    json += "\"latency\":" + String(latency) + ",";
    json += "\"jitter\":" + String(jitter) + ",";
    json += "\"agc\":" + String(currentAGC, 2) + ",";
    json += "\"noise\":" + String(noiseFloor, 1) + ",";
    json += "\"rms\":" + String(currentRMS, 1) + ",";
    json += "\"peak\":" + String(peakLevel, 1) + ",";
    json += "\"lost\":" + String(totalPacketsLost) + ",";
    json += "\"heap\":" + String(ESP.getFreeHeap()) + ",";
    json += "\"ip\":\"" + (WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : (apMode ? WiFi.softAPIP().toString() : "---")) + "\",";
    json += "\"serverIp\":\"" + String(activeIP) + "\",";
    json += "\"server\":" + String(activeServer + 1) + ",";
    json += "\"port_prm\":" + String(activePortPRM) + ",";
    json += "\"port_prd\":" + String(activePortPRD) + ",";
    json += "\"wifiConnected\":" + String(WiFi.status() == WL_CONNECTED ? "true" : "false") + ",";
    json += "\"registered\":" + String(registered ? "true" : "false") + ",";
    json += "\"ssid\":\"" + String(WiFi.SSID()) + "\",";
    json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
    json += "\"channelNum\":" + String(WiFi.channel()) + ",";
    json += "\"version\":\"" + String(VERSION) + "\"";
    json += "}";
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
    activeCell = 0;
    applyActiveCell();
    currentVolume = VOLUME_DEFAULT;
    currentEqMode = 2;
    for (int i = 0; i < EQ_BANDS; i++) eqGains[i] = eqPresets[currentEqMode][i];
    saveSettings();
    server.send(200, "text/plain", "OK");
    delay(1000);
    ESP.restart();
}

void handleReboot() {
    server.send(200, "text/plain", "OK");
    delay(1000);
    ESP.restart();
}

void handleNotFound() { server.send(404, "text/plain", "Not Found"); }

void setupWebServer() {
    server.on("/", handleRoot);
    server.on("/control", handleControl);
    server.on("/cell", HTTP_POST, handleCellSave);
    server.on("/cell_set", handleCellSet);
    server.on("/server", HTTP_POST, handleServerSave);
    server.on("/server_set", handleServerSet);
    server.on("/wifi", HTTP_POST, handleWiFi);
    server.on("/scan", handleScan);
    server.on("/scan_connect", handleScanConnect);
    server.on("/status", handleStatus);
    server.on("/ota_status", handleOTAStatus);
    server.on("/reset", HTTP_POST, handleReset);
    server.on("/reboot", HTTP_POST, handleReboot);
    server.onNotFound(handleNotFound);
    server.begin();
}

// ============================================================================
// ВЕБ-СТРАНИЦА (v4.0.6 - 5 ячеек M1..M5)
// ============================================================================

String getWebPage() {
    // Кнопки ячеек M1..M5
    String cellButtons = "";
    for (int i = 0; i < MAX_CELLS; i++) {
        cellButtons += "<div class='cell' data-cell='" + String(i) + "' id='cellBtn" + String(i) + "' onclick='selectCell(" + String(i) + ")'>";
        cellButtons += "M" + String(i + 1) + "</div>";
    }

    // Кнопки ячеек серверов S1..S5 (v4.0.7)
    String serverButtons = "";
    for (int i = 0; i < MAX_SERVERS; i++) {
        serverButtons += "<div class='scell' data-server='" + String(i) + "' id='srvBtn" + String(i) + "' onclick='selectServer(" + String(i) + ")'>";
        serverButtons += "S" + String(i + 1) + "</div>";
    }

    // Кнопки каналов 1..8 (v4.0.7)
    String chButtons = "";
    for (int i = 1; i <= 8; i++) {
        chButtons += "<div class='chbtn' id='chBtn" + String(i) + "' onclick='updateChannel(" + String(i) + ")'>";
        chButtons += String(i) + "</div>";
    }

    // 3 сети
    String wifiOptions = "";
    for (int i = 0; i < MAX_WIFI_NETWORKS; i++) {
        if (strlen(wifiNetworks[i].ssid) > 0) {
            wifiOptions += "<div style='display:flex;justify-content:space-between;padding:4px 0;border-bottom:1px solid rgba(255,255,255,0.03);font-size:12px;'>";
            wifiOptions += "<span>" + String(wifiNetworks[i].ssid) +
                          " <span style='color:#666;font-size:10px;'>P:" + String(wifiNetworks[i].priority) + "</span></span>";
            wifiOptions += "<span style='color:#888;font-size:11px;'>";
            wifiOptions += wifiNetworks[i].enabled ? "✅" : "❌";
            wifiOptions += " " + String(wifiNetworks[i].lastRssi) + "dBm</span>";
            wifiOptions += "</div>";
        }
    }

    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no'>";
    html += "<title>PMR v" + String(VERSION) + "</title>";
    html += "<style>*{margin:0;padding:0;box-sizing:border-box}body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Arial,sans-serif;background:#0a0a1a;color:#fff;padding:10px;font-size:14px}";
    html += ".container{max-width:600px;margin:0 auto}.header{text-align:center;padding:12px 10px;background:linear-gradient(135deg,#1a1a3e,#0d0d2b);border-radius:12px 12px 0 0;border:1px solid rgba(0,210,255,0.15)}";
    html += ".header h1{font-size:20px;color:#00d2ff}.header h1 small{font-size:11px;color:#666;display:block;margin-top:2px}";
    html += ".status-bar{display:flex;justify-content:center;gap:8px;margin-top:8px;flex-wrap:wrap;font-size:11px;color:#888}.status-item{display:flex;align-items:center;gap:4px}";
    html += ".dot{width:8px;height:8px;border-radius:50%;display:inline-block}.dot.green{background:#00ff88;box-shadow:0 0 8px rgba(0,255,136,0.4)}";
    html += ".dot.red{background:#ff4444;box-shadow:0 0 8px rgba(255,68,68,0.4)}.dot.yellow{background:#ffaa00;box-shadow:0 0 8px rgba(255,170,0,0.4)}.dot.blue{background:#00d2ff;box-shadow:0 0 8px rgba(0,210,255,0.4)}";
    html += ".dot.purple{background:#9b59b6;box-shadow:0 0 8px rgba(155,89,182,0.4)}";
    html += ".grid{display:grid;grid-template-columns:1fr;gap:10px;padding:10px;background:rgba(255,255,255,0.02);border:1px solid rgba(255,255,255,0.05);border-top:none;border-radius:0 0 12px 12px}";
    html += ".card{background:rgba(255,255,255,0.04);border-radius:10px;padding:12px;border:1px solid rgba(255,255,255,0.05)}";
    html += ".card h2{font-size:13px;color:#00d2ff;margin-bottom:10px;border-bottom:1px solid rgba(255,255,255,0.05);padding-bottom:8px}.card h2 .badge{float:right;font-size:10px;color:#666}";
    html += ".cell{flex:1;padding:10px 0;text-align:center;border-radius:8px;cursor:pointer;background:rgba(255,255,255,0.04);border:1px solid rgba(255,255,255,0.08);font-weight:bold;font-size:14px;color:#888}";
    html += ".cell.active{background:rgba(0,210,255,0.12);border-color:#00d2ff;color:#00d2ff}";
    html += ".scell{flex:1;padding:10px 0;text-align:center;border-radius:8px;cursor:pointer;background:rgba(255,255,255,0.04);border:1px solid rgba(255,255,255,0.08);font-weight:bold;font-size:14px;color:#888}";
    html += ".scell.active{background:rgba(207,126,255,0.14);border-color:#cf7eff;color:#cf7eff}";
    html += ".cell-row{display:flex;gap:6px;margin-bottom:10px}";
    html += ".chbtn{flex:1;padding:12px 0;text-align:center;border-radius:8px;cursor:pointer;background:rgba(255,255,255,0.04);border:1px solid rgba(255,255,255,0.08);font-weight:bold;font-size:16px;color:#888}";
    html += ".chbtn.active{background:rgba(0,255,136,0.15);border-color:#00ff88;color:#00ff88;box-shadow:0 0 8px rgba(0,255,136,0.3)}";
    html += ".ch-row{display:flex;gap:6px;margin-bottom:4px}";
    html += ".eq-btns{display:flex;gap:6px;flex-wrap:wrap}.eq-btns .btn{flex:1;min-width:60px;padding:9px 4px;font-size:11px;background:rgba(255,255,255,0.06);border:1px solid rgba(255,255,255,0.12);color:#aaa}.eq-btns .btn.active{background:linear-gradient(135deg,#00d2ff,#0077ff);border-color:#00d2ff;color:#fff}";
    html += ".srv-edit{display:flex;gap:6px;align-items:center;margin-bottom:6px}";
    html += ".srv-edit .label{width:24px;text-align:center;font-weight:bold;color:#00d2ff;font-size:12px}";
    html += ".srv-edit input{flex:1}";
    html += ".control-group{margin-bottom:10px}.control-group label{display:block;color:#888;font-size:11px;margin-bottom:3px}";
    html += "input[type=range]{width:100%;height:4px;-webkit-appearance:none;background:linear-gradient(to right,#00d2ff,#0077ff);border-radius:2px;outline:none}";
    html += "input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:16px;height:16px;border-radius:50%;background:#00d2ff;cursor:pointer}";
    html += "select,input[type=number],input[type=text],input[type=password]{width:100%;padding:8px 10px;border-radius:8px;border:1px solid rgba(255,255,255,0.08);background:rgba(255,255,255,0.05);color:#fff;font-size:13px}";
    html += "select:focus,input:focus{outline:none;border-color:#00d2ff}.btn{padding:8px 14px;border:none;border-radius:8px;font-size:12px;font-weight:bold;cursor:pointer;transition:0.2s;color:#fff}";
    html += ".btn:active{transform:scale(0.97)}.btn-primary{background:linear-gradient(135deg,#00d2ff,#0077ff)}.btn-success{background:linear-gradient(135deg,#00ff88,#00cc66)}";
    html += ".btn-danger{background:linear-gradient(135deg,#ff4444,#cc0000)}.btn-secondary{background:rgba(255,255,255,0.08)}.btn-block{width:100%}";
    html += ".btn-ota{background:linear-gradient(135deg,#ff6b35,#f7931e)}.btn-sm{padding:6px 12px;font-size:11px}";
    html += ".status-grid{display:grid;grid-template-columns:1fr 1fr 1fr 1fr;gap:6px}.status-grid .stat{text-align:center;padding:6px;background:rgba(255,255,255,0.03);border-radius:6px}";
    html += ".status-grid .stat .num{font-size:15px;font-weight:bold;color:#00d2ff}.status-grid .stat .lbl{font-size:8px;color:#666;text-transform:uppercase}";
    html += ".tab-bar{display:flex;gap:4px;margin-bottom:10px;flex-wrap:wrap}.tab-bar .tab{padding:6px 12px;border-radius:6px;cursor:pointer;background:rgba(255,255,255,0.04);color:#666;font-size:11px;border:1px solid transparent}";
    html += ".tab-bar .tab.active{background:rgba(0,210,255,0.1);color:#00d2ff;border-color:rgba(0,210,255,0.2)}.tab-content{display:none}.tab-content.active{display:block}";
    html += ".toast{position:fixed;bottom:10px;left:50%;transform:translateX(-50%);padding:8px 16px;border-radius:8px;color:#fff;font-weight:bold;z-index:1000;display:none;font-size:12px;max-width:90%;text-align:center}";
    html += ".toast.success{background:#00cc66}.toast.error{background:#ff4444}.toast.info{background:#00d2ff}.ota-status{padding:8px;border-radius:6px;background:rgba(255,107,53,0.08);border:1px solid rgba(255,107,53,0.2);margin-top:8px}";
    html += ".ota-status .label{color:#ff6b35;font-weight:bold;font-size:12px}.ota-status .info{color:#888;font-size:11px;margin-top:3px}.buffer-bar{width:100%;height:5px;background:rgba(255,255,255,0.08);border-radius:3px;overflow:hidden;margin-top:4px}";
    html += ".buffer-bar .fill{height:100%;border-radius:3px;transition:width 0.3s}.buffer-bar .fill.green{background:#00ff88}.buffer-bar .fill.yellow{background:#ffaa00}.buffer-bar .fill.red{background:#ff4444}";
    html += ".chart-container{background:rgba(0,0,0,0.3);border-radius:6px;padding:6px;margin-top:6px;height:60px;position:relative}";
    html += ".chart-container canvas{width:100%;height:100%;border-radius:3px}";
    html += ".preset-info{background:rgba(0,210,255,0.04);border:1px solid rgba(0,210,255,0.06);padding:5px 10px;border-radius:6px;margin-top:6px;font-size:11px;color:#888}";
    html += ".preset-info b{color:#00d2ff}";
    html += ".wifi-list{max-height:150px;overflow-y:auto;margin:6px 0;background:rgba(0,0,0,0.2);border-radius:6px;padding:3px}";
    html += ".wifi-item{display:flex;justify-content:space-between;padding:5px 8px;border-bottom:1px solid rgba(255,255,255,0.03);cursor:pointer;transition:0.15s;font-size:12px}";
    html += ".wifi-item:active{background:rgba(0,210,255,0.1)}";
    html += ".wifi-item .ssid{color:#fff}.wifi-item .rssi{color:#888;font-size:10px}";
    html += ".wifi-item .lock{color:#ffaa00;font-size:11px;margin-right:3px}";
    html += ".row{display:flex;gap:6px;flex-wrap:wrap}.row .btn{flex:1;min-width:60px}";
    html += "</style></head><body>";

    html += "<div class='container'><div class='header'><h1>📻 PMR <small>v" + String(VERSION) + "</small></h1>";
    html += "<div class='status-bar'><div class='status-item'><span class='dot' id='wifiDot'></span><span id='wifiStatus'>WiFi</span></div>";
    html += "<div class='status-item'><span class='dot' id='serverDot'></span><span id='serverStatus'>Srv</span></div>";
    html += "<div class='status-item'><span class='dot' id='packetDot'></span><span id='packetStatus'>Pkt</span></div>";
    html += "<div class='status-item'>IP: <span id='ipAddress'>---</span></div></div></div>";

    html += "<div class='grid'><div class='card'><h2>📊 Ячейки памяти <span class='badge' id='cmdLabel'>M1</span></h2>";
    html += "<div class='cell-row'>" + cellButtons + "</div>";
    html += "<div class='preset-info' id='cellInfo'>Index 0 | CH 0 | 0.0.0.0:0/0</div>";
    html += "<div class='status-grid'>";
    html += "<div class='stat'><div class='num' id='statChannel'>-</div><div class='lbl'>CH</div></div>";
    html += "<div class='stat'><div class='num' id='statIndex'>-</div><div class='lbl'>Index</div></div>";
    html += "<div class='stat'><div class='num' id='statVolume'>50%</div><div class='lbl'>Vol</div></div>";
    html += "<div class='stat'><div class='num' id='statSNR'>0dB</div><div class='lbl'>SNR</div></div>";
    html += "<div class='stat'><div class='num' id='statPackets'>0</div><div class='lbl'>Pkts</div></div>";
    html += "<div class='stat'><div class='num' id='statBuffer'>0/48</div><div class='lbl'>Buf</div></div>";
    html += "<div class='stat'><div class='num' id='statLatency'>0ms</div><div class='lbl'>Lat</div></div>";
    html += "<div class='stat'><div class='num' id='statDrops'>0</div><div class='lbl'>Drop</div></div>";
    html += "</div><div class='buffer-bar'><div class='fill green' id='bufferFill' style='width:0%'></div></div>";
    html += "<div class='chart-container'><canvas id='latencyChart'></canvas></div></div>";

    // Карточка серверов S1..S5 (v4.1.0 - раздел записи IP под кнопкой)
    html += "<div class='card'><h2>🌐 Серверы (S1..S5) <span class='badge' id='srvLabel'>S1</span></h2>";
    html += "<div class='cell-row'>" + serverButtons + "</div>";
    html += "<div class='preset-info' id='srvInfo'>IP: 0.0.0.0</div>";
    html += "<button class='btn btn-secondary btn-sm btn-block' onclick='toggleSrvEdit()' style='margin-top:4px;'>💾 Записать IP в ячейку сервера</button>";
    html += "<div id='srvEdit' style='display:none;margin-top:6px;'><div class='control-group'>";
    for (int i = 0; i < MAX_SERVERS; i++) {
        html += "<div class='srv-edit'><span class='label'>S" + String(i + 1) + "</span>";
        html += "<input type='text' id='srvIP" + String(i) + "' value='" + String(servers[i].ip) + "' placeholder='IP сервера'>";
        html += "<button class='btn btn-success btn-sm' onclick='saveServer(" + String(i) + ")'>✓</button></div>";
    }
    html += "</div></div></div>";

    // Карточка канала CH (v4.1.0 - отдельная карточка после Серверов)
    html += "<div class='card'><h2>📻 Канал <span class='badge' id='channelDisplay'>5/8</span></h2>";
    html += "<div class='ch-row'>" + chButtons + "</div></div>";

    html += "<div class='card'><div class='tab-bar'>";
    html += "<div class='tab active' onclick=\"switchTab('controls')\">🎛</div>";
    html += "<div class='tab' onclick=\"switchTab('cell')\">💾</div>";
    html += "<div class='tab' onclick=\"switchTab('wifi')\">🌐</div>";
    html += "<div class='tab' onclick=\"switchTab('ota')\">📦</div></div>";

    // Controls
    html += "<div id='tab-controls' class='tab-content active'>";
    html += "<div class='control-group'><label>🔊 Vol: <span id='volumeDisplay'>50%</span></label>";
    html += "<input type='range' min='0' max='100' value='" + String(currentVolume) + "' oninput='updateVolume(this.value)'></div>";
    html += "<div class='control-group'><label>🎚 Эквалайзер</label>";
    html += "<div class='eq-btns'>";
    for (int e = 0; e < 5; e++) {
        html += "<button class='btn" + String(currentEqMode == e ? " active" : "") + "' onclick='updateEQ(" + String(e) + ")'>" + String(eqModes[e]) + "</button>";
    }
    html += "</div></div></div>";

    // Cell write
    html += "<div id='tab-cell' class='tab-content'>";
    html += "<div class='control-group'><label>💾 Записать в ячейку (M1..M5)</label>";
    html += "<input type='text' id='cellIP' value='" + String(activeIP) + "' placeholder='IP сервера' style='margin-bottom:4px;'>";
    html += "<input type='number' id='cellIndex' value='" + String(activeIndex) + "' min='0' max='999999' placeholder='Index (ID)' style='margin-bottom:4px;'>";
    html += "<input type='number' id='cellCh' value='" + String(activeChannel) + "' min='1' max='8' placeholder='Канал 1-8' style='margin-bottom:4px;'>";
    html += "<div style='display:flex;gap:6px;'>";
    html += "<input type='number' id='cellPrd' value='" + String(activePortPRD) + "' min='1' max='65535' placeholder='Порт приёма'>";
    html += "<input type='number' id='cellPrm' value='" + String(activePortPRM) + "' min='1' max='65535' placeholder='Порт передача'>";
    html += "</div>";
    html += "<button class='btn btn-success btn-block btn-sm' onclick='saveCell()' style='margin-top:8px;'>💾 Записать</button></div></div>";

    // WiFi - 3 сети
    html += "<div id='tab-wifi' class='tab-content'>";
    html += "<div style='margin-bottom:8px;'><div style='color:#888;font-size:11px;margin-bottom:4px;'>📶 Saved Networks</div>";
    html += wifiOptions;
    html += "<div class='row' style='margin-top:6px;'>";
    html += "<button class='btn btn-primary btn-sm' onclick='scanNetworks()'>🔍 Scan</button>";
    html += "<button class='btn btn-success btn-sm' onclick='scanAndConnect()'>📶 Connect</button>";
    html += "</div>";
    html += "<div id='scanResults' style='margin-top:6px;display:none;'></div></div>";
    html += "<div class='control-group'><label>Network 1</label><input type='text' id='ssid1' value='" + String(wifiNetworks[0].ssid) + "'>";
    html += "<input type='password' id='pass1' value='" + String(wifiNetworks[0].password) + "' style='margin-top:4px;'>";
    html += "<input type='number' id='prio1' value='" + String(wifiNetworks[0].priority) + "' style='margin-top:4px;' placeholder='Priority (1-10)'></div>";
    html += "<div class='control-group'><label>Network 2</label><input type='text' id='ssid2' value='" + String(wifiNetworks[1].ssid) + "'>";
    html += "<input type='password' id='pass2' value='" + String(wifiNetworks[1].password) + "' style='margin-top:4px;'>";
    html += "<input type='number' id='prio2' value='" + String(wifiNetworks[1].priority) + "' style='margin-top:4px;' placeholder='Priority (1-10)'></div>";
    html += "<div class='control-group'><label>Network 3</label><input type='text' id='ssid3' value='" + String(wifiNetworks[2].ssid) + "'>";
    html += "<input type='password' id='pass3' value='" + String(wifiNetworks[2].password) + "' style='margin-top:4px;'>";
    html += "<input type='number' id='prio3' value='" + String(wifiNetworks[2].priority) + "' style='margin-top:4px;' placeholder='Priority (1-10)'></div>";
    html += "<button class='btn btn-success btn-block btn-sm' onclick='saveWiFi()'>💾 Save</button>";
    html += "<div class='row' style='margin-top:8px;'>";
    html += "<button class='btn btn-danger btn-sm' onclick='resetDevice()'>🔄 Reset</button>";
    html += "<button class='btn btn-secondary btn-sm' onclick='rebootDevice()'>🔁 Reboot</button>";
    html += "</div></div>";

    // OTA
    html += "<div id='tab-ota' class='tab-content'>";
    html += "<div class='ota-status'><div class='label'>📦 OTA Update</div>";
    html += "<div class='info'>Обновление по WiFi (Arduino IDE, порт pmr-receiver, пароль admin123)</div></div>";
    html += "<div style='margin-top:8px;padding:8px;background:rgba(0,0,0,0.2);border-radius:6px;font-size:10px;color:#888;display:flex;justify-content:space-between;flex-wrap:wrap;'>";
    html += "<span>📍 pmr-receiver.local</span>";
    html += "<span>🔑 admin123</span>";
    html += "<span>📦 v" + String(VERSION) + "</span></div>";
    html += "<button class='btn btn-ota btn-block btn-sm' onclick='otaUpdate()' style='margin-top:8px;'>🚀 Update</button></div>";

    html += "</div></div></div><div class='toast' id='toast'></div>";

    html += "<script>";
    html += "const ctx=document.getElementById('latencyChart').getContext('2d');const latencyData=[];const maxPoints=40;let chartWidth=0;";
    html += "function resizeCanvas(){const c=document.querySelector('.chart-container');if(c){chartWidth=c.clientWidth-12;document.getElementById('latencyChart').width=chartWidth;document.getElementById('latencyChart').height=50;}}";
    html += "function drawChart(){const canvas=document.getElementById('latencyChart');const ctx=canvas.getContext('2d');const w=canvas.width;const h=canvas.height;ctx.clearRect(0,0,w,h);";
    html += "if(latencyData.length<2){ctx.fillStyle='#666';ctx.font='9px sans-serif';ctx.textAlign='center';ctx.fillText('Waiting...',w/2,h/2);return;}";
    html += "const maxLat=Math.max(300,Math.max(...latencyData)+20);const step=w/maxPoints;";
    html += "ctx.beginPath();ctx.strokeStyle='#00d2ff';ctx.lineWidth=1.5;ctx.shadowColor='#00d2ff';ctx.shadowBlur=6;";
    html += "const start=Math.max(0,latencyData.length-maxPoints);for(let i=start;i<latencyData.length;i++){const x=(i-start)*step;const y=h-(latencyData[i]/maxLat*h);if(i===start)ctx.moveTo(x,y);else ctx.lineTo(x,y);}ctx.stroke();";
    html += "ctx.shadowBlur=0;ctx.fillStyle='rgba(0,210,255,0.08)';ctx.beginPath();const lastY=h-(latencyData[latencyData.length-1]/maxLat*h);ctx.lineTo(latencyData.length*step,lastY);ctx.lineTo((latencyData.length-1)*step,h);ctx.closePath();ctx.fill();";
    html += "ctx.fillStyle='#666';ctx.font='8px sans-serif';ctx.textAlign='left';ctx.fillText('0',0,h-4);ctx.fillText(maxLat.toFixed(0),w-20,8);}";
    html += "function switchTab(t){document.querySelectorAll('.tab').forEach(x=>x.classList.remove('active'));document.querySelectorAll('.tab-content').forEach(x=>x.classList.remove('active'));document.querySelector(`.tab[onclick=\"switchTab('${t}')\"]`).classList.add('active');document.getElementById(`tab-${t}`).classList.add('active');}";
    html += "function showToast(m,t){const toast=document.getElementById('toast');toast.textContent=m;toast.className='toast '+t;toast.style.display='block';setTimeout(()=>{toast.style.display='none';},2500);}";
    html += "function updateVolume(v){document.getElementById('volumeDisplay').textContent=v+'%';document.getElementById('statVolume').textContent=v+'%';fetch('/control?volume='+v);}";
    html += "function updateChannel(v){v=parseInt(v);document.getElementById('channelDisplay').textContent=v+'/8';document.getElementById('statChannel').textContent=v;document.querySelectorAll('.chbtn').forEach(x=>x.classList.remove('active'));const cb=document.getElementById('chBtn'+v);if(cb)cb.classList.add('active');fetch('/control?channel='+v);}";
    html += "function updateEQ(v){const n=['NORMAL','BASS','TREBLE','VOCAL','LOUD'];document.querySelectorAll('.eq-btns .btn').forEach(b=>b.classList.remove('active'));document.querySelectorAll('.eq-btns .btn')[v].classList.add('active');fetch('/control?eq='+v);}";
    html += "function selectCell(n){document.querySelectorAll('.cell').forEach(x=>x.classList.remove('active'));document.getElementById('cellBtn'+n).classList.add('active');fetch('/cell_set?set='+n).then(r=>r.text()).then(d=>{showToast('Cell M'+(n+1)+' active','success');setTimeout(()=>location.reload(),600);});}";
    html += "function selectServer(n){document.querySelectorAll('.scell').forEach(x=>x.classList.remove('active'));document.getElementById('srvBtn'+n).classList.add('active');fetch('/server_set?set='+n).then(r=>r.text()).then(d=>{showToast('Server S'+(n+1)+' active','success');setTimeout(()=>location.reload(),600);});}";
    html += "function toggleSrvEdit(){const el=document.getElementById('srvEdit');el.style.display=(el.style.display==='none')?'block':'none';}";
    html += "function saveServer(n){const ip=document.getElementById('srvIP'+n).value.trim();if(!ip){showToast('Введите IP','error');return;}const d={server:n,ip:ip};fetch('/server',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(d)}).then(r=>r.text()).then(d=>{if(d==='OK'){showToast('Saved S'+(n+1)+': '+ip,'success');setTimeout(()=>location.reload(),800);}else{showToast('Error','error');}});}";
    html += "function saveCell(){const ac=document.querySelector('.cell-row .cell.active')||document.getElementById('cellBtn0');const cell=parseInt(ac.getAttribute('data-cell'));const d={cell:cell,index:parseInt(document.getElementById('cellIndex').value)||0,channel:parseInt(document.getElementById('cellCh').value)||5,ip:document.getElementById('cellIP').value,port_prm:parseInt(document.getElementById('cellPrm').value)||26010,port_prd:parseInt(document.getElementById('cellPrd').value)||16000};fetch('/cell',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(d)}).then(r=>r.text()).then(d=>{if(d==='OK'){showToast('Saved to M'+(cell+1),'success');setTimeout(()=>location.reload(),800);}else{showToast('Error','error');}});}";
    html += "function scanNetworks(){const div=document.getElementById('scanResults');div.style.display='block';div.innerHTML='<div style=\"color:#888;text-align:center;padding:10px;font-size:12px;\">🔍 Scanning...</div>';fetch('/scan').then(r=>r.json()).then(data=>{if(!data||data.length===0){div.innerHTML='<div style=\"color:#888;text-align:center;padding:10px;font-size:12px;\">No networks</div>';return;}let html='<div class=\"wifi-list\">';data.forEach(n=>{const lock=n.secured?'🔒':'';html+=`<div class=\"wifi-item\" onclick=\"selectNetwork('${n.ssid}')\"><span class=\"ssid\">${lock} ${n.ssid}</span><span class=\"rssi\">${n.rssi}dBm</span></div>`;});html+='</div>';div.innerHTML=html;});}";
    html += "function selectNetwork(ssid){document.getElementById('ssid1').value=ssid;showToast('SSID: '+ssid,'info');}";
    html += "function saveWiFi(){const d={ssid1:document.getElementById('ssid1').value,pass1:document.getElementById('pass1').value,prio1:parseInt(document.getElementById('prio1').value)||0,ssid2:document.getElementById('ssid2').value,pass2:document.getElementById('pass2').value,prio2:parseInt(document.getElementById('prio2').value)||0,ssid3:document.getElementById('ssid3').value,pass3:document.getElementById('pass3').value,prio3:parseInt(document.getElementById('prio3').value)||0};fetch('/wifi',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(d)}).then(()=>{showToast('Saved','success');setTimeout(()=>location.reload(),1500);});}";
    html += "function scanAndConnect(){showToast('Connecting...','info');fetch('/scan_connect').then(()=>{showToast('Connected!','success');setTimeout(()=>location.reload(),2000);});}";
    html += "function resetDevice(){if(confirm('Reset all cells?')){fetch('/reset',{method:'POST'}).then(()=>{showToast('Resetting...','info');setTimeout(()=>location.reload(),2000);});}}";
    html += "function rebootDevice(){if(confirm('Reboot?')){fetch('/reboot',{method:'POST'}).then(()=>{showToast('Rebooting...','info');setTimeout(()=>location.reload(),3000);});}}";
    html += "function otaUpdate(){showToast('OTA: используйте Arduino IDE (порт pmr-receiver, пароль admin123)','info');}";
    html += "function updateStatus(){fetch('/status').then(r=>r.json()).then(d=>{";
    html += "document.getElementById('statChannel').textContent=d.channel;";
    html += "document.getElementById('statIndex').textContent=d.index;";
    html += "document.getElementById('statVolume').textContent=d.volume+'%';";
    html += "document.getElementById('statSNR').textContent=d.snr+'dB';";
    html += "document.getElementById('statPackets').textContent=d.packets;";
    html += "document.getElementById('statBuffer').textContent=d.bufferLevel+'/'+d.bufferMax;";
    html += "document.getElementById('statLatency').textContent=d.latency+'ms';";
    html += "document.getElementById('statDrops').textContent=d.bufferDrops;";
    html += "document.getElementById('ipAddress').textContent=d.ip;";
    html += "document.getElementById('cmdLabel').textContent='M'+d.cell;";
    html += "document.getElementById('cellInfo').textContent='Index '+d.index+' | CH '+d.channel+' | '+d.serverIp+':'+d.port_prd+'/'+d.port_prm;";
    html += "const fill=document.getElementById('bufferFill');const l=(d.bufferLevel/d.bufferTarget*100);";
    html += "fill.style.width=Math.min(l,100)+'%';";
    html += "if(l<50){fill.className='fill green';}else if(l<80){fill.className='fill yellow';}else{fill.className='fill red';}";
    html += "const wd=document.getElementById('wifiDot');if(d.wifiConnected){wd.className='dot green';document.getElementById('wifiStatus').textContent='WiFi';}else{wd.className='dot red';document.getElementById('wifiStatus').textContent='OFF';}";
    html += "const sd=document.getElementById('serverDot');if(d.registered){sd.className='dot green';document.getElementById('serverStatus').textContent='Srv';}else{sd.className='dot red';document.getElementById('serverStatus').textContent='OFF';}";
    html += "const pd=document.getElementById('packetDot');if(d.packets>0){pd.className='dot blue';document.getElementById('packetStatus').textContent=d.packets;}else{pd.className='dot yellow';document.getElementById('packetStatus').textContent='...';}";
    html += "if(d.latency>0){latencyData.push(d.latency);if(latencyData.length>maxPoints*2)latencyData.splice(0,latencyData.length-maxPoints);drawChart();}";
    html += "document.querySelectorAll('.cell').forEach(x=>{x.classList.remove('active');});const ac=document.getElementById('cellBtn'+(d.cell-1));if(ac)ac.classList.add('active');";
    html += "document.querySelectorAll('.chbtn').forEach(x=>{x.classList.remove('active');});const cc=document.getElementById('chBtn'+d.channel);if(cc)cc.classList.add('active');";
    html += "document.querySelectorAll('.scell').forEach(x=>{x.classList.remove('active');});const sc=document.getElementById('srvBtn'+(d.server-1));if(sc)sc.classList.add('active');";
    html += "document.getElementById('srvLabel').textContent='S'+d.server;";
    html += "document.getElementById('srvInfo').textContent='IP: '+d.serverIp;";
    html += "});}";
    html += "resizeCanvas();updateStatus();setInterval(updateStatus,1000);window.addEventListener('resize',resizeCanvas);";
    html += "</script></body></html>";
    return html;
}

void handleRoot() { server.send(200, "text/html", getWebPage()); }

// ============================================================================
// ЗАДАЧИ
// ============================================================================

void taskReceive(void* param) {
    uint8_t buffer[PACKET_SIZE + 10];
    bool firstPacket = true;

    while (true) {
        if (WiFi.status() == WL_CONNECTED && !otaInProgress) {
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
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

// ============================================================================
// ЗАДАЧА ВОСПРОИЗВЕДЕНИЯ (v4.0.3)
// ============================================================================

void taskPlayback(void* param) {
    const TickType_t xFrequency = pdMS_TO_TICKS(20);
    TickType_t xLastWakeTime = xTaskGetTickCount();
    unsigned long lastBufferLog = 0;

    static int localConsecutiveOverflows = 0;
    static int localAdaptiveTarget = TARGET_BUFFER_LEVEL;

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

        if (!otaInProgress && rxCount > 0) {
            int16_t* buffer = rxAudioBuffers[rxReadIdx];
            if (buffer != NULL) {
                playAudioI2S(buffer, FRAME_SAMPLES);
            }
            rxReadIdx = (rxReadIdx + 1) % RX_BUFFER_SIZE;
            rxCount--;
        } else if (!otaInProgress) {
            static int16_t silence[FRAME_SAMPLES] = {0};
            playAudioI2S(silence, FRAME_SAMPLES);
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
                "🎚️ AGC: %.2f, Noise: %.1f\n"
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
                currentAGC, noiseFloor,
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

    pinMode(LED_WIFI_PIN, OUTPUT);
    digitalWrite(LED_WIFI_PIN, LOW);

    Serial.println("\n\n=== PMR RECEIVER v" VERSION " ===");
    Serial.println("=========================================");
    Serial.printf("📊 Sample rate: %d Hz\n", SAMPLE_RATE);
    Serial.printf("💾 Free heap: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("📦 Buffer size: %d frames (target: %d)\n", RX_BUFFER_SIZE, TARGET_BUFFER_LEVEL);
    Serial.printf("🌐 Networks: %d\n", MAX_WIFI_NETWORKS);
    Serial.printf("💾 Cells: %d\n", MAX_CELLS);
    Serial.println("=========================================");

    loadSettings();

    applyActiveCell();

    Serial.printf("🔧 Active cell M%d: Index=%d, CH=%d, IP=%s, Ports %d/%d\n",
                  activeCell + 1, activeIndex, activeChannel, activeIP,
                  activePortPRM, activePortPRD);

    setupI2S();

    for (int i = 0; i < EQ_BANDS; i++) eqGains[i] = eqPresets[currentEqMode][i];
    updateChannelParams();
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

    // Индикация подключения к WiFi миганием синего светодиода (активный LOW).
    // При подключении к WiFi — мигает с периодом LED_BLINK_PERIOD_MS;
    // без подключения — светодиод погашен.
    bool wifiOk = (WiFi.status() == WL_CONNECTED);
    unsigned long now = millis();
    if (wifiOk) {
        if (now - lastLedToggle >= LED_BLINK_PERIOD_MS) {
            lastLedToggle = now;
            ledState = !ledState;
            digitalWrite(LED_WIFI_PIN, ledState ? LOW : HIGH);
        }
    } else {
        if (ledState) { ledState = false; digitalWrite(LED_WIFI_PIN, HIGH); }
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}