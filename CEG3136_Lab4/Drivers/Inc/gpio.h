#ifndef GPIO_H_
#define GPIO_H_

#include <stdint.h>
#include "mcu.h"

// Base address for a GPIO port
typedef GPIO_TypeDef * Port_t;

// Structure representing a single GPIO pin
typedef struct {
	Port_t port;   // GPIOA, GPIOB, etc.
	int    index;  // 0..15
} Pin_t;

// Enumerated types for register field values
typedef enum {INPUT=0b00, OUTPUT=0b01, ALTFUNC=0b10, ANALOG=0b11} PinMode_t;
typedef enum {LOW=0, HIGH=1} PinState_t;
typedef enum {FALL=0, RISE=1} PinEdge_t;
typedef enum {PP=0, OD=1} PinType_t;
typedef enum {S0=0b00, S1=0b01, S2=0b10, S3=0b11} PinSpeed_t;
typedef enum {NOPUPD=0b00, PU=0b01, PD=0b10} PinPUPD_t;

//GPIO register emulation for I/O expander
extern GPIO_TypeDef IOX_GPIO_Regs;
#define GPIOX (&IOX_GPIO_Regs)

// Driver methods
void GPIO_Enable(Pin_t pin);
void GPIO_PortEnable(Port_t port);
void GPIO_Mode(Pin_t pin, PinMode_t mode);
void GPIO_Config(Pin_t pin, PinType_t ot, PinSpeed_t osp, PinPUPD_t pupd);
void GPIO_AltFunc(Pin_t pin, int af);
PinState_t GPIO_Input(Pin_t pin);
uint16_t GPIO_PortInput(Port_t port);
void GPIO_Output(Pin_t pin, PinState_t state);
void GPIO_PortOutput(Port_t port, uint16_t state);
void GPIO_Toggle(Pin_t pin);
void GPIO_Callback(Pin_t pin, void (*func)(void), PinEdge_t edge);

//Housekeeping
void UpdateIOExpanders(void);

#endif /* GPIO_H_ */
