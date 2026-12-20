
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// =====================================
// DISPLAY SETTINGS
// =====================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// =====================================
// PIN DEFINITIONS
// =====================================

// Rotary encoder
const int ENC_CLK = 2;
const int ENC_DT  = 3;
const int ENC_SW  = 4;

// Motor controller
const int MOTOR_IN1 = 8;
const int MOTOR_IN2 = 9;

// =====================================
// MODES
// =====================================

enum Mode {
  TEST,
  ALERT,
  ATTACK,
  FAST_WAIL
};

const char* modeNames[] = {
  "TEST",
  "ALERT",
  "ATTACK",
  "FAST WAIL"
};

Mode selectedMode = TEST;

// =====================================
// MOTOR SETTINGS
// =====================================

const unsigned long RUN_DURATION = 60000;

// =====================================
// ENCODER VARIABLES
// =====================================

int lastEncoderState = 0;
int encoderPosition = 0;

const int8_t encoderTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

// =====================================
// BUTTON VARIABLES
// =====================================

bool buttonReading = HIGH;
bool buttonStable = HIGH;
bool lastButtonReading = HIGH;

unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 30;

// =====================================
// SIREN VARIABLES
// =====================================

bool sirenRunning = false;
bool motorOn = false;

unsigned long sirenStartTime = 0;
unsigned long lastDisplayUpdate = 0;

// =====================================
// MOTOR CONTROL
// =====================================


const int MOTOR_ENA = 5;

void motorStart() {
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);

  analogWrite(MOTOR_ENA, 255);
  motorOn = true;
}

void motorStop() {
  analogWrite(MOTOR_ENA, 0);

  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);

  motorOn = false;
}


// =====================================
// STOP SIREN
// =====================================

void stopSiren() {
  sirenRunning = false;
  motorStop();
}

// =====================================
// START SIREN
// =====================================

void startSiren() {

  if (selectedMode == TEST) {
    return;
  }

  sirenStartTime = millis();
  sirenRunning = true;
}

// =====================================
// READ ROTARY ENCODER
// =====================================

void readEncoder() {

  int clk = digitalRead(ENC_CLK);
  int dt = digitalRead(ENC_DT);

  int currentState = (clk << 1) | dt;

  int index = (lastEncoderState << 2) | currentState;

  encoderPosition += encoderTable[index];

  lastEncoderState = currentState;

  // One complete encoder detent
  if (encoderPosition >= 4) {

    encoderPosition = 0;

    if (!sirenRunning) {
      selectedMode = (Mode)((selectedMode + 1) % 4);
    }
  }

  if (encoderPosition <= -4) {

    encoderPosition = 0;

    if (!sirenRunning) {
      selectedMode = (Mode)((selectedMode + 3) % 4);
    }
  }
}

// =====================================
// READ BUTTON WITH DEBOUNCING
// =====================================

void readButton() {

  bool reading = digitalRead(ENC_SW);

  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
  }

  if (millis() - lastDebounceTime > debounceDelay) {

    if (reading != buttonStable) {

      buttonStable = reading;

      // Button pressed
      if (buttonStable == LOW) {

        if (selectedMode == TEST) {

          motorStart();

        } else {

          if (sirenRunning) {
            stopSiren();
          } else {
            startSiren();
          }
        }
      }

      // Button released
      else {

        if (selectedMode == TEST) {
          motorStop();
        }
      }
    }
  }

  lastButtonReading = reading;
}

// =====================================
// UPDATE SIREN PATTERN
// =====================================


void updateSiren() {

  if (!sirenRunning) {
    return;
  }

  unsigned long elapsed = millis() - sirenStartTime;

  // Stop after 60 seconds
  if (elapsed >= RUN_DURATION) {
    stopSiren();
    return;
  }

  bool shouldRunMotor = false;

  switch (selectedMode) {

    // =========================
    // ALERT
    // =========================

    case ALERT: {
      // Full power for the entire 60-second run.
      // Motor naturally spins up during the first 4 seconds.

      shouldRunMotor = true;

      break;
    }

    // =========================
    // ATTACK
    // Initial 8 seconds ON
    // Then 6 seconds ON / 2 OFF
    // =========================

    case ATTACK: {

      if (elapsed < 8000) {

        shouldRunMotor = true;

      } else {

        unsigned long phase = (elapsed - 8000) % 8000;

        shouldRunMotor = (phase >= 2000);

      }

      break;
    }

    // =========================
    // FAST WAIL
    // Initial 6 seconds ON
    // Then 1 second OFF,
    // 4 seconds ON, repeating
    // =========================

    case FAST_WAIL: {

      if (elapsed < 6000) {

        shouldRunMotor = true;

      } else {

        unsigned long phase = (elapsed - 6000) % 5000;

        shouldRunMotor = (phase >= 1000);

      }

      break;
    }

    case TEST:
      shouldRunMotor = false;
      break;
  }

  // Only change motor state when necessary
  if (shouldRunMotor && !motorOn) {
    motorStart();
  }
  else if (!shouldRunMotor && motorOn) {
    motorStop();
  }
}



// =====================================
// UPDATE OLED DISPLAY
// =====================================

void updateDisplay() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  // Header
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("SIREN CONTROLLER");

  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  // Selected mode
  display.setCursor(0, 17);
  display.print("MODE: ");

  display.println(modeNames[selectedMode]);

  display.setCursor(0, 30);

  if (selectedMode == TEST) {

    display.println("TEST MODE");

    display.setCursor(0, 43);

    if (motorOn) {
      display.println("MOTOR: RUNNING");
    } else {
      display.println("MOTOR: STOPPED");
    }

    display.setCursor(0, 55);
    display.println("Hold button to test");

  } else {

    if (sirenRunning) {

      unsigned long elapsed = millis() - sirenStartTime;

      unsigned long remaining =
        (RUN_DURATION - elapsed + 999) / 1000;

      display.println("STATUS: RUNNING");

      display.setCursor(0, 43);
      display.print("TIME LEFT: ");

      display.print(remaining);
      display.println(" sec");

      display.setCursor(0, 55);

      if (motorOn) {
        display.println("MOTOR: ON");
      } else {
        display.println("MOTOR: OFF");
      }

    } else {

      display.println("STATUS: STANDBY");

      display.setCursor(0, 43);
      display.println("DURATION: 60 SEC");

      display.setCursor(0, 55);
      display.println("Press to start");
    }
  }

  display.display();
}

// =====================================
// SETUP
// =====================================

void setup() {

  // Encoder
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  // Motor controller
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_ENA, OUTPUT);
  analogWrite(MOTOR_ENA, 0);

  motorStop();

  // Initialize encoder
  lastEncoderState =
    (digitalRead(ENC_CLK) << 1) |
    digitalRead(ENC_DT);

  // Initialize display
  if (!display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  )) {

    // Stop here if display initialization fails
    while (true) {
      motorStop();
    }
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(15, 25);
  display.println("SIREN CONTROLLER");
  display.display();

  delay(1000);
}

// =====================================
// MAIN LOOP
// =====================================

void loop() {

  readEncoder();

  readButton();

  updateSiren();

  // Refresh display every 100ms
  if (millis() - lastDisplayUpdate >= 100) {

    lastDisplayUpdate = millis();

    updateDisplay();
  }
}
