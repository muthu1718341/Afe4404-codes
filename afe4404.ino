#include <Wire.h>

// ─────────────────────────────────
// AFE4404 I2C Address & Reset Pin
// ─────────────────────────────────
#define AFE_ADDR   0x58
#define RESET_PIN  4

// ─────────────────────────────────
// Register Addresses
// ─────────────────────────────────
#define AFE_CONTROL0      0x00
#define AFE_CONTROL1      0x1E
#define AFE_CONTROL2      0x23
#define AFE_LEDCNTRL      0x22
#define AFE_TIAGAIN       0x20
#define AFE_TIAAMBGAIN    0x21
#define AFE_CLKDIV_PRF    0x39

// LED1 Timing Registers
#define AFE_LED1LEDSTC    0x03
#define AFE_LED1LEDENDC   0x04
#define AFE_LED1STC       0x07
#define AFE_LED1ENDC      0x08

// LED2 Timing Registers
#define AFE_LED2LEDSTC    0x09
#define AFE_LED2LEDENDC   0x0A
#define AFE_LED2STC       0x01
#define AFE_LED2ENDC      0x02

// LED3 Timing Registers
#define AFE_LED3LEDSTC    0x36
#define AFE_LED3LEDENDC   0x37
#define AFE_LED3STC       0x13
#define AFE_LED3ENDC      0x14

// Ambient Timing Registers
#define AFE_ALED1STC      0x0B
#define AFE_ALED1ENDC     0x0C

// ADC Reset Registers
#define AFE_ADCRSTSTCT0   0x15
#define AFE_ADCRSTENDCT0  0x16
#define AFE_ADCRSTSTCT1   0x17
#define AFE_ADCRSTENDCT1  0x18
#define AFE_ADCRSTSTCT2   0x19
#define AFE_ADCRSTENDCT2  0x1A
#define AFE_ADCRSTSTCT3   0x1B
#define AFE_ADCRSTENDCT3  0x1C

LED1 = Red/IR LED   → time slot 1 (count 0   to 479)
LED2 = Green LED    → time slot 2 (count 500 to 979)
LED3 = IR LED       → time slot 3 (count 1000 to 1479)
AMBIENT             → time slot 4 (count 1500 to 1979)

Each LED gets its OWN separate time slot
They NEVER fire at same time
Photodiode reads one LED at a time

// ─────────────────────────────────────────
// Write 24-bit value to AFE4404 register
// ─────────────────────────────────────────
void AFE_Write(uint8_t reg, uint32_t data) {
  Wire.beginTransmission(AFE_ADDR);
  Wire.write(reg);
  Wire.write((data >> 16) & 0xFF);  // Byte 1 MSB
  Wire.write((data >> 8)  & 0xFF);  // Byte 2
  Wire.write((data)       & 0xFF);  // Byte 3 LSB
  Wire.endTransmission();
}

// ─────────────────────────────────────────
// Enable Write Mode
// ─────────────────────────────────────────
void AFE_EnableWrite() {
  AFE_Write(AFE_CONTROL0, 0x000000);
  // REG_READ = 0 → registers unlocked for writing
}

// ─────────────────────────────────────────
// Hardware Reset
// ─────────────────────────────────────────
void AFE_Reset() {
  digitalWrite(RESET_PIN, LOW);
  // RESETZ LOW → entire chip resets
  // All registers go back to default
  delay(100);
  digitalWrite(RESET_PIN, HIGH);
  // RESETZ HIGH → chip boots up fresh
  delay(100);
}

// ─────────────────────────────────────────
// Configure AFE4404 — ALL 3 LEDs ON
// ─────────────────────────────────────────
void AFE_Init_ALL3_LEDs() {

  // ── Step 1: Unlock Registers ────────────
  AFE_EnableWrite();
  // Must do this first
  // Otherwise all writes below are ignored


  // ── Step 2: Internal Clock ON ───────────
  AFE_Write(AFE_CONTROL2, 0x104218);
  // Bit 14 = OSC_ENABLE = 1 → 4MHz clock ON
  // Bit 9  = CLKOUT_EN  = 1 → clock on pin
  // TX_REF bits → LED driver reference set
  // Without this → nothing works


  // ── Step 3: PRF Speed ───────────────────
  AFE_Write(AFE_CLKDIV_PRF, 0x000000);
  // CLKDIV   = 0 → no clock division
  // PRFCOUNT = 0 → default 10,000 ticks
  // 4MHz ÷ 10000 = 400 cycles/sec
  // 400 ÷ 4 phases = 100 readings/sec


  // ════════════════════════════════════════
  //   LED1 TIMING (Time Slot 1)
  //   Count 0 to 479
  // ════════════════════════════════════════

  AFE_Write(AFE_LED1LEDSTC,  0x000000);
  // LED1 physically turns ON at count 0
  // = 0 microseconds into cycle
  // LED1 driver starts pushing current

  AFE_Write(AFE_LED1LEDENDC, 0x0001DF);
  // LED1 physically turns OFF at count 479
  // 479 × 0.25µs = 119.75 microseconds
  // LED1 was ON for ~120µs

  AFE_Write(AFE_LED1STC,  0x000050);
  // ADC starts sampling LED1 at count 80
  // 80 × 0.25µs = 20µs
  // 20µs delay from LED ON → LED stabilizes first

  AFE_Write(AFE_LED1ENDC, 0x00018F);
  // ADC stops sampling LED1 at count 399
  // 399 × 0.25µs = 99.75µs
  // Result saved to LED1VAL register


  // ════════════════════════════════════════
  //   LED2 TIMING (Time Slot 2)
  //   Count 500 to 979
  // ════════════════════════════════════════

  AFE_Write(AFE_LED2LEDSTC,  0x0001F4);
  // LED2 physically turns ON at count 500
  // 500 × 0.25µs = 125µs into cycle
  // Starts AFTER LED1 time slot ends (479)
  // 21 count gap between LED1 OFF and LED2 ON
  // Gap prevents LED1 light bleeding into LED2

  AFE_Write(AFE_LED2LEDENDC, 0x0003D3);
  // LED2 physically turns OFF at count 979
  // 979 × 0.25µs = 244.75µs
  // LED2 was ON for ~120µs (500 to 979 = 479 counts)

  AFE_Write(AFE_LED2STC,  0x000244);
  // ADC starts sampling LED2 at count 580
  // 80 count guard time after LED2 ON (500+80=580)
  // Lets LED2 stabilize before measuring

  AFE_Write(AFE_LED2ENDC, 0x00038F);
  // ADC stops sampling LED2 at count 911
  // Result saved to LED2VAL register


  // ════════════════════════════════════════
  //   LED3 TIMING (Time Slot 3)
  //   Count 1000 to 1479
  // ════════════════════════════════════════

  AFE_Write(AFE_LED3LEDSTC,  0x0003E8);
  // LED3 physically turns ON at count 1000
  // 1000 × 0.25µs = 250µs into cycle
  // Starts AFTER LED2 time slot ends (979)
  // 21 count gap between LED2 OFF and LED3 ON

  AFE_Write(AFE_LED3LEDENDC, 0x0005C7);
  // LED3 physically turns OFF at count 1479
  // 1479 × 0.25µs = 369.75µs
  // LED3 was ON for ~120µs

  AFE_Write(AFE_LED3STC,  0x000438);
  // ADC starts sampling LED3 at count 1080
  // 80 count guard time after LED3 ON (1000+80=1080)

  AFE_Write(AFE_LED3ENDC, 0x000577);
  // ADC stops sampling LED3 at count 1399
  // Result saved to LED3VAL register


  // ════════════════════════════════════════
  //   AMBIENT TIMING (Time Slot 4)
  //   Count 1500 to 1979
  //   ALL LEDs OFF during this phase
  // ════════════════════════════════════════

  AFE_Write(AFE_ALED1STC,  0x0005DC);
  // Ambient sampling starts at count 1500
  // All 3 LEDs are OFF at this point
  // ADC measures only room/background light

  AFE_Write(AFE_ALED1ENDC, 0x0007BB);
  // Ambient sampling ends at count 1979
  // Result saved to ALED1VAL register
  // This value is auto-subtracted from LED readings
  // to cancel background light effect


  // ════════════════════════════════════════
  //   ADC RESET PULSES
  //   One reset before EACH time slot
  //   Clears capacitor charge before sampling
  // ════════════════════════════════════════

  AFE_Write(AFE_ADCRSTSTCT0,  0x000001);
  AFE_Write(AFE_ADCRSTENDCT0, 0x000003);
  // Reset pulse 1: count 1 to 3
  // Fires just before LED1 ADC window opens
  // Wipes capacitors for clean LED1 reading

  AFE_Write(AFE_ADCRSTSTCT1,  0x0001F5);
  AFE_Write(AFE_ADCRSTENDCT1, 0x0001F7);
  // Reset pulse 2: count 501 to 503
  // Fires just after LED2 turns ON (count 500)
  // Wipes capacitors for clean LED2 reading

  AFE_Write(AFE_ADCRSTSTCT2,  0x0003E9);
  AFE_Write(AFE_ADCRSTENDCT2, 0x0003EB);
  // Reset pulse 3: count 1001 to 1003
  // Fires just after LED3 turns ON (count 1000)
  // Wipes capacitors for clean LED3 reading

  AFE_Write(AFE_ADCRSTSTCT3,  0x0005DD);
  AFE_Write(AFE_ADCRSTENDCT3, 0x0005DF);
  // Reset pulse 4: count 1501 to 1503
  // Fires just as Ambient phase starts (count 1500)
  // Wipes capacitors for clean ambient reading


  // ── TIA Gain ────────────────────────────
  AFE_Write(AFE_TIAGAIN,    0x000000);
  // LED channel TIA gain = default
  // Feedback resistor = 10kΩ
  // Photodiode current → voltage conversion

  AFE_Write(AFE_TIAAMBGAIN, 0x000000);
  // Ambient channel TIA gain = default
  // Same 10kΩ resistor for ambient channel


  // ── LED Current ─────────────────────────
  // Register 0x22 layout:
  //
  // Bits [5:0]   = LED1 = 63 = 111111
  // Bits [11:6]  = LED2 = 63 = 111111
  // Bits [17:12] = LED3 = 63 = 111111
  //
  // LED1 = 63           =          0x00003F
  // LED2 = 63 << 6      =          0x000FC0
  // LED3 = 63 << 12     =          0x03F000
  //                       total  = 0x03FFFF
  //
  AFE_Write(AFE_LEDCNTRL, 0x03FFFF);
  // LED1 = 63 → 50mA → ON ✅
  // LED2 = 63 → 50mA → ON ✅
  // LED3 = 63 → 50mA → ON ✅


  // ── Start Timing Engine (3-LED mode) ────
  AFE_Write(AFE_CONTROL1, 0x000103);
  // Bit 0 = TIMEREN   = 1 → START engine ✅
  // Bit 1 = THREE_LED = 1 → 3 LED mode  ✅
  // Bit 8 = NUMAV     = 0 → no averaging
  //
  // After this line:
  // All 3 LEDs start pulsing
  // in their own time slots
  // 100 times per second

  Serial.println("AFE4404 Ready — ALL 3 LEDs ON!");

  void setup() {
  Serial.begin(115200);
  // USB serial at 115200 baud

  Wire.begin();
  Wire.setClock(400000);
  // I2C at 400kHz fast mode

  pinMode(RESET_PIN, OUTPUT);
  digitalWrite(RESET_PIN, HIGH);
  // Pin 4 = output, start HIGH
  // (HIGH = normal operation)

  Serial.println("Starting AFE4404...");

  AFE_Reset();
  // Pull RESETZ LOW 100ms → HIGH 100ms
  // Clears all registers to default

  AFE_Init_ALL3_LEDs();
  // Run all setup steps
  // All 3 LEDs now pulsing
}

void loop() {
  delay(1000);
  Serial.println("LED1 + LED2 + LED3 all pulsing at 100Hz.");
  // AFE runs independently
  // Arduino just prints status
  // every 1 second
}

Count→  0   80   399 479 500  580   911 979 1000 1080  1399 1479 1500      1979      10000
        │    │    │   │   │    │     │   │    │    │     │    │    │          │          │
        │    │    │   │   │    │     │   │    │    │     │    │    │          │          │
LED1  ──█████████████████───────────────────────────────────────────────────────────────
        ON   │    │  OFF  │                                                             │
             │ADC │       │                                                             │
             └────┘       │                                                             │
           sampling       │                                                             │
                          │                                                             │
LED2  ────────────────────█████████████████─────────────────────────────────────────── │
                          ON   │       │  OFF                                           │
                               │  ADC  │                                                │
                               └───────┘                                                │
                                                                                        │
LED3  ──────────────────────────────────────█████████████████──────────────────────────│
                                            ON    │      │  OFF                         │
                                                  │ ADC  │                              │
                                                  └──────┘                              │
                                                                                        │
AMB   ───────────────────────────────────────────────────────────██████████────────────│
                                                               ALL OFF                  │
                                                               bg light                 │
                                                               sampled                  │
IDLE  ───────────────────────────────────────────────────────────────────────█████████ │
                                                                         counter→10000  │
                                                                                        │
      └────────────────────────── ONE CYCLE = 2.5ms ────────────────────────────────── ┘
                                  repeats 400/sec
                                  = 100 readings/sec per LED



Change Gain in Your Code
Original (default)
void AFE_Init_ALL3_LEDs() {
  AFE_Write(AFE_TIAGAIN,    0x000000); // 10kΩ + 5pF
  AFE_Write(AFE_TIAAMBGAIN, 0x000000); // ambient same
}
Changed to Medium Gain
void AFE_Init_ALL3_LEDs() {
  AFE_Write(AFE_TIAGAIN,    0x000010); // 50kΩ + 5pF
  AFE_Write(AFE_TIAAMBGAIN, 0x000010); // ambient same
}