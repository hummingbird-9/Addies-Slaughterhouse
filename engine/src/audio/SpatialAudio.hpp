// HummingbirdSRC - Web Audio 3D spatial sound
#pragma once
#include "../core/Math.hpp"
#include <string>

namespace hb {

// Spatial audio built on the browser Web Audio API (driven from C++ through
// EM_JS). Every sound can be placed in the world: a PannerNode with HRTF
// panning and inverse distance roll-off is driven by the camera listener.
// Sounds are synthesised (tone, noise burst, mechanical hum, chain creak,
// room tone, voice blip) or decoded from URL buffers (PlaySoundAt).
class SpatialAudio {
public:
    enum SynthKind : int {
        Tone = 0,       // square UI tone
        NoiseBurst = 1, // filtered noise: footsteps, impacts
        Hum = 2,        // low mechanical hum loop
        Creak = 3,      // metal chain / hook creak
        RoomTone = 4,   // filtered noise room tone loop
        VoiceBlip = 5   // short triangle chirp for dialogue
    };

    void Init();
    void Resume();
    void UpdateListener(const Vec3& position, const Vec3& forward, const Vec3& up);

    // Plays a synthesised sound. With `spatial` the sound is positioned in 3D.
    int PlaySynth(int kind, float frequency, float duration, bool spatial, const Vec3& position, float volume,
                  bool loop = false, float refDistance = 1.4f, float maxDistance = 30.0f);
    int PlayToneAt(float freq, float duration, const Vec3& position, float volume = 0.5f, int kind = Tone);
    int Play2D(int kind, float frequency, float duration, float volume, bool loop = false);

    // Decodes (and caches) an audio file URL and plays it spatially.
    int PlaySoundAt(const char* url, const Vec3& position, float volume = 0.7f, bool loop = false,
                    float refDistance = 1.5f, float maxDistance = 32.0f);

    void SetPosition(int handle, const Vec3& position);
    void Stop(int handle);
};

} // namespace hb
