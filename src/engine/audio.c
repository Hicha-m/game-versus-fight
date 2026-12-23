#include <math.h>
#include "engine_internal.h"

#define SAMPLE_RATE 24000
#define SAMPLES_PER_CHUNK 600
#define MAX_QUEUED_SAMPLES 2400
#define SAMPLES_PER_NOTE 12000
#define PHASE_PERIOD 240000
#define EFFECT_LENGTH 3600
#define DEATH_FREQUENCY 110.0f
#define CLASH_FREQUENCY 660.0f
#define MELODY_GAIN 0.06f
#define EFFECT_GAIN 0.22f
#define TWO_PI 6.2831853f

static const f32 melody_notes[] = {220, 261.63f, 329.63f, 293.66f, 220, 196, 246.94f, 293.66f};

void engine_audio_start(Engine *engine)
{
    SDL_AudioSpec spec = {.format = SDL_AUDIO_F32, .channels = 1, .freq = SAMPLE_RATE};
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return;
    engine->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (engine->audio)
        SDL_ResumeAudioStreamDevice(engine->audio);
}

static f32 sine_wave(u64 sample_index, f32 frequency)
{
    return sinf((f32)(sample_index % PHASE_PERIOD) * frequency * TWO_PI / SAMPLE_RATE);
}

static f32 next_melody_sample(u64 sample_index)
{
    i32 note_count = (i32)(sizeof(melody_notes) / sizeof(melody_notes[0]));
    f32 note_progress = (f32)(sample_index % SAMPLES_PER_NOTE) / SAMPLES_PER_NOTE;
    f32 frequency = melody_notes[(sample_index / SAMPLES_PER_NOTE) % note_count];
    return sine_wave(sample_index, frequency) * (1.0f - note_progress) * MELODY_GAIN;
}

static f32 next_effect_sample(Engine *engine, u64 sample_index)
{
    if (engine->effect_samples <= 0)
        return 0;
    f32 envelope = (f32)engine->effect_samples-- / EFFECT_LENGTH;
    return sine_wave(sample_index, engine->effect_frequency) * envelope * EFFECT_GAIN;
}

void engine_audio_update(Engine *engine, f32 master, f32 music, f32 effects, bool playing,
                         u32 events)
{
    if (!engine || !engine->audio)
        return;
    if (events)
    {
        engine->effect_samples = EFFECT_LENGTH;
        engine->effect_frequency = events & AUDIO_EVENT_DEATH ? DEATH_FREQUENCY : CLASH_FREQUENCY;
    }
    if (SDL_GetAudioStreamQueued(engine->audio) >= MAX_QUEUED_SAMPLES * (i32)sizeof(f32))
        return;

    f32 samples[SAMPLES_PER_CHUNK];
    for (i32 i = 0; i < SAMPLES_PER_CHUNK; i++)
    {
        u64 sample_index = engine->audio_sample++;
        f32 melody = playing ? next_melody_sample(sample_index) * music : 0;
        f32 effect = next_effect_sample(engine, sample_index) * effects;
        samples[i] = (melody + effect) * master;
    }
    SDL_PutAudioStreamData(engine->audio, samples, sizeof(samples));
}
