#include <math.h>
#include "raylib.h"

int main(void)
{
    const int screenWidth = 640;
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "raylib [ogc] test - 3d camera & shapes");

    Camera3D camera = { 0 };
    camera.position = (Vector3){ 10.0f, 8.0f, 10.0f };
    camera.target = (Vector3){ 0.0f, 0.5f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    Vector3 centerPos = { 0.0f, 1.0f, 0.0f };

    DisableCursor();
    SetTargetFPS(60);

    TraceLog(LOG_INFO, "TEST: 3D camera scene starting (%dx%d)", GetScreenWidth(), GetScreenHeight());

    int frame = 0;

    while (!WindowShouldClose())
    {
        float t = (float)GetTime();

        // Orbit camera automatically around the origin (also supports free input once wired)
        UpdateCamera(&camera, CAMERA_ORBITAL);
        if (IsKeyPressed(KEY_Z)) camera.target = (Vector3){ 0.0f, 0.5f, 0.0f };

        Vector3 satellitePos = {
            cosf(t * 1.8f) * 3.5f,
            1.2f + sinf(t * 3.0f) * 0.6f,
            sinf(t * 1.8f) * 3.5f
        };

        BeginDrawing();
            ClearBackground(RAYWHITE);

            BeginMode3D(camera);
                DrawGrid(12, 1.0f);

                // Central cube + wireframe
                DrawCube(centerPos, 2.0f, 2.0f, 2.0f, RED);
                DrawCubeWires(centerPos, 2.0f, 2.0f, 2.0f, MAROON);

                // Reference pillars to verify Z-buffer occlusion from all angles
                DrawCube((Vector3){ -3.0f, 0.75f, -3.0f }, 1.0f, 1.5f, 1.0f, LIME);
                DrawCubeWires((Vector3){ -3.0f, 0.75f, -3.0f }, 1.0f, 1.5f, 1.0f, DARKGREEN);

                DrawCube((Vector3){ 3.0f, 1.25f, -2.5f }, 1.0f, 2.5f, 1.0f, VIOLET);
                DrawCubeWires((Vector3){ 3.0f, 1.25f, -2.5f }, 1.0f, 2.5f, 1.0f, PURPLE);

                // Orbiting sphere (exercises rlPushMatrix / rlTranslatef / rlPopMatrix)
                DrawSphere(satellitePos, 0.65f, GOLD);
                DrawSphereWires(satellitePos, 0.68f, 8, 8, ORANGE);
            EndMode3D();

            // 2D translucent overlay panel & geometric indicators
            DrawRectangle(14, 14, 300, 92, Fade(SKYBLUE, 0.55f));
            DrawRectangleLines(14, 14, 300, 92, BLUE);

            DrawCircle(40, 42, 10.0f, (frame % 60 < 30) ? LIME : GREEN);
            DrawTriangle(
                (Vector2){ 40.0f, 66.0f },
                (Vector2){ 28.0f, 90.0f },
                (Vector2){ 52.0f, 90.0f },
                ORANGE
            );
            DrawRectangleGradientH(70, 34, 224, 20, MAROON, GOLD);
            DrawRectangleGradientH(70, 66, 224, 20, DARKBLUE, SKYBLUE);
        EndDrawing();

        if ((frame % 60) == 0)
        {
            TraceLog(LOG_INFO, "TEST 3D: frame=%d fps=%d cam=(%.1f, %.1f, %.1f)",
                     frame, GetFPS(), camera.position.x, camera.position.y, camera.position.z);
        }
        frame++;
    }

    CloseWindow();
    return 0;
}
