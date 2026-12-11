#include <Arduino.h>

const int RELAY = A2;

void setup() {
    Serial.begin(115200);
    digitalWrite(RELAY, HIGH);
    pinMode(RELAY, OUTPUT);
}

void loop() {
    digitalWrite(RELAY, LOW);
    Serial.println("RELAY LOW");
    delay(2000);

    digitalWrite(RELAY, HIGH);
    Serial.println("RELAY HIGH");
    delay(2000);
}