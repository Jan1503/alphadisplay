// AlphaDisplay.h

#ifndef _ALPHADISPLAY_h
#define _ALPHADISPLAY_h

#if defined(ARDUINO) && ARDUINO >= 100
	#include "arduino.h"
#else
	#include "WProgram.h"
#endif

class AlphaDisplay {
	public:
		AlphaDisplay(int diPin, int clkPin, int strPin, int oePin);

		void begin();
		void display();
		void clearDisplay();
		void clearRow(uint8_t row);
		void writeCharacter(uint8_t digit, uint8_t a, bool d);
		void writeRow(char* text, uint8_t row, int8_t startDigit);
		void writeSegment(uint8_t digit, uint8_t segment, bool state);
		void drawBand(int band, int barHeight, bool show = true);
		void clearBands();

	private:
		static int dataPin, clockPin, strobePin, outputEnablePin;
		static int digitData[80];
		static int bufferData[80];
		static byte digitPosition[8];
		static byte currentDigit;

		hw_timer_t* timer = NULL;

		static void IRAM_ATTR displayRefresh();
};



#endif

