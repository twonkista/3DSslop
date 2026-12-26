#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <3ds.h>
#include <math.h>
#include <citro2d.h>


#define SCREEN_WIDTH  400
#define BOTTOM_WIDTH  320
#define SCREEN_HEIGHT 240

//bottom definitions
#define MARGIN 10
#define GAP 10
#define SLIDER_WIDTH 25


// Draws one deck's HI, MID and LOW values on a single line
static void drawEqLine(C2D_TextBuf buf, float x, float y,
                       float high, float mid, float low, u32 color)
{
	char str[64];
	C2D_Text text;

	snprintf(str, sizeof(str), "HI: %.0f dB  MID: %.0f dB  LOW: %.0f dB", high, mid, low);
	C2D_TextParse(&text, buf, str);

	// shrink the text if it would run past the deck's half of the screen
	float scale = 0.4f;
	float width;
	C2D_TextGetDimensions(&text, scale, scale, &width, NULL);
	if (width > 140.0f)
		scale *= 140.0f / width;

	C2D_DrawText(&text, C2D_WithColor, x, y, 0.5f, scale, scale, color);
}

typedef struct
{
	const char* name;
	float bpm;
	int length; // seconds
} Track;

// Placeholder tracks until real songs get loaded from the SD card
static const Track tracks[] =
{
	{ "Test Track 1", 120.0f, 180 },
	{ "Test Track 2", 128.0f, 215 },
	{ "Test Track 3", 140.0f, 154 },
};
#define TRACK_COUNT ((int)(sizeof(tracks) / sizeof(tracks[0])))

typedef struct
{
	int track;      // index into tracks[]
	float position; // playback position in seconds
} Deck;

// Draws text, shrinking it if it's wider than maxWidth.
// With C2D_AlignRight in flags, x is the right edge instead of the left.
static void drawFitText(C2D_TextBuf buf, const char* str, u32 flags, float x, float y,
                        float scale, float maxWidth, u32 color)
{
	C2D_Text text;
	C2D_TextParse(&text, buf, str);

	float width;
	C2D_TextGetDimensions(&text, scale, scale, &width, NULL);
	if (width > maxWidth)
		scale *= maxWidth / width;

	C2D_DrawText(&text, C2D_WithColor | flags, x, y, 0.5f, scale, scale, color);
}

// Draws one deck's half of the top screen (120px tall, starting at y)
static void drawDeckInfo(C2D_TextBuf buf, const Deck* deck, int number, float y, bool active)
{
	const Track* track = &tracks[deck->track];
	u32 white  = C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF);
	u32 orange = C2D_Color32(0xFF, 0xB3, 0x47, 0xFF);
	u32 barBg  = C2D_Color32(0x10, 0x10, 0x10, 0xFF);
	char str[32];

	// deck label, orange when the shoulder buttons control this deck
	snprintf(str, sizeof(str), "Deck %d", number);
	drawFitText(buf, str, 0, 10, y + 6, 0.45f, 100, active ? orange : white);

	// track name and BPM
	drawFitText(buf, track->name, 0, 10, y + 20, 0.65f, 260, white);
	snprintf(str, sizeof(str), "%.1f BPM", track->bpm);
	drawFitText(buf, str, C2D_AlignRight, 365, y + 22, 0.5f, 85, white);

	// next track arrow
	u32 arrow = active ? orange : white;
	C2D_DrawTriangle(375, y + 22, arrow, 375, y + 38, arrow, 389, y + 30, arrow, 0);

	// (y + 42 to y + 82 is free for the waveform)

	// playback bar
	float progress = deck->position / track->length;
	if (progress < 0.0f) progress = 0.0f;
	if (progress > 1.0f) progress = 1.0f;
	float playX = 10 + progress * 380;

	C2D_DrawRectSolid(10, y + 88, 0, 380, 6, barBg);
	C2D_DrawRectSolid(10, y + 88, 0, playX - 10, 6, orange);
	C2D_DrawRectSolid(playX - 2, y + 84, 0, 4, 14, white);

	// elapsed time on the left, track length on the right
	int elapsed = (int)deck->position;
	snprintf(str, sizeof(str), "%d:%02d", elapsed / 60, elapsed % 60);
	drawFitText(buf, str, 0, 10, y + 99, 0.45f, 100, white);
	snprintf(str, sizeof(str), "%d:%02d", track->length / 60, track->length % 60);
	drawFitText(buf, str, C2D_AlignRight, 390, y + 99, 0.45f, 100, white);
}

int main(int argc, char* argv[])
{
	// gfxInitDefault();
	// consoleInit(GFX_TOP, NULL);

	// printf("Testing!\n");

	// // Main loop
	// while (aptMainLoop())
	// {
	// 	gspWaitForVBlank();
	// 	gfxSwapBuffers();
	// 	hidScanInput();

	// 	// Your code goes here
	// 	u32 kDown = hidKeysDown();
	// 	if (kDown & KEY_START)
	// 		break; // break in order to return to hbmenu
	// }

	// gfxExit();
	// return 0;
	// Init libs
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();

	// Create screens
	C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	C3D_RenderTarget* bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT); //bottom screen

	// Create colors

	u32 clrClear = C2D_Color32(0x31, 0x3C, 0x4D, 0x68); // background color

	u32 black = C2D_Color32(0x00,0x00,0x00,0xFF);
	u32 knob_color = C2D_Color32(0xC0, 0xC0, 0xC0,0xFF);
	u32 white = C2D_Color32(0xFF,0xFF,0xFF,0xFF);

	u32 bgTop = C2D_Color32(0x28, 0x28, 0x28, 0xFF);
	u32 bgBottom = C2D_Color32(0x05, 0x05, 0x05, 0xFF);

	//cue colors
	u32 lightOrange = C2D_Color32(0xFF, 0xB3, 0x47, 0xFF);
	//u32 orange      = C2D_Color32(0xFF, 0x80, 0x00, 0xFF);
	u32 darkOrange  = C2D_Color32(0xCC, 0x55, 0x00, 0xFF);

	//text buffer
	C2D_TextBuf textBuffer = C2D_TextBufNew(256);
	C2D_Text cueText;

	C2D_TextParse(&cueText, textBuffer, "CUE");
	C2D_TextOptimize(&cueText);

	C2D_Text vol1Text;
	C2D_Text vol2Text;

	C2D_TextParse(&vol1Text, textBuffer, "Deck 1 Volume");
	C2D_TextOptimize(&vol1Text);

	C2D_TextParse(&vol2Text, textBuffer, "Deck 2 Volume");
	C2D_TextOptimize(&vol2Text);

	C2D_Text vol1Percent;
	C2D_Text vol2Percent;


	//editable text
	C2D_TextBuf dynamicBuffer = C2D_TextBufNew(512);
	C2D_Text text;

	float volume1 = 00.0f;
	char volume1Text[16];

	snprintf(volume1Text, sizeof(volume1Text), "%.0f%%", volume1);

	float volume2 = 00.0f;
	char volume2Text[16];

	snprintf(volume2Text, sizeof(volume2Text), "%.0f%%", volume2);

	//EQ stuff
	float EQ1HighNum = 0.0f;
	float EQ1MidNum = 0.0f;
	float EQ1LowNum = 0.0f;

	float EQ2HighNum = 0.0f;
	float EQ2MidNum = 0.0f;
	float EQ2LowNum = 0.0f;

	//crossfader position: 0 = all deck 1, 0.5 = center, 1 = all deck 2
	float crossfader = 0.5f;
	u32 faderLine = C2D_Color32(0x70, 0x70, 0x70, 0xFF);

	//decks: deck 1 starts on the first track, deck 2 on the second
	Deck decks[2] = { { 0, 0.0f }, { 1, 0.0f } };
	int activeDeck = 0; // 0 = deck 1, 1 = deck 2


	// Main loop
	while (aptMainLoop()) 
	{
		hidScanInput();

		// Respond to user input
		u32 kDown = hidKeysDown();
		if (kDown & KEY_START)
			break; // break in order to return to hbmenu

		// Outer shoulders: L selects deck 1, R selects deck 2
		if (kDown & KEY_L)
			activeDeck = 0;
		if (kDown & KEY_R)
			activeDeck = 1;

		// Inner shoulders: ZL = previous track, ZR = next track on the selected deck
		int trackStep = 0;
		if (kDown & KEY_ZL)
			trackStep--;
		if (kDown & KEY_ZR)
			trackStep++;
		if (trackStep != 0)
		{
			Deck* deck = &decks[activeDeck];
			deck->track = (deck->track + trackStep + TRACK_COUNT) % TRACK_COUNT;
			deck->position = 0.0f;
		}

		// printf("\x1b[1;1HSimple citro2d shapes example");
		// printf("\x1b[2;1HCPU:     %6.2f%%\x1b[K", C3D_GetProcessingTime()*6.0f);
		// printf("\x1b[3;1HGPU:     %6.2f%%\x1b[K", C3D_GetDrawingTime()*6.0f);
		// printf("\x1b[4;1HCmdBuf:  %6.2f%%\x1b[K", C3D_GetCmdBufUsage()*100.0f);


		// Render the scene
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TargetClear(top, clrClear);
		C2D_SceneBegin(top);
		C2D_TextBufClear(dynamicBuffer);

		// Draw waveforms
		// Draw track names (done)
		// Draw BPM (done)
		// Draw playback bars (done)
		// Draw beat grid
		drawDeckInfo(dynamicBuffer, &decks[0], 1, 0, activeDeck == 0);
		drawDeckInfo(dynamicBuffer, &decks[1], 2, 120, activeDeck == 1);
		C2D_DrawRectSolid(0, 119, 0, SCREEN_WIDTH, 2, black); //line between the decks
		


		//Bottom Screen
		C2D_TargetClear(bottom, black);
		C2D_SceneBegin(bottom);

		C2D_DrawRectangle(0, 0, 0, BOTTOM_WIDTH, SCREEN_HEIGHT, bgTop, bgTop, bgBottom, bgBottom);

		// Draw jog wheels (done)
		// Draw volume sliders (done)
		// Draw crossfader (done)
		// Draw cue buttons (done)

		//orange ring around the selected deck's jog wheel
		C2D_DrawCircleSolid(activeDeck == 0 ? 80 : 240, 60, 0, 53, lightOrange);

		//jogwheel 1 and 2
		for (int r = 50; r >= 40; r--)
		{
    		float t = (r - 1) / 49.0f;
			u8 shade = (u8)(192.0f * t * t);

			u32 color = C2D_Color32(shade, shade, shade, 0xFF);

    		C2D_DrawCircleSolid(80, 60, 0, r, color);
    		C2D_DrawCircleSolid(240, 60, 0, r, color);
		}

		C2D_DrawCircleSolid(80, 60, 1, 5, black);
    	C2D_DrawCircleSolid(240, 60, 1, 5, black);

		//slider text
		C2D_DrawText(&vol1Text, C2D_WithColor,
             10, 113, 0.4f,
             0.4f, 0.4f,
             white);

		C2D_DrawText(&vol2Text, C2D_WithColor,
             170, 113, 0.4f,
             0.4f, 0.4f,
             white);

		//Drawing volume sliders
		C2D_DrawLine(10, 130, black, 150, 130, black, 5, 0); //first jog wheel line
		C2D_DrawLine(170, 130, black, 310, 130, black, 5, 0); //second

		//slider knobs
		C2D_DrawRectangle(10, 125, 0, 10, 10, knob_color, knob_color, knob_color, knob_color);
		C2D_DrawRectangle(170, 125, 0, 10, 10, knob_color, knob_color, knob_color, knob_color);

		C2D_TextParse(&vol1Percent, dynamicBuffer, volume1Text);
		C2D_TextParse(&vol2Percent, dynamicBuffer, volume2Text);

		C2D_DrawText(&vol1Percent, C2D_WithColor,
             10, 137, 0.5f, 0.5f, 0.5f, white);

		C2D_DrawText(&vol2Percent, C2D_WithColor,
             170, 137, 0.5f, 0.5f, 0.5f, white);

		//cue buttons
		C2D_DrawRectangle(60, 210, 0, 40, 20,
                  lightOrange, lightOrange,
                  darkOrange, darkOrange);

		C2D_DrawRectangle(220, 210, 0, 40, 20,
                  lightOrange, lightOrange,
                  darkOrange, darkOrange);

		C2D_DrawText(&cueText, C2D_WithColor,
             65, 210, 0.5f,
             0.6f, 0.6f,
             white);

		C2D_DrawText(&cueText, C2D_WithColor,
             225, 210, 0.5f,
             0.6f, 0.6f,
             white);

		//EQ text for deck 1 and deck 2
		drawEqLine(dynamicBuffer, 10, 160, EQ1HighNum, EQ1MidNum, EQ1LowNum, white);
		drawEqLine(dynamicBuffer, 170, 160, EQ2HighNum, EQ2MidNum, EQ2LowNum, white);


		// Circles require a state change (an expensive operation) within citro2d's internals, so draw them last.
		// Although it is possible to draw them in the middle of drawing non-circular objects
		// (sprites, images, triangles, rectangles, etc.) this is not recommended. They should either
		// be drawn before all non-circular objects, or afterwards.

		//crossfader: 100px track centered at x = 160, level with the cue buttons
		C2D_DrawLine(110, 220, faderLine, 210, 220, faderLine, 3, 0);

		//tick lines every 25px
		for (int x = 110; x <= 210; x += 25)
			C2D_DrawLine(x, 213, faderLine, x, 227, faderLine, 1, 0);

		//crossfader knob: 25px tall (1.25x the 20px cue button), with a center line
		float faderX = 110 + crossfader * 100;
		C2D_DrawRectangle(faderX - 6, 207.5f, 0, 12, 25, knob_color, knob_color, knob_color, knob_color);
		C2D_DrawLine(faderX, 210, black, faderX, 230, black, 2, 0);

		C3D_FrameEnd(0);
	}

	C2D_TextBufDelete(dynamicBuffer);
	C2D_TextBufDelete(textBuffer);

	// Deinit libs
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
