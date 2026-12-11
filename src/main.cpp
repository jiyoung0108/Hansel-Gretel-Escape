#include <Arduino.h>
#include <DHT.h>

const int SW1 = 2;
const int SW2 = 3;

const int RED_LED = 4;
const int GREEN_LED = A3;

const int POT = A0;
const int CDS = A1;

const int TRIG = 11;
const int ECHO = 12;
const int DHT_PIN = 13;

DHT dht(DHT_PIN, DHT22);

unsigned long lastPrint = 0;
unsigned long lastDHT = 0;

float temperature = NAN;
float humidity = NAN;

// 초음파 거리 측정 함수
float readDistance() {
    digitalWrite(TRIG, LOW);
    delayMicroseconds(2);

    digitalWrite(TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG, LOW);

    unsigned long duration =
        pulseIn(ECHO, HIGH, 25000UL);

    if (duration == 0) {
        return -1;
    }

    return duration * 0.0343 / 2.0;
}

void setup() {
    Serial.begin(115200);

    pinMode(SW1, INPUT_PULLUP);
    pinMode(SW2, INPUT_PULLUP);

    pinMode(RED_LED, OUTPUT);
    pinMode(GREEN_LED, OUTPUT);

    pinMode(POT, INPUT);
    pinMode(CDS, INPUT);

    pinMode(TRIG, OUTPUT);
    pinMode(ECHO, INPUT);

    digitalWrite(TRIG, LOW);

    dht.begin();
}

void loop() {
    // 스위치 및 LED
    digitalWrite(RED_LED,
                 digitalRead(SW1) == LOW);

    digitalWrite(GREEN_LED,
                 digitalRead(SW2) == LOW);

    // 온습도는 2초마다 측정
    if (millis() - lastDHT >= 2000) {
        lastDHT = millis();

        temperature = dht.readTemperature();
        humidity = dht.readHumidity();
    }

    // 센서값은 200ms마다 출력
    if (millis() - lastPrint >= 200) {
        lastPrint = millis();

        int potValue = analogRead(POT);
        int cdsValue = analogRead(CDS);
        float distance = readDistance();

        Serial.print("POT: ");
        Serial.print(potValue);

        Serial.print(" | CDS: ");
        Serial.print(cdsValue);

        Serial.print(" | TEMP: ");
        Serial.print(temperature);

        Serial.print(" | HUM: ");
        Serial.print(humidity);

        Serial.print(" | DIST: ");
        Serial.println(distance);
    }
}