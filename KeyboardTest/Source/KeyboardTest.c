//------------------------------------------------------------------------------------------------
//---- KeyDecoder.c - 2026 Dave Gaunt                                                         ----
//------------------------------------------------------------------------------------------------
//---- v1.0 - Establish sync and recieve scan codes from an amiga 500 keyboard                ----
//------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "types.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"

#include "vga111.h"

#include "Keyboard_A500.h"
#include "KeyPositions.h"

#define VGA_RESOLUTION_X    	(640)
#define VGA_RESOLUTION_Y  		(480)
#define TERMINAL_CHARS_WIDE		(VGA_RESOLUTION_X >> 3)
#define TERMINAL_CHARS_HIGH		(VGA_RESOLUTION_Y >> 3)

#define KEYBOARD_COL_FGND		(RGB_BLUE)
#define KEYBOARD_COL_BGND		(RGB_BLACK)
#define KEYBOARD_COL_PRESS		(RGB_WHITE)
#define KEYBOARD_COL_RELEASE	(RGB_GREEN)

enum keyboardCodes {KBCODE_RESET_WARNING = 0x78, KBCODE_LAST_KEY_BAD = 0xF9, KBCODE_BUFFER_OVERFLOW, KBCODE_HARDWARE_FAILURE, KBCODE_SELFTEST_FAIL, KBCODE_INITIATE_POWERUP, KBCODE_TERMINATE_POWERUP, KBCODE_INTERRUPT};
enum vga_pins {PIN_RED = 0, PIN_GREEN, PIN_BLUE, PIN_HSYNC = 8, PIN_VSYNC, PIN_KEYBOARD_CLOCK, PIN_KEYBOARD_DATA, PIN_KEYBOARD_RESET};
enum rgbColours {RGB_BLACK, RGB_RED, RGB_GREEN, RGB_YELLOW, RGB_BLUE, RGB_MAGENTA, RGB_CYAN, RGB_WHITE};

static volatile u32 s_uKeyCode = KBCODE_LAST_KEY_BAD;

//------------------------------------------------------------------------------------------------
//---- Send 20 microsecond acknowledge pulse                                                  ----
//------------------------------------------------------------------------------------------------
static void KeybaordAcknowledge(void)
{
	gpio_set_dir(PIN_KEYBOARD_DATA, GPIO_OUT);
	gpio_put(PIN_KEYBOARD_DATA, false);
	sleep_us(85);
	gpio_set_dir(PIN_KEYBOARD_DATA, GPIO_IN);
}

//------------------------------------------------------------------------------------------------
//---- Sync Reciever with the Keyboard data stream                                            ----
//------------------------------------------------------------------------------------------------
static void KeyboardSync(void)
{
	u32 uLow32Pins = gpioc_lo_in_get();

	// Wait For Keyboard Clock To Assert LOW
	while (((uLow32Pins >> PIN_KEYBOARD_CLOCK) & 1) == 1)
		uLow32Pins = gpioc_lo_in_get();

	// Wait For Keyboard Clock To Return HI	(Should Be 20 microseconds)
	while (((uLow32Pins >> PIN_KEYBOARD_CLOCK) & 1) == 0)
		uLow32Pins = gpioc_lo_in_get();

	// Wait 20 microseconds for the keyboard to be ready for data.
	sleep_us(20);
	KeybaordAcknowledge();
}

//------------------------------------------------------------------------------------------------
//---- Main Keyboard read function                                                            ----
//------------------------------------------------------------------------------------------------
static void __not_in_flash_func(function_core1)(void)
{
	save_and_disable_interrupts();

	KeyboardSync();

 	while(true)
 	{
		u32 uKeyCode = 0;

		for (u32 i=0; i<8; ++i)
		{
			u32 uLow32Pins = gpioc_lo_in_get();

			while (((uLow32Pins >> PIN_KEYBOARD_CLOCK) & 1) == 1)
				uLow32Pins = gpioc_lo_in_get();

			uKeyCode |= ((~uLow32Pins >> PIN_KEYBOARD_DATA) & 1) << (7 - i);

			while (((uLow32Pins >> PIN_KEYBOARD_CLOCK) & 1) == 0)
				uLow32Pins = gpioc_lo_in_get();
		}

		// Wait 20 microseconds for the keyboard to be ready to recieve data.
		sleep_us(20);
		KeybaordAcknowledge();
		s_uKeyCode = uKeyCode;
	}
}

//------------------------------------------------------------------------------------------------
//---- Yep it's main...                                                                       ----
//------------------------------------------------------------------------------------------------
int main()
{
	stdio_init_all();

	// Assert RESET until we are ready
	gpio_init(PIN_KEYBOARD_RESET);
	gpio_set_dir(PIN_KEYBOARD_RESET, GPIO_OUT);
	gpio_put(PIN_KEYBOARD_RESET, false);

	gpio_init(PIN_KEYBOARD_CLOCK);
	gpio_set_dir(PIN_KEYBOARD_CLOCK, GPIO_IN);

	gpio_init(PIN_KEYBOARD_DATA);
	gpio_set_dir(PIN_KEYBOARD_DATA, GPIO_IN);

	multicore_launch_core1(function_core1);

	vga_Init(PIN_RED, PIN_HSYNC, PIN_VSYNC);
	vga_FilledRect(0, 0, VGA_RESOLUTION_X, VGA_RESOLUTION_Y, RGB_BLACK);

	u32 uLastKey = KBCODE_LAST_KEY_BAD;
	bool bRecievedKeyDown = false;
	bool bReset = true;

	const u8 aColourDefault[2] = {KEYBOARD_COL_BGND, KEYBOARD_COL_FGND};
	const u8 aColourPressed[2] = {KEYBOARD_COL_PRESS, KEYBOARD_COL_FGND};
	const u8 aColourReleased[2] = {KEYBOARD_COL_RELEASE, KEYBOARD_COL_FGND};

	char szTempString[128];
	u32 aErrorCodes[8] = {0, 0, 0, 0, 0, 0, 0, 0};
	const char aErrorStrings[8][32] =
	{
		"Last Key Bad = %d\0",
		"Buffer Overflow = %d\0",
		"Controller Fail = %d (unused)\0",
		"Selftest Failed = %d\0",
		"Initiate PowerUp = %d\0",
		"Terminate PowerUp = %d\0",
		"Interrupt = %d (unused)\0",
		"\0"
	};

	// Release the keyboard from reset.
	gpio_put(PIN_KEYBOARD_RESET, true);
	gpio_set_dir(PIN_KEYBOARD_RESET, GPIO_IN);

	while(true)
	{
		vga_DrawString(2, 40, "Reset Warning = 0", RGB_CYAN);

		if (gpio_get(PIN_KEYBOARD_RESET))
		{
			if (bReset)
			{
				// Draw the keyboard to the top of the screen.
				vga_CopyRect(Keyboard_A500, 0, 0, 640, 200, aColourDefault);
				
				uLastKey = KBCODE_LAST_KEY_BAD;
				s_uKeyCode = KBCODE_LAST_KEY_BAD;
				bRecievedKeyDown = false;
				bReset = false;
			}

			vga_DrawString(2, 32, "Keyboard State = Running", RGB_GREEN);
		}
		else
		{
			bReset = true;
			vga_DrawString(2, 32, "Keyboard State = RESET!!", RGB_RED);
		}

		if (uLastKey != s_uKeyCode)
		{
			uLastKey = s_uKeyCode;

			if (0 == (s_uKeyCode & 1))
				bRecievedKeyDown = true;

			// Ignore any key release until we get at least 1 key pressed.
			if ((s_uKeyCode < KBCODE_LAST_KEY_BAD) && (bRecievedKeyDown == true))
			{
				vga_CopyRect(	Keyboard_A500,
								aKeyPosition[s_uKeyCode >> 1].uXPos,
								aKeyPosition[s_uKeyCode >> 1].uYPos,
								aKeyPosition[s_uKeyCode >> 1].uWidth,
								aKeyPosition[s_uKeyCode >> 1].uHeight,
								(s_uKeyCode & 1) ? aColourReleased : aColourPressed
							);
							
				// Hack to draw the L shaped Return key.
				if (0x44 == (s_uKeyCode >> 1))
					vga_CopyRect(Keyboard_A500, 366, 100, 18, 21, (s_uKeyCode & 1) ? aColourReleased : aColourPressed);

				vga_FilledRect(240, 32 * 8, VGA_RESOLUTION_X-240, 8, RGB_BLACK);
				sprintf(szTempString, "Key Scan Code = 0x%02X (%d) State %s", s_uKeyCode >> 1, s_uKeyCode >> 1, (s_uKeyCode & 1) ? "Released" : "Pressed ");
				vga_DrawString(30, 32, szTempString, RGB_GREEN);
			}
			else
			{
				// Ignore 0xFF as this is just clocking in wait for Acknowledge bits.
				if (0xFF != s_uKeyCode)
				{
					const u8 uErrorCode = (s_uKeyCode >> 1) | 128;		// ROR
					aErrorCodes[uErrorCode - KBCODE_LAST_KEY_BAD]++;

					for(u32 i=0; i<7; ++i)
					{
						sprintf(szTempString, aErrorStrings[i], aErrorCodes[i]);
						vga_DrawString(2, 42 + (i << 1), szTempString, RGB_CYAN);
					}
				}
			}
		}
	}
}
