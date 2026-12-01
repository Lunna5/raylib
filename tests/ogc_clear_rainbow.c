#include <math.h>
#include "raylib.h"

int main(void)
{
    InitWindow(640, 480, "raylib [ogc] test - clear rainbow");
    SetTargetFPS(60);

    TraceLog(LOG_INFO, "TEST: Clear rainbow loop starting on GX (%dx%d)",
             GetScreenWidth(), GetScreenHeight());

    int frame = 0;

    while (!WindowShouldClose())
    {
        float t = (float)GetTime();
        Color bg = ColorFromHSV(fmodf(t * 60.0f, 360.0f), 0.75f, 0.85f);

        BeginDrawing();
            ClearBackground(bg);
        EndDrawing();

        if ((frame % 60) == 0)
        {
            TraceLog(LOG_INFO, "TEST: frame=%d time=%.2fs fps=%d", frame, t, GetFPS());
        }
        frame++;
    }

    CloseWindow();
    return 0;
}
