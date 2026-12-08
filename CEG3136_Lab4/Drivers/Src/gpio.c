// General-purpose input/output (GPIO) driver

#include "gpio.h"
#include "i2c.h"

#include "mcu.h"

// --------------------------------------------------------
// Initialization
// --------------------------------------------------------

// Enable the specified GPIO pin
void GPIO_Enable (Pin_t pin) {
	GPIO_PortEnable(pin.port);
}

// Enable the peripheral clock for a GPIO port
void GPIO_PortEnable (Port_t port) {
	uint32_t *regAddr;  // Register address
	uint32_t  regVal;   // Register value

	regAddr = (uint32_t *)0x4002104C;
	regVal   = *regAddr;
	int portNum = ((uint32_t)(port) - (uint32_t)GPIOA) /0x400;
	regVal  |= 0b1 << portNum;
	*regAddr = regVal;
}

// Set the operating mode of a GPIO pin
void GPIO_Mode (Pin_t pin, PinMode_t mode) {
	uint32_t *regAddr;  // Register address
	uint32_t  regVal;   // Register value

	int portAddr = ((uint32_t)(pin.port) - (uint32_t)GPIOA);
	regAddr  = (uint32_t *)(0x42020000 + portAddr);  // Address of GPIOB_MODER
	regVal   = *regAddr;                // Read from register
	regVal  &= ~(0b11 << 2*pin.index);           // Clear MODE7[1:0] in bits 15:pin.index
	regVal  |=  mode << 2*pin.index;             // Set new value (01=Output)
	*regAddr = regVal;                  // Write back to register
}

//configure additional setting for a GPIO pin
void GPIO_Config(Pin_t pin, PinType_t ot, PinSpeed_t osp, PinPUPD_t pupd){
	pin.port->OTYPER = (pin.port->OTYPER & ~(0b1 << pin.index)) | (ot << pin.index);
	pin.port->OSPEEDR = (pin.port->OSPEEDR & ~(0b11 << 2*pin.index)) | (osp << 2*pin.index);
	pin.port->PUPDR = (pin.port->PUPDR & ~(0b11 << 2*pin.index)) | (pupd << 2*pin.index);
}

//Select which alternate function is to be used in ALTFUNC mode
void GPIO_AltFunc(Pin_t pin, int af){
	if(pin.index <= 7 && pin.index >= 0){
		pin.port->AFR[0] = (pin.port->AFR[0] & ~(0b1111 << 4*pin.index)) | (af << 4*pin.index);
	}
	else if(pin.index <= 15 && pin.index >= 8){
		pin.port->AFR[1] = (pin.port->AFR[1] & ~(0b1111 << 4*(pin.index - 8))) | (af << 4*(pin.index - 8));
	}
}

// --------------------------------------------------------
// Pin observation and control
// --------------------------------------------------------

// Observe the state of an input pin
PinState_t GPIO_Input (const Pin_t pin) {
	uint32_t *regAddr;  // Register address
	uint32_t  regVal;   // Register value

	int portAddr = ((uint32_t)(pin.port) - (uint32_t)GPIOA);
	regAddr = (uint32_t *)(0x42020010+portAddr);  // Address of GPIOC_IDR
	regVal  = *regAddr;                // Read from register

	return (regVal >> pin.index) & 0x1;
}

// Observe states of an entire input port
uint16_t GPIO_PortInput (const Port_t port) {
 return port->IDR;
}

// Control the state of an output pin
void GPIO_Output (Pin_t pin, const PinState_t state) {
	if (pin.port == GPIOX) {
		if (state == HIGH)
			pin.port->ODR |= 1 << pin.index;
		else
			pin.port->ODR &= ~(1 << pin.index);
	}
	else {
		if (state == HIGH)
			pin.port->BSRR = 1 << pin.index;
		else
			pin.port->BSRR = 1 << (pin.index + 16);
	}
}

// Control states of an entire output port
void GPIO_PortOutput (Port_t port, const uint16_t states) {
 port->ODR = states;
}

// Toggle the state of an output pin
void GPIO_Toggle (Pin_t pin) {
	uint32_t *regAddr;  // Register address
	uint32_t  regVal;   // Register value

	int portAddr = ((uint32_t)(pin.port) - (uint32_t)GPIOA);
	regAddr  = (uint32_t *)(0x42020014+portAddr);  // Address of GPIOB_BSRR
	regVal  = *regAddr;                // Read from register
	regVal ^= 0b1 << pin.index;
	*regAddr = regVal;                  // Write to register

}

// --------------------------------------------------------
// I/O expander management
// --------------------------------------------------------
// Emulated GPIO peripheral registers for I/O expander
GPIO_TypeDef IOX_GPIO_Regs = {0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0, {0, 0}, 0, 0, 0};
// Transmit/receive data buffers
static uint8_t IOX_txData = 0xFF;
static uint8_t IOX_rxData = 0xFF;
// I2C transfer structures bus addr data size stop
// Refer to your Lab User’s Guide for I2C target addresses
static I2C_Xfer_t IOX_LEDs = {&LeafyI2C, 0x70, &IOX_txData, 1, 1};
static I2C_Xfer_t IOX_PBs = {&LeafyI2C, 0x73, &IOX_rxData, 1, 1}; //push button
void UpdateIOExpanders(void) {
	// Copy to/from data buffers, with polarity inversion
	IOX_txData = ~(GPIOX->ODR & 0xFF); // LEDs in bits 7:0
	GPIOX->IDR = (~IOX_rxData) << 8; // PBs in bits 15:8
	// Keep requesting transfers to/from I/O expanders
	if (!IOX_LEDs.busy)
		I2C_Request(&IOX_LEDs);
	if (!IOX_PBs.busy)
		I2C_Request(&IOX_PBs);
}

// --------------------------------------------------------
// Interrupt handling
// --------------------------------------------------------

// Array of callback function pointers
// Bits 0 to 15 (each can select one port GPIOA to GPIOH)
// Rising and falling edge triggers for each
static void (*callbacks[16][2]) (void);

// Register a function to be called when an interrupt occurs
void GPIO_Callback(Pin_t pin, void (*func)(void), PinEdge_t edge)
{
	callbacks[pin.index][edge] = func;

	// Enable interrupt generation
	if (edge == RISE)
	  EXTI->RTSR1 |= 1 << pin.index;
	else     // FALL
	  EXTI->FTSR1 |= 1 << pin.index;

	int portNum = ((uint32_t)pin.port - (uint32_t)GPIOA) / 0x400;
	EXTI->EXTICR[pin.index / 4] |= portNum << 8*(pin.index % 4);
	EXTI->IMR1 |= 1 << pin.index;

	// Enable interrupt vector
	NVIC->IPR[EXTI0_IRQn + pin.index] = 0;
	__COMPILER_BARRIER();
	NVIC->ISER[(EXTI0_IRQn + pin.index) / 32] = 1 << ((EXTI0_IRQn + pin.index) % 32);
	__COMPILER_BARRIER();
}

// Interrupt handler for all GPIO pins
void GPIO_IRQHandler (int i) {
	// Clear pending IRQ
    NVIC->ICPR[(EXTI0_IRQn + i) / 32] = 1 << ((EXTI0_IRQn + i) % 32);

    // Detect rising edge
	if (EXTI->RPR1 & (1 << i)) {
		EXTI->RPR1 = (1 << i);  // Service interrupt
		callbacks[i][RISE]();   // Invoke callback function
	}

    // Detect falling edge
	if (EXTI->FPR1 & (1 << i)) {
		EXTI->FPR1 = (1 << i);  // Service interrupt
		callbacks[i][FALL]();   // Invoke callback function
	}
}

// Dispatch all GPIO IRQs to common handler function
void  EXTI0_IRQHandler() { GPIO_IRQHandler( 0); }
void  EXTI1_IRQHandler() { GPIO_IRQHandler( 1); }
void  EXTI2_IRQHandler() { GPIO_IRQHandler( 2); }
void  EXTI3_IRQHandler() { GPIO_IRQHandler( 3); }
void  EXTI4_IRQHandler() { GPIO_IRQHandler( 4); }
void  EXTI5_IRQHandler() { GPIO_IRQHandler( 5); }
void  EXTI6_IRQHandler() { GPIO_IRQHandler( 6); }
void  EXTI7_IRQHandler() { GPIO_IRQHandler( 7); }
void  EXTI8_IRQHandler() { GPIO_IRQHandler( 8); }
void  EXTI9_IRQHandler() { GPIO_IRQHandler( 9); }
void EXTI10_IRQHandler() { GPIO_IRQHandler(10); }
void EXTI11_IRQHandler() { GPIO_IRQHandler(11); }
void EXTI12_IRQHandler() { GPIO_IRQHandler(12); }
void EXTI13_IRQHandler() { GPIO_IRQHandler(13); }
void EXTI14_IRQHandler() { GPIO_IRQHandler(14); }
void EXTI15_IRQHandler() { GPIO_IRQHandler(15); }
