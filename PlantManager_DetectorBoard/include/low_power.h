#pragma once
#include <Arduino.h>

// Usypia MCU (power-down) na zadany czas zamiast aktywnie czekać jak delay() - patrz low_power.cpp
void lowPowerSleepSec(uint16_t sec);

// Loguje przyczynę ostatniego resetu MCU (power-on/external/brown-out/watchdog) z MCUSR, po czym go czyści i wyłącza WDT
void logResetReason();
