/*
 * 隔空簡報翻頁器 v2（AMB82-MINI + HC-SR04 超音波）
 *
 * 超音波模組平放在桌上、朝上。手在上方上下揮動來翻頁：
 *   - 手往下壓（距離變小 ≥ 8 cm）→ 下一頁（NEXT）
 *   - 手往上抬（距離變大 ≥ 8 cm）→ 上一頁（PREV）
 * 以「手進入偵測範圍時的距離」為起點，之後只要往上或往下移動超過 8 cm 就立刻觸發。
 * 觸發後要等手離開偵測範圍、再冷卻 0.5 秒，避免一次手勢翻兩頁。
 * 手在範圍內 3 秒都沒有明顯上下移動 → 忽略。
 *
 * v1（揮過＝下一頁、停留 1.5 秒＝上一頁）保存在 archive/air_slide_v1_swipe_hold.ino.txt。
 * v1 實測：停留時手稍微偏出偵測範圍，會被誤判成下一頁（10 次中 2 次），v2 改用上下方向判斷。
 *
 * 手勢從 USB 序列埠送到電腦，由 scripts/slide_control.ps1 對簡報送出 → / ← 鍵。
 *
 * 序列埠（115200）輸出：
 *   D,時間ms,距離cm,狀態
 *   EVENT,GESTURE,NEXT|PREV,時間ms,手進入到觸發的ms
 *   EVENT,IGNORED,時間ms,手停留ms
 *
 * 接線（模組以 3.3 V 供電，Echo 也是 3.3 V，可直接接）：
 *   HC-SR04 VCC → VDD33，GND → GND，Trig → D1，Echo → D2
 */

// ---- 腳位 ----
constexpr int TRIG_PIN = 1;    // D1
constexpr int ECHO_PIN = 2;    // D2
constexpr int PIN_NEXT_LED = LED_G;
constexpr int PIN_PREV_LED = LED_B;

// ---- 手勢規則 ----
constexpr float HAND_CM = 40.0f;              // 小於此距離視為「手在上方」（放大範圍，才有空間上下移動）
constexpr float MOVE_CM = 8.0f;               // 上下移動超過此距離才觸發
constexpr unsigned long GIVE_UP_MS = 3000;    // 手在範圍內這麼久都沒移動夠 → 忽略
constexpr unsigned long COOLDOWN_MS = 500;    // 手離開後再冷卻
constexpr int RELEASE_READINGS = 2;           // 連續 2 筆沒看到手才算離開（避免單次漏測）
constexpr unsigned long TIMEOUT_US = 30000;   // 約 5 m 來回
constexpr int SAMPLES = 3;                    // 每筆量 3 次，取最近的一次
constexpr unsigned long SAMPLE_GAP_MS = 5;
constexpr unsigned long FLASH_MS = 400;

enum State { IDLE, HAND, WAIT_RELEASE, COOLDOWN };
const char* const STATE_NAMES[] = {"IDLE", "HAND", "WAIT_RELEASE", "COOLDOWN"};

State state = IDLE;
unsigned long handSinceMs = 0;
float startCm = 0;                 // 手進入範圍時的距離
unsigned long cooldownUntilMs = 0;
int farReadings = 0;
unsigned long flashUntilMs = 0;
int flashPin = -1;

// 浮點數轉成「整數.一位小數」字串（不依賴 printf 的 %f）
const char* fmt1(float v, char* buf)
{
    if (v < 0) {
        strcpy(buf, "-1.0");
        return buf;
    }
    const long t = (long)(v * 10 + 0.5f);
    sprintf(buf, "%ld.%ld", t / 10, t % 10);
    return buf;
}

float readOnceCm()
{
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);
    const unsigned long duration = pulseIn(ECHO_PIN, HIGH, TIMEOUT_US);
    if (duration == 0) {
        return -1;    // 沒收到回波（上方沒有東西，或太遠）
    }
    return duration * 0.0343f / 2.0f;    // 音速 343 m/s，來回除以 2
}

// 量 SAMPLES 次，回傳最近的那一次；全部量不到才回傳 -1。
// v1 測試發現：取中位數會把快速經過的手當成雜訊濾掉，因此改取最近值。
float readNearestCm()
{
    float nearest = -1;
    for (int i = 0; i < SAMPLES; i++) {
        const float d = readOnceCm();
        if (d > 0 && (nearest < 0 || d < nearest)) {
            nearest = d;
        }
        delay(SAMPLE_GAP_MS);
    }
    return nearest;
}

void fireGesture(const char* name, int pin, unsigned long now)
{
    printf("EVENT,GESTURE,%s,%lu,%lu\r\n", name, now, now - handSinceMs);
    flashPin = pin;
    flashUntilMs = now + FLASH_MS;
    state = WAIT_RELEASE;
}

void updateState(unsigned long now, float cm)
{
    const bool hand = (cm > 0 && cm < HAND_CM);
    farReadings = hand ? 0 : farReadings + 1;
    const bool released = farReadings >= RELEASE_READINGS;

    switch (state) {
    case IDLE:
        if (hand) {
            state = HAND;
            handSinceMs = now;
            startCm = cm;
        }
        break;
    case HAND:
        if (hand && cm <= startCm - MOVE_CM) {
            fireGesture("NEXT", PIN_NEXT_LED, now);    // 往下壓
        } else if (hand && cm >= startCm + MOVE_CM) {
            fireGesture("PREV", PIN_PREV_LED, now);    // 往上抬
        } else if (released || now - handSinceMs > GIVE_UP_MS) {
            printf("EVENT,IGNORED,%lu,%lu\r\n", now, now - handSinceMs);
            state = released ? COOLDOWN : WAIT_RELEASE;
            cooldownUntilMs = now + COOLDOWN_MS;
        }
        break;
    case WAIT_RELEASE:
        if (released) {
            state = COOLDOWN;
            cooldownUntilMs = now + COOLDOWN_MS;
        }
        break;
    case COOLDOWN:
        if (hand) {
            state = WAIT_RELEASE;    // 冷卻中手又回來 → 等它離開，不當成新手勢
        } else if ((long)(now - cooldownUntilMs) >= 0) {
            state = IDLE;
        }
        break;
    }
}

void updateLeds(unsigned long now)
{
    const bool flashing = (long)(flashUntilMs - now) > 0;
    const bool blink = (now / 100) % 2;
    // 平常：手在範圍內等待動作時綠燈恆亮；觸發時對應的燈快閃
    digitalWrite(PIN_NEXT_LED, flashing ? (flashPin == PIN_NEXT_LED && blink) : (state == HAND));
    digitalWrite(PIN_PREV_LED, flashing ? (flashPin == PIN_PREV_LED && blink) : LOW);
}

void setup()
{
    Serial.begin(115200);
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);
    pinMode(PIN_NEXT_LED, OUTPUT);
    pinMode(PIN_PREV_LED, OUTPUT);
    digitalWrite(TRIG_PIN, LOW);
    delay(500);
    Serial.println("==== Air slide v2 (HC-SR04) ====");
    Serial.println("move hand down = NEXT, move hand up = PREV");
}

void loop()
{
    const float cm = readNearestCm();
    const unsigned long now = millis();
    updateState(now, cm);
    updateLeds(now);
    char b[16];
    printf("D,%lu,%s,%s\r\n", now, fmt1(cm, b), STATE_NAMES[state]);
}
