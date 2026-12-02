#include <math.h>
#include <string.h>
#include "raylib.h"

// Minimal valid Wavefront OBJ (textured pyramid) written to SD if test_model.obj does not exist
static const char *FALLBACK_OBJ =
    "# raylib OGC SD test pyramid\n"
    "v  0.0  1.6  0.0\n"
    "v -1.2 -0.8  1.2\n"
    "v  1.2 -0.8  1.2\n"
    "v  1.2 -0.8 -1.2\n"
    "v -1.2 -0.8 -1.2\n"
    "vt 0.5 1.0\n"
    "vt 0.0 0.0\n"
    "vt 1.0 0.0\n"
    "vt 1.0 1.0\n"
    "vt 0.0 1.0\n"
    "f 1/1 2/2 3/3\n"
    "f 1/1 3/2 4/3\n"
    "f 1/1 4/2 5/3\n"
    "f 1/1 5/2 2/3\n"
    "f 2/2 5/5 4/4\n"
    "f 2/2 4/4 3/3\n";

static bool RunDeflateRoundtripTest(void)
{
    const char *sample =
        "raylib Wii/GameCube Big-Endian sinfl/sdefl roundtrip test! "
        "0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ "
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit. ";
    int srcLen = (int)strlen(sample) + 1;

    int compLen = 0;
    unsigned char *comp = CompressData((const unsigned char *)sample, srcLen, &compLen);
    if (comp == NULL || compLen <= 0)
    {
        TraceLog(LOG_ERROR, "TEST SD: CompressData failed");
        return false;
    }

    int decompLen = 0;
    unsigned char *decomp = DecompressData(comp, compLen, &decompLen);
    MemFree(comp);

    if (decomp == NULL)
    {
        TraceLog(LOG_ERROR, "TEST SD: DecompressData failed");
        return false;
    }

    bool ok = (decompLen == srcLen) && (memcmp(decomp, sample, (size_t)srcLen) == 0);
    TraceLog(ok ? LOG_INFO : LOG_ERROR,
             "TEST SD: DEFLATE roundtrip %s (src=%d comp=%d decomp=%d)",
             ok ? "PASSED" : "FAILED", srcLen, compLen, decompLen);
    MemFree(decomp);
    return ok;
}

int main(void)
{
    const int screenWidth = 640;
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "raylib [ogc] test - SD filesystem & Big-Endian assets");

    const char *cwd = GetWorkingDirectory();

    // 1. Test Big-Endian DEFLATE (sdefl + sinfl)
    bool deflateOk = RunDeflateRoundtripTest();

    // 2. Test SD text write/read
    const char *txtPath = "raylib_sd_test.txt";
    const char *txtPayload = "Hello from raylib OGC!";
    bool sdWriteOk = SaveFileText(txtPath, (char *)txtPayload);
    bool sdReadOk = false;
    if (sdWriteOk)
    {
        char *loaded = LoadFileText(txtPath);
        if (loaded != NULL)
        {
            sdReadOk = (strcmp(loaded, txtPayload) == 0);
            UnloadFileText(loaded);
        }
    }

    // 3. Test PNG export & load from SD (or memory fallback if no SD)
    const char *pngPath = "test_texture.png";
    bool pngFromSd = false;
    Texture2D tex = { 0 };

    if (!FileExists(pngPath) && sdWriteOk)
    {
        Image img = GenImageChecked(128, 128, 16, 16, MAROON, GOLD);
        ExportImage(img, pngPath);
        UnloadImage(img);
    }

    if (FileExists(pngPath))
    {
        tex = LoadTexture(pngPath);
        pngFromSd = (tex.id > 0);
    }
    else
    {
        // Fallback: test PNG encode/decode in RAM even if no SD card is attached
        Image img = GenImageChecked(128, 128, 16, 16, DARKBLUE, SKYBLUE);
        int pngSize = 0;
        unsigned char *pngBytes = ExportImageToMemory(img, ".png", &pngSize);
        UnloadImage(img);
        if (pngBytes != NULL && pngSize > 0)
        {
            Image decoded = LoadImageFromMemory(".png", pngBytes, pngSize);
            MemFree(pngBytes);
            tex = LoadTextureFromImage(decoded);
            UnloadImage(decoded);
        }
    }

    if (tex.id > 0) SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);

    // 4. Test OBJ model load from SD
    const char *objPath = "test_model.obj";
    bool objFromSd = false;
    Model model = { 0 };

    if (!FileExists(objPath) && sdWriteOk)
    {
        SaveFileText(objPath, (char *)FALLBACK_OBJ);
    }

    if (FileExists(objPath))
    {
        model = LoadModel(objPath);
        objFromSd = (model.meshCount > 0);
    }
    else
    {
        model = LoadModelFromMesh(GenMeshCube(1.8f, 1.8f, 1.8f));
    }

    if (tex.id > 0 && model.materialCount > 0)
    {
        model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
    }

    Camera3D camera = { 0 };
    camera.position = (Vector3){ 0.0f, 2.2f, 5.5f };
    camera.target = (Vector3){ 0.0f, 0.3f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 50.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        float t = (float)GetTime();

        BeginDrawing();
            ClearBackground((Color){ 24, 28, 38, 255 });

            BeginMode3D(camera);
                DrawGrid(10, 1.0f);
                DrawModelEx(model, (Vector3){ 0.0f, 0.6f, 0.0f },
                            (Vector3){ 0.2f, 1.0f, 0.0f }, t * 45.0f,
                            (Vector3){ 1.0f, 1.0f, 1.0f }, WHITE);
            EndMode3D();

            // 2D status HUD
            DrawRectangle(12, 12, 430, 146, Fade(BLACK, 0.65f));
            DrawRectangleLines(12, 12, 430, 146, SKYBLUE);

            DrawText(TextFormat("CWD: %s  |  FPS: %d", cwd, GetFPS()), 22, 22, 14, RAYWHITE);
            DrawText(TextFormat("1. Big-Endian DEFLATE (sinfl): %s", deflateOk ? "OK" : "FAIL"),
                     22, 46, 14, deflateOk ? LIME : RED);
            DrawText(TextFormat("2. SD Text Write/Read (libfat): %s",
                                (sdWriteOk && sdReadOk) ? "OK" : "NO SD / FAIL"),
                     22, 68, 14, (sdWriteOk && sdReadOk) ? LIME : ORANGE);
            DrawText(TextFormat("3. PNG Texture Load: %s (%dx%d)",
                                pngFromSd ? "OK (SD)" : (tex.id > 0 ? "OK (RAM)" : "FAIL"),
                                tex.width, tex.height),
                     22, 90, 14, (tex.id > 0) ? LIME : RED);
            DrawText(TextFormat("4. OBJ Model Load: %s (%d meshes)",
                                objFromSd ? "OK (SD)" : "FALLBACK (RAM)",
                                model.meshCount),
                     22, 112, 14, objFromSd ? LIME : ORANGE);
            DrawText("Tip: replace test_texture.png / test_model.obj on SD!", 22, 136, 12, LIGHTGRAY);

            // 2D PNG preview in top-right corner
            if (tex.id > 0)
            {
                DrawRectangle(screenWidth - 116, 12, 104, 104, Fade(BLACK, 0.65f));
                DrawTexturePro(tex,
                               (Rectangle){ 0, 0, (float)tex.width, (float)tex.height },
                               (Rectangle){ (float)(screenWidth - 112), 16.0f, 96.0f, 96.0f },
                               (Vector2){ 0, 0 }, 0.0f, WHITE);
                DrawRectangleLines(screenWidth - 116, 12, 104, 104, GOLD);
            }
        EndDrawing();
    }

    if (model.materialCount > 0)
    {
        model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
    }
    UnloadModel(model);
    if (tex.id > 0) UnloadTexture(tex);

    CloseWindow();
    return 0;
}
