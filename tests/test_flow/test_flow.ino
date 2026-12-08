// Stage 2.4: YF-S201 flow sensor on D2. Run a known volume through it to calibrate PULSES_PER_LITRE.
volatile unsigned long flow_pulses = 0;

const byte flowsensor = 2;
const unsigned long sample_interval = 1000;
// YF-S201 nominal: 7.5 Hz per L/min = 450 pulses per litre. Replace after the bucket test.
const float PULSES_PER_LITRE = 450.0;

unsigned long previous_time = 0;
unsigned long total_pulses = 0;

void flow() {
  flow_pulses++;
}

void setup() {
  Serial.begin(115200);

  pinMode(flowsensor, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(flowsensor), flow, RISING);

  previous_time = millis();

  Serial.println("=== Flow test ===");
  Serial.println("Pulses, Flow (L/min), Total pulses, Total (L)");
}

void loop() {
  unsigned long now = millis();
  unsigned long elapsed = now - previous_time;

  if (elapsed >= sample_interval) {
    // Take a consistent snapshot of the pulse counter
    noInterrupts();
    unsigned long pulses = flow_pulses;
    flow_pulses = 0;
    interrupts();

    previous_time = now;
    total_pulses += pulses;

    // pulses per ms -> Hz needs x1000 (the old sketch used 250, reading 4x low)
    float flow_l_min = (pulses * 60000.0 / elapsed) / PULSES_PER_LITRE;

    Serial.print(pulses);
    Serial.print(", ");
    Serial.print(flow_l_min, 3);
    Serial.print(", ");
    Serial.print(total_pulses);
    Serial.print(", ");
    Serial.println(total_pulses / PULSES_PER_LITRE, 3);
  }
}
