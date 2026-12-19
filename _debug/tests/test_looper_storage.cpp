// Exercise the firmware storage state machine against files in a disposable directory.
#include "apps/looper/engine.h"
#include "src/toern_pattern_slots.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

using namespace looper;
namespace fs = std::filesystem;
float ToernWsola::weights[ToernWsola::Hop];
constexpr int FILE_WRITE_BEGIN = 1;
#define FLASHMEM
#define DMAMEM

static bool corruptNextRead;
struct File {
    std::shared_ptr<FILE> handle;
    explicit operator bool() const { return bool(handle); }
    void close() { handle.reset(); }
    int read(void *bytes, size_t count) {
        size_t n = fread(bytes, 1, count, handle.get());
        if (corruptNextRead && n) {
            static_cast<char *>(bytes)[0] ^= 1;
            corruptNextRead = false;
        }
        return n;
    }
    size_t write(const void *bytes, size_t count) { return fwrite(bytes, 1, count, handle.get()); }
    size_t size() {
        auto position = ftell(handle.get());
        fseek(handle.get(), 0, SEEK_END);
        auto length = ftell(handle.get());
        fseek(handle.get(), position, SEEK_SET);
        return length;
    }
    bool truncate() { return ftruncate(fileno(handle.get()), 0) == 0; }
};
struct {
    std::string rejectInstall;
    File open(const char *path, int mode = 0) {
        FILE *f = fopen(path, mode ? (exists(path) ? "r+b" : "w+b") : "rb");
        return f ? File{std::shared_ptr<FILE>(f, fclose)} : File{};
    }
    bool exists(const char *path) { return fs::exists(path); }
    bool mkdir(const char *path) { return fs::create_directory(path); }
    bool remove(const char *path) { return fs::remove(path); }
    bool rename(const char *oldPath, const char *newPath) {
        if (oldPath == rejectInstall || exists(newPath)) return false;
        return std::rename(oldPath, newPath) == 0;
    }
} SD;
constexpr int APP_PATTERN_STEPS = 16, APP_PATTERN_ROWS = 16;
struct Guard {};
void yield() {}
struct { struct { unsigned channel; } grid[17][17]; } pattern;
auto &appPattern() { return pattern; }
uint8_t voice[Tracks]{}, gridBase[Tracks]{}, gridRepeats[Tracks]{};
bool recoveryOnly;
static int16_t pcm[Pages][Page];
Engine *engine;
#include "apps/looper/kit.h"

static std::vector<char> bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), {}};
}
static void flushTrack() {
    for (unsigned n = 0; saved[0] != engine->tracks[0].revision && !storeError; ++n) {
        assert(n < 20000);
        serviceKit();
    }
}
static void capture(int16_t value) {
    engine->countIn = false;  // Start storage fixtures on the first beat.
    assert(engine->arm(0, 16, 120));
    engine->step(1, 120);
    int16_t input[128];
    std::fill_n(input, 128, value);
    for (int step = 1; step <= 16; ++step) {
        for (int block = 0; block < 3; ++block)
            engine->capture(input, 128);
        engine->step(1 + step % 16, 120);
    }
    engine->stop();
}
int main() {
    // All files created by this test belong to its own empty directory.
    assert(fs::is_empty(fs::current_path()));
    Engine first(pcm);
    engine = &first;
    assert(!openKit(false) && fs::is_empty(fs::current_path()));
    fs::create_directory("99");
    assert(!openKit() && !fs::exists("looper.id"));
    fs::remove("99");
    std::ofstream("99-B.txt") << "existing pattern";
    assert(!openKit() && !fs::exists("looper.id"));
    fs::remove("99-B.txt");
    fs::create_directories("kits/99");
    assert(!openKit() && !fs::exists("looper.id"));
    fs::remove("kits/99");
    SD.rejectInstall = "looper.tmp";
    assert(!openKit() && !fs::exists("looper.id"));
    SD.rejectInstall.clear();
    assert(openKit(false) && !fs::exists("looper.id"));
    assert(openKit() && kit == 99 && openKit(false) && restoreTracks());
    for (int i = 0; i < Tracks; ++i) assert(voice[i] == 5 + i);
    const fs::path folder = "kits/99";
    capture(310);
    flushTrack();
    assert(!storeError);
    auto original = bytes(folder / "5.wav");
    capture(940);
    SD.rejectInstall = "kits/99/5.loop-next";
    flushTrack();
    assert(storeError && bytes(folder / "5.wav") == original && disk[0].generation == 1);
    auto replacement = bytes(folder / "5.loop-next");
    assert(replacement != original);
    serviceKit();
    assert(storeError && bytes(folder / "5.loop-next") == replacement);
    SD.rejectInstall.clear();
    storeError = false;  // A new Stop.
    flushTrack();
    assert(!storeError && bytes(folder / "5.wav") == replacement);
    assert(!fs::exists(folder / "B5-1.wav"));

    // Mimic the field failure: advertised size matches but the take starts with
    // unrelated data. Only the numbered WAV is eligible to restore active PCM.
    char assetPath[64];
    audioPath(assetPath, 0, disk[0].active.file);
    std::fstream damaged(assetPath, std::ios::in | std::ios::out | std::ios::binary);
    damaged.write("BAD!", 4);
    damaged.close();
    Engine reboot(pcm);
    engine = &reboot;
    std::fill_n(saved, Tracks, 0);
    assert(restoreTracks());
    auto &t = reboot.tracks[0];
    assert(reboot.sample(t.current, 1100) == 940 && reboot.sample(t.previous, 1100) == 310);
    assert(!reboot.clips[t.current].fileId);
    assert(recoveryOnly);
    ++t.revision;
    serviceKit();
    assert(writing == -1 && bytes(assetPath)[0] == 'B' && bytes(folder / "5.wav") == replacement);
    // Stand in for a backup restored onto a fresh card before the next test.
    fs::copy_file(folder / "5.wav", assetPath, fs::copy_options::overwrite_existing);
    recoveryOnly = false;
    Engine recovered(pcm);
    engine = &recovered;
    assert(restoreTracks() && !recoveryOnly);

    // Interrupt a publish after the previous WAV is parked. The next Stop
    // must rebuild the numbered file even when the take ID is unchanged.
    char interrupted[64];
    backupPath(interrupted, voice[0], disk[0].generation);
    fs::rename(folder / "5.wav", interrupted);
    Engine interruptedBoot(pcm);
    engine = &interruptedBoot;
    std::fill_n(saved, Tracks, 0);
    assert(restoreTracks() && !recoveryOnly);
    flushTrack();
    assert(!storeError && bytes(folder / "5.wav") == replacement);

    capture(2100);
    while (io != Io::VerifyAsset) {
        serviceKit();
        assert(!storeError);
    }
    // A readback mismatch must keep the previous manifest and numbered WAV.
    corruptNextRead = true;
    auto generation = disk[0].generation;
    flushTrack();
    assert(storeError && disk[0].generation == generation && bytes(folder / "5.wav") == replacement);
    char manifest[64];
    trackPath(manifest, 0, (disk[0].generation & 1) ? 'A' : 'B');
    TrackFile legacy = disk[0];
    legacy.voice = 1;
    legacy.checksum = hashBytes(&legacy, offsetof(TrackFile, checksum));
    assert(writeBlob(manifest, &legacy, sizeof(legacy)));
    fs::copy_file(folder / "5.wav", folder / "1.wav");
    pattern.grid[1][2].channel = 1;
    pattern.grid[1][3].channel = 2;
    Engine upgraded(pcm);
    engine = &upgraded;
    std::fill_n(saved, Tracks, 0);
    storeError = false;
    assert(restoreTracks() && remappedTracks && voice[0] == 5);
    assert(pattern.grid[1][2].channel == 5 && pattern.grid[1][3].channel == 2);
    flushTrack();
    assert(disk[0].voice == 5 && bytes(folder / "1.wav") == replacement);

    const auto previousGeneration = disk[0].generation;
    Engine ramOnly(pcm);
    engine = &ramOnly;
    std::fill_n(disk, Tracks, TrackFile{});
    std::fill_n(saved, Tracks, 0);
    capture(2600);
    assert(disk[0].generation == 0 && bytes(folder / "5.wav") == replacement);
    assert(prepareKitSave());
    flushTrack();
    assert(disk[0].generation == previousGeneration + 1);
    assert(bytes(folder / "5.wav") != replacement && bytes(folder / "1.wav") == replacement);

}
