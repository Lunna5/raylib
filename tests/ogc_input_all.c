#include <math.h>
#include "raylib.h"

static void DrawStick(int cx, int cy, int radius, float x, float y, Color accent)
{
    DrawCircleLines(cx, cy, (float)radius, GRAY);
    DrawLine(cx - radius, cy, cx + radius, cy, Fade(GRAY, 0.4f));
    DrawLine(cx, cy - radius, cx, cy + radius, Fade(GRAY, 0.4f));
    DrawCircle(cx + (int)(x * (radius - 4)), cy + (int)(y * (radius - 4)), 5.0f, accent);
}

static void DrawTriggerBar(int x, int y, int w, int h, float axisVal, Color accent)
{
    float norm = (axisVal + 1.0f) * 0.5f;
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    DrawRectangleLines(x, y, w, h, GRAY);
    DrawRectangle(x + 1, y + 1, (int)((w - 2) * norm), h - 2, accent);
}

static void DrawBtnBadge(int x, int y, const char *label, bool active)
{
    int w = 30;
    int h = 18;
    DrawRectangle(x, y, w, h, active ? LIME : DARKGRAY);
    DrawRectangleLines(x, y, w, h, active ? WHITE : GRAY);
    DrawText(label, x + 4, y + 4, 10, active ? BLACK : LIGHTGRAY);
}

int main(void)
{
    const int screenWidth = 640;
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "raylib [ogc] test - all controllers & input config");
    SetTargetFPS(60);

    const char *modeNames[4] = {
        "Both (Prefer GC)",
        "Both (Prefer Wii)",
        "Wii Only (No GC)",
        "GC Only (No Wii)"
    };
    const char *modeCmds[4] = {
        "ogc:gcpad=1 ogc:wpad=1 ogc:prefer_gcpad",
        "ogc:gcpad=1 ogc:wpad=1 ogc:prefer_wpad",
        "ogc:wpad_only",
        "ogc:gcpad_only"
    };
    int currentMode = 0;
    SetGamepadMappings(modeCmds[currentMode]);

    Rectangle modeRects[4] = {
        { 12,  36, 148, 24 },
        { 168, 36, 148, 24 },
        { 324, 36, 148, 24 },
        { 480, 36, 148, 24 }
    };

    while (!WindowShouldClose())
    {
        // Clickable mode selector via Wii IR Mouse
        Vector2 mouse = GetMousePosition();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            for (int m = 0; m < 4; m++)
            {
                if (CheckCollisionPointRec(mouse, modeRects[m]))
                {
                    currentMode = m;
                    SetGamepadMappings(modeCmds[currentMode]);
                }
            }
        }

        // Allow cycling modes with MIDDLE_LEFT (- on Wii) or triggering rumble with START/+
        for (int i = 0; i < 4; i++)
        {
            if (!IsGamepadAvailable(i)) continue;

            if (IsGamepadButtonPressed(i, GAMEPAD_BUTTON_MIDDLE_LEFT))
            {
                currentMode = (currentMode + 1) % 4;
                SetGamepadMappings(modeCmds[currentMode]);
            }
            if (IsGamepadButtonPressed(i, GAMEPAD_BUTTON_MIDDLE_RIGHT))
            {
                SetGamepadVibration(i, 1.0f, 1.0f, 0.35f);
            }
        }

        BeginDrawing();
            ClearBackground((Color){ 20, 24, 32, 255 });

            DrawText(TextFormat("OGC Input Test  |  Mode: %s  |  FPS: %d",
                                modeNames[currentMode], GetFPS()),
                     12, 10, 16, RAYWHITE);

            // Mode selector bar
            for (int m = 0; m < 4; m++)
            {
                bool sel = (m == currentMode);
                DrawRectangleRec(modeRects[m], sel ? DARKBLUE : (Color){ 36, 42, 54, 255 });
                DrawRectangleLinesEx(modeRects[m], 1, sel ? SKYBLUE : GRAY);
                DrawText(modeNames[m], (int)modeRects[m].x + 8, (int)modeRects[m].y + 7, 10,
                         sel ? WHITE : LIGHTGRAY);
            }

            // 2x2 grid for all 4 gamepad slots
            for (int i = 0; i < 4; i++)
            {
                int col = i % 2;
                int row = i / 2;
                int px = 12 + col * 312;
                int py = 72 + row * 190;
                int pw = 304;
                int ph = 180;

                bool ready = IsGamepadAvailable(i);
                DrawRectangle(px, py, pw, ph, (Color){ 30, 35, 46, 255 });
                DrawRectangleLines(px, py, pw, ph, ready ? SKYBLUE : DARKGRAY);

                DrawText(TextFormat("Slot %d: %s", i + 1, ready ? GetGamepadName(i) : "Disconnected"),
                         px + 8, py + 8, 12, ready ? YELLOW : GRAY);

                if (!ready) continue;

                float lx = GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_X);
                float ly = GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_Y);
                float rx = GetGamepadAxisMovement(i, GAMEPAD_AXIS_RIGHT_X);
                float ry = GetGamepadAxisMovement(i, GAMEPAD_AXIS_RIGHT_Y);
                float lt = GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_TRIGGER);
                float rt = GetGamepadAxisMovement(i, GAMEPAD_AXIS_RIGHT_TRIGGER);

                // Sticks & Triggers
                DrawStick(px + 42, py + 66, 26, lx, ly, SKYBLUE);
                DrawStick(px + 108, py + 66, 26, rx, ry, ORANGE);
                DrawText("L-Trig", px + 14, py + 100, 10, LIGHTGRAY);
                DrawTriggerBar(px + 54, py + 100, 82, 10, lt, SKYBLUE);
                DrawText("R-Trig", px + 14, py + 116, 10, LIGHTGRAY);
                DrawTriggerBar(px + 54, py + 116, 82, 10, rt, ORANGE);

                // Buttons matrix
                int bx = px + 152;
                int by = py + 32;
                DrawBtnBadge(bx + 0,   by + 0,  "UP",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_LEFT_FACE_UP));
                DrawBtnBadge(bx + 34,  by + 0,  "DN",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_LEFT_FACE_DOWN));
                DrawBtnBadge(bx + 68,  by + 0,  "LT",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_LEFT_FACE_LEFT));
                DrawBtnBadge(bx + 102, by + 0,  "RT",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));

                DrawBtnBadge(bx + 0,   by + 24, "DN*", IsGamepadButtonDown(i, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
                DrawBtnBadge(bx + 34,  by + 24, "RT*", IsGamepadButtonDown(i, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
                DrawBtnBadge(bx + 68,  by + 24, "LT*", IsGamepadButtonDown(i, GAMEPAD_BUTTON_RIGHT_FACE_LEFT));
                DrawBtnBadge(bx + 102, by + 24, "UP*", IsGamepadButtonDown(i, GAMEPAD_BUTTON_RIGHT_FACE_UP));

                DrawBtnBadge(bx + 0,   by + 48, "L1",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_LEFT_TRIGGER_1));
                DrawBtnBadge(bx + 34,  by + 48, "L2",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_LEFT_TRIGGER_2));
                DrawBtnBadge(bx + 68,  by + 48, "R1",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_RIGHT_TRIGGER_1));
                DrawBtnBadge(bx + 102, by + 48, "R2",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_RIGHT_TRIGGER_2));

                DrawBtnBadge(bx + 0,   by + 72, "-",   IsGamepadButtonDown(i, GAMEPAD_BUTTON_MIDDLE_LEFT));
                DrawBtnBadge(bx + 34,  by + 72, "HM",  IsGamepadButtonDown(i, GAMEPAD_BUTTON_MIDDLE));
                DrawBtnBadge(bx + 68,  by + 72, "+",   IsGamepadButtonDown(i, GAMEPAD_BUTTON_MIDDLE_RIGHT));

                DrawText("START/+: Rumble  |  -: Cycle Mode", px + 8, py + 158, 10, LIGHTGRAY);
            }

            DrawText("Wii IR: click top buttons to test SetGamepadMappings() live",
                     12, screenHeight - 20, 12, LIGHTGRAY);

            if (IsCursorOnScreen())
            {
                DrawCircleLines((int)mouse.x, (int)mouse.y, 10.0f, YELLOW);
                DrawCircle((int)mouse.x, (int)mouse.y, 3.0f, RED);
            }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
