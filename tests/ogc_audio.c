#include <math.h>
#include <stdlib.h>
#include "raylib.h"

#define STREAM_SAMPLE_RATE  44100
#define STREAM_BUFFER_SIZE  1024

static Wave GenToneWave(float freqStart, float freqEnd, float durationSec, int sampleRate)
{
    unsigned int frameCount = (unsigned int)(durationSec * (float)sampleRate);
    short *samples = (short *)MemAlloc(frameCount * sizeof(short));
    float phase = 0.0f;

    for (unsigned int i = 0; i < frameCount; i++)
    {
        float t = (float)i / (float)frameCount;
        float freq = freqStart + (freqEnd - freqStart) * t;
        phase += 2.0f * PI * freq / (float)sampleRate;

        // Smooth attack & decay envelope to avoid clicks
        float env = 1.0f;
        if (t < 0.05f) env = t / 0.05f;
        else if (t > 0.70f) env = (1.0f - t) / 0.30f;

        samples[i] = (short)(sinf(phase) * env * 18000.0f);
    }

    Wave wave = { 0 };
    wave.frameCount = frameCount;
    wave.sampleRate = (unsigned int)sampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;
    return wave;
}

static Wave GenArpeggioWave(int sampleRate)
{
    const float notes[3] = { 523.25f, 659.25f, 783.99f };  // C5, E5, G5
    const float durationSec = 0.54f;
    unsigned int frameCount = (unsigned int)(durationSec * (float)sampleRate);
    short *samples = (short *)MemAlloc(frameCount * sizeof(short));
    float phase = 0.0f;

    for (unsigned int i = 0; i < frameCount; i++)
    {
        float t = (float)i / (float)frameCount;
        int noteIdx = (int)(t * 3.0f);
        if (noteIdx > 2) noteIdx = 2;

        float localT = (t * 3.0f) - (float)noteIdx;
        float env = (1.0f - localT);
        if (localT < 0.08f) env = localT / 0.08f;

        phase += 2.0f * PI * notes[noteIdx] / (float)sampleRate;
        samples[i] = (short)(sinf(phase) * env * 16000.0f);
    }

    Wave wave = { 0 };
    wave.frameCount = frameCount;
    wave.sampleRate = (unsigned int)sampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;
    return wave;
}

int main(void)
{
    const int screenWidth = 640;
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "raylib [ogc] test - native AI DMA audio");
    InitAudioDevice();

    bool audioReady = IsAudioDeviceReady();

    // Generate procedural sound effects (exercises resampling 22050/44100 -> 48000 Hz)
    Wave wBeep = GenToneWave(440.0f, 440.0f, 0.30f, 44100);
    Wave wChime = GenArpeggioWave(44100);
    Wave wBass = GenToneWave(180.0f, 75.0f, 0.38f, 22050);

    Sound sndBeep = LoadSoundFromWave(wBeep);
    Sound sndChime = LoadSoundFromWave(wChime);
    Sound sndBass = LoadSoundFromWave(wBass);

    UnloadWave(wBeep);
    UnloadWave(wChime);
    UnloadWave(wBass);

    // Optional background music from SD card (background.wav)
    const char *bgMusicPath = "background.wav";
    Music bgMusic = { 0 };
    bool bgMusicLoaded = false;
    bool bgMusicPlaying = false;

    if (audioReady && FileExists(bgMusicPath))
    {
        SetAudioStreamBufferSizeDefault(4096);
        bgMusic = LoadMusicStream(bgMusicPath);
        bgMusicLoaded = IsMusicValid(bgMusic);
        if (bgMusicLoaded)
        {
            bgMusic.looping = true;
            TraceLog(LOG_INFO, "TEST AUDIO: Loaded %s (%.1fs)", bgMusicPath, GetMusicTimeLength(bgMusic));
        }
    }

    // Real-time AudioStream (44100 Hz mono -> resampled live to 48000 Hz stereo)
    SetAudioStreamBufferSizeDefault(STREAM_BUFFER_SIZE);
    AudioStream stream = LoadAudioStream(STREAM_SAMPLE_RATE, 16, 1);
    short streamBuf[STREAM_BUFFER_SIZE] = { 0 };
    bool streamActive = false;
    float streamPhase = 0.0f;
    unsigned int streamSampleCursor = 0;

    float masterVol = 0.85f;
    float pan = 0.5f;  // 0.5 = center, 1.0 = left, 0.0 = right
    SetMasterVolume(masterVol);

    // Play startup chime so audio is verified immediately on boot
    if (audioReady) PlaySound(sndChime);

    SetTargetFPS(60);

    const float melody[4] = { 261.63f, 329.63f, 392.00f, 329.63f };  // C4, E4, G4, E4

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // Controller input (supports GC pad or Wii Remote/Nunchuk/Classic on slot 0)
        if (IsGamepadAvailable(0))
        {
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))
            {
                SetSoundPan(sndBeep, pan);
                PlaySound(sndBeep);
            }
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))
            {
                SetSoundPan(sndChime, pan);
                PlaySound(sndChime);
            }
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))
            {
                SetSoundPan(sndBass, pan);
                PlaySound(sndBass);
            }
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP))
            {
                streamActive = !streamActive;
                if (streamActive) PlayAudioStream(stream);
                else PauseAudioStream(stream);
            }
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT) && bgMusicLoaded)
            {
                bgMusicPlaying = !bgMusicPlaying;
                if (bgMusicPlaying)
                {
                    if (GetMusicTimePlayed(bgMusic) > 0.0f) ResumeMusicStream(bgMusic);
                    else PlayMusicStream(bgMusic);
                }
                else
                {
                    PauseMusicStream(bgMusic);
                }
            }

            if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_UP))
            {
                masterVol += 0.6f * dt;
                if (masterVol > 1.0f) masterVol = 1.0f;
                SetMasterVolume(masterVol);
            }
            if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN))
            {
                masterVol -= 0.6f * dt;
                if (masterVol < 0.0f) masterVol = 0.0f;
                SetMasterVolume(masterVol);
            }

            float lx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
            if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT) || lx < -0.25f)
            {
                pan += 0.8f * dt;
                if (pan > 1.0f) pan = 1.0f;
            }
            if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || lx > 0.25f)
            {
                pan -= 0.8f * dt;
                if (pan < 0.0f) pan = 0.0f;
            }
        }

        // Keep SD background music streaming
        if (bgMusicLoaded && bgMusicPlaying)
        {
            SetMusicPan(bgMusic, pan);
            UpdateMusicStream(bgMusic);
        }

        // Refill AudioStream when needed
        if (audioReady && streamActive && IsAudioStreamProcessed(stream))
        {
            SetAudioStreamPan(stream, pan);
            for (int i = 0; i < STREAM_BUFFER_SIZE; i++)
            {
                int noteIdx = (streamSampleCursor / (STREAM_SAMPLE_RATE / 3)) % 4;
                float freq = melody[noteIdx];
                streamPhase += 2.0f * PI * freq / (float)STREAM_SAMPLE_RATE;
                if (streamPhase > 2.0f * PI) streamPhase -= 2.0f * PI;

                streamBuf[i] = (short)(sinf(streamPhase) * 11000.0f);
                streamSampleCursor++;
            }
            UpdateAudioStream(stream, streamBuf, STREAM_BUFFER_SIZE);
        }

        BeginDrawing();
            ClearBackground((Color){ 18, 22, 30, 255 });

            DrawText("raylib [ogc] - Native AI DMA + LWP Audio Test", 20, 14, 20, RAYWHITE);
            DrawText(TextFormat("Audio Device: %s  |  FPS: %d",
                                audioReady ? "READY (48kHz Stereo16)" : "FAILED", GetFPS()),
                     20, 42, 15, audioReady ? LIME : RED);

            // Volume, Pan & SD Music status panel
            DrawRectangle(20, 70, 600, 114, (Color){ 28, 34, 46, 255 });
            DrawRectangleLines(20, 70, 600, 114, SKYBLUE);

            DrawText(TextFormat("Master Volume [DPad Up/Down]: %d%%", (int)(masterVol * 100.0f)),
                     36, 80, 14, YELLOW);
            DrawRectangle(36, 98, 240, 14, DARKGRAY);
            DrawRectangle(36, 98, (int)(240.0f * masterVol), 14, LIME);

            DrawText(TextFormat("Stereo Pan [DPad L/R]: %.2f (%s)",
                                pan, (pan > 0.65f) ? "LEFT" : ((pan < 0.35f) ? "RIGHT" : "CENTER")),
                     320, 80, 14, ORANGE);
            DrawRectangle(320, 98, 240, 14, DARKGRAY);
            int panMarkerX = 320 + (int)((1.0f - pan) * 232.0f);
            DrawRectangle(panMarkerX, 96, 8, 18, ORANGE);

            DrawText(TextFormat("Stream Synth [Y / 2]: %s", streamActive ? "PLAYING" : "PAUSED"),
                     36, 122, 14, streamActive ? LIME : LIGHTGRAY);

            if (bgMusicLoaded)
            {
                float played = GetMusicTimePlayed(bgMusic);
                float total = GetMusicTimeLength(bgMusic);
                float progress = (total > 0.0f) ? (played / total) : 0.0f;
                if (progress > 1.0f) progress = 1.0f;

                DrawText(TextFormat("SD Music [START / +] background.wav: %s (%.1f / %.1fs)",
                                    bgMusicPlaying ? "PLAYING" : "PAUSED", played, total),
                         36, 144, 14, bgMusicPlaying ? LIME : GOLD);
                DrawRectangle(36, 164, 524, 10, DARKGRAY);
                DrawRectangle(36, 164, (int)(524.0f * progress), 10, GOLD);
            }
            else
            {
                DrawText("SD Music [START / +]: background.wav NOT FOUND on SD",
                         36, 148, 14, ORANGE);
            }

            // Waveform preview box
            DrawRectangle(20, 196, 600, 126, (Color){ 12, 16, 22, 255 });
            DrawRectangleLines(20, 196, 600, 126, GRAY);
            DrawLine(20, 259, 620, 259, Fade(GRAY, 0.35f));

            if (streamActive)
            {
                for (int x = 0; x < 596; x++)
                {
                    int idx = (x * STREAM_BUFFER_SIZE) / 596;
                    int y = 259 - (streamBuf[idx] * 50) / 16000;
                    DrawPixel(22 + x, y, SKYBLUE);
                    DrawPixel(22 + x, y + 1, SKYBLUE);
                }
            }
            else
            {
                DrawText("Press [Y] (GC/Classic) or [2] (Wiimote) to start AudioStream",
                         86, 251, 14, GRAY);
            }

            // Controls legend
            DrawRectangle(20, 334, 600, 130, (Color){ 28, 34, 46, 255 });
            DrawRectangleLines(20, 334, 600, 130, DARKGRAY);
            DrawText("Controls (Slot 1 - GC / Wiimote / Classic):", 36, 344, 14, RAYWHITE);
            DrawText("  [A]         Play 440Hz Beep (44.1kHz -> 48kHz)", 36, 366, 13, LIGHTGRAY);
            DrawText("  [B]         Play C-E-G Chime Arpeggio", 36, 384, 13, LIGHTGRAY);
            DrawText("  [X / 1]     Play Bass Sweep (22.05kHz -> 48kHz)", 36, 402, 13, LIGHTGRAY);
            DrawText("  [Y / 2]     Toggle Live AudioStream Synth", 36, 420, 13, LIGHTGRAY);
            DrawText("  [START / +] Play/Pause background.wav from SD card", 36, 438, 13, GOLD);
        EndDrawing();
    }

    if (bgMusicLoaded)
    {
        StopMusicStream(bgMusic);
        UnloadMusicStream(bgMusic);
    }
    StopAudioStream(stream);
    UnloadAudioStream(stream);
    UnloadSound(sndBeep);
    UnloadSound(sndChime);
    UnloadSound(sndBass);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
