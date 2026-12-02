#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#define PILLAR_COUNT 8

static float ApplyDeadzone(float value, float deadzone)
{
    if (fabsf(value) < deadzone) return 0.0f;
    float sign = (value > 0.0f) ? 1.0f : -1.0f;
    return sign * (fabsf(value) - deadzone) / (1.0f - deadzone);
}

int main(void)
{
    const int screenWidth = 720;
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "raylib [ogc] test - 3d models & FPS camera");

    // First-person camera
    const Vector3 initialPos = { 0.0f, 2.0f, 10.0f };
    const Vector3 initialTarget = { 0.0f, 1.5f, 0.0f };

    Camera3D camera = { 0 };
    camera.position = initialPos;
    camera.target = initialTarget;
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 60.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    // 1. Procedural textures exercising multiple GX formats (RGBA8, RGB565, I8)
    Image imgChecker = GenImageChecked(128, 128, 16, 16, DARKBLUE, SKYBLUE);
    Texture2D texChecker = LoadTextureFromImage(imgChecker);
    UnloadImage(imgChecker);
    SetTextureWrap(texChecker, TEXTURE_WRAP_REPEAT);
    SetTextureFilter(texChecker, TEXTURE_FILTER_BILINEAR);

    Image imgGrad = GenImageGradientLinear(128, 128, 45, ORANGE, PURPLE);
    ImageFormat(&imgGrad, PIXELFORMAT_UNCOMPRESSED_R5G6B5);
    Texture2D texRgb565 = LoadTextureFromImage(imgGrad);
    UnloadImage(imgGrad);
    SetTextureFilter(texRgb565, TEXTURE_FILTER_BILINEAR);

    Image imgGray = GenImageCellular(64, 64, 16);
    ImageFormat(&imgGray, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
    Texture2D texGray = LoadTextureFromImage(imgGray);
    UnloadImage(imgGray);
    SetTextureFilter(texGray, TEXTURE_FILTER_BILINEAR);

    // 2. Procedural 3D models (UploadMesh + DrawModel / DrawModelEx)
    Model modelFloor = LoadModelFromMesh(GenMeshPlane(24.0f, 24.0f, 4, 4));
    modelFloor.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texChecker;

    Model modelCube = LoadModelFromMesh(GenMeshCube(2.0f, 2.0f, 2.0f));
    modelCube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texChecker;

    Model modelTorus = LoadModelFromMesh(GenMeshTorus(0.32f, 2.2f, 16, 32));
    modelTorus.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texRgb565;

    Model modelKnot = LoadModelFromMesh(GenMeshKnot(1.0f, 1.8f, 16, 64));
    modelKnot.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texGray;

    // Untextured sphere (tests GX_SRC_REG material color path + state restore)
    Model modelSphere = LoadModelFromMesh(GenMeshSphere(0.85f, 16, 16));

    // 3. Instanced pillars (tests DrawMeshInstanced)
    Mesh meshPillar = GenMeshCylinder(0.55f, 3.6f, 12);
    Material matPillar = LoadMaterialDefault();
    matPillar.maps[MATERIAL_MAP_DIFFUSE].color = BEIGE;

    Matrix pillarTransforms[PILLAR_COUNT] = { 0 };
    for (int i = 0; i < PILLAR_COUNT; i++)
    {
        float angle = (float)i * (2.0f * PI / (float)PILLAR_COUNT);
        float px = cosf(angle) * 8.5f;
        float pz = sinf(angle) * 8.5f;
        pillarTransforms[i] = MatrixTranslate(px, 0.0f, pz);
    }

    bool bilinearFilter = true;
    bool backfaceCulling = true;
    int gamepad = 0;

    SetTargetFPS(60);

    TraceLog(LOG_INFO, "TEST MODELS 3D: starting (%dx%d)", GetScreenWidth(), GetScreenHeight());

    int frame = 0;

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        if (dt > 0.1f) dt = 0.1f;

        // First-person camera movement & look
        const float moveSpeed = 7.5f;
        const float lookSpeed = 120.0f;  // degrees per second
        const float deadzone = 0.15f;

        Vector3 movement = { 0.0f, 0.0f, 0.0f };
        Vector3 rotation = { 0.0f, 0.0f, 0.0f };

        if (IsGamepadAvailable(gamepad))
        {
            float lx = ApplyDeadzone(GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_LEFT_X), deadzone);
            float ly = ApplyDeadzone(GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_LEFT_Y), deadzone);
            float rx = ApplyDeadzone(GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_RIGHT_X), deadzone);
            float ry = ApplyDeadzone(GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_RIGHT_Y), deadzone);

            // Left stick: move forward/back and strafe
            movement.x += (-ly) * moveSpeed * dt;
            movement.y += lx * moveSpeed * dt;

            // D-Pad digital fallback for movement
            if (IsGamepadButtonDown(gamepad, GAMEPAD_BUTTON_LEFT_FACE_UP))    movement.x += moveSpeed * dt;
            if (IsGamepadButtonDown(gamepad, GAMEPAD_BUTTON_LEFT_FACE_DOWN))  movement.x -= moveSpeed * dt;
            if (IsGamepadButtonDown(gamepad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) movement.y += moveSpeed * dt;
            if (IsGamepadButtonDown(gamepad, GAMEPAD_BUTTON_LEFT_FACE_LEFT))  movement.y -= moveSpeed * dt;

            // Right stick (C-Stick): yaw & pitch
            rotation.x += rx * lookSpeed * dt;
            rotation.y += ry * lookSpeed * dt;

            // R / L buttons or analog triggers: fly up / down
            float trigL = (GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_LEFT_TRIGGER) + 1.0f) * 0.5f;
            float trigR = (GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_RIGHT_TRIGGER) + 1.0f) * 0.5f;
            if (trigR > 0.15f || IsGamepadButtonDown(gamepad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2))
                movement.z += moveSpeed * 0.7f * dt;
            if (trigL > 0.15f || IsGamepadButtonDown(gamepad, GAMEPAD_BUTTON_LEFT_TRIGGER_2))
                movement.z -= moveSpeed * 0.7f * dt;

            // A: toggle texture filtering (tests rlTextureParameters live)
            if (IsGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))
            {
                bilinearFilter = !bilinearFilter;
                int filter = bilinearFilter ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT;
                SetTextureFilter(texChecker, filter);
                SetTextureFilter(texRgb565, filter);
                SetTextureFilter(texGray, filter);
            }

            // X: toggle backface culling
            if (IsGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))
            {
                backfaceCulling = !backfaceCulling;
            }

            // B: reset camera
            if (IsGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))
            {
                camera.position = initialPos;
                camera.target = initialTarget;
                camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
            }
        }

        // Keyboard fallback (for desktop builds)
        if (IsKeyDown(KEY_W)) movement.x += moveSpeed * dt;
        if (IsKeyDown(KEY_S)) movement.x -= moveSpeed * dt;
        if (IsKeyDown(KEY_D)) movement.y += moveSpeed * dt;
        if (IsKeyDown(KEY_A)) movement.y -= moveSpeed * dt;
        if (IsKeyDown(KEY_E)) movement.z += moveSpeed * dt;
        if (IsKeyDown(KEY_Q)) movement.z -= moveSpeed * dt;
        if (IsKeyDown(KEY_RIGHT)) rotation.x += lookSpeed * dt;
        if (IsKeyDown(KEY_LEFT))  rotation.x -= lookSpeed * dt;
        if (IsKeyDown(KEY_DOWN))  rotation.y += lookSpeed * dt;
        if (IsKeyDown(KEY_UP))    rotation.y -= lookSpeed * dt;

        UpdateCameraPro(&camera, movement, rotation, 0.0f);

        // Keep camera above the floor
        if (camera.position.y < 0.6f)
        {
            float deltaY = 0.6f - camera.position.y;
            camera.position.y += deltaY;
            camera.target.y += deltaY;
        }

        float t = (float)GetTime();

        BeginDrawing();
            ClearBackground((Color){ 28, 34, 48, 255 });

            BeginMode3D(camera);
                if (backfaceCulling) rlEnableBackfaceCulling();
                else rlDisableBackfaceCulling();

                // Textured floor plane
                DrawModel(modelFloor, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);

                // Central rotating textured cube (RGBA8)
                DrawModelEx(modelCube, (Vector3){ 0.0f, 1.5f, 0.0f },
                            (Vector3){ 0.0f, 1.0f, 0.0f }, t * 35.0f,
                            (Vector3){ 1.0f, 1.0f, 1.0f }, WHITE);

                // Rotating torus (RGB565 texture)
                DrawModelEx(modelTorus, (Vector3){ -4.2f, 2.2f, -1.5f },
                            (Vector3){ 1.0f, 0.6f, 0.0f }, t * 50.0f,
                            (Vector3){ 1.0f, 1.0f, 1.0f }, WHITE);

                // Rotating knot (I8 grayscale texture + tint)
                DrawModelEx(modelKnot, (Vector3){ 4.2f, 2.2f, -1.5f },
                            (Vector3){ 0.3f, 1.0f, 0.2f }, t * 40.0f,
                            (Vector3){ 1.0f, 1.0f, 1.0f }, GOLD);

                // Orbiting untextured sphere (material color via GX_SRC_REG)
                Vector3 orbitPos = { cosf(t * 1.4f) * 3.8f, 3.8f + sinf(t * 2.5f) * 0.4f, sinf(t * 1.4f) * 3.8f };
                DrawModel(modelSphere, orbitPos, 1.0f, ORANGE);

                // Instanced ring of pillars
                DrawMeshInstanced(meshPillar, matPillar, pillarTransforms, PILLAR_COUNT);

                // Reference grid slightly above floor
                DrawGrid(24, 1.0f);

                rlEnableBackfaceCulling();
            EndMode3D();

            // Center FPS crosshair
            int cx = GetScreenWidth() / 2;
            int cy = GetScreenHeight() / 2;
            DrawLine(cx - 6, cy, cx + 6, cy, Fade(WHITE, 0.8f));
            DrawLine(cx, cy - 6, cx, cy + 6, Fade(WHITE, 0.8f));

            // 2D HUD overlay
            DrawRectangle(10, 10, 340, 102, Fade(BLACK, 0.6f));
            DrawRectangleLines(10, 10, 340, 102, SKYBLUE);
            DrawText(TextFormat("FPS: %d  |  Cam: (%.1f, %.1f, %.1f)",
                                GetFPS(), camera.position.x, camera.position.y, camera.position.z),
                     20, 20, 14, RAYWHITE);
            DrawText(TextFormat("Filter [A]: %s  |  Cull [X]: %s",
                                bilinearFilter ? "BILINEAR" : "POINT",
                                backfaceCulling ? "ON" : "OFF"),
                     20, 42, 14, YELLOW);
            DrawText("L-Stick/DPad: Move  |  C-Stick: Look", 20, 66, 12, LIGHTGRAY);
            DrawText("L/R: Down/Up  |  B: Reset Camera", 20, 86, 12, LIGHTGRAY);
        EndDrawing();

        if ((frame % 120) == 0)
        {
            TraceLog(LOG_INFO, "TEST MODELS 3D: frame=%d fps=%d cam=(%.1f, %.1f, %.1f)",
                     frame, GetFPS(), camera.position.x, camera.position.y, camera.position.z);
        }
        frame++;
    }

    // Detach shared textures before unloading models so each texture is unloaded once
    modelFloor.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
    modelCube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
    modelTorus.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
    modelKnot.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;

    // Cleanup (exercises rlUnloadVertexBuffer + rlUnloadTexture)
    UnloadModel(modelFloor);
    UnloadModel(modelCube);
    UnloadModel(modelTorus);
    UnloadModel(modelKnot);
    UnloadModel(modelSphere);
    UnloadMesh(meshPillar);
    UnloadMaterial(matPillar);
    UnloadTexture(texChecker);
    UnloadTexture(texRgb565);
    UnloadTexture(texGray);

    CloseWindow();
    return 0;
}
