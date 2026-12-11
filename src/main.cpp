#include <Arduino.h>
#include <Servo.h>

const int SERVO_PIN = 9;

Servo lockServo;

void setup() {
    Serial.begin(115200);
    lockServo.attach(SERVO_PIN);
}

void loop() {
    lockServo.write(30);
    Serial.println("LOCK");
    delay(2000);

    lockServo.write(120);
    Serial.println("OPEN");
    delay(2000);
}