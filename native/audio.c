#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include "platform.h"
#include "raylib.h"
#include "exports.h"
#define SUPPORT_FILEFORMAT_XM 0
#define SUPPORT_FILEFORMAT_MOD 0
#define SUPPORT_FILEFORMAT_QOA 0
#define SUPPORT_FILEFORMAT_FLAC 1
#include "config.h"

enum { RLB_AUDIO_OK, RLB_ALLOC, RLB_DECODE, RLB_FORMAT, RLB_LIMIT, RLB_BAD_AUDIO,
       RLB_IN_USE, RLB_DEVICE, RLB_THREAD, RLB_BUSY, RLB_ENCODE, RLB_POSITION, RLB_NOT_STARTED };
enum { MAX_SAMPLES = 32*1024*1024, MAX_ENCODED = 256*1024*1024 };
static bool rlb_silent;
static int rlb_stream_error;
typedef struct { void *data; size_t size; } EncodedWave;
static _Thread_local EncodedWave *exporting;

// AU-05: a single retry after rewind permits short loops, not a stalled decoder.
static bool rlb_decoder_progress(int frames, bool *retried)
{
    if (frames < 0 || (!frames && *retried)) {
        rlb_stream_error = RLB_DECODE;
        return false;
    }
    *retried = !frames;
    return true;
}

static bool capture_wave_text(const char *path, const char *text)
{
    if (!exporting) return SaveFileText(path, text);
    if (!text || !*text) return false;
    size_t size = strlen(text);
    exporting->data = malloc(size);
    if (!exporting->data) return false;
    memcpy(exporting->data, text, size);
    exporting->size = size;
    return true;
}

// Never enter the window's single-threaded diagnostic queue from an audio thread.
#undef TRACELOG
#define TRACELOG(level, ...) ((void)0)
// Silent opens may not probe physical devices. Real opens must not fall back to null.
#if defined(_WIN32)
#define RLB_AUDIO_BACKENDS ma_backend_wasapi, ma_backend_dsound, ma_backend_winmm
#else
#define RLB_AUDIO_BACKENDS ma_backend_pulseaudio, ma_backend_alsa
#endif
#define RLB_AUDIO_CONTEXT(config, context) \
    ma_context_init(rlb_silent ? (ma_backend[]){ma_backend_null} : (ma_backend[]){RLB_AUDIO_BACKENDS}, \
                    rlb_silent ? 1 : (ma_uint32)(sizeof((ma_backend[]){RLB_AUDIO_BACKENDS})/sizeof(ma_backend)), \
                    config, context)
#define SaveFileText capture_wave_text
// The validated identifier needs no path parsing or shared GetFileNameWithoutExt buffer.
#define GetFileNameWithoutExt(name) (exporting ? (name) : GetFileNameWithoutExt(name))
#include "raudio.c"
#undef GetFileNameWithoutExt
#undef RLB_AUDIO_CONTEXT
#undef SaveFileText
#include "compat/6.2/wave.inc"

typedef struct { Music music; unsigned char *bytes; } OwnedMusic;
_Static_assert(sizeof(Wave) == 24 && offsetof(Wave, data) == 16 && sizeof(EncodedWave) == 16, "check NativeWave");
_Static_assert(sizeof(AudioStream) == 32 && offsetof(AudioStream, sampleRate) == 16 &&
               sizeof(Sound) == 40 && offsetof(Sound, frameCount) == 32, "check NativeStream and NativeSound");
_Static_assert(sizeof(Music) == 56 && offsetof(Music, looping) == 36 && offsetof(Music, ctxType) == 40 &&
               offsetof(Music, ctxData) == 48 && sizeof(OwnedMusic) == 64, "check NativeMusic");
_Static_assert(AUDIO_DEVICE_CHANNELS == 2 && AUDIO_DEVICE_FORMAT == ma_format_f32, "sound update requires float stereo");

static bool audio_layout(unsigned rate, unsigned channels)
{
    return rate >= 8000 && rate <= 192000 && (channels == 1 || channels == 2);
}

// 6.2 truncates frame counts to u32 and multiplies by sample bits in WaveCopy.
// Check the decoder's original width before allocating the full PCM buffer.
static int inspect_audio(const unsigned char *bytes, size_t size, bool stream, const char **ext)
{
    if (size > MAX_ENCODED) return RLB_LIMIT;
    if (size < 12) return RLB_DECODE;
    unsigned rate, channels;
    uint64_t frames;
    if (!memcmp(bytes, "RIFF", 4) && !memcmp(bytes + 8, "WAVE", 4)) {
        *ext = ".wav";
        drwav wav;
        if (!drwav_init_memory(&wav, bytes, size, NULL)) return RLB_DECODE;
        rate = wav.sampleRate;
        channels = wav.channels;
        frames = wav.totalPCMFrameCount;
        drwav_uninit(&wav);
    } else if (!memcmp(bytes, "OggS", 4)) {
        *ext = ".ogg";
        stb_vorbis *ogg = stb_vorbis_open_memory(bytes, (int)size, NULL, NULL);
        if (!ogg) return RLB_DECODE;
        stb_vorbis_info info = stb_vorbis_get_info(ogg);
        rate = info.sample_rate;
        channels = info.channels;
        frames = stb_vorbis_stream_length_in_samples(ogg);
        stb_vorbis_close(ogg);
    } else if (!memcmp(bytes, "fLaC", 4)) {
        *ext = ".flac";
        drflac *flac = drflac_open_memory(bytes, size, NULL);
        if (!flac) return RLB_DECODE;
        rate = flac->sampleRate;
        channels = flac->channels;
        frames = flac->totalPCMFrameCount;
        drflac_close(flac);
    } else if (!memcmp(bytes, "ID3", 3) || (bytes[0] == 255 && (bytes[1] & 0xe0) == 0xe0)) {
        *ext = ".mp3";
        drmp3 mp3;
        if (!drmp3_init_memory(&mp3, bytes, size, NULL)) return RLB_DECODE;
        rate = mp3.sampleRate;
        channels = mp3.channels;
        frames = drmp3_get_pcm_frame_count(&mp3);
        drmp3_uninit(&mp3);
    } else return RLB_FORMAT;
    if (!frames) return RLB_DECODE;
    if (!audio_layout(rate, channels)) return RLB_FORMAT;
    if (frames > (stream? INT_MAX : MAX_SAMPLES/channels)) return RLB_LIMIT;
    return RLB_AUDIO_OK;
}

int rlb_wave_decode(Wave *out, const unsigned char *bytes, size_t size)
{
    const char *ext;
    int error = inspect_audio(bytes, size, false, &ext);
    if (error) return error;
    Wave wave = LoadWaveFromMemory(ext, bytes, (int)size);
    if (!IsWaveValid(wave) || !audio_layout(wave.sampleRate, wave.channels) || wave.frameCount > MAX_SAMPLES/wave.channels) {
        UnloadWave(wave);
        return RLB_DECODE;
    }
    *out = wave;
    return RLB_AUDIO_OK;
}

static bool normalized_samples(const float *data, size_t n)
{
    for (size_t i = 0; i < n; ++i) if (!(data[i] >= -1 && data[i] <= 1)) return false;
    return true;
}

int rlb_wave_samples_new(Wave *out, unsigned rate, unsigned channels, const float *samples, size_t count)
{
    if (!audio_layout(rate, channels) || !count || count%channels) return RLB_BAD_AUDIO;
    if (count > MAX_SAMPLES) return RLB_LIMIT;
    if (!normalized_samples(samples, count)) return RLB_BAD_AUDIO;
    Wave input = { count/channels, rate, 32, channels, (void *)samples };
    *out = WaveCopy(input);
    return out->data? RLB_AUDIO_OK : RLB_ALLOC;
}

void rlb_wave_close(const Wave *wave) { UnloadWave(*wave); }

int rlb_wave_copy(const Wave *wave, Wave *out)
{
    *out = WaveCopy(*wave);
    return out->data? RLB_AUDIO_OK : RLB_ALLOC;
}

int rlb_wave_crop(Wave *wave, int start, int end)
{
    if (start < 0 || start >= end || (unsigned)end > wave->frameCount) return RLB_BAD_AUDIO;
    if (!start && (unsigned)end == wave->frameCount) return RLB_AUDIO_OK;
    WaveCrop(wave, start, end);
    return wave->frameCount == (unsigned)(end - start)? RLB_AUDIO_OK : RLB_ALLOC;
}

static bool fits_conversion(const Wave *wave, unsigned rate, unsigned channels)
{
    return ((uint64_t)wave->frameCount*rate + wave->sampleRate - 1)/wave->sampleRate <= MAX_SAMPLES/channels;
}

int rlb_wave_format(Wave *wave, unsigned rate, unsigned bits, unsigned channels)
{
    if (!audio_layout(rate, channels) || (bits != 8 && bits != 16 && bits != 32)) return RLB_BAD_AUDIO;
    if (!fits_conversion(wave, rate, channels)) return RLB_LIMIT;
    if (rate != wave->sampleRate || bits != wave->sampleSize || channels != wave->channels) {
        WaveFormat(wave, rate, bits, channels);
        if (rate != wave->sampleRate || bits != wave->sampleSize || channels != wave->channels) return RLB_ALLOC;
    }
    return RLB_AUDIO_OK;
}

int rlb_wave_samples(const Wave *wave, float *out, size_t count)
{
    size_t needed = wave->frameCount*wave->channels;
    if (count < needed) return RLB_BAD_AUDIO;
    float *samples = LoadWaveSamples(*wave);
    if (!samples) return RLB_ALLOC;
    memcpy(out, samples, needed*sizeof(float));
    UnloadWaveSamples(samples);
    return RLB_AUDIO_OK;
}

int rlb_wave_encode(const Wave *wave, const char *name, EncodedWave *out)
{
    if (!*name) return rlb_compat_wav(*wave, out) ? RLB_AUDIO_OK : RLB_ENCODE;
    if (!rlb_export_identifier(name)) return RLB_BAD_AUDIO;
    if ((uint64_t)wave->frameCount*wave->channels*(wave->sampleSize/8) > 16*1024*1024) return RLB_LIMIT;
    ExportLocale locale;
    if (!rlb_export_begin(&locale)) return RLB_ALLOC;
    exporting = out;
    bool ok = ExportWaveAsCode(*wave, name);
    exporting = NULL;
    rlb_export_end(locale);
    return ok? RLB_AUDIO_OK : RLB_ENCODE;
}

void rlb_wave_take(const EncodedWave *src, unsigned char *out, size_t n)
{
    if (n >= src->size) memcpy(out, src->data, src->size);
    free(src->data);
}

int rlb_audio_open(bool silent, unsigned *rate)
{
    if (!rlb_main_thread()) return RLB_THREAD;
    if (IsAudioDeviceReady()) return RLB_IN_USE;
    rlb_silent = silent;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return RLB_DEVICE;
    *rate = AUDIO.System.device.sampleRate;
    SetAudioStreamBufferSizeDefault(0);
    return RLB_AUDIO_OK;
}

typedef struct { float left, right; } StereoPeaks;
static StereoPeaks peaks;

// Raylib calls both processors under AUDIO.System.lock on the device thread.
static void measure_peaks(void *buffer, unsigned frames)
{
    const float *samples = buffer;
    for (unsigned i = 0; i < frames; ++i) {
        float l = fabsf(samples[2*i]), r = fabsf(samples[2*i + 1]);
        if (l > peaks.left) peaks.left = l;
        if (r > peaks.right) peaks.right = r;
    }
}

static void fold_mono(void *buffer, unsigned frames)
{
    float *samples = buffer;
    for (unsigned i = 0; i < frames; ++i) {
        float average = 0.5f*(samples[2*i] + samples[2*i + 1]);
        samples[2*i] = samples[2*i + 1] = average;
    }
}

static bool attached(rAudioProcessor *head, AudioCallback callback)
{
    for (rAudioProcessor *p = head; p; p = p->next) if (p->process == callback) return true;
    return false;
}

void rlb_audio_peaks(StereoPeaks *out)
{
    ma_mutex_lock(&AUDIO.System.lock);
    *out = peaks;
    peaks = (StereoPeaks){0};
    ma_mutex_unlock(&AUDIO.System.lock);
}

int rlb_audio_meter(bool enabled)
{
    if (enabled) {
        if (attached(AUDIO.mixedProcessor, measure_peaks)) return RLB_AUDIO_OK;
        AttachAudioMixedProcessor(measure_peaks);
        if (!attached(AUDIO.mixedProcessor, measure_peaks)) return RLB_ALLOC;
    } else {
        DetachAudioMixedProcessor(measure_peaks);
        peaks = (StereoPeaks){0};
    }
    return RLB_AUDIO_OK;
}

void rlb_audio_close(void)
{
    rlb_audio_meter(false);
    CloseAudioDevice();
}

int rlb_audio_mono(const AudioStream *stream, bool enabled)
{
    if (enabled) {
        if (attached(stream->buffer->processor, fold_mono)) return RLB_AUDIO_OK;
        AttachAudioStreamProcessor(*stream, fold_mono);
        if (!attached(stream->buffer->processor, fold_mono)) return RLB_ALLOC;
    } else DetachAudioStreamProcessor(*stream, fold_mono);
    return RLB_AUDIO_OK;
}

int rlb_sound_new(const Wave *wave, Sound *out)
{
    if (!fits_conversion(wave, AUDIO.System.device.sampleRate, AUDIO_DEVICE_CHANNELS)) return RLB_LIMIT;
    *out = LoadSoundFromWave(*wave);
    return IsSoundValid(*out)? RLB_AUDIO_OK : RLB_ALLOC;
}

int rlb_sound_alias(const Sound *sound, Sound *out)
{
    *out = LoadSoundAlias(*sound);
    return IsSoundValid(*out)? RLB_AUDIO_OK : RLB_ALLOC;
}

void rlb_sound_close(const Sound *sound) { rlb_audio_mono(&sound->stream, false); UnloadSound(*sound); }
void rlb_alias_close(const Sound *sound) { rlb_audio_mono(&sound->stream, false); UnloadSoundAlias(*sound); }

int rlb_sound_update(const Sound *sound, const float *data, size_t n)
{
    if (n != (size_t)sound->frameCount*2 || !normalized_samples(data, n)) return RLB_BAD_AUDIO;
    UpdateSound(*sound, data, sound->frameCount);
    return RLB_AUDIO_OK;
}

int rlb_music_open(OwnedMusic *out, const unsigned char *bytes, size_t size)
{
    const char *ext;
    int error = inspect_audio(bytes, size, true, &ext);
    if (error) return error;
    unsigned char *copy = malloc(size);
    if (!copy) return RLB_ALLOC;
    memcpy(copy, bytes, size);
    Music m = LoadMusicStreamFromMemory(ext, copy, (int)size);
    if (!IsMusicValid(m) || !IsAudioStreamValid(m.stream) || m.frameCount > INT_MAX) {
        error = m.ctxData && !m.stream.buffer? RLB_ALLOC : RLB_DECODE;
        UnloadMusicStream(m);
        free(copy);
        return error;
    }
    *out = (OwnedMusic){ m, copy };
    return RLB_AUDIO_OK;
}

void rlb_music_close(const OwnedMusic *src)
{
    rlb_audio_mono(&src->music.stream, false);
    UnloadMusicStream(src->music);
    free(src->bytes);
}

void rlb_music_play(const OwnedMusic *src)
{
    StopMusicStream(src->music);
    PlayMusicStream(src->music);
}

int rlb_music_seek(const OwnedMusic *src, float seconds)
{
    Music m = src->music;
    if (!(seconds >= 0 && seconds*m.stream.sampleRate < m.frameCount)) return RLB_POSITION;
    ma_mutex_lock(&AUDIO.System.lock);
    bool started = m.stream.buffer->playing;
    ma_mutex_unlock(&AUDIO.System.lock);
    if (!started) return RLB_POSITION;
    rlb_stream_error = 0;
    SeekMusicStream(m, seconds);
    if (rlb_stream_error) StopMusicStream(m);
    return rlb_stream_error;
}

int rlb_music_update(const OwnedMusic *src)
{
    rlb_stream_error = 0;
    UpdateMusicStream(src->music);
    if (rlb_stream_error) StopMusicStream(src->music);
    return rlb_stream_error;
}

float rlb_music_length(const OwnedMusic *src) { return GetMusicTimeLength(src->music); }
float rlb_music_time(const OwnedMusic *src) { return GetMusicTimePlayed(src->music); }

int rlb_stream_open(AudioStream *out, unsigned rate, unsigned channels, unsigned *capacity)
{
    if (!audio_layout(rate, channels)) return RLB_BAD_AUDIO;
    *out = LoadAudioStream(rate, 32, channels);
    if (!IsAudioStreamValid(*out)) return RLB_ALLOC;
    *capacity = out->buffer->sizeInFrames/2;
    return RLB_AUDIO_OK;
}

void rlb_stream_close(const AudioStream *stream) { rlb_audio_mono(stream, false); UnloadAudioStream(*stream); }
bool rlb_stream_processed(const AudioStream *stream) { return IsAudioStreamProcessed(*stream); }

int rlb_stream_update(const AudioStream *stream, const float *data, size_t n)
{
    if (!n || n%stream->channels || n/stream->channels > stream->buffer->sizeInFrames/2 || !normalized_samples(data, n)) return RLB_BAD_AUDIO;
    ma_mutex_lock(&AUDIO.System.lock);
    bool started = stream->buffer->playing;
    ma_mutex_unlock(&AUDIO.System.lock);
    if (!started) return RLB_NOT_STARTED;
    if (!IsAudioStreamProcessed(*stream)) return RLB_BUSY;
    UpdateAudioStream(*stream, data, (int)(n/stream->channels));
    return RLB_AUDIO_OK;
}

void rlb_sound_play(const Sound *voice) { PlaySound(*voice); }
void rlb_sound_pause(const Sound *voice) { PauseSound(*voice); }
void rlb_sound_resume(const Sound *voice) { ResumeSound(*voice); }
void rlb_sound_stop(const Sound *voice) { StopSound(*voice); }
bool rlb_sound_playing(const Sound *voice) { return IsSoundPlaying(*voice); }
void rlb_sound_volume(const Sound *voice, float value) { SetSoundVolume(*voice, value); }
void rlb_sound_pitch(const Sound *voice, float value) { SetSoundPitch(*voice, value); }
void rlb_sound_pan(const Sound *voice, float value) { SetSoundPan(*voice, value); }

void rlb_music_pause(const OwnedMusic *voice) { PauseMusicStream(voice->music); }
void rlb_music_resume(const OwnedMusic *voice) { ResumeMusicStream(voice->music); }
void rlb_music_stop(const OwnedMusic *voice) { StopMusicStream(voice->music); }
bool rlb_music_playing(const OwnedMusic *voice) { return IsMusicStreamPlaying(voice->music); }
void rlb_music_volume(const OwnedMusic *voice, float value) { SetMusicVolume(voice->music, value); }
void rlb_music_pitch(const OwnedMusic *voice, float value) { SetMusicPitch(voice->music, value); }
void rlb_music_pan(const OwnedMusic *voice, float value) { SetMusicPan(voice->music, value); }

void rlb_stream_play(const AudioStream *voice) { PlayAudioStream(*voice); }
void rlb_stream_pause(const AudioStream *voice) { PauseAudioStream(*voice); }
void rlb_stream_resume(const AudioStream *voice) { ResumeAudioStream(*voice); }
void rlb_stream_stop(const AudioStream *voice) { StopAudioStream(*voice); }
bool rlb_stream_playing(const AudioStream *voice) { return IsAudioStreamPlaying(*voice); }
void rlb_stream_volume(const AudioStream *voice, float value) { SetAudioStreamVolume(*voice, value); }
void rlb_stream_pitch(const AudioStream *voice, float value) { SetAudioStreamPitch(*voice, value); }
void rlb_stream_pan(const AudioStream *voice, float value) { SetAudioStreamPan(*voice, value); }
