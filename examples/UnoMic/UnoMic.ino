// SPDX-License-Identifier: Apache-2.0
// Uno R3, 16 MHz. Local press to start. Second press to stop in continuous mode.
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
volatile bool overflowed, streaming;

ISR(ADC_vect) {
  TIFR1 = _BV(OCF1B);  // clear the trigger edge for the next period
  const uint8_t sample = ADCH;
  const uint8_t next = head + 1;
  if (next == tail) overflowed = true;
  else {
    ring[head] = sample;
    head = next;
  }
  if ((!streaming && --left == 0) || overflowed) {
    TCCR1B = 0;
    ADCSRA = 0;
  }
}

static void capture(bool continuous) {
  streaming = continuous;
  digitalWrite(LED_BUILTIN, HIGH);
  if (continuous) Serial.println(F("LX8 LIVE"));
  else Serial.println(F("LX8 24000"));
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
  if (continuous) {
    // Each block has a 16-bit sequence, 160 samples and a CRC. The last
    // packet is a separate checked end marker. No new press, no restart.
    uint16_t sequence = 0;
    bool released = false, ending = false;
    uint32_t lastHigh = millis(), heartbeat = millis();
    while (!overflowed && millis() - heartbeat < 3000UL) {
      if (Serial.available()) {
        int command = Serial.read();
        if (command == '+') heartbeat = millis();
        else ending = true;
      }
      if (digitalRead(button) == HIGH) {
        lastHigh = millis();
        if (lastHigh - start >= 70) released = true;
      } else if (released && millis() - lastHigh >= 35) ending = true;
      if (head == tail) continue;
      if (sent == 0) {
        Serial.write(uint8_t(1));
        crc = 0xffff;
        Serial.write(uint8_t(sequence >> 8));
        Serial.write(uint8_t(sequence));
        crc = _crc_xmodem_update(crc, uint8_t(sequence >> 8));
        crc = _crc_xmodem_update(crc, uint8_t(sequence));
      }
      const uint8_t sample = ring[tail++];
      crc = _crc_xmodem_update(crc, sample);
      Serial.write(sample);
      if (++sent == 160) {
        Serial.write(uint8_t(crc >> 8));
        Serial.write(uint8_t(crc));
        sent = 0;
        ++sequence;
        if (ending) break;
      }
    }
    TCCR1B = 0;
    ADCSRA = 0;
    digitalWrite(LED_BUILTIN, LOW);
    if (!overflowed && !sent && ending) {
      crc = _crc_xmodem_update(0xffff, uint8_t(sequence >> 8));
      crc = _crc_xmodem_update(crc, uint8_t(sequence));
      Serial.write(uint8_t(0));
      Serial.write(uint8_t(sequence >> 8));
      Serial.write(uint8_t(sequence));
      Serial.write(uint8_t(crc >> 8));
      Serial.write(uint8_t(crc));
    }
    return;
  }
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
  while (Serial.available() && (Serial.peek() == '+' || Serial.peek() == '-')) Serial.read();
  if (!Serial.available()) return;
  char request[12] = {};
  const size_t n = Serial.readBytesUntil('\n', request, sizeof(request));
  if (n == 3 && !memcmp(request, "LX?", 3)) Serial.println(F("LX UNO 1"));
  bool continuous = n == 7 && !memcmp(request, "LX LIVE", 7);
  if (!continuous && (n != 7 || memcmp(request, "LX ARM!", 7))) return;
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
        capture(continuous);
        return;
      }
    }
  }
  Serial.println(F("TIMEOUT"));
}
