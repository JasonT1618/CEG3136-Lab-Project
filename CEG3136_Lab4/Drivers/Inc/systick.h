#ifndef SYSTICK_H_
#define SYSTICK_H_

#define SYSCLK_FREQ  48e6  // 48 MHz clock
#define SYSTICK_US   1000  // 1 ms tick

typedef unsigned int Time_t;

// Driver methods
void ConfigureSysClk();
void StartSysTick();
void WaitForSysTick();
Time_t TimeNow();
Time_t TimePassedSince(Time_t previous);
void DelayFor(Time_t duration);  // Blocking delay!

#endif /* SYSTICK_H_ */
