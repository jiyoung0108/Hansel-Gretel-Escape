#include <Arduino.h>

const int SW1 = 2;
const int SW2 = 3;

const int RED_LED = 4;
const int GREEN_LED = A3;

void setup() {
    Serial.begin(115200);

    pinMode(SW1, INPUT_PULLUP);
    pinMode(SW2, INPUT_PULLUP);

    pinMode(RED_LED, OUTPUT);
    pinMode(GREEN_LED, OUTPUT);

    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, LOW);
}

void loop() {
    digitalWrite(RED_LED, digitalRead(SW1) == LOW);
    digitalWrite(GREEN_LED, digitalRead(SW2) == LOW);
}