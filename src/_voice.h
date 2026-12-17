#pragma once
// > MODULE: VOICE
// Dictation into a text field: PipeWire's pw-record takes the microphone, then
// whisper.cpp writes what was said, on this computer (nothing is sent
// anywhere). Both run as KC_Proc, never blocking a frame. run/build-voice.sh
// installs whisper.cpp and its model once, apart from the project and shared by
// every checkout and ship: ~/.local/share/kairos-commander/voice (XDG_DATA_HOME).
// KC_VOICE is another
// directory with them (the tests' stand-ins, with a `record` in place of
// pw-record).
#include "_session.h"

#define KC_VOICE_MAX_S      180     // A forgotten microphone closes
// Is anybody heard? SteamOS's noise filter gives digital silence for what it
// does not take for a near voice, and whisper.cpp makes words up from silence
#define KC_VOICE_RATE       16000
#define KC_VOICE_BLOCK      (KC_VOICE_RATE / 10)
#define KC_VOICE_LOUD       16      // Of 32768, the RMS of a block with sound (-66 dB)
#define KC_VOICE_SKIP       3       // Blocks at the start: the microphone's click as it opens
#define KC_VOICE_HEARD      2       // Blocks with sound that are worth writing

typedef enum {
    EKC_Voice_Idle,
    EKC_Voice_Recording,
    EKC_Voice_Closing,          // The recorder ends its file
    EKC_Voice_Writing           // whisper.cpp works
} EKC_Voice;

typedef struct {
    EKC_Voice   state;
    KC_Proc     proc;
    double      started;
    long        heard_at;               // How much of the recording was listened to, in bytes
    int         blocks;                 // Of a tenth of a second
    int         loud;                   // Those with sound
    int         quiet;                  // Without it since the last one that had
    char        file[KC_PATH_MAX];      // The recording; its text is file.txt
    char        *target;                // The field: what is said goes at its end
    size_t      target_size;
    char        error[256];             // Why the last one gave nothing, empty if it did
} KC_Voice;

// > INDEX
bool    KC_VoiceInstalled(void);
bool    KC_VoiceStart(KC_Voice *voice, char *target, size_t size, double now);
void    KC_VoiceStop(KC_Voice *voice);                  // Enough: write it
void    KC_VoiceCancel(KC_Voice *voice);                // Forget it
bool    KC_VoicePoll(KC_Voice *voice, double now);      // True once when it ends: text in the field, or an error

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL
static void KC_VoicePath(const char *name, char *out, size_t size)
{
    const char *directory = getenv("KC_VOICE"), *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (directory != NULL && directory[0])  snprintf(out, size, "%s/%s", directory, name);
    else if (data != NULL && data[0] == '/') snprintf(out, size, "%s/kairos-commander/voice/%s", data, name);
    else                                    snprintf(out, size, "%s/.local/share/kairos-commander/voice/%s", home != NULL ? home : "", name);
}

bool KC_VoiceInstalled(void)
{
    char whisper[KC_PATH_MAX], model[KC_PATH_MAX];
    KC_VoicePath("whisper-cli", whisper, sizeof(whisper));
    KC_VoicePath("model.bin", model, sizeof(model));
    return access(whisper, X_OK) == 0 && access(model, R_OK) == 0;
}

// The level of what was recorded since the last time
static void KC_VoiceListen(KC_Voice *voice)
{
    FILE *file = fopen(voice->file, "rb");
    if (file == NULL) return;
    int16_t block[KC_VOICE_BLOCK];
    if (voice->heard_at == 0) voice->heard_at = 44;     // The WAV header
    if (fseek(file, voice->heard_at, SEEK_SET) == 0) {
        while (fread(block, sizeof(block), 1, file) == 1) {
            double sum = 0;
            for (int i = 0; i < KC_VOICE_BLOCK; i++) sum += (double)block[i] * block[i];
            voice->heard_at += (long)sizeof(block);
            if (voice->blocks++ < KC_VOICE_SKIP) continue;
            bool loud       = sum > (double)KC_VOICE_LOUD * KC_VOICE_LOUD * KC_VOICE_BLOCK;
            voice->loud    += loud;
            voice->quiet    = loud ? 0 : voice->quiet + 1;
        }
    }
    fclose(file);
}

static void KC_VoiceEnd(KC_Voice *voice)
{
    char text[KC_PATH_MAX + 8];
    KC_ProcFree(&voice->proc);
    snprintf(text, sizeof(text), "%s.txt", voice->file);
    unlink(voice->file);
    unlink(text);
    voice->state = EKC_Voice_Idle;
}

bool KC_VoiceStart(KC_Voice *voice, char *target, size_t size, double now)
{
    if (voice->state != EKC_Voice_Idle) return false;
    voice->error[0] = '\0';
    if (!KC_VoiceInstalled()) {
        snprintf(voice->error, sizeof(voice->error), "Voice is not installed: run sh run/build-voice.sh");
        return false;
    }
    // In the user's own runtime directory, when there is one; only they read it
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    snprintf(voice->file, sizeof(voice->file), "%s/kairos-voice-XXXXXX.wav", runtime != NULL && runtime[0] == '/' ? runtime : "/tmp");
    int fd = mkstemps(voice->file, 4);
    if (fd < 0) {
        snprintf(voice->error, sizeof(voice->error), "Cannot write the recording");
        return false;
    }
    close(fd);
    char recorder[KC_PATH_MAX];
    KC_VoicePath("record", recorder, sizeof(recorder));
    if (access(recorder, X_OK) != 0) snprintf(recorder, sizeof(recorder), "pw-record");
    char *argv[] = { recorder, "--rate", "16000", "--channels", "1", "--format", "s16", voice->file, NULL };
    if (!KC_ProcStart(&voice->proc, NULL, argv)) {
        snprintf(voice->error, sizeof(voice->error), "Cannot record");
        KC_VoiceEnd(voice);
        return false;
    }
    voice->target       = target;
    voice->target_size  = size;
    voice->started      = now;
    voice->heard_at     = 0;
    voice->blocks       = voice->loud = voice->quiet = 0;
    voice->state        = EKC_Voice_Recording;
    return true;
}

void KC_VoiceStop(KC_Voice *voice)
{
    if (voice->state != EKC_Voice_Recording) return;
    if (voice->proc.running) kill(voice->proc.pid, SIGINT);
    voice->state = EKC_Voice_Closing;
}

void KC_VoiceCancel(KC_Voice *voice)
{
    if (voice->state != EKC_Voice_Idle) KC_VoiceEnd(voice);
}

// What whisper.cpp wrote, in one line, at the end of the field
static bool KC_VoiceTake(KC_Voice *voice)
{
    char path[KC_PATH_MAX + 8], said[8192];
    snprintf(path, sizeof(path), "%s.txt", voice->file);
    FILE *file = fopen(path, "r");
    if (file == NULL) return false;
    size_t length = fread(said, 1, sizeof(said) - 1, file), at = 0;
    fclose(file);
    for (size_t i = 0; i < length; i++) {
        bool space = said[i] == ' ' || said[i] == '\n' || said[i] == '\r' || said[i] == '\t';
        if (space && (at == 0 || said[at - 1] == ' ')) continue;
        said[at++] = space ? ' ' : said[i];
    }
    while (at > 0 && said[at - 1] == ' ') at--;
    // "[BLANK_AUDIO]", "(music)": nothing was said
    if (at == 0 || (said[0] == '[' && said[at - 1] == ']') || (said[0] == '(' && said[at - 1] == ')')) return false;
    size_t used = strlen(voice->target), room = voice->target_size - used - 1;
    bool gap = used > 0 && voice->target[used - 1] != ' ' && voice->target[used - 1] != '\n';
    if (room <= (size_t)gap) return false;
    if (gap) { voice->target[used++] = ' '; room--; }
    if (at > room) {
        at = room;
        while (at > 0 && ((unsigned char)said[at] & 0xC0) == 0x80) at--;    // Not half a character
    }
    memcpy(voice->target + used, said, at);
    voice->target[used + at] = '\0';
    return true;
}

// The recording is closed: whisper.cpp writes it
static bool KC_VoiceWrite(KC_Voice *voice)
{
    struct stat info;
    if (stat(voice->file, &info) != 0 || info.st_size < 8000) {     // A quarter of a second
        snprintf(voice->error, sizeof(voice->error), "Nothing recorded");
        return false;
    }
    KC_VoiceListen(voice);
    if (voice->loud < KC_VOICE_HEARD) {
        snprintf(voice->error, sizeof(voice->error), "Not heard: speak nearer, or use another microphone");
        return false;
    }
    char whisper[KC_PATH_MAX], model[KC_PATH_MAX];
    KC_VoicePath("whisper-cli", whisper, sizeof(whisper));
    KC_VoicePath("model.bin", model, sizeof(model));
    // whisper.cpp always works on 30 s (1500): only what was said and some
    // more takes a third less and writes the same
    char context[16];
    long wanted = (long)info.st_size / (2 * KC_VOICE_RATE) * 50 + 512;
    snprintf(context, sizeof(context), "%ld", wanted < 1500 ? wanted : 0);
    // In the language spoken, without sound effects, the text to file.txt
    char *argv[] = { whisper, "-m", model, "-f", voice->file, "-l", "auto", "-t", "4", "-nt", "-np", "-sns", "-ac", context, "-otxt", "-of", voice->file, NULL };
    KC_ProcFree(&voice->proc);
    if (!KC_ProcStart(&voice->proc, NULL, argv)) {
        snprintf(voice->error, sizeof(voice->error), "Cannot start whisper-cli");
        return false;
    }
    voice->state = EKC_Voice_Writing;
    return true;
}

bool KC_VoicePoll(KC_Voice *voice, double now)
{
    if (voice->state == EKC_Voice_Idle) return false;
    if (voice->state == EKC_Voice_Recording && now - voice->started > KC_VOICE_MAX_S) KC_VoiceStop(voice);
    if (voice->state == EKC_Voice_Recording) KC_VoiceListen(voice);
    if (!KC_ProcPoll(&voice->proc)) return false;
    int status = voice->proc.exit_status;
    if (voice->state == EKC_Voice_Closing && KC_VoiceWrite(voice)) return false;
    if (voice->state == EKC_Voice_Recording)
        snprintf(voice->error, sizeof(voice->error), "The microphone does not record (pw-record: %d)", status);
    else if (voice->state == EKC_Voice_Writing && status != 0)
        snprintf(voice->error, sizeof(voice->error), "whisper-cli failed (%d)", status);
    else if (voice->state == EKC_Voice_Writing && !KC_VoiceTake(voice))
        snprintf(voice->error, sizeof(voice->error), "Nothing understood: try again");
    KC_VoiceEnd(voice);
    return true;
}
#endif
// < MODULE: VOICE
