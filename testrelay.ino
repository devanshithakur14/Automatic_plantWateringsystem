
#define RELAY_PIN 26

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  Serial.begin(115200);
}

void loop() {
  digitalWrite(RELAY_PIN, LOW);
  Serial.println("Relay signal: LOW");
  delay(2000);

  digitalWrite(RELAY_PIN, HIGH);
  Serial.println("Relay signal: HIGH");
  delay(2000);
}
