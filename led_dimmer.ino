/*
  ESP32 Auto-Dimming LED Driver
  -----------------------------
  Reads ambient light via an LDR voltage divider and adjusts LED
  brightness (via PWM through an N-channel MOSFET) accordingly.
  A push button toggles between AUTO mode (light-sensor controlled)
  and MANUAL mode (fixed brightness, cycled by repeated presses).

  Hardware:
    GPIO34 - LDR voltage divider (analog input, ADC1_CH6)
    GPIO25 - PWM output -> gate resistor -> MOSFET gate
    GPIO27 - push button (INPUT_PULLUP, active LOW)
    GPIO2  - status LED (optional, onboard on most DevKits)
*/

const int LDR_PIN     = 34;
const int PWM_PIN     = 25;
const int BUTTON_PIN  = 27;
const int STATUS_LED  = 2;

// PWM configuration
const int PWM_CHANNEL    = 0;
const int PWM_FREQ       = 5000;   // 5 kHz, above flicker/audible range
const int PWM_RESOLUTION = 8;      // 0-255 duty cycle

// Mode handling
enum Mode { AUTO, MANUAL };
Mode currentMode = AUTO;

// Manual brightness levels to cycle through on each press (in MANUAL mode)
const int manualLevels[] = {64, 128, 192, 255, 0};
const int numManualLevels = sizeof(manualLevels) / sizeof(manualLevels[0]);
int manualIndex = 0;

// Button debounce
unsigned long lastPressTime = 0;
const unsigned long debounceDelay = 250; // ms
unsigned long buttonHoldStart = 0;
bool buttonWasPressed = false;
const unsigned long longPressDuration = 800; // ms, hold to switch AUTO<->MANUAL

void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(STATUS_LED, OUTPUT);

  ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(PWM_PIN, PWM_CHANNEL);

  Serial.println("ESP32 Auto-Dimming LED Driver");
  Serial.println("Mode: AUTO");
}

void loop() {
  handleButton();

  if (currentMode == AUTO) {
    int brightness = readAutoBrightness();
    ledcWrite(PWM_CHANNEL, brightness);
    digitalWrite(STATUS_LED, HIGH);
  } else {
    ledcWrite(PWM_CHANNEL, manualLevels[manualIndex]);
    digitalWrite(STATUS_LED, LOW);
  }

  delay(50); // simple sample/update rate
}

// Reads the LDR and maps ambient light level to an inverse PWM brightness:
// darker room -> higher brightness, brighter room -> lower brightness.
int readAutoBrightness() {
  int raw = analogRead(LDR_PIN);        // 0-4095 (12-bit ADC)
  int brightness = map(raw, 0, 4095, 255, 0);
  brightness = constrain(brightness, 0, 255);
  return brightness;
}

void handleButton() {
  bool pressed = (digitalRead(BUTTON_PIN) == LOW);

  if (pressed && !buttonWasPressed) {
    buttonHoldStart = millis();
    buttonWasPressed = true;
  }

  if (!pressed && buttonWasPressed) {
    unsigned long heldFor = millis() - buttonHoldStart;
    buttonWasPressed = false;

    if (millis() - lastPressTime < debounceDelay) return;
    lastPressTime = millis();

    if (heldFor >= longPressDuration) {
      // Long press: toggle AUTO / MANUAL
      currentMode = (currentMode == AUTO) ? MANUAL : AUTO;
      Serial.println(currentMode == AUTO ? "Mode: AUTO" : "Mode: MANUAL");
    } else {
      // Short press: cycle manual brightness (only meaningful in MANUAL mode)
      if (currentMode == MANUAL) {
        manualIndex = (manualIndex + 1) % numManualLevels;
        Serial.print("Manual brightness: ");
        Serial.println(manualLevels[manualIndex]);
      }
    }
  }
}
