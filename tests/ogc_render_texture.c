#include <math.h>
#include "raylib.h"

#define DYN_TEX_SIZE 64
#define PATCH_SIZE   16

static void DrawSceneObjects(Model modelCube, Vector3 orbitPos, float angle)
{
    DrawGrid(12, 1.0f);

    // Central rotating cube with dynamic UpdateTexture() surface
    DrawModelEx(modelCube, (Vector3){ 0.0f, 1.1f, 0.0f },
                (Vector3){ 0.2f, 1.0f, 0.1f }, angle,
                (Vector3){ 1.0f, 1.0f, 1.0f }, WHITE);

    // Corner pillars
    DrawCube((Vector3){ -3.5f, 1.0f, -3.5f }, 1.0f, 2.0f, 1.0f, LIME);
    DrawCube((Vector3){  3.5f, 1.0f, -3.5f }, 1.0f, 2.0f, 1.0f, SKYBLUE);
    DrawCube((Vector3){ -3.5f, 1.0f,  3.5f }, 1.0f, 2.0f, 1.0f, ORANGE);
    DrawCube((Vector3){  3.5f, 1.0f,  3.5f }, 1.0f, 2.0f, 1.0f, VIOLET);

    // Orbiting marker sphere
    DrawSphere(orbitPos, 0.55f, RED);
}

int main(void)
{
    const int screenWidth = 640;
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "raylib [ogc] test - RenderTexture2D & UpdateTexture");

    // 1. RenderTexture2D for a live top-down 3D minimap (160x160, multiple of 4 for GX_CopyTex)
    RenderTexture2D minimap = LoadRenderTexture(160, 160);
    SetTextureFilter(minimap.texture, TEXTURE_FILTER_BILINEAR);

    // 2. Dynamic RGBA8 texture updated every frame via UpdateTexture() + UpdateTextureRec()
    Image dynImg = GenImageColor(DYN_TEX_SIZE, DYN_TEX_SIZE, BLACK);
    Texture2D dynTex = LoadTextureFromImage(dynImg);
    UnloadImage(dynImg);
    SetTextureFilter(dynTex, TEXTURE_FILTER_BILINEAR);

    Color dynPixels[DYN_TEX_SIZE * DYN_TEX_SIZE] = { 0 };
    Color patchPixels[PATCH_SIZE * PATCH_SIZE] = { 0 };
    for (int i = 0; i < PATCH_SIZE * PATCH_SIZE; i++)
    {
        int px = i % PATCH_SIZE;
        int py = i / PATCH_SIZE;
        bool border = (px == 0 || py == 0 || px == PATCH_SIZE - 1 || py == PATCH_SIZE - 1);
        patchPixels[i] = border ? WHITE : GOLD;
    }

    Model modelCube = LoadModelFromMesh(GenMeshCube(2.0f, 2.0f, 2.0f));
    modelCube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = dynTex;

    // Main orbiting 3D camera
    Camera3D mainCam = { 0 };
    mainCam.position = (Vector3){ 7.5f, 5.0f, 7.5f };
    mainCam.target = (Vector3){ 0.0f, 0.8f, 0.0f };
    mainCam.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    mainCam.fovy = 50.0f;
    mainCam.projection = CAMERA_PERSPECTIVE;

    // Top-down minimap 3D camera
    Camera3D mapCam = { 0 };
    mapCam.position = (Vector3){ 0.0f, 12.5f, 0.01f };
    mapCam.target = (Vector3){ 0.0f, 0.0f, 0.0f };
    mapCam.up = (Vector3){ 0.0f, 0.0f, -1.0f };
    mapCam.fovy = 55.0f;
    mapCam.projection = CAMERA_PERSPECTIVE;

    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        float t = (float)GetTime();

        // Orbit main camera
        mainCam.position.x = cosf(t * 0.45f) * 9.5f;
        mainCam.position.z = sinf(t * 0.45f) * 9.5f;

        Vector3 orbitPos = { cosf(t * 1.8f) * 2.8f, 1.2f, sinf(t * 1.8f) * 2.8f };
        float cubeAngle = t * 40.0f;

        // Update full dynamic texture (animated plasma)
        for (int y = 0; y < DYN_TEX_SIZE; y++)
        {
            for (int x = 0; x < DYN_TEX_SIZE; x++)
            {
                float v = sinf((float)x * 0.16f + t * 3.0f) + cosf((float)y * 0.16f - t * 2.4f);
                unsigned char r = (unsigned char)(127.5f + 127.5f * sinf(v * 1.5f));
                unsigned char g = (unsigned char)(127.5f + 127.5f * sinf(v * 1.5f + 2.0f));
                unsigned char b = (unsigned char)(127.5f + 127.5f * sinf(v * 1.5f + 4.0f));
                dynPixels[y * DYN_TEX_SIZE + x] = (Color){ r, g, b, 255 };
            }
        }
        UpdateTexture(dynTex, dynPixels);

        // Update a moving 16x16 sub-rectangle via UpdateTextureRec()
        int patchX = (int)((sinf(t * 2.1f) * 0.5f + 0.5f) * (float)(DYN_TEX_SIZE - PATCH_SIZE));
        int patchY = (int)((cosf(t * 1.7f) * 0.5f + 0.5f) * (float)(DYN_TEX_SIZE - PATCH_SIZE));
        UpdateTextureRec(dynTex,
                         (Rectangle){ (float)patchX, (float)patchY, PATCH_SIZE, PATCH_SIZE },
                         patchPixels);

        BeginDrawing();
            // Step 1: Render top-down minimap into RenderTexture2D (must happen before main scene on GX)
            BeginTextureMode(minimap);
                ClearBackground((Color){ 16, 24, 36, 255 });
                BeginMode3D(mapCam);
                    DrawSceneObjects(modelCube, orbitPos, cubeAngle);
                EndMode3D();
                DrawText("MINIMAP", 8, 6, 12, GOLD);
            EndTextureMode();

            // Step 2: Render main 3D scene to the screen
            ClearBackground((Color){ 26, 30, 42, 255 });
            BeginMode3D(mainCam);
                DrawSceneObjects(modelCube, orbitPos, cubeAngle);
            EndMode3D();

            // HUD: Top-left status
            DrawRectangle(12, 12, 310, 62, Fade(BLACK, 0.65f));
            DrawRectangleLines(12, 12, 310, 62, SKYBLUE);
            DrawText(TextFormat("RenderTexture2D + UpdateTexture | FPS: %d", GetFPS()),
                     20, 22, 12, RAYWHITE);
            DrawText("Top-Right: GX_CopyTex 3D Minimap", 20, 40, 11, GOLD);
            DrawText("Bottom-Left: UpdateTexture + Rec", 20, 54, 11, LIME);

            // HUD: Top-right RenderTexture2D minimap
            DrawTexture(minimap.texture, screenWidth - 174, 12, WHITE);
            DrawRectangleLines(screenWidth - 174, 12, 160, 160, GOLD);

            // HUD: Bottom-left dynamic texture preview (2x scaled)
            DrawTexturePro(dynTex,
                           (Rectangle){ 0, 0, DYN_TEX_SIZE, DYN_TEX_SIZE },
                           (Rectangle){ 12, (float)(screenHeight - 140), 128, 128 },
                           (Vector2){ 0, 0 }, 0.0f, WHITE);
            DrawRectangleLines(12, screenHeight - 140, 128, 128, LIME);
        EndDrawing();
    }

    modelCube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
    UnloadModel(modelCube);
    UnloadTexture(dynTex);
    UnloadRenderTexture(minimap);
    CloseWindow();
    return 0;
}
