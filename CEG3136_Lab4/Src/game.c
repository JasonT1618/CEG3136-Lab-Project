/*
game.c
 */
#include <stdlib.h>
#include <stdbool.h>
#include "game.h"
#include "gpio.h"
#include "systick.h"
#include "display.h"
#define SHIFT_TIME 200
#define GAME_TIME 60000 // Game lasts 1 minute
#define PRESS_PERIOD 50 // 50 ms
#define HOLD_PERIOD 100 // 100 ms
#define DEBOUNCE_TIME 50 // 50 ms
#define TOGGLE_GAME_TIME 500
#define GAME_END_TIME 3000

static Time_t timeShift; // Time LED position was last shifted
static int position = 0; // Current position of illuminated LED
static bool flag = false;
static int direction = 0; // Current LED shift direction: 0=right 1=left
static int reversed = 0; // Flag to indicate direction has been reversed
static Time_t startTime = 0;
static int speed = 1000;
static int points = 0;
static int highScore = 0;
static uint32_t moles = 0b00000000;
static uint32_t input = 0b00000000;
static uint32_t recordInput = 0b00000000;
static uint32_t hitFlag = 0b00000000;
static Time_t lastPress[8] = {0, 0, 0, 0, 0, 0, 0, 0};
static Time_t spawnTime[8] = {0, 0, 0, 0, 0, 0, 0, 0};
// Linear Pong specific global variables
static int shiftTime = 150;
static int blinkFlag = 0; // Tens digit: Yellow, Ones digit: Red
static int lost[2] = {0, 0}; // lost[0] = yellow, lost[1] = red
static Time_t lastStartPress = 0;
static Time_t lastP1Press[3] = {0, 0, 0}; // RED (indices 7, 6, 5)
static Time_t lastP2Press[3] = {0, 0, 0}; // YELLOW (indices 0, 1, 2)
static enum {TITLE, PLAY, END} state = TITLE;
static enum {WHACK_A_MOLE, LINEAR_PONG} gameSelect = WHACK_A_MOLE;
static void BlinkRed(void);
static void BlinkYel(void);
void Init_Game (void) {
	Time_t now = TimeNow();
	GPIO_PortEnable(GPIOX);
	timeShift = now;
	lastStartPress = now;
	for (int i = 0; i < 3; i++) {
		lastP1Press[i] = now;
		lastP2Press[i] = now;
	}
	DisplayEnable();
	srand(TimeNow());
	DisplayColor(GAME, BLUE);
	DisplayPrint(GAME,0,"WHACK A MOLE");
	DisplayPrint(GAME,1,"Speed: SLOWEST");
}
void Task_Game (void) {
	int tmp;
	Time_t gameTime = 0;
	switch(gameSelect){
	case WHACK_A_MOLE:
		switch(state){
		case TITLE:
			if (TimePassedSince(timeShift) >= speed){
				timeShift = TimeNow();
				position = rand() % 8; // Set position as a random position
				GPIO_PortOutput(GPIOX, 1 << position); // Update LEDs
			}
			input = GPIO_PortInput(GPIOX) >> 8; // LEDs are lower 8 bits and switches are upper 8 bits
			if (input == 0x80){ speed = 1000; flag = true; }
			else if(input == 0x40){ speed = 750; flag = true; }
			else if(input == 0x20){ speed = 500; flag = true; }
			else if(input == 0x10){ speed = 250; flag = true; }
			//enter to GAME
			if (input == 0x08){
				state = PLAY;
				flag = false;
				points = 0;
				GPIO_PortOutput(GPIOX, 0x00);
				DisplayPrint(GAME,1,"Points: %d", points);
				startTime = TimeNow();
				timeShift = startTime;
			}
			else if (input == 0x01 && TimePassedSince(startTime) >= TOGGLE_GAME_TIME){
				gameSelect = LINEAR_PONG;
				flag = false;
				position = 0;
				direction = 0;
				timeShift = TimeNow();
				startTime = timeShift;
				GPIO_PortOutput(GPIOX, 0b1 << position);
				DisplayPrint(GAME, 0, "LINEAR PONG");
				DisplayPrint(GAME, 1, "Shift: %d ms", shiftTime);
			}
			if (flag == true){ // Update display for game speed on LCD if speed was changed
				switch(speed){
				case 250:
					DisplayPrint(GAME,1,"Speed: FASTEST"); flag = false; break;
				case 500:
					DisplayPrint(GAME,1,"Speed: FAST"); flag = false; break;
				case 750:
					DisplayPrint(GAME,1,"Speed: SLOW"); flag = false; break;
				case 1000:
					DisplayPrint(GAME,1,"Speed: SLOWEST"); flag = false; break;
				default:
					speed = 1000;
					DisplayPrint(GAME,1,"Speed: %d ms", speed);
					flag = false;
					break;
				}
			}
			break;
		case PLAY:
			recordInput = input;
			input = GPIO_PortInput(GPIOX) >> 8; // LEDs are lower 8 bits and switches are upper 8 bits
			for (int i = 0; i < 8; i++){
				//mole left
				if(TimePassedSince(spawnTime[i]) > 4*speed){
					moles &= ~(0b1 << i);
				}
			}
			// Spawn a mole
			if (TimePassedSince(timeShift) >= speed){
				position = rand() % 8; // Set position as a random position
				if (!(moles & (0b1 << position))){
					moles |= 1 << position;
					timeShift = TimeNow();
					spawnTime[position] = timeShift;
				}
			}
			// Check if switch input states have changed, tmp set to the bit representation of toggled switches
			if((tmp = (input ^ recordInput))){
				for (int i = 0; i < 8; i++){
					//the whack move
					if (((tmp >> i) & 0b1) == 0b1 && TimePassedSince(lastPress[i]) >= DEBOUNCE_TIME){ // Bit i of the input bit string has been toggled
						if(((input >> i) & 0b1) == 0b1){
							lastPress[i] = TimeNow();
							hitFlag |= 0b1 << i;
						}
						else{
							hitFlag &= ~(0b1 << i);
						}
					}
				}
			}
			if(input){
				for (int i = 0; i < 8; i++){
					if((((input >> i) & 0b1) == 0b1)
							&& (((hitFlag >> i) & 0b1) == 0b1)
							&& (TimePassedSince(spawnTime[i]) >= TimePassedSince(lastPress[i]))){
						//hit
						if(((moles >> i) & 0b1) == 0b1){
							moles &= ~(0b1 << i);
							points++;
							DisplayPrint(GAME,1,"Points: %d", points);
						}
						//miss
						else if(((moles >> i) & 0b1) != 0b1){
							points--;
							DisplayPrint(GAME,1,"Points: %d", points);
						}
						hitFlag &= ~(0b1 << i);
					}
				}
			}
			GPIO_PortOutput(GPIOX, moles); // Update LEDs
			gameTime = TimePassedSince(startTime);
			DisplayPrint(GAME,0,"Time: %d", gameTime / 1000);
			if(gameTime >= GAME_TIME){
				state = END;
				if(points > highScore){
					highScore = points;
				}
				DisplayPrint(GAME,0,"Points: %d", points);
				DisplayPrint(GAME,1,"Record: %d", highScore);
				startTime = TimeNow();
			}
			break;
		case END:
			recordInput = input;
			input = GPIO_PortInput(GPIOX) >> 8; // LEDs are lower 8 bits and switches are upper 8 bits'
			if((TimePassedSince(startTime) >= GAME_END_TIME) && (tmp = (input ^ recordInput))){
				if (tmp & input){
					state = TITLE;
					DisplayPrint(GAME,0,"WHACK A MOLE");
					DisplayPrint(GAME,1,"Speed: SLOWEST");
					gameTime = 0;
					timeShift = TimeNow();
				}
			}
			break;
		}
		break;
		case LINEAR_PONG:
			switch (state) {
			case TITLE:
				if (TimePassedSince(timeShift) >= SHIFT_TIME) {
					if (position == (direction ? 7 : 0))
						position = direction ? 0 : 7;
					else
						position += direction ? +1 : -1;
					GPIO_PortOutput(GPIOX, 0b1 << position);
					timeShift = TimeNow();
				}
				recordInput = input;
				input = GPIO_PortInput(GPIOX) >> 8;
				// Switch back to WHACK A MOLE
				if (input == 0x01 && TimePassedSince(startTime) >= TOGGLE_GAME_TIME) {
					gameSelect = WHACK_A_MOLE;
					flag = false;
					timeShift = TimeNow();
					startTime = timeShift;
					DisplayPrint(GAME, 0, "WHACK A MOLE");
					DisplayPrint(GAME, 1, "Speed: SLOWEST");
				}
				// Adjust shift speed
				else if (input == 0x80){ shiftTime = 150; flag = true; }
				else if(input == 0x40){ shiftTime = 125; flag = true; }
				else if(input == 0x20){ shiftTime = 100; flag = true; }
				else if(input == 0x10){ shiftTime = 75; flag = true; }
				// Start Pong rally
				else if (input & (0b1 << 3)) {
					if (TimePassedSince(lastStartPress) > PRESS_PERIOD) {
						lastStartPress = TimeNow();
						Time_t now = TimeNow();
						for (int i = 0; i < 3; i++) {
							lastP1Press[i] = now;
							lastP2Press[i] = now;
						}
						lost[0] = 0;
						lost[1] = 0;
						position = 0;
						direction = 1;
						reversed = 0;
						timeShift = now;
						state = PLAY;
						GPIO_PortOutput(GPIOX, 0b1 << position);
						DisplayPrint(GAME, 0, "LINEAR PONG");
						DisplayPrint(GAME, 1, "Shift: %d ms", shiftTime);
					}
				}
				if (flag == true){ // Update display for shift time on LCD if speed was changed
					DisplayPrint(GAME, 1, "Shift: %d ms", shiftTime);
					flag = false;
				}
				break;
			case PLAY:
				recordInput = input;
				input = GPIO_PortInput(GPIOX) >> 8;
				if ((tmp = (int)(input ^ recordInput))) {
					Time_t now = TimeNow();
					if (((tmp >> 7) & 1) && ((input >> 7) & 1)) lastP1Press[0] = now;
					if (((tmp >> 6) & 1) && ((input >> 6) & 1)) lastP1Press[1] = now;
					if (((tmp >> 5) & 1) && ((input >> 5) & 1)) lastP1Press[2] = now;
					if (((tmp >> 0) & 1) && ((input >> 0) & 1)) lastP2Press[0] = now;
					if (((tmp >> 1) & 1) && ((input >> 1) & 1)) lastP2Press[1] = now;
					if (((tmp >> 2) & 1) && ((input >> 2) & 1)) lastP2Press[2] = now;
				}
				if (TimePassedSince(timeShift) >= (Time_t)shiftTime) {
					if (direction && position == 7) {
						lost[1] = 1;
						state = END;
						startTime = TimeNow();
						timeShift = startTime;
						DisplayPrint(GAME, 0, "YELLOW WINS!");
						DisplayPrint(GAME, 1, "RED LOST");
						break;
					} else if (!direction && position == 0) {
						lost[0] = 1;
						state = END;
						startTime = TimeNow();
						timeShift = startTime;
						DisplayPrint(GAME, 0, "RED WINS!");
						DisplayPrint(GAME, 1, "YELLOW LOST");
						break;
					} else {
						position += direction ? +1 : -1;
					}
					GPIO_PortOutput(GPIOX, 0b1 << position);
					timeShift = TimeNow();
					reversed = 0;
				}
				// RED paddle hit (switches 7, 6, 5 at positions 7, 6, 5)
				if (!reversed &&
						(((input & (0b1 << 7)) && TimePassedSince(lastP1Press[0]) < HOLD_PERIOD && position == 7) ||
								((input & (0b1 << 6)) && TimePassedSince(lastP1Press[1]) < HOLD_PERIOD && position == 6) ||
								((input & (0b1 << 5)) && TimePassedSince(lastP1Press[2]) < HOLD_PERIOD && position == 5))) {
					direction = 0;
					reversed = 1;
					GPIO_PortOutput(GPIOX, 0b1 << position);
					timeShift = TimeNow();
				}
				// YELLOW paddle hit (switches 0, 1, 2 at positions 0, 1, 2)
				if (!reversed &&
						(((input & 0b1) && TimePassedSince(lastP2Press[0]) < HOLD_PERIOD && position == 0) ||
								((input & (0b1 << 1)) && TimePassedSince(lastP2Press[1]) < HOLD_PERIOD && position == 1) ||
								((input & (0b1 << 2)) && TimePassedSince(lastP2Press[2]) < HOLD_PERIOD && position == 2))) {
					direction = 1;
					reversed = 1;
					GPIO_PortOutput(GPIOX, 0b1 << position);
					timeShift = TimeNow();
				}
				break;
			case END:
				if (lost[1]) BlinkYel();
				else if (lost[0]) BlinkRed();
				recordInput = input;
				input = GPIO_PortInput(GPIOX) >> 8;
				if ((TimePassedSince(startTime) >= GAME_END_TIME) && (tmp = (int)(input ^ recordInput))) {
					if (tmp & (int)input) {
						state = TITLE;
						position = 0;
						direction = 0;
						timeShift = TimeNow();
						GPIO_PortOutput(GPIOX, 0b1 << position);
						DisplayPrint(GAME, 0, "LINEAR PONG");
						DisplayPrint(GAME, 1, "Shift: %d ms", shiftTime);
					}
				}
				break;
			}
			break;
	}
}
static void BlinkRed(void) {
	if (TimePassedSince(timeShift) > SHIFT_TIME) {
		blinkFlag = blinkFlag - 1 + (((blinkFlag % 10) + 2) % 3);
		timeShift = TimeNow();
	}
	if (blinkFlag % 10 == 1) {
		GPIO_PortOutput(GPIOX, 0b1111 << 4);
	}
	else {
		GPIO_PortOutput(GPIOX, 0b0);
	}
}
static void BlinkYel(void) {
	if (TimePassedSince(timeShift) > SHIFT_TIME) {
		blinkFlag = blinkFlag - 10 + ((((blinkFlag / 10) * 10) + 20) % 30);
		timeShift = TimeNow();
	}
	if (blinkFlag / 10 == 1) {
		GPIO_PortOutput(GPIOX, 0b1111);
	}
	else {
		GPIO_PortOutput(GPIOX, 0b0000);
	}
}
