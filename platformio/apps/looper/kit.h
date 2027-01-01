// Included in the app translation unit. Capture never touches the SD card.
// Each track publishes a small alternating manifest after all new PCM is closed.
struct TakeRef {
    uint32_t file, frames, steps;
};
struct TrackFile {
    uint32_t magic, generation;
    TakeRef active, undo;
    uint8_t voice, level, stretch, grid, undoable, muted;
    int8_t pitch;
    uint8_t reserved;
    uint32_t checksum;
};
static uint32_t hashBytes(const void *ptr, unsigned size) {
    uint32_t h = 2166136261u;
    auto bytes = static_cast<const uint8_t *>(ptr);
    while (size--)
        h = (h ^ *bytes++) * 16777619u;
    return h;
}
unsigned kit;
TrackFile disk[Tracks]{};
unsigned saved[Tracks]{};
int writing = -1;
int srcId = -1, undoId = -1, pcmId = -1;
unsigned offset = 0;
TrackFile nextFile{};
uint32_t snapshotRevision = 0;
File sink, mirror;
enum class Io { Idle, Assets, Pcm, VerifyAsset, Publish, Mirror, VerifyMirror, Manifest } io = Io::Idle;
bool storeError = false;
bool remappedTracks = false;
bool mirrorNeedsPublish[Tracks]{};
// One bounded SD operation per background service pass, including readback.
constexpr unsigned TransferFrames = 4096;
alignas(32) DMAMEM int16_t transferSamples[TransferFrames];
char asset[64], temporary[64], standard[64], backup[64];
FLASHMEM void trackPath(char *path, int i, char suffix) {
    snprintf(path, 64, "kits/%u/L%d%c.bin", kit, i + 1, suffix);
}
FLASHMEM void audioPath(char *path, int i, uint32_t id) {
    snprintf(path, 64, "kits/%u/L%d-%lu.wav", kit, i + 1, (unsigned long)id);
}
// A backup belongs to the manifest generation whose numbered WAV it preserves.
FLASHMEM void backupPath(char *path, unsigned channel, uint32_t generation) {
    snprintf(path, 64, "kits/%u/B%u-%lu.wav", kit, channel, (unsigned long)generation);
}
FLASHMEM File openOutput(const char *path) {
    File f = SD.open(path, FILE_WRITE_BEGIN);
    if (f && !f.truncate())
        f.close();
    return f;
}
FLASHMEM bool writeBlob(const char *path, const void *bytes, size_t size) {
    File f = openOutput(path);
    bool ok = f && f.write(bytes, size) == size && f.size() == size;
    f.close();
    return ok;
}
FLASHMEM bool readBlob(const char *path, void *bytes, size_t n) {
    File f = SD.open(path);
    bool ok = f && f.size() == n && f.read(bytes, n) == int(n);
    f.close();
    return ok;
}
FLASHMEM bool openKit(bool create = true) {
    uint16_t slot = 0;
    if (SD.exists("looper.id")) {
        if (!readBlob("looper.id", &slot, sizeof(slot)) || !slot || slot > 999)
            return false;
        char owner[64];
        snprintf(owner, sizeof(owner), "kits/%u/LOOPER.ID", slot);
        uint16_t check = 0;
        if (!readBlob(owner, &check, sizeof(check)) || check != slot)
            return false;
        kit = slot;
        return true;
    }
    slot = 99;
    if (!create) {
        uint16_t owner = 0;
        if (!readBlob("kits/99/LOOPER.ID", &owner, sizeof(owner)) || owner != slot)
            return false;
        kit = slot;
        return true;
    }
    if (!SD.exists("kits/99")) {
        if (SD.exists("99") || SD.exists("patterns/99"))
            return false;
        char pattern[48];
        for (unsigned letter = 0; letter < toern_pattern_slots::count; ++letter)
            if (toern_pattern_slots::resolve(pattern, sizeof(pattern), slot, letter,
                                             [](const char *name) { return SD.exists(name); }))
                return false;
        if (!SD.exists("kits") && !SD.mkdir("kits"))
            return false;
        const char *staging = "kits/.looper-99-new";
        if (!SD.exists(staging) && !SD.mkdir(staging))
            return false;
        if (!writeBlob("kits/.looper-99-new/LOOPER.ID", &slot, sizeof(slot)) ||
            !SD.rename(staging, "kits/99"))
            return false;
    }
    uint16_t owner = 0;
    if (!readBlob("kits/99/LOOPER.ID", &owner, sizeof(owner)) || owner != slot ||
        !writeBlob("looper.tmp", &slot, sizeof(slot)) || !SD.rename("looper.tmp", "looper.id"))
        return false;
    kit = slot;
    return true;
}
FLASHMEM bool validRef(const TakeRef &ref) {
    return ref.file ? (ref.frames && ref.frames <= MaxFrames && ref.steps && ref.steps <= 256)
                    : (!ref.frames && !ref.steps);
}
FLASHMEM bool readTrack(int i, char suffix, TrackFile &info) {
    char path[64];
    trackPath(path, i, suffix);
    return readBlob(path, &info, sizeof(info)) && info.magic == 0x31504f4c && info.generation &&
           info.checksum == hashBytes(&info, offsetof(TrackFile, checksum)) && info.voice >= 1 &&
           info.voice <= 8 && info.level <= 100 && info.pitch >= -12 && info.pitch <= 12 &&
           validRef(info.active) && validRef(info.undo);
}
FLASHMEM void makeHeader(uint8_t (&header)[44], unsigned n) {
    static const uint8_t base[44] = {'R',  'I',  'F', 'F', 0, 0, 0,  0, 'W', 'A', 'V',  'E',  'f', 'm',
                          't',  ' ',  16,  0,   0, 0, 1,  0, 1,   0,   0x44, 0xac, 0,   0,
                          0x88, 0x58, 1,   0,   2, 0, 16, 0, 'd', 'a', 't',  'a'};
    memcpy(header, base, sizeof(base));
    uint32_t bytes = n * 2, riff = bytes + 36;
    memcpy(header + 4, &riff, 4);
    memcpy(header + 40, &bytes, 4);
}
FLASHMEM bool writeHeader(File &f, unsigned frames) {
    uint8_t header[44];
    makeHeader(header, frames);
    return f.write(header, sizeof(header)) == sizeof(header);
}
FLASHMEM bool openAudio(File &f, const char *path, unsigned frames) {
    uint8_t expected[44], actual[44];
    makeHeader(expected, frames);
    f = SD.open(path);
    return f && f.size() == sizeof(actual) + 2 * frames &&
           f.read(actual, sizeof(actual)) == sizeof(actual) && !memcmp(actual, expected, sizeof(actual));
}
struct TrackLoadProgress {
    void (*show)(unsigned) = nullptr;
    unsigned part = 0;
};
FLASHMEM int loadAudio(const char *path, const TakeRef &ref, TrackLoadProgress progress = {}) {
    File f;
    if (!openAudio(f, path, ref.frames))
        return -2;
    int id = engine->reserve(ref.frames);
    if (id < 0)
        return -2;
    auto &c = engine->clips[id];
    for (unsigned n = 0; n < ref.frames;) {
        const unsigned frames = std::min<unsigned>(TransferFrames, ref.frames - n);
        const unsigned bytes = frames * sizeof(int16_t);
        if (f.read(transferSamples, bytes) != int(bytes)) {
            engine->release(id);
            return -2;
        }
        for (unsigned copied = 0; copied < frames;) {
            const unsigned position = n + copied;
            const unsigned block = std::min(frames - copied, Page - position % Page);
            memcpy(&engine->sample(id, position), transferSamples + copied, block * sizeof(int16_t));
            copied += block;
        }
        n += frames;
        if (progress.show)
            progress.show((progress.part * 100 + n * 100 / ref.frames) / (Tracks * 2));
        yield();
    }
    c.frames = ref.frames;
    c.steps = ref.steps;
    c.fileId = ref.file;
    return id;
}
FLASHMEM int loadTake(int i, const TakeRef &ref, unsigned mirrorVoice, TrackLoadProgress progress) {
    if (!ref.file)
        return -1;
    char path[64];
    audioPath(path, i, ref.file);
    int id = loadAudio(path, ref, progress);
    if (id != -2 || !mirrorVoice)
        return id;
    // The numbered WAV is a second copy of the published active take.
    // Undo and an uncommitted staging file have different identities.
    backupPath(path, mirrorVoice, disk[i].generation);
    if (!SD.exists(path))
        snprintf(path, sizeof(path), "kits/%u/%u.wav", kit, mirrorVoice);
    id = loadAudio(path, ref, progress);
    if (id >= 0) {
        // The card can list intact WAVs whose clusters are marked free.
        // Another allocation could overwrite a different voice.
        recoveryOnly = true;
        engine->clips[id].fileId = 0;
    }
    return id;
}
FLASHMEM bool restoreTracks(void (*progress)(unsigned) = nullptr, bool remapGrid = true) {
    bool claimed[9]{};
    uint8_t reassigned[9]{};
    remappedTracks = false;
    for (int i = 0; i < Tracks; ++i) {
        if (progress)
            progress(i * 100 / Tracks);
        voice[i] = 5 + i;
        TrackFile a{}, b{};
        bool haveA = readTrack(i, 'A', a), haveB = readTrack(i, 'B', b);
        if (!haveA && !haveB) {
            char file[64];
            trackPath(file, i, 'A');
            if (SD.exists(file))
                return false;
            trackPath(file, i, 'B');
            if (SD.exists(file))
                return false;
            continue;
        }
        auto &m = disk[i] = (haveA && (!haveB || a.generation > b.generation)) ? a : b;
        if (claimed[m.voice])
            return false;
        claimed[m.voice] = true;
        auto &t = engine->tracks[i];
        t.current = loadTake(i, m.active, m.voice, {progress, unsigned(i * 2)});
        t.previous = loadTake(i, m.undo, 0, {progress, unsigned(i * 2 + 1)});
        if (t.current == -2 || t.previous == -2)
            return false;
        char previous[64];
        backupPath(previous, m.voice, m.generation);
        if (SD.exists(previous)) {
            // Power loss between the two renames or before the manifest commit.
            // Rebuild the numbered WAV from the committed take on the next Stop.
            mirrorNeedsPublish[i] = true;
            ++t.revision;
        }
        if (voice[i] != m.voice) {
            reassigned[m.voice] = voice[i];
            remappedTracks = true;
            mirrorNeedsPublish[i] = true;
            ++t.revision;
        }
        t.undoable = m.undoable;
        t.muted = m.muted;
        t.level = 100;  // Channel volume is the shared voice level.
        t.pitch = m.pitch;
        t.rate = powf(2.f, t.pitch / 12.f);
        t.stretch = m.stretch;
        t.grid = m.grid != 0;
        gridRepeats[i] = m.grid;
        gridBase[i] = m.reserved;
    }
    if (remapGrid && remappedTracks) {
        auto &pattern = appPattern();
        for (unsigned x = 1; x <= APP_PATTERN_STEPS; ++x)
            for (unsigned y = 1; y <= APP_PATTERN_ROWS; ++y) {
                Note cell = pattern.grid[x][y];
                if (cell.channel <= 8 && reassigned[cell.channel]) {
                    cell.channel = reassigned[cell.channel];
                    pattern.grid[x][y] = cell;
                }
            }
    }
    return true;
}
// A RAM-only session can save to an existing kit without first loading its takes.
FLASHMEM bool prepareKitSave() {
    if (!openKit())
        return false;
    for (int i = 0; i < Tracks; ++i) {
        if (disk[i].generation)
            continue;
        TrackFile a{}, b{};
        bool haveA = readTrack(i, 'A', a), haveB = readTrack(i, 'B', b);
        if (haveA || haveB) {
            disk[i] = haveA && (!haveB || a.generation > b.generation) ? a : b;
            if (saved[i] != engine->tracks[i].revision)
                mirrorNeedsPublish[i] = true;
        }
    }
    return true;
}
int errorLine = 0;
FLASHMEM void ioFailed(int line) {
    errorLine = line;
    sink.close();
    mirror.close();
    writing = -1;
    io = Io::Idle;
    storeError = true;
}
FLASHMEM TakeRef refOf(int id) {
    if (id < 0)
        return {};
    auto &c = engine->clips[id];
    return {c.fileId, c.frames, c.steps};
}
// A rotated take may cross a non-contiguous RAM page or its wrap point.
FLASHMEM bool writeAudioChunk(File &out, int id) {
    const unsigned count = std::min(TransferFrames, engine->clips[id].frames - offset);
    engine->copyTake(id, offset, transferSamples, count);
    const unsigned bytes = count * sizeof(int16_t);
    if (out.write(transferSamples, bytes) != bytes)
        return false;
    offset += count;
    return true;
}
FLASHMEM bool verifyAudioChunk(File &file, int id) {
    const auto &clip = engine->clips[id];
    const unsigned count = std::min(TransferFrames, clip.frames - offset);
    const unsigned bytes = count * sizeof(int16_t);
    if (file.read(transferSamples, bytes) != int(bytes))
        return false;
    for (unsigned checked = 0; checked < count;) {
        const unsigned source = clip.sourceFrame(offset + checked);
        const unsigned block = std::min({count - checked, Page - source % Page, clip.frames - source});
        if (memcmp(transferSamples + checked, &engine->sample(id, source), block * sizeof(int16_t)))
            return false;
        checked += block;
    }
    offset += count;
    return true;
}
FLASHMEM void serviceKit() {
    if (storeError || recoveryOnly)
        return;
    if (io == Io::Idle) {
        for (int i = 0; i < Tracks; ++i) {
            if (!voice[i] || engine->tracks[i].revision == saved[i] || engine->owner == i)
                continue;
            {
                Guard lock;
                auto &t = engine->tracks[i];
                writing = i;
                snapshotRevision = t.revision;
                srcId = t.current;
                undoId = t.previous;
                nextFile = {0x31504f4c,
                            disk[i].generation + 1,
                            refOf(t.current),
                            refOf(t.previous),
                            voice[i],
                            uint8_t(100),
                            uint8_t(t.stretch),
                            uint8_t(t.grid ? gridRepeats[i] : 0),
                            uint8_t(t.undoable),
                            uint8_t(t.muted),
                            int8_t(t.pitch),
                            gridBase[i],
                            0};
            }
            io = Io::Assets;
            return;
        }
        return;
    }
    if (io == Io::Assets) {
        // Several replacements can now occur before Stop. Save both RAM clips
        // before publishing a manifest which references either of them.
        for (int id : {undoId, srcId}) {
            if (id < 0 || engine->clips[id].fileId)
                continue;
            pcmId = id;
            auto &ref = id == srcId ? nextFile.active : nextFile.undo;
            ref.file = nextFile.generation;
            do {
                audioPath(asset, writing, ref.file);
                if (!SD.exists(asset))
                    break;
                ++ref.file;
            } while (true);
            sink = openOutput(asset);
            if (!sink || !writeHeader(sink, ref.frames)) {
                ioFailed(__LINE__);
                return;
            }
            offset = 0;
            io = Io::Pcm;
            return;
        }
        io = nextFile.active.file == disk[writing].active.file && !mirrorNeedsPublish[writing]
                 ? Io::Manifest : Io::Publish;
        return;
    }
    if (io == Io::Pcm) {
        auto &ref = pcmId == srcId ? nextFile.active : nextFile.undo;
        if (!writeAudioChunk(sink, pcmId)) {
            ioFailed(__LINE__);
            return;
        }
        if (offset == ref.frames) {
            if (sink.size() != 44 + offset * 2) {
                ioFailed(__LINE__);
                return;
            }
            sink.close();
            offset = 0;
            if (!openAudio(sink, asset, ref.frames)) {
                ioFailed(__LINE__);
                return;
            }
            io = Io::VerifyAsset;
        }
        return;
    }
    if (io == Io::VerifyAsset || io == Io::VerifyMirror) {
        bool isAsset = io == Io::VerifyAsset;
        int id = isAsset ? pcmId : srcId;
        auto &file = isAsset ? sink : mirror;
        if (id >= 0 && offset < engine->clips[id].frames) {
            if (!verifyAudioChunk(file, id)) {
                ioFailed(__LINE__);
                return;
            }
            return;
        }
        file.close();
        if (isAsset) {
            const auto &ref = pcmId == srcId ? nextFile.active : nextFile.undo;
            engine->clips[pcmId].fileId = ref.file;
            io = Io::Assets;
            return;
        }
        mirrorNeedsPublish[writing] = true;
        if (SD.exists(standard)) {
            char displaced[64];
            const char *destination = backup;
            if (SD.exists(backup)) {
                // Both files survived an interrupted publish. Keep the known
                // previous generation and park the uncommitted numbered WAV.
                unsigned sequence = 0;
                do {
                    snprintf(displaced, sizeof(displaced), "kits/%u/R%u-%u.wav", kit, voice[writing], sequence++);
                } while (SD.exists(displaced));
                destination = displaced;
            }
            if (!SD.rename(standard, destination)) {
                ioFailed(__LINE__);
                return;
            }
        }
        if (!SD.rename(temporary, standard)) {
            if (!SD.exists(standard) && SD.exists(backup))
                SD.rename(backup, standard);
            ioFailed(__LINE__);
            return;
        }
        io = Io::Manifest;
        return;
    }
    if (io == Io::Publish) {
        snprintf(standard, sizeof(standard), "kits/%u/%u.wav", kit, voice[writing]);
        snprintf(temporary, sizeof(temporary), "kits/%u/%u.loop-next", kit, voice[writing]);
        backupPath(backup, voice[writing], disk[writing].generation);
        mirror = openOutput(temporary);
        if (!mirror || !writeHeader(mirror, nextFile.active.frames)) {
            ioFailed(__LINE__);
            return;
        }
        offset = 0;
        io = Io::Mirror;
        return;
    }
    if (io == Io::Mirror) {
        if (offset < nextFile.active.frames) {
            if (!writeAudioChunk(mirror, srcId)) {
                ioFailed(__LINE__);
                return;
            }
            return;
        }
        mirror.close();
        offset = 0;
        if (!openAudio(mirror, temporary, nextFile.active.frames)) {
            ioFailed(__LINE__);
            return;
        }
        io = Io::VerifyMirror;
        return;
    }
    char path[64];
    trackPath(path, writing, (nextFile.generation & 1) ? 'A' : 'B');
    TrackFile obsolete{};
    bool hadOld = readTrack(writing, (nextFile.generation & 1) ? 'A' : 'B', obsolete);
    nextFile.checksum = hashBytes(&nextFile, offsetof(TrackFile, checksum));
    TrackFile written{};
    if (!writeBlob(path, &nextFile, sizeof(nextFile)) ||
        !readBlob(path, &written, sizeof(written)) || memcmp(&written, &nextFile, sizeof(written))) {
        ioFailed(__LINE__);
        return;
    }
    if (srcId >= 0)
        engine->clips[srcId].fileId = nextFile.active.file;
    if (hadOld)
        for (auto ref : {obsolete.active, obsolete.undo}) {
            if (ref.file && ref.file != nextFile.active.file && ref.file != nextFile.undo.file &&
                ref.file != disk[writing].active.file && ref.file != disk[writing].undo.file) {
                audioPath(path, writing, ref.file);
                File old;
                bool valid = openAudio(old, path, ref.frames);
                old.close();
                if (valid)
                    SD.remove(path);
            }
        }
    if (mirrorNeedsPublish[writing]) {
        SD.remove(backup);
        mirrorNeedsPublish[writing] = false;
    }
    disk[writing] = nextFile;
    saved[writing] = snapshotRevision;
    writing = -1;
    io = Io::Idle;
    storeError = false;
}
