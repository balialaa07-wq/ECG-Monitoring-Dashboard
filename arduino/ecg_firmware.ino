/*
 * ECG Monitor Firmware  
 * Sensor : AD8232  
 * Board  : Arduino Uno  
 *
 * Serial output at 115200 baud, approximately 200 Hz:
 *     raw,beat,bpm
 *
 * raw      = 0..1023 ADC reading from AD8232 OUTPUT
 * leadsOff = 1 if either electrode lead is disconnected, otherwise 0
 * beat     = 1 on the sample where a beat is detected, otherwise 0
 * bpm      = estimated beats per minute (0 until a valid RR interval)
 *
 * Wiring (Arduino Uno ):
 * AD8232 3.3V  -> Arduino 3.3V
 * AD8232 GND   -> Arduino GND
 * AD8232 OUT   -> Arduino A0
 * AD8232 LO+   -> Arduino D10
 * AD8232 LO-   -> Arduino D11
 */

// ---------- Pin map ----------
const uint8_t PIN_ECG  = A0;  // AD8232 OUTPUT
const uint8_t PIN_LO_P = 10;  // AD8232 LO+
const uint8_t PIN_LO_M = 11;  // AD8232 LO-

// ---------- Sampling ----------
const uint16_t SAMPLE_HZ = 200;
const uint16_t SAMPLE_US = 1000000UL / SAMPLE_HZ;

// ---------- Beat detection ----------
float baseline = 512.0;
float envelope = 40.0;

const float THRESH_FRAC = 0.6;
const uint16_t REFRACTORY_MS = 250;

unsigned long lastSampleUs = 0;
unsigned long lastBeatMs = 0;

bool aboveThresh = false;
int bpm = 0;

void setup() 
{
  Serial.begin(115200);

  pinMode(PIN_LO_P, INPUT);
  pinMode(PIN_LO_M, INPUT);
}

void loop() {
  const unsigned long nowUs = micros();

  // Maintain a 200 Hz sampling rate.
  if (nowUs - lastSampleUs < SAMPLE_US) {
    return;
  }
  lastSampleUs += SAMPLE_US;

  const unsigned long nowMs = millis();

  // 1. Detect disconnected electrode leads.
  const bool leadsOff =
      (digitalRead(PIN_LO_P) == HIGH) ||
      (digitalRead(PIN_LO_M) == HIGH);

  const int raw = leadsOff ? 512 : analogRead(PIN_ECG);

  // 2. Detect beats when the electrodes are connected.
  bool beat = false;

  if (!leadsOff) {
    // Track the baseline to reduce slow DC drift.
    baseline += (raw - baseline) * 0.002;

    float amp = raw - baseline;
    if (amp < 0) {
      amp = 0;
    }

    const float threshold = envelope * THRESH_FRAC;

    if (!aboveThresh &&
        amp > threshold &&
        (nowMs - lastBeatMs) > REFRACTORY_MS) {

      aboveThresh = true;
      beat = true;

      // Calculate BPM only after a previous beat has been recorded.
      if (lastBeatMs != 0) {
        const unsigned long rr = nowMs - lastBeatMs;

        // Accept RR intervals from 250 to 3000 ms.
        if (rr > 250 && rr < 3000) {
          bpm = (int)(60000.0 / rr);
        }
      }

      lastBeatMs = nowMs;

      // Adapt the envelope to the detected peak amplitude.
      envelope += (amp - envelope) * 0.25;
    }

    // Reset the trigger after the signal falls below the threshold.
    if (amp < threshold * 0.5) {
      aboveThresh = false;
    }

  } else {
    // Do not report a heart rate when the leads are disconnected.
    bpm = 0;
    aboveThresh = false;
    lastBeatMs = 0;
  }

  // 3. Send the same four-field CSV protocol used by the PC dashboards.
  Serial.print(raw);
  Serial.print(',');
  Serial.print(leadsOff ? 1 : 0);
  Serial.print(',');
  Serial.print(beat ? 1 : 0);
  Serial.print(',');
  Serial.println(bpm);
}
