// main.cpp
#include <Arduino.h>
#include <WiFi.h>
#include <SPI.h>
#include <ADS1256.h>
#include "config.h"

#define BATCH_SIZE 32
#define CHANNELS 8
#define TARGET_SAMPLING_RATE_HZ 350  // [수정] 목표 주파수 350Hz 설정

const int DRDY_PIN = 3;
const int RST_PIN = 2;
const int CS_PIN = 7;

WiFiClient client;
ADS1256 adc(DRDY_PIN, RST_PIN, -1, CS_PIN, 2.5);

// 전송 및 수집 제어용 버퍼 규격
int32_t emgPacket[BATCH_SIZE][CHANNELS];
int dataCount = 0;

// 인터럽트 동기화용 하드웨어 제어 플래그
volatile bool timerTriggered = false;
hw_timer_t * timer = NULL;
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;

// ==============================================================================
// 타이머 인터럽트 서비스 루틴 (ISR)
// ==============================================================================
void IRAM_ATTR onTimer() {
    portENTER_CRITICAL_ISR(&timerMux);
    timerTriggered = true; // 4ms 주기가 도달했음을 플래그로 마킹
    portEXIT_CRITICAL_ISR(&timerMux);
}

void setup()
{
    // Serial.begin(115200);
    
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);
    }

    client.setNoDelay(true);
    SPI.begin(4, 5, 6, 7);
    adc.InitializeADC();

    // ADS1256 내부 변환 속도는 최고 속도로 열어두어 8채널 스캔 오버헤드를 최소화
    adc.setDRATE(DRATE_30000SPS);
    adc.setPGA(PGA_1);

    // ==============================================================================
    // 하드웨어 타이머 제어 및 알람 인터럽트 등록
    // ==============================================================================
    // 타이머 0번 채택, 분주비 80 (1MHz 변환, 1tick = 1us)
    timer = timerBegin(0, 80, true);
    timerAttachInterrupt(timer, &onTimer, true);
    
    // 250Hz 타이머 알람 주기 설정 (1,000,000us / 250Hz = 4,000us 간격 발생)
    uint64_t alarmMicroSeconds = 1000000 / TARGET_SAMPLING_RATE_HZ;
    timerAlarmWrite(timer, alarmMicroSeconds, true);
    timerAlarmEnable(timer);

    // Serial.println("[SUCCESS] 하드웨어 onTimer 기반 고정 350Hz 8채널 수집 모드 가동");
}

void loop()
{
    if (!client.connected())
    {
        client.connect(SERVER_IP, SERVER_PORT);
        return;
    }

    bool processAcquisition = false;

    // 인터럽트 변수 무결성 확보용 크리티컬 섹션 제어
    portENTER_CRITICAL(&timerMux);
    if (timerTriggered) {
        timerTriggered = false;
        processAcquisition = true;
    }
    portEXIT_CRITICAL(&timerMux);

    // 4ms 정밀 타이밍 주기에만 진입하여 ADC 값 디코딩 처리
    if (processAcquisition) {
        adc.readWholeData(emgPacket[dataCount]);
        dataCount++;

        // 32개 배치 단위 충족 시 PC 서버로 일괄 스트리밍 전송
        if(dataCount >= BATCH_SIZE) {
            client.write((const uint8_t*)emgPacket, sizeof(emgPacket));
            dataCount = 0;
        }
    }
}