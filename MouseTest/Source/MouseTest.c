//------------------------------------------------------------------------------------------------
//---- MouseDecoder.c - 2026 Dave Gaunt                                                       ----
//------------------------------------------------------------------------------------------------
//---- v1.0 - Decode Amiga Mechanical Mouse										              ----
//------------------------------------------------------------------------------------------------

#include <stdio.h>
#include "types.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"

#include "vga111.h"

#define VGA_RESOLUTION_X    	(640)
#define VGA_RESOLUTION_Y  		(480)
#define TERMINAL_CHARS_WIDE		(VGA_RESOLUTION_X >> 3)
#define TERMINAL_CHARS_HIGH		(VGA_RESOLUTION_Y >> 3)

enum vga_pins {PIN_RED = 0, PIN_GREEN, PIN_BLUE, PIN_BUTTON_RIGHT, PIN_BUTTON_LEFT = 5, PIN_HSYNC = 8, PIN_VSYNC, PIN_MOUSE_V = 10, PIN_MOUSE_VQ, PIN_MOUSE_HQ, PIN_MOUSE_H};
enum rgbColours {RGB_BLACK, RGB_RED, RGB_GREEN, RGB_YELLOW, RGB_BLUE, RGB_MAGENTA, RGB_CYAN, RGB_WHITE};

static volatile u32 s_uDirectionH = 0;
static volatile u32 s_uDirectionV = 0;
static volatile u32 s_uCountH = 0;
static volatile u32 s_uCountV = 0;

//------------------------------------------------------------------------------------------------
//---- Main Mouse read function   	                                                          ----
//------------------------------------------------------------------------------------------------
static void __not_in_flash_func(function_core1)(void)
{
	save_and_disable_interrupts();

	u32 uLow32Pins = gpioc_lo_in_get();
	u32 uCurrentH = (uLow32Pins >> PIN_MOUSE_H) & 1;
	u32 uCurrentV = (uLow32Pins >> PIN_MOUSE_V) & 1;

 	while(true)
 	{
		uLow32Pins = gpioc_lo_in_get();

		if (uCurrentH != ((uLow32Pins >> PIN_MOUSE_H) & 1))
		{
			uCurrentH = (uLow32Pins >> PIN_MOUSE_H) & 1;

			if(uCurrentH)
			{
				delay_40ns();
				uLow32Pins = gpioc_lo_in_get();
				s_uDirectionH = (uLow32Pins >> PIN_MOUSE_HQ) & 1;
				++s_uCountH;
			}
		}

		if (uCurrentV != ((uLow32Pins >> PIN_MOUSE_V) & 1))
		{
			uCurrentV = (uLow32Pins >> PIN_MOUSE_V) & 1;

			if(uCurrentV)
			{
				delay_40ns();
				uLow32Pins = gpioc_lo_in_get();
				s_uDirectionV = (uLow32Pins >> PIN_MOUSE_VQ) & 1;
				++s_uCountV;
			}
		}
	}
}

//------------------------------------------------------------------------------------------------
//---- Yep it's main...                                                                       ----
//------------------------------------------------------------------------------------------------
int main()
{
	stdio_init_all();

	gpio_init(PIN_BUTTON_LEFT);
    gpio_set_dir(PIN_BUTTON_LEFT, GPIO_IN);
	gpio_set_pulls(PIN_BUTTON_LEFT, true, false);

	gpio_init(PIN_BUTTON_RIGHT);
    gpio_set_dir(PIN_BUTTON_RIGHT, GPIO_IN);
	gpio_set_pulls(PIN_BUTTON_RIGHT, true, false);

	gpio_init(PIN_MOUSE_V);
    gpio_set_dir(PIN_MOUSE_V, GPIO_IN);

	gpio_init(PIN_MOUSE_VQ);
    gpio_set_dir(PIN_MOUSE_VQ, GPIO_IN);

	gpio_init(PIN_MOUSE_H);
    gpio_set_dir(PIN_MOUSE_H, GPIO_IN);

	gpio_init(PIN_MOUSE_HQ);
    gpio_set_dir(PIN_MOUSE_HQ, GPIO_IN);

	multicore_launch_core1(function_core1);

	vga_Init(PIN_RED, PIN_HSYNC, PIN_VSYNC);
	vga_FilledRect(0, 0, VGA_RESOLUTION_X, VGA_RESOLUTION_Y, RGB_GREEN);
	vga_FilledRect(1, 1, VGA_RESOLUTION_X-2, VGA_RESOLUTION_Y-2, RGB_BLACK);

	u32 uOnTime = 0;
	char szTempString[128];

	while(true)
	{
		const u32 uLow32Pins = gpioc_lo_in_get();

		sprintf(szTempString, "Left Button %d      Right Button %d", ~(uLow32Pins >> PIN_BUTTON_LEFT) & 1, ~(uLow32Pins >> PIN_BUTTON_RIGHT) & 1);
		vga_DrawString(20, 30, szTempString, RGB_YELLOW);

		sprintf(szTempString, "Last  Vertical  Move Was %s  Count = %d", (s_uDirectionV & 1) ? "Up   " : "Down ", s_uCountV);
		vga_DrawString(16, 34, szTempString, RGB_YELLOW);

		sprintf(szTempString, "Last Horizontal Move Was %s  Count = %d", (s_uDirectionH & 1) ? "Left " : "Right", s_uCountH);
		vga_DrawString(16, 36, szTempString, RGB_YELLOW);

		sprintf(szTempString, "Time On = %d.%d", uOnTime / 50, (uOnTime % 50) * 2);
		vga_DrawString(60, 2, szTempString, RGB_MAGENTA);

		sleep_ms(16);
		uOnTime++;
	}
}
