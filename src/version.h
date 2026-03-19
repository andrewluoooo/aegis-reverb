#pragma once

// ---------------------------------------------------------------------------
// AegisReverb — version & plugin metadata
// ---------------------------------------------------------------------------

#define AEGIS_REVERB_VERSION_MAJOR 1
#define AEGIS_REVERB_VERSION_MINOR 0
#define AEGIS_REVERB_VERSION_PATCH 0

#define AEGIS_REVERB_VERSION_STRING "1.0.0"

// Plugin name shown in the host
#define AEGIS_REVERB_NAME        "AegisReverb"
#define AEGIS_REVERB_VENDOR      "AegisAudio"
#define AEGIS_REVERB_URL         "https://aegisaudio.com"
#define AEGIS_REVERB_EMAIL       "support@aegisaudio.com"

// ---------------------------------------------------------------------------
// Unique IDs — MUST be unique per plugin and controller.
// Generate fresh GUIDs before shipping (e.g. https://www.guidgenerator.com/).
// Format: 0xAABBCCDD, 0xEEFF0011, 0x22334455, 0x66778899
// ---------------------------------------------------------------------------

// Processor UID
static const Steinberg::FUID AegisReverbProcessorUID(
    0xA3F1C820, 0x5D4B11ED, 0xBF420242, 0xAC130002);

// Controller UID
static const Steinberg::FUID AegisReverbControllerUID(
    0xB9E07431, 0x6C5A11ED, 0xBF420242, 0xAC130002);
