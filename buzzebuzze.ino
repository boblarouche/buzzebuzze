#include <BleKeyboard.h>
#include <esp_system.h>

BleKeyboard keyboard("Buzzé en jeux", "365 jours par année");

constexpr int BUTTON_PINS[] = {32, 33};
constexpr int LED_PINS[] = {25, 26};
constexpr int STATUS_LED_PIN = 27;
constexpr char KEYS[] = {'1', '2'};

constexpr unsigned long DEBOUNCE_MS = 20;
constexpr unsigned long LOCKOUT_MS = 5500;
constexpr unsigned long OFFLINE_FLASH_MS = 5000;
constexpr unsigned long OFFLINE_FLASH_HALF_PERIOD_MS = 125;
constexpr unsigned long STATUS_BLINK_MS = 500;

struct Button {
  int raw;
  int stable;
  unsigned long changedAt;
};

Button buttons[2];
bool armed = false;
bool locked = false;
unsigned long buzzedAt = 0;
int winningTeam = 0;

void updateStatusLed(bool connected, unsigned long now) {
  static bool ledOn = true;
  static unsigned long changedAt = 0;

  if (connected) {
    if (!ledOn) {
      ledOn = true;
      digitalWrite(STATUS_LED_PIN, HIGH);
    }
    changedAt = now;
  } else if (now - changedAt >= STATUS_BLINK_MS) {
    ledOn = !ledOn;
    changedAt = now;
    digitalWrite(STATUS_LED_PIN, ledOn ? HIGH : LOW);
  }
}

void playBootAnimation() {
  constexpr unsigned long BOOT_ANIMATION_MS = 2000;
  const unsigned long startedAt = millis();
  bool ledOn = false;

  digitalWrite(LED_PINS[0], LOW);
  digitalWrite(LED_PINS[1], LOW);

  while (millis() - startedAt < BOOT_ANIMATION_MS) {
    const unsigned long elapsed = millis() - startedAt;
    updateStatusLed(false, millis());

    const float progress = (float)elapsed / BOOT_ANIMATION_MS;
    const unsigned long intervalMs =
        20 + (unsigned long)(140.0F * pow(0.08F, progress));

    ledOn = !ledOn;
    digitalWrite(LED_PINS[0], ledOn ? HIGH : LOW);
    digitalWrite(LED_PINS[1], ledOn ? LOW : HIGH);
    delay(intervalMs);
  }

  digitalWrite(LED_PINS[0], LOW);
  digitalWrite(LED_PINS[1], LOW);
}

void setup() {
  Serial.begin(115200);

  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, HIGH);

  for (int i = 0; i < 2; i++) {
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
    pinMode(LED_PINS[i], OUTPUT);
    digitalWrite(LED_PINS[i], LOW);

    buttons[i].raw = digitalRead(BUTTON_PINS[i]);
    buttons[i].stable = buttons[i].raw;
    buttons[i].changedAt = millis();
  }

  playBootAnimation();

  keyboard.begin();
  Serial.println("Pair with 'Buzzé en jeux' in Bluetooth settings.");
}

void loop() {
  unsigned long now = millis();
  bool connected = keyboard.isConnected();

  updateStatusLed(connected, now);

  bool pressed[2] = {false, false};

  for (int i = 0; i < 2; i++) {
    int reading = digitalRead(BUTTON_PINS[i]);

    if (reading != buttons[i].raw) {
      buttons[i].raw = reading;
      buttons[i].changedAt = now;
    }

    if (reading != buttons[i].stable &&
        now - buttons[i].changedAt >= DEBOUNCE_MS) {
      buttons[i].stable = reading;
      pressed[i] = (reading == LOW);
    }
  }

  if (locked && now - buzzedAt >= LOCKOUT_MS) {
    digitalWrite(LED_PINS[0], LOW);
    digitalWrite(LED_PINS[1], LOW);
    locked = false;
    armed = false;
  } else if (locked) {
    const unsigned long elapsed = now - buzzedAt;
    const bool ledOn = connected ||
        (elapsed < OFFLINE_FLASH_MS &&
         (elapsed / OFFLINE_FLASH_HALF_PERIOD_MS) % 2 == 0);

    digitalWrite(LED_PINS[winningTeam], ledOn ? HIGH : LOW);
  }

  if (!locked && !armed &&
      buttons[0].raw == HIGH && buttons[0].stable == HIGH &&
      buttons[1].raw == HIGH && buttons[1].stable == HIGH &&
      now - buttons[0].changedAt >= DEBOUNCE_MS &&
      now - buttons[1].changedAt >= DEBOUNCE_MS) {
    armed = true;
  }

  if (armed && (pressed[0] || pressed[1])) {
    int winner;

    if (pressed[0] && pressed[1]) {
      if (buttons[0].changedAt == buttons[1].changedAt) {
        winner = esp_random() % 2;
      } else {
        winner = (now - buttons[1].changedAt >
                  now - buttons[0].changedAt) ? 1 : 0;
      }
    } else {
      winner = pressed[0] ? 0 : 1;
    }

    armed = false;
    locked = true;
    buzzedAt = now;
    winningTeam = winner;

    digitalWrite(LED_PINS[winner], HIGH);

    if (connected) {
      keyboard.write(KEYS[winner]);
    }

    Serial.printf("Team %d buzzed in\n", winner + 1);
  }
}