
// =============================================
// WITCH'S HEART
// Hansel & Gretel Escape Game
// =============================================

#include <Arduino.h>
#include <DHT.h>
#include <Adafruit_NeoPixel.h>
#include <Servo.h>

// =============================================
// 1. 핀 설정
// =============================================

const int SW1 = 3;
const int SW2 = 2;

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

// =============================================
// 2. 게임 설정
// =============================================

const int DARK_THRESHOLD = 20;

const int DISTANCE_MIN = 10;
const int DISTANCE_MAX = 15;

const unsigned long HOLD_TIME = 2000;

const int PIXEL_COUNT = 16;
const int ACTIVE_PIXELS = 8;
const int TARGET_PIXEL = 0;

const unsigned long PIXEL_INTERVAL = 250;

const int MOTOR_PWM = 100;

const int LOCK_ANGLE = 120;
const int OPEN_ANGLE = 30;

// 반대로 작동하면 HIGH와 LOW를 서로 변경
const int RELAY_ON = HIGH;
const int RELAY_OFF = LOW;

// =============================================
// 3. 하드웨어 객체
// =============================================

DHT dht(DHT_PIN, DHT22);

Adafruit_NeoPixel pixels(
    PIXEL_COUNT,
    PIXEL_PIN,
    NEO_GRBW + NEO_KHZ800
);

Servo lockServo;

// =============================================
// 4. 게임 상태
// =============================================

enum GameState {
    IDLE = 0,
    STAGE1 = 1,
    STAGE2 = 2,
    STAGE3 = 3,
    SUCCESS = 4
};

GameState gameState = IDLE;

// =============================================
// 5. 변수 설정
// =============================================

volatile bool sw1Event = false;
volatile bool sw2Event = false;

unsigned long lastSW1 = 0;
unsigned long lastSW2 = 0;

unsigned long lastDHT = 0;
unsigned long lastDistance = 0;
unsigned long lastStatus = 0;
unsigned long lastPixel = 0;

unsigned long holdStart = 0;
unsigned long holdElapsed = 0;

bool holding = false;

int potValue = 0;
int cdsValue = 0;

float temperature = NAN;
float humidity = NAN;

int distance = -1;

int savedTemperature = 0;
int savedHumidity = 0;

int secretCode = 0;
int inputCode = 0;

int pixelIndex = 0;
int pixelDirection = 1;

bool servoMoving = false;
unsigned long servoStart = 0;

bool endingPending = false;
unsigned long endingStart = 0;

bool warningActive = false;
unsigned long warningStart = 0;

bool frameReceiving = false;
char rxBuffer[85];
uint8_t rxLength = 0;
unsigned long rxLast = 0;

// =============================================
// 6. UART 프로토콜
// =============================================

// 패킷 구조: <CMD LEN DATA>
// CMD: 16진수 문자 2개
// LEN: DATA 길이, 16진수 문자 2개

void printHexByte(uint8_t value) {
    const char hex[] = "0123456789ABCDEF";

    Serial.write(hex[value >> 4]);
    Serial.write(hex[value & 0x0F]);
}

void sendPacket(uint8_t cmd, const char* data) {
    size_t len = strlen(data);

    Serial.write('<');

    printHexByte(cmd);
    printHexByte((uint8_t)len);

    Serial.print(data);
    Serial.println('>');
}

void sendEvent(const char* message) {
    sendPacket(0x90, message);
}

void sendAck(uint8_t cmd) {
    char data[3];

    snprintf(data, sizeof(data), "%02X",
             (unsigned int)cmd);

    sendPacket(0x80, data);
}

void sendError(const char* message) {
    sendPacket(0xFF, message);
}

// =============================================
// 7. 스위치 인터럽트
// =============================================

void sw1ISR() {
    sw1Event = true;
}

void sw2ISR() {
    sw2Event = true;
}

// =============================================
// 8. DC 모터 제어
// =============================================

void motorStart() {
    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, LOW);

    digitalWrite(STBY, HIGH);

    analogWrite(PWMA, MOTOR_PWM);
}

void motorStop() {
    analogWrite(PWMA, 0);

    digitalWrite(STBY, LOW);

    digitalWrite(AIN1, LOW);
    digitalWrite(AIN2, LOW);
}

// =============================================
// 9. 서보모터 제어
// =============================================

void moveServo(int angle) {
    lockServo.write(angle);

    if (!lockServo.attached()) {
        lockServo.attach(SERVO_PIN);
    }

    lockServo.write(angle);

    servoMoving = true;
    servoStart = millis();
}

void updateServo(unsigned long now) {
    if (servoMoving &&
        now - servoStart >= 800) {

        lockServo.detach();

        servoMoving = false;
    }
}

// =============================================
// 10. 릴레이 제어
// =============================================

void relayOn() {
    digitalWrite(RELAY, RELAY_ON);
}

void relayOff() {
    digitalWrite(RELAY, RELAY_OFF);
}

// =============================================
// 11. 효과음 및 LED
// =============================================

void successSound() {
    tone(BUZZER, 1200, 200);
}

void errorSound() {
    tone(BUZZER, 250, 300);

    digitalWrite(RED_LED, HIGH);

    warningActive = true;
    warningStart = millis();
}

void updateWarning(unsigned long now) {
    if (warningActive &&
        now - warningStart >= 500) {

        warningActive = false;

        digitalWrite(RED_LED, LOW);
    }
}

// =============================================
// 12. NeoPixel 제어
// =============================================

void clearPixels() {
    pixels.clear();
    pixels.show();
}

void drawMagicCircle() {

    pixels.clear();

    // 초록색 목표 지점
    pixels.setPixelColor(
        TARGET_PIXEL,
        pixels.Color(0, 255, 0)
    );

    // 이동하는 마법의 빛
    if (pixelIndex == TARGET_PIXEL) {

        pixels.setPixelColor(
            pixelIndex,
            pixels.Color(255, 255, 255)
        );

    } else {

        pixels.setPixelColor(
            pixelIndex,
            pixels.Color(100, 0, 255)
        );
    }

    pixels.show();
}

void updateMagicCircle(unsigned long now) {

    if (now - lastPixel >= PIXEL_INTERVAL) {

        lastPixel = now;

        pixelIndex += pixelDirection;

        if (pixelIndex >= ACTIVE_PIXELS - 1) {
            pixelIndex = ACTIVE_PIXELS - 1;
            pixelDirection = -1;
        }

        if (pixelIndex <= 0) {
            pixelIndex = 0;
            pixelDirection = 1;
        }

        drawMagicCircle();
    }
}

// =============================================
// 13. 초음파센서
// =============================================

int readDistance() {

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

    return (int)(duration * 0.0343 / 2.0);
}

// =============================================
// 14. 센서 측정
// =============================================

void updateSensors(unsigned long now) {

    potValue = analogRead(POT);

    cdsValue = analogRead(CDS);

    inputCode = map(
        potValue, 0, 1023, 0, 99
    );

    // 온습도는 게임 시작 전에 측정
    if (gameState == IDLE &&
        !servoMoving &&
        now - lastDHT >= 2000) {

        lastDHT = now;

        temperature = dht.readTemperature();
        humidity = dht.readHumidity();
    }

    // 초음파 측정
    if ((gameState == IDLE ||
         gameState == STAGE2) &&
        now - lastDistance >= 100) {

        lastDistance = now;

        distance = readDistance();
    }
}

// =============================================
// 15. 게임 초기화
// =============================================

void resetGame() {

    gameState = IDLE;

    motorStop();
    relayOff();
    clearPixels();

    moveServo(LOCK_ANGLE);

    noTone(BUZZER);

    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, LOW);

    holdStart = 0;
    holdElapsed = 0;
    holding = false;

    pixelIndex = 0;

    secretCode = 0;

    endingPending = false;
    warningActive = false;

    sendEvent("RESET");
}

// =============================================
// 16. STAGE 1 시작
// =============================================

bool startGame() {

    if (gameState != IDLE) {
        sendError("GAME_BUSY");
        return false;
    }

    if (isnan(temperature) ||
        isnan(humidity)) {

        sendError("SENSOR_NOT_READY");

        return false;
    }

    motorStop();
    relayOff();
    clearPixels();

    moveServo(LOCK_ANGLE);

    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, LOW);

    savedTemperature = (int)temperature;
    savedHumidity = (int)humidity;

    // 100 이상이면 마지막 두 자리 사용
    secretCode = (
        (savedTemperature + savedHumidity)
        % 100 + 100
    ) % 100;

    gameState = STAGE1;

    successSound();

    sendEvent("STAGE1_START");

    return true;
}

// =============================================
// 17. STAGE 2 시작
// =============================================

void startStage2() {

    gameState = STAGE2;

    holding = false;
    holdElapsed = 0;

    successSound();

    sendEvent("STAGE1_CLEAR");
    sendEvent("STAGE2_START");
}

// =============================================
// 18. STAGE 3 시작
// =============================================

void startStage3() {

    gameState = STAGE3;

    pixelIndex = 0;
    pixelDirection = 1;
    lastPixel = millis();

    motorStart();

    drawMagicCircle();

    successSound();

    sendEvent("STAGE2_CLEAR");
    sendEvent("STAGE3_START");
}

// =============================================
// 19. 탈출 성공
// =============================================

void finishGame() {

    gameState = SUCCESS;

    motorStop();

    pixels.clear();

    for (int i = 0; i < ACTIVE_PIXELS; i++) {

        pixels.setPixelColor(
            i,
            pixels.Color(0, 255, 0)
        );
    }

    pixels.show();

    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, HIGH);

    warningActive = false;

    // 모터 정지 후 잠시 뒤 서보 작동
    endingPending = true;
    endingStart = millis();

    sendEvent("STAGE3_CLEAR");
}

void updateEnding(unsigned long now) {

    if (endingPending &&
        now - endingStart >= 300) {

        endingPending = false;

        moveServo(OPEN_ANGLE);

        relayOn();

        tone(BUZZER, 1500, 800);

        sendEvent("ESCAPE_SUCCESS");
    }
}

// =============================================
// 20. STAGE 2 진행
// =============================================

void updateStage2(unsigned long now) {

    bool darkEnough =
        cdsValue <= DARK_THRESHOLD;

    bool distanceOK =
        distance >= DISTANCE_MIN &&
        distance <= DISTANCE_MAX;

    if (darkEnough && distanceOK) {

        if (!holding) {

            holding = true;
            holdStart = now;
        }

        holdElapsed = now - holdStart;

        if (holdElapsed >= HOLD_TIME) {

            holdElapsed = HOLD_TIME;

            startStage3();
        }

    } else {

        holding = false;
        holdElapsed = 0;
    }
}

// =============================================
// 21. 스위치 처리
// =============================================

void updateSwitches(unsigned long now) {

    noInterrupts();

    bool event1 = sw1Event;
    bool event2 = sw2Event;

    sw1Event = false;
    sw2Event = false;

    interrupts();

    // SW2 초기화 우선 처리
    if (event2 && now - lastSW2 >= 150) {

        lastSW2 = now;

        resetGame();

        return;
    }

    if (!event1 ||
        now - lastSW1 < 150) {
        return;
    }

    lastSW1 = now;

    switch (gameState) {

        case IDLE:

            startGame();

            break;

        case STAGE1:

            if (inputCode == secretCode) {

                startStage2();

            } else {

                errorSound();

                sendEvent("WRONG_CODE");
            }

            break;

        case STAGE2:

            sendEvent("HOLD_SENSORS");

            break;

        case STAGE3:

            if (pixelIndex == TARGET_PIXEL) {

                finishGame();

            } else {

                errorSound();

                sendEvent("WRONG_TIMING");
            }

            break;

        case SUCCESS:

            break;
    }
}

// =============================================
// 22. 상태 데이터 전송
// =============================================

void sendStatus() {

    char data[80];

    int temp;
    int hum;

    if (gameState == IDLE) {

        temp = isnan(temperature)
            ? -999
            : (int)temperature;

        hum = isnan(humidity)
            ? -999
            : (int)humidity;

    } else {

        temp = savedTemperature;
        hum = savedHumidity;
    }

    snprintf(
        data,
        sizeof(data),
        "%d,%d,%d,%d,%d,%d,%lu,%d,%d,%d",
        (int)gameState,
        temp,
        hum,
        inputCode,
        cdsValue,
        distance,
        holdElapsed,
        pixelIndex,
        TARGET_PIXEL,
        potValue
    );

    sendPacket(0x91, data);
}

// =============================================
// 23. UART 명령 실행
// =============================================

void executeCommand(uint8_t cmd) {

    switch (cmd) {

        // START
        case 0x01:

            if (startGame()) {
                sendAck(cmd);
            }

            break;

        // RESET
        case 0x02:

            resetGame();
            sendAck(cmd);

            break;

        // GET STATUS
        case 0x03:

            sendAck(cmd);
            sendStatus();

            break;

        // PING
        case 0x04:

            sendAck(cmd);
            sendEvent("PONG");

            break;

        default:

            sendError("UNKNOWN_CMD");

            break;
    }
}

int hexValue(char c) {

    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    return -1;
}

void parseFrame() {

    if (rxLength < 4) {

        sendError("BAD_FRAME");
        return;
    }

    int c1 = hexValue(rxBuffer[0]);
    int c2 = hexValue(rxBuffer[1]);

    int l1 = hexValue(rxBuffer[2]);
    int l2 = hexValue(rxBuffer[3]);

    if (c1 < 0 || c2 < 0 ||
        l1 < 0 || l2 < 0) {

        sendError("BAD_HEX");
        return;
    }

    uint8_t cmd = (c1 << 4) | c2;

    int len = (l1 << 4) | l2;

    if (len != rxLength - 4) {

        sendError("BAD_LENGTH");
        return;
    }

    // 현재 PC 명령은 DATA 없이 전송
    if (len != 0) {

        sendError("UNEXPECTED_DATA");
        return;
    }

    executeCommand(cmd);
}

// =============================================
// 24. UART 수신 처리
// =============================================

void handleSerial() {

    if (frameReceiving &&
        millis() - rxLast >= 500) {

        frameReceiving = false;
        rxLength = 0;

        sendError("TIMEOUT");
    }

    while (Serial.available() > 0) {

        char c = Serial.read();

        if (c == '<') {

            frameReceiving = true;
            rxLength = 0;
            rxLast = millis();

        } else if (c == '>' &&
                   frameReceiving) {

            frameReceiving = false;

            parseFrame();

            rxLength = 0;

        } else if (frameReceiving) {

            rxLast = millis();

            if (rxLength < sizeof(rxBuffer)) {

                rxBuffer[rxLength++] = c;

            } else {

                frameReceiving = false;
                rxLength = 0;

                sendError("OVERFLOW");
            }
        }
    }
}

// =============================================
// 25. 초기 설정
// =============================================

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

    pinMode(BUZZER, OUTPUT);

    digitalWrite(RELAY, RELAY_OFF);
    pinMode(RELAY, OUTPUT);

    digitalWrite(STBY, LOW);
    pinMode(STBY, OUTPUT);

    pinMode(PWMA, OUTPUT);
    pinMode(AIN1, OUTPUT);
    pinMode(AIN2, OUTPUT);

    motorStop();
    relayOff();

    dht.begin();

    pixels.begin();
    pixels.setBrightness(20);

    clearPixels();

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

    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, LOW);

    sendEvent("SYSTEM_READY");
}

// =============================================
// 26. 메인 반복문
// =============================================

void loop() {

    handleSerial();

    unsigned long now = millis();

    updateServo(now);

    updateSensors(now);

    now = millis();

    updateSwitches(now);
    updateWarning(now);

    switch (gameState) {

        case IDLE:
            break;

        case STAGE1:
            break;

        case STAGE2:
            updateStage2(now);
            break;

        case STAGE3:
            updateMagicCircle(now);
            break;

        case SUCCESS:
            updateEnding(now);
            break;
    }

    // 500ms마다 PC로 게임 상태 전송
    if (now - lastStatus >= 500) {

        lastStatus = now;

        sendStatus();
    }
}
