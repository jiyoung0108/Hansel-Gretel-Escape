#include <Arduino.h>

const int SW1 = 2;
const int SW2 = 3;

const int RED_LED = 4;
const int GREEN_LED = A3;

const int POT = A0;
const int CDS = A1;

unsigned long lastPrint = 0;

void setup() {
    Serial.begin(115200);

    pinMode(SW1, INPUT_PULLUP);
    pinMode(SW2, INPUT_PULLUP);

    pinMode(RED_LED, OUTPUT);
    pinMode(GREEN_LED, OUTPUT);

    pinMode(POT, INPUT);
    pinMode(CDS, INPUT);
}

void loop() {
    // 기존 스위치 및 LED 제어
    digitalWrite(RED_LED, digitalRead(SW1) == LOW);
    digitalWrite(GREEN_LED, digitalRead(SW2) == LOW);

    // ADC 센서값 읽기
    int potValue = analogRead(POT);
    int cdsValue = analogRead(CDS);

    // 200ms마다 센서값 출력
    if (millis() - lastPrint >= 200) {
        lastPrint = millis();

        Serial.print("POT: ");
        Serial.print(potValue);

        Serial.print(" | CDS: ");
        Serial.println(cdsValue);
    }
}