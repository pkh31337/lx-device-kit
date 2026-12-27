// SPDX-License-Identifier: Apache-2.0
// Uno R3, 16 MHz. One finite transfer after both a USB request and a local press.
// MAX4466 OUT -> A0, VCC -> 3.3V, GND -> GND. Momentary switch D2 -> GND.
#include <Arduino.h>
#include <util/crc16.h>
#if !defined(__AVR_ATmega328P__) || F_CPU != 16000000UL
#error "Select a 16 MHz Arduino Uno R3 (ATmega328P)."
#endif

constexpr uint8_t button = 2;
constexpr uint16_t count = 24000;
volatile uint8_t ring[256], head, tail;
volatile uint16_t left;
volatile bool overflowed;

ISR(ADC_vect) {
  TIFR1 = _BV(OCF1B);  // clear the trigger edge for the next period
  const uint8_t sample = ADCH;
  const uint8_t next = head + 1;
  if (next == tail) overflowed = true;
  else {
    ring[head] = sample;
    head = next;
  }
  if (--left == 0 || overflowed) {
    TCCR1B = 0;
    ADCSRA = 0;
  }
}

static void capture() {
  digitalWrite(LED_BUILTIN, HIGH);
  Serial.println(F("LX8 24000"));
  head = tail = 0;
  overflowed = false;
  left = count;
  // Prime the ADC. A0, AVcc reference, high 8 bits, 125 kHz ADC clock.
  ADMUX = _BV(REFS0) | _BV(ADLAR);
  ADCSRB = 0;
  ADCSRA = _BV(ADEN) | _BV(ADSC) | 7;
  while (ADCSRA & _BV(ADSC)) {}
  TCCR1A = TCCR1B = 0;
  TCNT1 = 0;
  OCR1A = 1999;  // 16 MHz / 2000 = 8000 samples/s
  OCR1B = 999;
  TIFR1 = _BV(OCF1B);
  ADCSRB = _BV(ADTS2) | _BV(ADTS0);  // Timer 1 compare B
  ADCSRA = _BV(ADEN) | _BV(ADIF) | _BV(ADATE) | _BV(ADIE) | 7;
  TCCR1B = _BV(WGM12) | _BV(CS10);
  uint16_t crc = 0xffff, sent = 0;
  const uint32_t start = millis();
  while (sent < count && !overflowed && millis() - start < 4000UL) {
    if (tail == head) continue;
    const uint8_t sample = ring[tail++];
    Serial.write(sample);
    crc = _crc_xmodem_update(crc, sample);
    ++sent;
  }
  TCCR1B = 0;
  ADCSRA = 0;
  digitalWrite(LED_BUILTIN, LOW);
  if (sent == count && !overflowed) {
    Serial.write(uint8_t(crc >> 8));
    Serial.write(uint8_t(crc));
  }
}

void setup() {
  pinMode(button, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  Serial.setTimeout(250);
}

void loop() {
  if (!Serial.available()) return;
  char request[12] = {};
  const size_t n = Serial.readBytesUntil('\n', request, sizeof(request));
  if (n == 3 && !memcmp(request, "LX?", 3)) Serial.println(F("LX UNO 1"));
  if (n != 7 || memcmp(request, "LX ARM!", 7)) return;
  if (digitalRead(button) == LOW) {
    Serial.println(F("RELEASE"));
    return;
  }
  Serial.println(F("PRESS"));
  const uint32_t start = millis();
  while (millis() - start < 20000UL) {
    if (Serial.available()) return;
    if (digitalRead(button) == LOW) {
      delay(30);
      if (digitalRead(button) == LOW) {
        capture();
        return;
      }
    }
  }
  Serial.println(F("TIMEOUT"));
}
