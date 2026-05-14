#include <Arduino.h>
#include <WiFi.h>
#include <SPI.h>
#include <ADS1256.h>

#define BATCH_SIZE 32
#define CHANNELS 8

const char *ssid = "capstone_test";
const char *password = "kim09309";
const char *serverIP = "192.168.137.1";
const uint16_t serverPort = 5000;

const int DRDY_PIN = 3;
const int RST_PIN = 2;
const int CS_PIN = 7;

WiFiClient client;
ADS1256 adc(DRDY_PIN, RST_PIN, -1, CS_PIN, 2.5);
int32_t emgPacket[BATCH_SIZE][CHANNELS];
int dataCount;

void setup()
{
    dataCount = 0;

    // Serial.begin(921600);

    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);
        // Serial.print(".");
    }

    client.setNoDelay(true);

    SPI.begin(4, 5, 6, 7);

    adc.InitializeADC();

    adc.setDRATE(DRATE_30000SPS);
    adc.setPGA(PGA_1);

    // Serial.println("[INFO] ADS1256 고속 8채널 모드 시작");
}

void loop()
{
    if (!client.connected())
    {
        client.connect(serverIP, serverPort);
        return;
    }

    uint32_t start_time = micros();

    adc.readWholeData(emgPacket[dataCount]);
    uint32_t read_time = micros() - start_time; 
    // Serial.printf("[DATA] CH0: %ld | CH7: %ld\n", emgPacket[0], emgPacket[7]);
    dataCount++;

    if(dataCount >= BATCH_SIZE) {
        uint32_t send_start = micros();
        client.write((const uint8_t*)emgPacket, sizeof(emgPacket));
        uint32_t send_time = micros() - send_start;
        
        // 1초에 한 번만 성능 로그 출력 (평소엔 주석 처리)
        // Serial.printf("Read: %lu us, Send: %lu us\n", read_time, send_time);
        dataCount = 0;
    }
}
