/**********************************************************************************************
 *
 *   rcore_ogc - Functions to manage video output, graphics device and inputs
 *
 *   PLATFORM: OGC (Nintendo Wii / Nintendo GameCube)
 *       - Nintendo Wii (HW_RVL)
 *       - Nintendo GameCube (HW_DOL)
 *
 *   LIMITATIONS:
 *       - Single fullscreen output using VIDEO_GetPreferredMode(NULL); desktop window management,
 *         clipboard, cursor styles, and OpenURL() are not available
 *       - Monitor query functions (width, height, refresh rate) currently return stub values
 *       - SwapScreenBuffer() is always VSync-locked via VIDEO_WaitVSync()
 *       - DVD/ISO filesystem mounting (dvd:/) is not yet implemented (reserved in InitStorage)
 *
 *   POSSIBLE IMPROVEMENTS:
 *       - Mount DVD/ISO9660 filesystem (dvd:/) alongside FAT in InitStorage() for retail/ISO builds
 *       - Return actual VI dimensions and refresh rate from GetMonitor*() using platform.videoMode
 *       - Optional virtual stick cursor for Mouse emulation on GameCube
 *
 *   ADDITIONAL NOTES:
 *       - TRACELOG() function is located in raylib [utils] module (routed to SYS_Report on OGC)
 *       - Uses double-buffered uncached XFB (MEM_K0_TO_K1) with GX_CopyDisp() for EFB-to-XFB copy
 *       - High-resolution timing uses the PowerPC Time Base via gettime() and TB_TIMER_CLOCK
 *       - Input supports up to 4 GameCube controllers (PAD) on both Wii and GameCube, plus up to 4
 *         Wii Remotes (WPAD) with automatic Nunchuk and Classic Controller detection, timed rumble
 *         (PAD_ControlMotor / WPAD_Rumble), and Wiimote 0 IR pointer mapped to raylib Mouse on Wii
 *       - Input behavior can be configured at runtime via SetGamepadMappings() directives:
 *           "ogc:wpad_only", "ogc:gcpad_only", "ogc:gcpad=0|1", "ogc:wpad=0|1",
 *           "ogc:prefer_wpad", "ogc:prefer_gcpad", "ogc:ir_mouse=0|1"
 *       - Storage initializes FAT (SD/USB) via libfat (fatInitDefault) and unmounts cleanly on exit
 *       - Console Reset/Power buttons are captured through libogc callbacks: Power calls
 *         SYS_POWEROFF on Wii; Reset triggers SYS_HOTRESET on GameCube and returns to loader
 *         (e.g. Homebrew Channel) on Wii
 *
 *   CONFIGURATION:
 *       #define HW_RVL
 *           Selects Nintendo Wii paths (WPAD/IR/extensions, SYS_SetPowerCallback, SYS_POWEROFF).
 *           When undefined, compiles for Nintendo GameCube (HW_DOL)
 *
 *   DEPENDENCIES:
 *       - devkitPPC (PowerPC EABI toolchain)
 *       - libogc (gccore: VIDEO, GX, PAD, SYS; ogc/lwp_watchdog)
 *       - libfat (SD/USB FAT filesystem via devoptab)
 *       - wiiuse + bte (Wii Remote, Nunchuk, Classic Controller, IR on HW_RVL)
 *
 *
 *   LICENSE: zlib/libpng
 *
 *   Copyright (c) 2013-2026 Ramon Santamaria (@raysan5) and contributors
 *
 *   This software is provided "as-is", without any express or implied warranty. In no event
 *   will the authors be held liable for any damages arising from the use of this software.
 *
 *   Permission is granted to anyone to use this software for any purpose, including commercial
 *   applications, and to alter it and redistribute it freely, subject to the following
 * restrictions:
 *
 *     1. The origin of this software must not be misrepresented; you must not claim that you
 *     wrote the original software. If you use this software in a product, an acknowledgment
 *     in the product documentation would be appreciated but is not required.
 *
 *     2. Altered source versions must be plainly marked as such, and must not be misrepresented
 *     as being the original software.
 *
 *     3. This notice may not be removed or altered from any source distribution.
 *
 **********************************************************************************************/

#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <stdbool.h>
#include <stdio.h>
#include <fat.h>

#if defined(HW_RVL)
#include <wiiuse/wpad.h>
#endif

#include "config.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

//----------------------------------------------------------------------------------
// Types and Structures Definition
//----------------------------------------------------------------------------------
typedef enum
{
    OGC_PAD_NONE = 0,
    OGC_PAD_GC,
    OGC_PAD_WII
} OgcPadSource;

typedef struct
{
    GXRModeObj videoModeData;    // Local mutable copy of preferred video mode
    GXRModeObj* videoMode;       // Pointer to active video mode object
    void* xfb[2];                // Framebuffers (double buffering)
    u32 xfbIndex;                // Framebuffer index
    bool initialized;            // Platform initialized flag

    // Input
    double rumbleEndTime[4];     // Rumble end times for each controller
    OgcPadSource padSource[4];   // Active input source per gamepad slot
    bool gcPadEnabled;           // Enable GameCube controller input
    bool wiiPadEnabled;          // Enable Wii Remote / Nunchuk / Classic input (Wii only)
    bool preferWiiPad;           // Prefer Wii pad over GC pad when both are on the same slot
    bool irMouseEnabled;         // Map Wiimote 0 IR pointer to Mouse (Wii only)
    bool inputConfigSet;         // True if input options were explicitly initialized

    // FS
    bool fatMounted;             // FAT filesystem mounted flag
    bool dvdMounted;             // DVD filesystem mounted flag
    char storageRoot[32];        // Storage root path (e.g., "sd:/", "dvd:/", "/")
} PlatformData;

typedef enum
{
    OGC_EXIT_NONE = 0,
    OGC_EXIT_RESET,
    OGC_EXIT_POWEROFF
} OgcExitAction;

static volatile OgcExitAction ogcExitAction = OGC_EXIT_NONE;

//----------------------------------------------------------------------------------
// Global Variables Definition
//----------------------------------------------------------------------------------
extern CoreData CORE;  // Global CORE state context

static PlatformData platform = {0};  // Platform specific data

//----------------------------------------------------------------------------------
// Module Internal Functions Declaration
//----------------------------------------------------------------------------------
int InitPlatform(void);         // Initialize platform (graphics, inputs and more)
bool InitGraphicsDevice(void);  // Initialize graphics device

//----------------------------------------------------------------------------------
// Module Functions Declaration
//----------------------------------------------------------------------------------
// NOTE: Functions declaration is provided by raylib.h

//----------------------------------------------------------------------------------
// Module Functions Definition: Window and Graphics Device
//----------------------------------------------------------------------------------

// Check if application should close
bool WindowShouldClose(void)
{
    if (CORE.Window.ready)
        return CORE.Window.shouldClose;
    else
        return true;
}

// Toggle fullscreen mode
void ToggleFullscreen(void)
{
    TRACELOG(LOG_WARNING, "ToggleFullscreen() not available on target platform");
}

// Toggle borderless windowed mode
void ToggleBorderlessWindowed(void)
{
    TRACELOG(LOG_WARNING, "ToggleBorderlessWindowed() not available on target platform");
}

// Set window state: maximized, if resizable
void MaximizeWindow(void)
{
    TRACELOG(LOG_WARNING, "MaximizeWindow() not available on target platform");
}

// Set window state: minimized
void MinimizeWindow(void)
{
    TRACELOG(LOG_WARNING, "MinimizeWindow() not available on target platform");
}

// Restore window from being minimized/maximized
void RestoreWindow(void)
{
    TRACELOG(LOG_WARNING, "RestoreWindow() not available on target platform");
}

// Set window configuration state using flags
void SetWindowState(unsigned int flags)
{
    TRACELOG(LOG_WARNING, "SetWindowState() not available on target platform");
}

// Clear window configuration state flags
void ClearWindowState(unsigned int flags)
{
    TRACELOG(LOG_WARNING, "ClearWindowState() not available on target platform");
}

// Set icon for window
void SetWindowIcon(Image image)
{
    TRACELOG(LOG_WARNING, "SetWindowIcon() not available on target platform");
}

// Set icon for window
void SetWindowIcons(Image* images, int count)
{
    TRACELOG(LOG_WARNING, "SetWindowIcons() not available on target platform");
}

// Set title for window
void SetWindowTitle(const char* title) { CORE.Window.title = title; }

// Set window position on screen (windowed mode)
void SetWindowPosition(int x, int y)
{
    TRACELOG(LOG_WARNING, "SetWindowPosition() not available on target platform");
}

// Set monitor for the current window
void SetWindowMonitor(int monitor)
{
    TRACELOG(LOG_WARNING, "SetWindowMonitor() not available on target platform");
}

// Set window minimum dimensions (FLAG_WINDOW_RESIZABLE)
void SetWindowMinSize(int width, int height)
{
    CORE.Window.screenMin.width = width;
    CORE.Window.screenMin.height = height;
}

// Set window maximum dimensions (FLAG_WINDOW_RESIZABLE)
void SetWindowMaxSize(int width, int height)
{
    CORE.Window.screenMax.width = width;
    CORE.Window.screenMax.height = height;
}

// Set window dimensions
void SetWindowSize(int width, int height)
{
    TRACELOG(LOG_WARNING, "SetWindowSize() not available on target platform");
}

// Set window opacity, value opacity is between 0.0 and 1.0
void SetWindowOpacity(float opacity)
{
    TRACELOG(LOG_WARNING, "SetWindowOpacity() not available on target platform");
}

// Set window focused
void SetWindowFocused(void)
{
    TRACELOG(LOG_WARNING, "SetWindowFocused() not available on target platform");
}

// Get native window handle
void* GetWindowHandle(void)
{
    TRACELOG(LOG_WARNING, "GetWindowHandle() not implemented on target platform");
    return NULL;
}

// Get number of monitors
int GetMonitorCount(void)
{
    TRACELOG(LOG_WARNING, "GetMonitorCount() not implemented on target platform");
    return 1;
}

// Get current monitor where window is placed
int GetCurrentMonitor(void)
{
    TRACELOG(LOG_WARNING, "GetCurrentMonitor() not implemented on target platform");
    return 0;
}

// Get selected monitor position
Vector2 GetMonitorPosition(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorPosition() not implemented on target platform");
    return (Vector2){0, 0};
}

// Get selected monitor width (currently used by monitor)
int GetMonitorWidth(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorWidth() not implemented on target platform");
    return 0;
}

// Get selected monitor height (currently used by monitor)
int GetMonitorHeight(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorHeight() not implemented on target platform");
    return 0;
}

// Get selected monitor physical width in millimetres
int GetMonitorPhysicalWidth(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorPhysicalWidth() not implemented on target platform");
    return 0;
}

// Get selected monitor physical height in millimetres
int GetMonitorPhysicalHeight(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorPhysicalHeight() not implemented on target platform");
    return 0;
}

// Get selected monitor refresh rate
int GetMonitorRefreshRate(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorRefreshRate() not implemented on target platform");
    return 0;
}

// Get the human-readable, UTF-8 encoded name of the selected monitor
const char* GetMonitorName(int monitor)
{
    TRACELOG(LOG_WARNING, "GetMonitorName() not implemented on target platform");
    return "";
}

// Get window position XY on monitor
Vector2 GetWindowPosition(void)
{
    TRACELOG(LOG_WARNING, "GetWindowPosition() not implemented on target platform");
    return (Vector2){0, 0};
}

// Get window scale DPI factor for current monitor
Vector2 GetWindowScaleDPI(void)
{
    TRACELOG(LOG_WARNING, "GetWindowScaleDPI() not implemented on target platform");
    return (Vector2){1.0f, 1.0f};
}

// Set clipboard text content
void SetClipboardText(const char* text)
{
    TRACELOG(LOG_WARNING, "SetClipboardText() not implemented on target platform");
}

// Get clipboard text content
// NOTE: returned string is allocated and freed by GLFW
const char* GetClipboardText(void)
{
    TRACELOG(LOG_WARNING, "GetClipboardText() not implemented on target platform");
    return NULL;
}

// Set clipboard image content
bool SetClipboardImage(Image image)
{
    bool result = false;

    TRACELOG(LOG_WARNING, "SetClipboardImage() not implemented on target platform");

    return result;
}

// Get clipboard image
Image GetClipboardImage(void)
{
    Image image = {0};

    TRACELOG(LOG_WARNING, "Clipboard image retrieving not implemented");

    return image;
}

// Show mouse cursor
void ShowCursor(void) { CORE.Input.Mouse.cursorHidden = false; }

// Hide mouse cursor
void HideCursor(void) { CORE.Input.Mouse.cursorHidden = true; }

// Enable cursor (unlock cursor)
void EnableCursor(void)
{
    // Set cursor position in the middle
    SetMousePosition(CORE.Window.screen.width / 2, CORE.Window.screen.height / 2);

    CORE.Input.Mouse.cursorHidden = false;
}

// Disable cursor (lock cursor)
void DisableCursor(void)
{
    // Set cursor position in the middle
    SetMousePosition(CORE.Window.screen.width / 2, CORE.Window.screen.height / 2);

    CORE.Input.Mouse.cursorHidden = true;
}

// Swap back buffer with front buffer (screen drawing)
void SwapScreenBuffer(void)
{
    f32 yscale = GX_GetYScaleFactor(platform.videoMode->efbHeight, platform.videoMode->xfbHeight);
    u32 xfbHeight = GX_SetDispCopyYScale(yscale);
    GX_SetDispCopySrc(0, 0, platform.videoMode->fbWidth, platform.videoMode->efbHeight);
    GX_SetDispCopyDst(platform.videoMode->fbWidth, (u16)xfbHeight);

    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetColorUpdate(GX_TRUE);
    GX_SetAlphaUpdate(GX_TRUE);
    GX_CopyDisp(platform.xfb[platform.xfbIndex], GX_TRUE);
    GX_DrawDone();

    VIDEO_SetNextFramebuffer(platform.xfb[platform.xfbIndex]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    platform.xfbIndex ^= 1;
}

//----------------------------------------------------------------------------------
// Module Functions Definition: Misc
//----------------------------------------------------------------------------------

// Get elapsed time measure in seconds since InitTimer()
double GetTime(void)
{
    u64 ticks = gettime() - CORE.Time.base;
    u64 tbClock = (u64)TB_TIMER_CLOCK * 1000ULL;
    return (double)(ticks / tbClock) + (double)(ticks % tbClock) / (double)tbClock;
}

// Open URL with default system browser (if available)
// WARNING: This function is only safe to use if you control the URL given,
// a user could craft a malicious string to perform and undesired action
// NOTE: Some safety checks have been added to mitigate security issues
void OpenURL(const char* url)
{
    TRACELOG(LOG_WARNING, "OpenURL() cannot be implemented on Nintendo PPC platform");
}

//----------------------------------------------------------------------------------
// Module Functions Definition: Inputs
//----------------------------------------------------------------------------------

static void InitInputDefaults(void)
{
    if (platform.inputConfigSet) return;

    platform.gcPadEnabled = true;
#if defined(HW_RVL)
    platform.wiiPadEnabled = true;
    platform.preferWiiPad = false;
    platform.irMouseEnabled = true;
#else
    platform.wiiPadEnabled = false;
    platform.preferWiiPad = false;
    platform.irMouseEnabled = false;
#endif
    platform.inputConfigSet = true;
}

static void StopSlotRumble(int slot)
{
    if ((slot < 0) || (slot >= 4)) return;

    if (platform.padSource[slot] == OGC_PAD_GC)
    {
        PAD_ControlMotor(slot, PAD_MOTOR_STOP);
    }
#if defined(HW_RVL)
    else if (platform.padSource[slot] == OGC_PAD_WII)
    {
        WPAD_Rumble(slot, 0);
    }
#endif
    platform.rumbleEndTime[slot] = 0.0;
}

// Set internal gamepad mappings / OGC input configuration directives:
//   "ogc:wpad_only"    -> Disable GameCube pads, enable Wii pads (Wii only)
//   "ogc:gcpad_only"   -> Enable GameCube pads, disable Wii pads
//   "ogc:gcpad=0|1"    -> Disable/enable GameCube pads
//   "ogc:wpad=0|1"     -> Disable/enable Wii pads (Wii only)
//   "ogc:prefer_wpad"  -> Prefer Wii pad when both GC and Wii pad exist on the same slot
//   "ogc:prefer_gcpad" -> Prefer GameCube pad when both exist on the same slot (default)
//   "ogc:ir_mouse=0|1" -> Disable/enable Wiimote 0 IR pointer mapped to Mouse (Wii only)
int SetGamepadMappings(const char* mappings)
{
    if (mappings == NULL) return 0;

    InitInputDefaults();
    int matched = 0;

    if (strstr(mappings, "ogc:wpad_only") != NULL)
    {
#if defined(HW_RVL)
        platform.gcPadEnabled = false;
        platform.wiiPadEnabled = true;
        platform.preferWiiPad = true;
        matched = 1;
#else
        TRACELOG(LOG_WARNING, "INPUT: ogc:wpad_only ignored on GameCube");
#endif
    }
    if (strstr(mappings, "ogc:gcpad_only") != NULL)
    {
        platform.gcPadEnabled = true;
        platform.wiiPadEnabled = false;
        platform.preferWiiPad = false;
        matched = 1;
    }
    if (strstr(mappings, "ogc:gcpad=0") != NULL)
    {
        platform.gcPadEnabled = false;
        matched = 1;
    }
    if (strstr(mappings, "ogc:gcpad=1") != NULL)
    {
        platform.gcPadEnabled = true;
        matched = 1;
    }
    if (strstr(mappings, "ogc:wpad=0") != NULL)
    {
        platform.wiiPadEnabled = false;
        matched = 1;
    }
    if (strstr(mappings, "ogc:wpad=1") != NULL)
    {
#if defined(HW_RVL)
        platform.wiiPadEnabled = true;
        matched = 1;
#else
        TRACELOG(LOG_WARNING, "INPUT: ogc:wpad=1 ignored on GameCube");
#endif
    }
    if (strstr(mappings, "ogc:prefer_wpad") != NULL)
    {
#if defined(HW_RVL)
        platform.preferWiiPad = true;
        matched = 1;
#endif
    }
    if (strstr(mappings, "ogc:prefer_gcpad") != NULL)
    {
        platform.preferWiiPad = false;
        matched = 1;
    }
    if (strstr(mappings, "ogc:ir_mouse=0") != NULL)
    {
        platform.irMouseEnabled = false;
        matched = 1;
    }
    if (strstr(mappings, "ogc:ir_mouse=1") != NULL)
    {
#if defined(HW_RVL)
        platform.irMouseEnabled = true;
        matched = 1;
#endif
    }

    if (matched)
    {
        if (!platform.gcPadEnabled)
        {
            for (int i = 0; i < 4; i++)
            {
                if (platform.padSource[i] == OGC_PAD_GC) StopSlotRumble(i);
            }
        }
#if defined(HW_RVL)
        if (!platform.wiiPadEnabled)
        {
            for (int i = 0; i < 4; i++)
            {
                if (platform.padSource[i] == OGC_PAD_WII) StopSlotRumble(i);
            }
        }
#endif
        TRACELOG(LOG_INFO, "INPUT: OGC config updated (gcpad=%d wpad=%d preferWii=%d irMouse=%d)",
                 platform.gcPadEnabled, platform.wiiPadEnabled, platform.preferWiiPad,
                 platform.irMouseEnabled);
    }

    return matched;
}

// Set gamepad vibration
void SetGamepadVibration(int gamepad, float leftMotor, float rightMotor, float duration)
{
    if ((gamepad < 0) || (gamepad >= 4) || !CORE.Input.Gamepad.ready[gamepad]) return;

    bool enable = ((leftMotor > 0.0f) || (rightMotor > 0.0f)) && (duration > 0.0f);

    if (platform.padSource[gamepad] == OGC_PAD_GC)
    {
        PAD_ControlMotor(gamepad, enable ? PAD_MOTOR_RUMBLE : PAD_MOTOR_STOP);
        platform.rumbleEndTime[gamepad] = enable ? (GetTime() + (double)duration) : 0.0;
    }
#if defined(HW_RVL)
    else if (platform.padSource[gamepad] == OGC_PAD_WII)
    {
        WPAD_Rumble(gamepad, enable ? 1 : 0);
        platform.rumbleEndTime[gamepad] = enable ? (GetTime() + (double)duration) : 0.0;
    }
#endif
}

// Set mouse position XY
void SetMousePosition(int x, int y)
{
    CORE.Input.Mouse.currentPosition = (Vector2){(float)x, (float)y};
}

// Set mouse cursor
void SetMouseCursor(int cursor)
{
    TRACELOG(LOG_WARNING, "SetMouseCursor() not implemented on target platform");
}

// Get physical key name.
const char* GetKeyName(int key)
{
    TRACELOG(LOG_WARNING, "GetKeyName() not implemented on target platform");
    return "";
}

static float NormalizePadStick(s8 value)
{
    return (value < 0) ? ((float)value / 128.0f) : ((float)value / 127.0f);
}

#if defined(HW_RVL)
static float NormalizeWpadAxis(u8 pos, u8 center, u8 minVal, u8 maxVal)
{
    float v = 0.0f;
    if (pos > center)
    {
        float range = (float)(maxVal - center);
        v = (range > 0.0f) ? ((float)(pos - center) / range) : 0.0f;
    }
    else if (pos < center)
    {
        float range = (float)(center - minVal);
        v = (range > 0.0f) ? -((float)(center - pos) / range) : 0.0f;
    }
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return v;
}
#endif

static void UpdatePadButton(int gamepad, int button, bool pressed)
{
    CORE.Input.Gamepad.currentButtonState[gamepad][button] = pressed ? 1 : 0;

    if (pressed && (CORE.Input.Gamepad.previousButtonState[gamepad][button] == 0))
    {
        CORE.Input.Gamepad.lastButtonPressed = button;
    }
}

static void ResetGamepadAxes(int slot)
{
    for (int a = 0; a < 4; a++) CORE.Input.Gamepad.axisState[slot][a] = 0.0f;
    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_TRIGGER] = -1.0f;
    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_TRIGGER] = -1.0f;
}

static void PollGameCubePad(int slot)
{
    snprintf(CORE.Input.Gamepad.name[slot], sizeof(CORE.Input.Gamepad.name[slot]),
             "GameCube Controller %d", slot + 1);
    CORE.Input.Gamepad.axisCount[slot] = 6;

    u16 held = PAD_ButtonsHeld(slot);

    UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_UP, (held & PAD_BUTTON_UP) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, (held & PAD_BUTTON_RIGHT) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_DOWN, (held & PAD_BUTTON_DOWN) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_LEFT, (held & PAD_BUTTON_LEFT) != 0);

    UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, (held & PAD_BUTTON_A) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, (held & PAD_BUTTON_B) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_LEFT, (held & PAD_BUTTON_X) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_UP, (held & PAD_BUTTON_Y) != 0);

    UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_TRIGGER_2, (held & PAD_TRIGGER_L) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_TRIGGER_2, (held & PAD_TRIGGER_R) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_TRIGGER_1, (held & PAD_TRIGGER_Z) != 0);
    UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_RIGHT, (held & PAD_BUTTON_START) != 0);

    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_X] = NormalizePadStick(PAD_StickX(slot));
    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_Y] = -NormalizePadStick(PAD_StickY(slot));
    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_X] =
        NormalizePadStick(PAD_SubStickX(slot));
    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_Y] =
        -NormalizePadStick(PAD_SubStickY(slot));

    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_TRIGGER] =
        ((float)PAD_TriggerL(slot) / 127.5f) - 1.0f;
    CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_TRIGGER] =
        ((float)PAD_TriggerR(slot) / 127.5f) - 1.0f;
}

#if defined(HW_RVL)
static void PollWiiPad(int slot)
{
    WPADData* wd = WPAD_Data(slot);
    if (wd == NULL)
    {
        ResetGamepadAxes(slot);
        return;
    }

    u32 held = wd->btns_h;
    ResetGamepadAxes(slot);
    CORE.Input.Gamepad.axisCount[slot] = 6;

    if (wd->exp.type == WPAD_EXP_CLASSIC)
    {
        snprintf(CORE.Input.Gamepad.name[slot], sizeof(CORE.Input.Gamepad.name[slot]),
                 "Wii Classic Controller %d", slot + 1);

        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_UP, (held & WPAD_CLASSIC_BUTTON_UP) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
                        (held & WPAD_CLASSIC_BUTTON_RIGHT) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
                        (held & WPAD_CLASSIC_BUTTON_DOWN) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_LEFT,
                        (held & WPAD_CLASSIC_BUTTON_LEFT) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, (held & WPAD_CLASSIC_BUTTON_B) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, (held & WPAD_CLASSIC_BUTTON_A) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_LEFT, (held & WPAD_CLASSIC_BUTTON_Y) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_UP, (held & WPAD_CLASSIC_BUTTON_X) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_TRIGGER_1,
                        (held & WPAD_CLASSIC_BUTTON_FULL_L) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_TRIGGER_2, (held & WPAD_CLASSIC_BUTTON_ZL) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
                        (held & WPAD_CLASSIC_BUTTON_FULL_R) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_TRIGGER_2, (held & WPAD_CLASSIC_BUTTON_ZR) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_LEFT, (held & WPAD_CLASSIC_BUTTON_MINUS) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE, (held & WPAD_CLASSIC_BUTTON_HOME) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_RIGHT, (held & WPAD_CLASSIC_BUTTON_PLUS) != 0);

        joystick_t ljs = wd->exp.classic.ljs;
        joystick_t rjs = wd->exp.classic.rjs;
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_X] =
            NormalizeWpadAxis(ljs.pos.x, ljs.center.x, ljs.min.x, ljs.max.x);
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_Y] =
            -NormalizeWpadAxis(ljs.pos.y, ljs.center.y, ljs.min.y, ljs.max.y);
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_X] =
            NormalizeWpadAxis(rjs.pos.x, rjs.center.x, rjs.min.x, rjs.max.x);
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_Y] =
            -NormalizeWpadAxis(rjs.pos.y, rjs.center.y, rjs.min.y, rjs.max.y);

        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_TRIGGER] =
            (wd->exp.classic.l_shoulder * 2.0f) - 1.0f;
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_RIGHT_TRIGGER] =
            (wd->exp.classic.r_shoulder * 2.0f) - 1.0f;
    }
    else if (wd->exp.type == WPAD_EXP_NUNCHUK)
    {
        snprintf(CORE.Input.Gamepad.name[slot], sizeof(CORE.Input.Gamepad.name[slot]),
                 "Wii Remote + Nunchuk %d", slot + 1);

        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_UP, (held & WPAD_BUTTON_UP) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, (held & WPAD_BUTTON_RIGHT) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_DOWN, (held & WPAD_BUTTON_DOWN) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_LEFT, (held & WPAD_BUTTON_LEFT) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, (held & WPAD_BUTTON_A) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, (held & WPAD_BUTTON_B) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_LEFT, (held & WPAD_BUTTON_1) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_UP, (held & WPAD_BUTTON_2) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_TRIGGER_1, (held & WPAD_NUNCHUK_BUTTON_C) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_TRIGGER_2, (held & WPAD_NUNCHUK_BUTTON_Z) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_LEFT, (held & WPAD_BUTTON_MINUS) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE, (held & WPAD_BUTTON_HOME) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_RIGHT, (held & WPAD_BUTTON_PLUS) != 0);

        joystick_t js = wd->exp.nunchuk.js;
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_X] =
            NormalizeWpadAxis(js.pos.x, js.center.x, js.min.x, js.max.x);
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_Y] =
            -NormalizeWpadAxis(js.pos.y, js.center.y, js.min.y, js.max.y);
        CORE.Input.Gamepad.axisState[slot][GAMEPAD_AXIS_LEFT_TRIGGER] =
            (held & WPAD_NUNCHUK_BUTTON_Z) ? 1.0f : -1.0f;
    }
    else
    {
        snprintf(CORE.Input.Gamepad.name[slot], sizeof(CORE.Input.Gamepad.name[slot]),
                 "Wii Remote %d", slot + 1);

        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_UP, (held & WPAD_BUTTON_UP) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, (held & WPAD_BUTTON_RIGHT) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_DOWN, (held & WPAD_BUTTON_DOWN) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_LEFT_FACE_LEFT, (held & WPAD_BUTTON_LEFT) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, (held & WPAD_BUTTON_A) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, (held & WPAD_BUTTON_B) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_LEFT, (held & WPAD_BUTTON_1) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_RIGHT_FACE_UP, (held & WPAD_BUTTON_2) != 0);

        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_LEFT, (held & WPAD_BUTTON_MINUS) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE, (held & WPAD_BUTTON_HOME) != 0);
        UpdatePadButton(slot, GAMEPAD_BUTTON_MIDDLE_RIGHT, (held & WPAD_BUTTON_PLUS) != 0);
    }
}
#endif

// Register all input events
void PollInputEvents(void)
{
    if (ogcExitAction != OGC_EXIT_NONE)
    {
        CORE.Window.shouldClose = true;
    }

    CORE.Input.Gamepad.lastButtonPressed = GAMEPAD_BUTTON_UNKNOWN;

    u32 gcConnected = platform.gcPadEnabled ? PAD_ScanPads() : 0;
#if defined(HW_RVL)
    if (platform.wiiPadEnabled || platform.irMouseEnabled)
    {
        WPAD_ScanPads();
    }
#endif

    double now = GetTime();
    int maxPads = (MAX_GAMEPADS < 4) ? MAX_GAMEPADS : 4;

    for (int i = 0; i < maxPads; i++)
    {
        for (int b = 0; b < MAX_GAMEPAD_BUTTONS; b++)
        {
            CORE.Input.Gamepad.previousButtonState[i][b] =
                CORE.Input.Gamepad.currentButtonState[i][b];
            CORE.Input.Gamepad.currentButtonState[i][b] = 0;
        }

        // Stop timed rumble if expired
        if ((platform.rumbleEndTime[i] > 0.0) && (now >= platform.rumbleEndTime[i]))
        {
            StopSlotRumble(i);
        }

        bool gcReady = platform.gcPadEnabled && ((gcConnected & (1u << i)) != 0);
        bool wiiReady = false;
#if defined(HW_RVL)
        if (platform.wiiPadEnabled)
        {
            u32 expType = WPAD_EXP_NONE;
            wiiReady = (WPAD_Probe(i, &expType) == WPAD_ERR_NONE);
        }
#endif

        OgcPadSource newSource = OGC_PAD_NONE;
        if (platform.preferWiiPad)
        {
            if (wiiReady) newSource = OGC_PAD_WII;
            else if (gcReady) newSource = OGC_PAD_GC;
        }
        else
        {
            if (gcReady) newSource = OGC_PAD_GC;
            else if (wiiReady) newSource = OGC_PAD_WII;
        }

        if (newSource != platform.padSource[i])
        {
            StopSlotRumble(i);
            platform.padSource[i] = newSource;
        }

        CORE.Input.Gamepad.ready[i] = (newSource != OGC_PAD_NONE);

        if (newSource == OGC_PAD_GC)
        {
            PollGameCubePad(i);
        }
#if defined(HW_RVL)
        else if (newSource == OGC_PAD_WII)
        {
            PollWiiPad(i);
        }
#endif
        else
        {
            CORE.Input.Gamepad.name[i][0] = '\0';
            ResetGamepadAxes(i);
        }
    }

#if defined(HW_RVL)
    CORE.Input.Mouse.previousPosition = CORE.Input.Mouse.currentPosition;
    for (int i = 0; i < MAX_MOUSE_BUTTONS; i++)
    {
        CORE.Input.Mouse.previousButtonState[i] = CORE.Input.Mouse.currentButtonState[i];
    }

    if (platform.irMouseEnabled)
    {
        ir_t ir;
        WPAD_IR(WPAD_CHAN_0, &ir);

        if (ir.valid)
        {
            CORE.Input.Mouse.currentPosition.x = ir.x;
            CORE.Input.Mouse.currentPosition.y = ir.y;
            CORE.Input.Mouse.cursorOnScreen = true;
        }
        else
        {
            CORE.Input.Mouse.cursorOnScreen = false;
        }

        u32 held = WPAD_ButtonsHeld(WPAD_CHAN_0);
        CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_LEFT]   = (held & WPAD_BUTTON_A) ? 1 : 0;
        CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_RIGHT]  = (held & WPAD_BUTTON_B) ? 1 : 0;
        CORE.Input.Mouse.currentButtonState[MOUSE_BUTTON_MIDDLE] = (held & WPAD_BUTTON_1) ? 1 : 0;
    }
    else
    {
        CORE.Input.Mouse.cursorOnScreen = false;
        for (int i = 0; i < MAX_MOUSE_BUTTONS; i++)
        {
            CORE.Input.Mouse.currentButtonState[i] = 0;
        }
    }
#endif

    if (ogcExitAction != OGC_EXIT_NONE)
    {
        CORE.Window.shouldClose = true;
    }
}

static void OnResetPressed(u32 irq, void* ctx)
{
    (void)irq;
    (void)ctx;
    ogcExitAction = OGC_EXIT_RESET;
}

#if defined(HW_RVL)
static void OnPowerPressed(void) { ogcExitAction = OGC_EXIT_POWEROFF; }
#endif
//----------------------------------------------------------------------------------
// Module Internal Functions Definition
//----------------------------------------------------------------------------------

static void InitStorage(void)
{
    platform.fatMounted = false;
    platform.dvdMounted = false;
    strcpy(platform.storageRoot, "/");

    if (fatInitDefault())
    {
        platform.fatMounted = true;
        TRACELOG(LOG_INFO, "STORAGE: FAT filesystem mounted successfully");
    }
    else
    {
        TRACELOG(LOG_WARNING, "STORAGE: FAT filesystem not mounted, SD/USB access unavailable");
    }

    // TODO: Implement DVD filesystem

    const char *cwd = GetWorkingDirectory();
    if (cwd != NULL && cwd[0] != '\0')
    {
        strncpy(platform.storageRoot, cwd, sizeof(platform.storageRoot) - 1);
        platform.storageRoot[sizeof(platform.storageRoot) - 1] = '\0';
    }

    TRACELOG(LOG_INFO, "STORAGE: Active working directory: %s", platform.storageRoot);
}

static void CloseStorage(void)
{
    if (platform.fatMounted)
    {
        fatUnmount("sd:");
        fatUnmount("usb:");
        platform.fatMounted = false;
    }

    // TODO: Implement DVD filesystem unmounting (if I ever implement it)
}

// Initialize platform: graphics, inputs and more
int InitPlatform(void)
{
    FLAG_SET(CORE.Window.flags, FLAG_FULLSCREEN_MODE);

    VIDEO_Init();
    platform.videoModeData = *VIDEO_GetPreferredMode(NULL);
    platform.videoMode = &platform.videoModeData;

#if defined(HW_RVL)
    if (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
    {
        platform.videoMode->viWidth = 678;
    }
    else
    {
        platform.videoMode->viWidth = 672;
    }

    int xOrigin = (VI_MAX_WIDTH_NTSC - platform.videoMode->viWidth) / 2;
    s8 hOffset = 0;
    if (CONF_GetDisplayOffsetH(&hOffset) >= 0) xOrigin += hOffset;
    if (xOrigin < 0) xOrigin = 0;
    if (xOrigin > (VI_MAX_WIDTH_NTSC - platform.videoMode->viWidth))
        xOrigin = VI_MAX_WIDTH_NTSC - platform.videoMode->viWidth;
    platform.videoMode->viXOrigin = (u16)xOrigin;
#endif

    // Leave a safe vertical overscan margin on scaled PAL 576i modes (480 -> 544 instead of 574)
    if ((platform.videoMode->xfbHeight >= 570) && (platform.videoMode->efbHeight == 480))
    {
        platform.videoMode->xfbHeight = 544;
        platform.videoMode->viHeight = 544;
        platform.videoMode->viYOrigin = (VI_MAX_HEIGHT_PAL - 544) / 2;
    }

    rlgxSetVideoMode(platform.videoMode);

    platform.xfb[0] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(platform.videoMode));
    platform.xfb[1] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(platform.videoMode));
    VIDEO_ClearFrameBuffer(platform.videoMode, platform.xfb[0], COLOR_BLACK);
    VIDEO_ClearFrameBuffer(platform.videoMode, platform.xfb[1], COLOR_BLACK);
    VIDEO_Configure(platform.videoMode);
    VIDEO_SetNextFramebuffer(platform.xfb[0]);
    VIDEO_SetBlack(FALSE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (platform.videoMode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();

    platform.xfbIndex = 1;
    platform.initialized = true;

    CORE.Window.render.width = platform.videoMode->fbWidth;
    CORE.Window.render.height = platform.videoMode->efbHeight;
    CORE.Window.currentFbo.width = platform.videoMode->fbWidth;
    CORE.Window.currentFbo.height = platform.videoMode->efbHeight;
    CORE.Window.display.width = platform.videoMode->fbWidth;
    CORE.Window.display.height = platform.videoMode->xfbHeight;
    CORE.Window.screen.width = platform.videoMode->fbWidth;
    CORE.Window.screen.height = platform.videoMode->efbHeight;

    CORE.Window.ready = true;
    CORE.Window.screenScale = MatrixIdentity();

    TRACELOG(LOG_INFO, "DISPLAY: Device initialized successfully %s",
             FLAG_IS_SET(CORE.Window.flags, FLAG_WINDOW_HIGHDPI) ? "(HighDPI)" : "");
    TRACELOG(LOG_INFO, "    > Display size: %i x %i", CORE.Window.display.width,
             CORE.Window.display.height);
    TRACELOG(LOG_INFO, "    > Screen size:  %i x %i", CORE.Window.screen.width,
             CORE.Window.screen.height);
    TRACELOG(LOG_INFO, "    > Render size:  %i x %i", CORE.Window.render.width,
             CORE.Window.render.height);
    TRACELOG(LOG_INFO, "    > Viewport offsets: %i, %i", CORE.Window.renderOffset.x,
             CORE.Window.renderOffset.y);

    //----------------------------------------------------------------------------
    CORE.Time.base = gettime();
    InitTimer();
    //----------------------------------------------------------------------------

    InitStorage();

    //----------------------------------------------------------------------------
    CORE.Storage.basePath = GetWorkingDirectory();
    //----------------------------------------------------------------------------

    SYS_SetResetCallback(OnResetPressed);
#if defined(HW_RVL)
    SYS_SetPowerCallback(OnPowerPressed);
#endif

#if defined(PLATFORM_WII)
    TRACELOG(LOG_INFO, "PLATFORM: NINTENDO_WII: Initialized successfully");
#else
    TRACELOG(LOG_INFO, "PLATFORM: NINTENDO_GAMECUBE: Initialized successfully");
#endif

    InitInputDefaults();
    PAD_Init();

    for (int i = 0; i < MAX_GAMEPADS; i++)
    {
        CORE.Input.Gamepad.ready[i] = false;
        CORE.Input.Gamepad.axisCount[i] = 6;
        CORE.Input.Gamepad.axisState[i][GAMEPAD_AXIS_LEFT_TRIGGER] = -1.0f;
        CORE.Input.Gamepad.axisState[i][GAMEPAD_AXIS_RIGHT_TRIGGER] = -1.0f;
        if (i < 4) platform.padSource[i] = OGC_PAD_NONE;
    }

#if defined(HW_RVL)
    WPAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
    for (int i = 0; i < 4; i++)
    {
        WPAD_SetVRes(i, CORE.Window.screen.width, CORE.Window.screen.height);
    }
#endif

    return 0;
}

// Close platform
void ClosePlatform(void)
{
    CloseStorage();

    for (int i = 0; i < 4; i++)
    {
        PAD_ControlMotor(i, PAD_MOTOR_STOP);
#if defined(HW_RVL)
        WPAD_Rumble(i, 0);
#endif
    }

    if (ogcExitAction == OGC_EXIT_POWEROFF)
    {
#if defined(HW_RVL)
        SYS_ResetSystem(SYS_POWEROFF, 0, 0);
#endif
    }
    else if (ogcExitAction == OGC_EXIT_RESET)
    {
#if defined(HW_RVL)
        // Skipped for now to return to HomebrewChannel (srry convinience)
        // SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
#else
        SYS_ResetSystem(SYS_HOTRESET, 0, 0);
#endif
    }
}

// EOF
