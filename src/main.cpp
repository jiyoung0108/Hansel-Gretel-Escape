
#include <Arduino.h>
#include <DHT.h>
#include <Adafruit_NeoPixel.h>
#include <Servo.h>

// ========================================
// 1. 핀 설정
// ========================================

const int SW1 = 2;
const int SW2 = 3;

const int RED_LED = 4;
const int GREEN_LED = A3;

const int PWMA = 5;
const int AIN1 = 6;
const int AIN2 = 7;
const int STBY = A4;

const int PIXEL_PIN = 8;
const int SERVO_PIN = 9;
const int BUZZER = 10;

const int TRIG = 11;
const int ECHO = 12;
const int DHT_PIN = 13;

const int POT = A0;
const int CDS = A1;
const int RELAY = A2;

// NeoPixel 설정
const int PIXEL_COUNT = 16;
const int ACTIVE_PIXELS = 12;

// 릴레이 작동 조건
const int RELAY_ON = LOW;
const int RELAY_OFF = HIGH;

// ========================================
// 2. 객체 생성
// ========================================

DHT dht(DHT_PIN, DHT22);

Adafruit_NeoPixel pixels(
    PIXEL_COUNT,
    PIXEL_PIN,
    NEO_GRB + NEO_KHZ800
);

Servo lockServo;

// ========================================
// 3. 변수 설정
// ========================================

volatile bool sw1Event = false;
volatile bool sw2Event = false;

unsigned long lastSW1 = 0;
unsigned long lastSW2 = 0;

unsigned long lastDHT = 0;
unsigned long lastDistance = 0;
unsigned long lastPrint = 0;
unsigned long lastPixel = 0;

int potValue = 0;
int cdsValue = 0;
int motorSpeed = 0;
int pixelIndex = 0;

float temperature = NAN;
float humidity = NAN;
float distance = -1;

bool motorEnabled = false;
bool pixelEnabled = false;
bool relayEnabled = false;
bool servoEnabled = false;

// ========================================
// 4. 스위치 인터럽트
// ========================================

void sw1ISR() {
    sw1Event = true;
}

void sw2ISR() {
    sw2Event = true;
}

// ========================================
// 5. 초음파센서
// ========================================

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

// ========================================
// 6. 모터 제어
// ========================================

void stopMotor() {
    analogWrite(PWMA, 0);
    digitalWrite(STBY, LOW);

    motorSpeed = 0;
    motorEnabled = false;
}

void updateMotor() {
    if (!motorEnabled) {
        return;
    }

    motorSpeed = map(
        potValue, 0, 1023, 0, 180
    );

    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, LOW);
    digitalWrite(STBY, HIGH);

    analogWrite(PWMA, motorSpeed);
}

// ========================================
// 7. NeoPixel 제어
// ========================================

void updatePixels(unsigned long now) {
    if (!pixelEnabled) {
        return;
    }

    if (now - lastPixel >= 150) {
        lastPixel = now;

        pixels.clear();

        pixels.setPixelColor(
            pixelIndex,
            pixels.Color(100, 0, 255)
        );

        pixels.show();

        pixelIndex++;

        if (pixelIndex >= ACTIVE_PIXELS) {
            pixelIndex = 0;
        }
    }
}

// ========================================
// 8. 스위치 처리
// ========================================

void updateSwitches(unsigned long now) {

    noInterrupts();

    bool event1 = sw1Event;
    bool event2 = sw2Event;

    sw1Event = false;
    sw2Event = false;

    interrupts();

    if (event1 && now - lastSW1 >= 50) {
        lastSW1 = now;

        tone(BUZZER, 440, 150);

        Serial.println("SW1 PRESSED");
    }

    if (event2 && now - lastSW2 >= 50) {
        lastSW2 = now;

        tone(BUZZER, 880, 150);

        Serial.println("SW2 PRESSED");
    }

    digitalWrite(
        RED_LED,
        digitalRead(SW1) == LOW
    );

    digitalWrite(
        GREEN_LED,
        digitalRead(SW2) == LOW
    );
}

// ========================================
// 9. 센서 측정
// ========================================

void updateSensors(unsigned long now) {

    potValue = analogRead(POT);
    cdsValue = analogRead(CDS);

    if (now - lastDHT >= 2000) {
        lastDHT = now;

        temperature = dht.readTemperature();
        humidity = dht.readHumidity();
    }

    if (now - lastDistance >= 200) {
        lastDistance = now;

        distance = readDistance();
    }
}

// ========================================
// 10. 시리얼 명령 처리
// ========================================

void handleSerial() {

    while (Serial.available() > 0) {

        char cmd = Serial.read();

        switch (cmd) {

            // DC 모터 시작
            case 'M':
                motorEnabled = true;
                Serial.println("MOTOR ON");
                break;

            // DC 모터 정지
            case 'S':
                stopMotor();
                Serial.println("MOTOR OFF");
                break;

            // 서보모터 열기
            case 'O':
                if (!servoEnabled) {
                    lockServo.attach(SERVO_PIN);
                    servoEnabled = true;
                }

                lockServo.write(120);
                Serial.println("LOCK OPEN");
                break;

            // 서보모터 닫기
            case 'L':
                if (!servoEnabled) {
                    lockServo.attach(SERVO_PIN);
                    servoEnabled = true;
                }

                lockServo.write(30);
                Serial.println("LOCK CLOSED");
                break;

            // 릴레이 작동 전환
            case 'R':
                relayEnabled = !relayEnabled;

                digitalWrite(
                    RELAY,
                    relayEnabled
                    ? RELAY_ON
                    : RELAY_OFF
                );

                Serial.println(
                    relayEnabled
                    ? "RELAY ON"
                    : "RELAY OFF"
                );
                break;

            // NeoPixel 작동 전환
            case 'P':
                pixelEnabled = !pixelEnabled;

                if (!pixelEnabled) {
                    pixels.clear();
                    pixels.show();
                }

                Serial.println(
                    pixelEnabled
                    ? "PIXEL ON"
                    : "PIXEL OFF"
                );
                break;

            // 부저 테스트
            case 'B':
                tone(BUZZER, 1000, 300);
                Serial.println("BUZZER");
                break;

            // 모든 출력 정지
            case 'X':
                stopMotor();

                pixelEnabled = false;
                pixels.clear();
                pixels.show();

                relayEnabled = false;
                digitalWrite(RELAY, RELAY_OFF);

                noTone(BUZZER);

                if (servoEnabled) {
                    lockServo.detach();
                    servoEnabled = false;
                }

                Serial.println("ALL ACTUATORS STOP");
                break;
        }
    }
}

// ========================================
// 11. 센서 상태 출력
// ========================================

void printStatus(unsigned long now) {

    if (now - lastPrint < 1000) {
        return;
    }

    lastPrint = now;

    Serial.print("POT: ");
    Serial.print(potValue);

    Serial.print(" | CDS: ");
    Serial.print(cdsValue);

    Serial.print(" | TEMP: ");
    Serial.print(temperature);

    Serial.print(" | HUM: ");
    Serial.print(humidity);

    Serial.print(" | DIST: ");
    Serial.print(distance);

    Serial.print(" | PWM: ");
    Serial.println(motorSpeed);
}

// ========================================
// 12. 초기 설정
// ========================================

void setup() {

    Serial.begin(115200);

    pinMode(SW1, INPUT_PULLUP);
    pinMode(SW2, INPUT_PULLUP);

    pinMode(RED_LED, OUTPUT);
    pinMode(GREEN_LED, OUTPUT);

    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, LOW);

    pinMode(POT, INPUT);
    pinMode(CDS, INPUT);

    pinMode(TRIG, OUTPUT);
    pinMode(ECHO, INPUT);

    digitalWrite(TRIG, LOW);

    pinMode(BUZZER, OUTPUT);

    digitalWrite(RELAY, RELAY_OFF);
    pinMode(RELAY, OUTPUT);

    digitalWrite(STBY, LOW);
    pinMode(STBY, OUTPUT);

    pinMode(PWMA, OUTPUT);
    pinMode(AIN1, OUTPUT);
    pinMode(AIN2, OUTPUT);

    digitalWrite(AIN1, LOW);
    digitalWrite(AIN2, LOW);

    stopMotor();

    dht.begin();

    pixels.begin();
    pixels.setBrightness(20);
    pixels.clear();
    pixels.show();

    attachInterrupt(
        digitalPinToInterrupt(SW1),
        sw1ISR,
        FALLING
    );

    attachInterrupt(
        digitalPinToInterrupt(SW2),
        sw2ISR,
        FALLING
    );

    Serial.println("====================");
    Serial.println("WITCH'S BOX");
    Serial.println("HARDWARE SYSTEM READY");
    Serial.println("====================");
}

// ========================================
// 13. 메인 반복문
// ========================================

void loop() {

    unsigned long now = millis();

    handleSerial();
    updateSwitches(now);
    updateSensors(now);
    updateMotor();
    updatePixels(now);
    printStatus(now);
}
