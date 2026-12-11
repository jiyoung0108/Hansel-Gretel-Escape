#include <Arduino.h>

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(115200);
}

void loop() {
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.println("WITCH'S BOX - LED ON");
    delay(500);

    digitalWrite(LED_BUILTIN, LOW);
    Serial.println("WITCH'S BOX - LED OFF");
    delay(500);
}