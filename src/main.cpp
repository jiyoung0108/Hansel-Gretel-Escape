#include <Arduino.h>

const int PWMA = 5;
const int AIN1 = 6;
const int AIN2 = 7;
const int STBY = A4;

void setup() {
    Serial.begin(115200);

    pinMode(STBY, OUTPUT);
    digitalWrite(STBY, LOW);

    pinMode(PWMA, OUTPUT);
    pinMode(AIN1, OUTPUT);
    pinMode(AIN2, OUTPUT);

    analogWrite(PWMA, 0);
}

void loop() {
    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, LOW);
    digitalWrite(STBY, HIGH);

    analogWrite(PWMA, 150);
    Serial.println("MOTOR RUN");
    delay(2000);

    analogWrite(PWMA, 0);
    digitalWrite(STBY, LOW);

    Serial.println("MOTOR STOP");
    delay(2000);
}