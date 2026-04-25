#include <msp430.h>

// This program turns the MSP430FR6989 into a simple three-voice PWM synth.
// A joystick chooses one of four chords, and three timer output pins produce
// square waves for the three notes in the selected chord.

// --- Pre-Calculated Timer Periods for a 1 MHz Clock ---
// The timers count SMCLK ticks. With the default ~1 MHz SMCLK, a note period is:
//
//     timer_period = 1,000,000 / note_frequency
//
// Smaller period values make higher notes. Each value below is loaded into a
// timer CCR0 register to set the PWM frequency for one synth voice.

// F minor chord notes: F4, Ab4, C5.
#define PERIOD_F4   2863
#define PERIOD_Ab4  2408
#define PERIOD_C5   1911

// Db major chord notes: Db4, F4, Ab4.
#define PERIOD_Db4  3608
// F4 = 2863
// Ab4 = 2408

// Bb minor chord notes: Bb3, Db4, F4.
#define PERIOD_Bb3  4290
// Db4 = 3608
// F4 = 2863

// Eb major chord notes: Eb4, G4, Bb4.
#define PERIOD_Eb4  3214
#define PERIOD_G4   2551
#define PERIOD_Bb4  2145

// --- Global Variables ---
// The ADC read routine updates these with the latest joystick position.
// "volatile" tells the compiler to always read the actual variable value,
// which is useful for hardware-related values that can change between checks.
volatile int joy_X = 0;
volatile int joy_Y = 0;

// --- Function Prototypes ---
// These declarations let main() call functions that are defined later.
void initClocks(void);
void initPWM(void);
void config_ADC_JOYSTICK(void);
void readJoystick(void);
void playChord(unsigned int period1, unsigned int period2, unsigned int period3);

int main(void) {
    // Stop the watchdog timer. The watchdog resets the chip if software does
    // not service it, but this simple demo does not use watchdog servicing.
    WDTCTL = WDTPW | WDTHOLD;

    // Disable the FRAM device's high-impedance GPIO lock. On FRAM MSP430s, pins
    // stay locked after reset until this bit is cleared.
    PM5CTL0 &= ~LOCKLPM5;

    // Set up the major hardware pieces before entering the forever loop:
    // clock source, three PWM note outputs, and ADC joystick inputs.
    initClocks();
    initPWM();
    config_ADC_JOYSTICK();

    // Track which chord is currently playing. This prevents the loop from
    // rewriting timer registers over and over while the joystick stays still.
    // -1 means "nothing has been selected yet."
    int current_chord = -1;

    while(1) {
        // Sample the joystick so the decision logic uses fresh X/Y values.
        readJoystick();

        // The ADC is 12-bit, so readings range from 0 to 4095. These thresholds
        // leave a wide neutral zone around the joystick center.
        if (joy_Y > 3000) {
            // Joystick UP selects F minor.
            if (current_chord != 1) {
                playChord(PERIOD_F4, PERIOD_Ab4, PERIOD_C5);
                current_chord = 1;
            }
        }
        }
            // Joystick DOWN selects Db major.
            if (current_chord != 2) {
                playChord(PERIOD_Db4, PERIOD_F4, PERIOD_Ab4);
                current_chord = 2;
            }
        }
        else if (joy_X > 3000) {
            // Joystick RIGHT selects Eb major.
            if (current_chord != 3) {
                playChord(PERIOD_Eb4, PERIOD_G4, PERIOD_Bb4);
                current_chord = 3;
            }
        }
        else if (joy_X < 1000) {
            // Joystick LEFT selects Bb minor.
            if (current_chord != 4) {
                playChord(PERIOD_Bb3, PERIOD_Db4, PERIOD_F4);
                current_chord = 4;
            }
        }
        else {
            // Centered joystick means silence.
            if (current_chord != 0) {
                playChord(0, 0, 0);
                current_chord = 0;
            }
        }

        // Slow the polling loop slightly. At 1 MHz this is roughly 10 ms, which
        // is fast enough for joystick response but avoids constant ADC polling.
        __delay_cycles(10000);
    }
}

void initClocks(void) {
    // This project relies on the MSP430 default DCO/SMCLK setting, which is
    // approximately 1 MHz after reset. The timer period constants above assume
    // this clock speed, so changing SMCLK would change the note pitches.
}

void initPWM(void) {
    // Configure three GPIO pins as timer PWM outputs. Each output drives one
    // note of the chord, so three timers create a three-note harmony.

    // Voice 1: configure P1.6 for TA0.1 output (Wire 1 -> J2, Pin 15).
    P1DIR |= BIT6;       // Make P1.6 an output pin.
    P1SEL1 |= BIT6;      // Select the secondary module function for P1.6.
    P1SEL0 &= ~BIT6;     // P1SEL1=1 and P1SEL0=0 maps this pin to TA0.1.

    // Voice 2: configure P3.3 for TA1.1 output (Wire 2 -> J4, Pin 38).
    P3DIR |= BIT3;       // Make P3.3 an output pin.
    P3SEL1 &= ~BIT3;     // Select the primary module function for P3.3.
    P3SEL0 |= BIT3;      // P3SEL1=0 and P3SEL0=1 maps this pin to TA1.1.

    // Voice 3: configure P2.6 for TB0.5 output (Wire 3 -> J4, Pin 39).
    P2DIR |= BIT6;       // Make P2.6 an output pin.
    P2SEL1 &= ~BIT6;     // Select the primary module function for P2.6.
    P2SEL0 |= BIT6;      // P2SEL1=0 and P2SEL0=1 maps this pin to TB0.5.

    // Timer A0 drives voice 1.
    // TASSEL_2 selects SMCLK, MC_1 selects up mode, and TACLR clears the timer.
    TA0CTL = TASSEL_2 | MC_1 | TACLR;
    // OUTMOD_7 is reset/set PWM mode. The output changes state at CCR1 and CCR0.
    TA0CCTL1 = OUTMOD_7;

    // Timer A1 drives voice 2 with the same SMCLK/up-mode PWM setup.
    TA1CTL = TASSEL_2 | MC_1 | TACLR;
    TA1CCTL1 = OUTMOD_7;

    // Timer B0 drives voice 3. Timer B uses TBSSEL/TBCLR names, but the idea is
    // the same: SMCLK source, up mode, and reset/set PWM on compare channel 5.
    TB0CTL = TBSSEL_2 | MC_1 | TBCLR;
    TB0CCTL5 = OUTMOD_7;
}

void config_ADC_JOYSTICK(void) {
    // Put the joystick pins into analog input mode so the ADC can read them.
    P9SEL1 |= BIT2;
    P9SEL0 |= BIT2;
    P8SEL1 |= BIT7;
    P8SEL0 |= BIT7;

    // Disable ADC conversions before changing ADC configuration registers.
    ADC12CTL0 &= ~ADC12ENC;

    // Turn on the ADC, enable multiple sample/conversion mode, and choose the
    // sample-and-hold time. ADC12SHT0_2 is long enough for these joystick reads.
    ADC12CTL0 = ADC12ON | ADC12MSC | ADC12SHT0_2;

    // Use the software trigger, sampling timer, divided ADC clock, and default
    // ADC oscillator. These settings make conversion timing self-contained.
    ADC12CTL1 = ADC12SHS_0 | ADC12SHP | ADC12DIV_7 | ADC12SSEL_0;

    // Sequence-of-channels mode converts ADC12MCTL0, then ADC12MCTL1.
    ADC12CTL1 |= ADC12CONSEQ_1;

    // Use 12-bit ADC resolution, giving readings from 0 to 4095.
    ADC12CTL2 = ADC12RES_2;

    // Memory slot 0 reads input channel A10, used here as joystick X.
    ADC12MCTL0 = ADC12INCH_10 | ADC12VRSEL_0;

    // Memory slot 1 reads input channel A4, used here as joystick Y.
    // ADC12EOS marks this as the end of the conversion sequence.
    ADC12MCTL1 = ADC12INCH_4 | ADC12VRSEL_0 | ADC12EOS;

    // Re-enable ADC conversions after setup is complete.
    ADC12CTL0 |= ADC12ENC;
}

void readJoystick(void) {
    // Start the ADC sequence. Because ADC12CONSEQ_1 is selected, this triggers
    // both joystick channels instead of only one single conversion.
    ADC12CTL0 |= ADC12SC;

    // Wait until memory slot 1 is finished. Since slot 1 is the end of the
    // sequence, both X and Y readings are ready once BIT1 is set.
    while(!(ADC12IFGR0 & BIT1));

    // Copy the converted ADC values into the global joystick variables.
    joy_X = ADC12MEM0;
    joy_Y = ADC12MEM1;
}

void playChord(unsigned int period1, unsigned int period2, unsigned int period3) {
    // A zero period is this program's "turn sound off" command. Setting each
    // duty-cycle compare register to zero keeps the PWM outputs inactive.
    if (period1 == 0) {
        TA0CCR1 = 0;
        TA1CCR1 = 0;
        TB0CCR5 = 0;
    } else {
        // Voice 1: CCR0 sets the note period, and CCR1 at half the period gives
        // a 50% duty-cycle square wave.
        TA0CCR0 = period1;
        TA0CCR1 = period1 / 2;

        // Voice 2 uses Timer A1 channel 1.
        TA1CCR0 = period2;
        TA1CCR1 = period2 / 2;

        // Voice 3 uses Timer B0 channel 5.

        // This is a test
        TB0CCR0 = period3;
        TB0CCR5 = period3 / 2;
    }
}
