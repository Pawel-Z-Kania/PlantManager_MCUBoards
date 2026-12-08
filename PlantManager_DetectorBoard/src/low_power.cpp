#include "low_power.h"

#include <avr/sleep.h>
#include <avr/wdt.h>
#include <avr/interrupt.h>
#include <avr/io.h>

#include "config.h"

// Liczniki diagnostyczne: ISR kontra powroty z sleep_cpu() pokazuja, czy budzi je WDT czy cos innego
static volatile uint16_t wdtIsrCount = 0;
static uint16_t sleepReturns = 0;
static uint8_t dbgWdtcsrArmed = 0, dbgSmcr = 0, dbgWdtcsrAfter = 0;

// Samo przerwanie WDT budzi CPU z sleep_cpu(); handler tylko liczy wywolania do diagnozy
ISR(WDT_vect) { wdtIsrCount++; }

void logResetReason() {
    // Odczytujemy zanim cokolwiek inne zdąży zmienić MCUSR
    uint8_t reason = MCUSR;
    MCUSR = 0;
    wdt_disable();

    Serial.print(F("[Boot] Powod resetu: "));
    if (reason & (1 << PORF))  Serial.print(F("POWER-ON "));
    if (reason & (1 << EXTRF)) Serial.print(F("EXTERNAL "));
    if (reason & (1 << BORF))  Serial.print(F("BROWN-OUT "));
    if (reason & (1 << WDRF))  Serial.print(F("WATCHDOG "));
    if (reason == 0) Serial.print(F("NIEZNANY"));
    Serial.println();
}

// Tryb przerwanie+reset (wdt_enable + WDIE) jak w LowPower Rocketscream, ktory dziala na ATmega328PB.
// Przy braku przerwania drugi timeout resetuje MCU - widoczne jako WATCHDOG w logResetReason().
static void wdtSleepOnce(uint8_t wdto) {
    cli();
    wdt_reset();
    wdt_enable(wdto);
    WDTCSR |= (1 << WDIE);

    set_sleep_mode(SLEEP_MODE_PWR_DOWN);
    sleep_enable();
    dbgWdtcsrArmed = WDTCSR;
    dbgSmcr = SMCR;
    sei();
    sleep_cpu();
    dbgWdtcsrAfter = WDTCSR;
    sleep_disable();
    sleepReturns++;
}

void lowPowerSleepSec(uint16_t sec) {
    uint32_t ms = static_cast<uint32_t>(sec) * 1000UL;

#if DEBUG_LOG
    wdtIsrCount = 0;
    sleepReturns = 0;
    Serial.print(F("[Sleep] start sec="));
    Serial.print(sec);
#if defined(__AVR_ATmega328PB__)
    Serial.print(F(" MCU=328PB"));
#elif defined(__AVR_ATmega328P__)
    Serial.print(F(" MCU=328P"));
#endif
    Serial.print(F(" ms="));
    Serial.print(ms);
    Serial.print(F(" EIMSK="));
    Serial.print(EIMSK, HEX);
    Serial.print(F(" PCICR="));
    Serial.print(PCICR, HEX);
    Serial.print(F(" TWCR="));
    Serial.print(TWCR, HEX);
    Serial.print(F(" SPCR="));
    Serial.print(SPCR, HEX);
    Serial.print(F(" ADCSRA="));
    Serial.print(ADCSRA, HEX);
#if defined(__AVR_ATmega328PB__)
    Serial.print(F(" PCICR="));
    Serial.print(PCICR, HEX);
    Serial.print(F(" TWCR1="));
    Serial.print(TWCR1, HEX);
    Serial.print(F(" SPCR1="));
    Serial.print(SPCR1, HEX);
    Serial.print(F(" UCSR1B="));
    Serial.print(UCSR1B, HEX);
    Serial.print(F(" UCSR0D="));
    Serial.print(UCSR0D, HEX);
#endif
    Serial.println();
#endif

    // Bez tego ostatnie znaki poprzedniego Serial.print/println (bufor UART jest asynchroniczny)
    // mogłyby zostać ucięte przez wyłączenie zegara peryferiów w SLEEP_MODE_PWR_DOWN
    Serial.flush();

    // Flaga ADIF po pomiarze ADC powoduje na tym ukladzie natychmiastowy powrot z power-down
    ADCSRA &= ~(1 << ADEN);

    // Dostepne kroki WDT (czas, stala WDTO_*), od najwiekszego do najmniejszego
    static const struct { uint16_t ms; uint8_t wdto; } steps[] = {
        {8000, WDTO_8S},
        {4000, WDTO_4S},
        {2000, WDTO_2S},
        {1000, WDTO_1S},
        {500,  WDTO_500MS},
        {250,  WDTO_250MS},
        {125,  WDTO_120MS},
        {64,   WDTO_60MS},
        {32,   WDTO_30MS},
        {16,   WDTO_15MS},
    };
    static const uint8_t stepCount = sizeof(steps) / sizeof(steps[0]);

    while (ms >= 16) {
        for (uint8_t i = 0; i < stepCount; i++) {
            if (ms >= steps[i].ms) {
                wdtSleepOnce(steps[i].wdto);
                ms -= steps[i].ms;
                break;
            }
        }
    }

    wdt_disable();
    ADCSRA |= (1 << ADEN);

#if DEBUG_LOG
    Serial.print(F("[Sleep] end isr="));
    Serial.print(wdtIsrCount);
    Serial.print(F(" wakes="));
    Serial.print(sleepReturns);
    Serial.print(F(" ms_left="));
    Serial.print(ms);
    Serial.print(F(" WDTCSR_armed="));
    Serial.print(dbgWdtcsrArmed, HEX);
    Serial.print(F(" SMCR="));
    Serial.print(dbgSmcr, HEX);
    Serial.print(F(" WDTCSR_after="));
    Serial.println(dbgWdtcsrAfter, HEX);
#endif
}
