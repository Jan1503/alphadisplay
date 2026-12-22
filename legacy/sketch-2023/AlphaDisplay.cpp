// 
// 
// 

#include "AlphaDisplay.h"
#include "AlphaFontTable.h"

int AlphaDisplay::dataPin, AlphaDisplay::clockPin, AlphaDisplay::strobePin, AlphaDisplay::outputEnablePin;
int AlphaDisplay::digitData[80];
int AlphaDisplay::bufferData[80];
byte AlphaDisplay::digitPosition[8];
byte AlphaDisplay::currentDigit;

AlphaDisplay::AlphaDisplay(int diPin, int clkPin, int strPin, int oePin)
{
    dataPin = diPin;
    clockPin = clkPin;
    strobePin = strPin;
    outputEnablePin = oePin;

    for (size_t i = 0; i <= 7; i++)
    {
        digitPosition[i] = pow(2, i);
    }

    pinMode(dataPin, OUTPUT); //SI
    pinMode(clockPin, OUTPUT); //CLK
    pinMode(strobePin, OUTPUT); //STR
    pinMode(outputEnablePin, OUTPUT); //OE
}

void AlphaDisplay::begin()
{
	timer = timerBegin(0, 2, true); //80			
	timerAttachInterrupt(timer, &AlphaDisplay::displayRefresh, true);
	timerAlarmWrite(timer, 60000, true); //50000
	timerAlarmEnable(timer);
}

void AlphaDisplay::display()
{
    memcpy(bufferData, digitData, sizeof(digitData));
}

void AlphaDisplay::clearDisplay()
{
    memset(bufferData, 0, sizeof(bufferData));
}

void AlphaDisplay::writeCharacter(uint8_t digit, uint8_t a, bool d) {
    if (digit < 0 || digit > 79) return;
    
    uint16_t font = pgm_read_word(alphafonttable + a);

    digitData[digit] = font;

    if (d)
        digitData[digit] |= (1 << 1);
}

void AlphaDisplay::writeRow(char* text, uint8_t row, int8_t startDigit)
{
    bool writeDot;
    int startIndex;
    int offset = 0;

    for (int i = 0; i < strlen(text); i++)
    {
        writeDot = false;

        if (i + 1 < strlen(text) && text[i + 1] == '.')
            writeDot = true;

        startIndex = (i + (row * 16)) + startDigit - offset;

        //make sure we don't alter content on next row.
        if (startIndex >= row * 16 && startIndex < (row * 16) + 16)
            writeCharacter(startIndex, text[i], writeDot);

        if (writeDot)
        {
            i++;
            offset++;
        }
    }
}

void AlphaDisplay::clearRow(uint8_t row)
{
    if (row < 0 || row > 4) return;
    int startIndex = row * 16;
    for (size_t i = startIndex; i < startIndex + 16; i++)
    {
        digitData[i] = 0;
        //bufferData[i] = 0;
    }
}

void AlphaDisplay::writeSegment(uint8_t digit, uint8_t segment, bool state)
{
    if (state)
    {
        digitData[digit] |= (1 << segment);
        return;
    }
    digitData[digit] &= ~(1 << segment);
}



void AlphaDisplay::drawBand(int band, int barHeight, bool show)
{
    switch (barHeight) {
    case 0:
        writeSegment(64 + band, 12, show);
        break;
    case 1:
        writeSegment(64 + band, 12, show);
        writeSegment(64 + band, 7, show);
        writeSegment(64 + band, 3, show);
        break;
    case 2:
        writeSegment(64 + band, 12, show);
        writeSegment(64 + band, 7, show);
        writeSegment(64 + band, 3, show);
        writeSegment(64 + band, 15, show);
        break;
    case 3:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);

        writeSegment(48 + band, 12, show);
        break;
    case 4:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);

        writeSegment(48 + band, 12, show);
        writeSegment(48 + band, 7, show);
        writeSegment(48 + band, 3, show);
        break;
    case 5:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);

        writeSegment(48 + band, 12, show);
        writeSegment(48 + band, 7, show);
        writeSegment(48 + band, 3, show);
        writeSegment(48 + band, 15, show);
        break;
    case 6:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);

        writeSegment(32 + band, 12, show);
        break;
    case 7:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);

        writeSegment(32 + band, 12, show);
        writeSegment(32 + band, 7, show);
        writeSegment(32 + band, 3, show);
        break;
    case 8:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);

        writeSegment(32 + band, 12, show);
        writeSegment(32 + band, 7, show);
        writeSegment(32 + band, 3, show);
        writeSegment(32 + band, 15, show);
        break;
    case 9:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);
        drawBand(band, 6, show);
        drawBand(band, 7, show);
        drawBand(band, 8, show);

        writeSegment(16 + band, 12, show);
        break;
    case 10:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);
        drawBand(band, 6, show);
        drawBand(band, 7, show);
        drawBand(band, 8, show);

        writeSegment(16 + band, 12, show);
        writeSegment(16 + band, 7, show);
        writeSegment(16 + band, 3, show);
        break;
    case 11:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);
        drawBand(band, 6, show);
        drawBand(band, 7, show);
        drawBand(band, 8, show);

        writeSegment(16 + band, 12, show);
        writeSegment(16 + band, 7, show);
        writeSegment(16 + band, 3, show);
        writeSegment(16 + band, 15, show);
        break;
    case 12:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);
        drawBand(band, 6, show);
        drawBand(band, 7, show);
        drawBand(band, 8, show);
        drawBand(band, 9, show);
        drawBand(band, 10, show);
        drawBand(band, 11, show);

        writeSegment(band, 12, show);
        break;
    case 13:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);
        drawBand(band, 6, show);
        drawBand(band, 7, show);
        drawBand(band, 8, show);
        drawBand(band, 9, show);
        drawBand(band, 10, show);
        drawBand(band, 11, show);

        writeSegment(band, 12, show);
        writeSegment(band, 7, show);
        writeSegment(band, 3, show);
        break;
    case 14:
        drawBand(band, 0, show);
        drawBand(band, 1, show);
        drawBand(band, 2, show);
        drawBand(band, 3, show);
        drawBand(band, 4, show);
        drawBand(band, 5, show);
        drawBand(band, 6, show);
        drawBand(band, 7, show);
        drawBand(band, 8, show);
        drawBand(band, 9, show);
        drawBand(band, 10, show);
        drawBand(band, 11, show);

        writeSegment(band, 12, show);
        writeSegment(band, 7, show);
        writeSegment(band, 3, show);
        writeSegment(band, 15, show);
        break;
    }
}

void AlphaDisplay::clearBands()
{
    for (byte band = 0; band < 16; band++)
    {
        for (byte barHeight = 0; barHeight < 15; barHeight++)
        {
            drawBand(band, barHeight, false);
        }
    }
}





void IRAM_ATTR AlphaDisplay::displayRefresh()
{
    // Disable output
    digitalWrite(outputEnablePin, HIGH);

    for (int module = 0; module < 80; module += 8)
    {
        shiftOut(dataPin, clockPin, LSBFIRST, bufferData[currentDigit + module]);
        shiftOut(dataPin, clockPin, LSBFIRST, bufferData[currentDigit + module] >> 8);

        shiftOut(dataPin, clockPin, MSBFIRST, digitPosition[currentDigit]);
    }

    // Latch buffer to output
    digitalWrite(strobePin, HIGH);
    digitalWrite(strobePin, LOW);

    // Enable output
    digitalWrite(outputEnablePin, LOW);   

    currentDigit++;

    if (currentDigit > 7) currentDigit = 0;
}
