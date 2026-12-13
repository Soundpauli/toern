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
enum class Io { Idle, Assets, Pcm, Publish, Mirror, Manifest } io = Io::Idle;
bool storeError = false;
uint32_t retryAt = 0;
char asset[64], temporary[64], standard[64];
FLASHMEM void trackPath(char *path, int i, char suffix) {
    snprintf(path, 64, "kits/%u/L%d%c.bin", kit, i + 1, suffix);
}
FLASHMEM void audioPath(char *path, int i, uint32_t id) {
    snprintf(path, 64, "kits/%u/L%d-%lu.wav", kit, i + 1, (unsigned long)id);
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
FLASHMEM bool openKit() {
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
    for (slot = 999; slot; --slot) {
        char folder[32], legacy[24], pattern[32];
        snprintf(folder, sizeof(folder), "kits/%u", slot);
        snprintf(legacy, sizeof(legacy), "%u", slot);
        snprintf(pattern, sizeof(pattern), "patterns/%u", slot);
        if (SD.exists(folder) || SD.exists(legacy) || SD.exists(pattern))
            continue;
        if (!SD.exists("kits") && !SD.mkdir("kits"))
            return false;
        if (!SD.mkdir(folder))
            return false;
        char owner[64];
        snprintf(owner, sizeof(owner), "%s/LOOPER.ID", folder);
        if (!writeBlob(owner, &slot, sizeof(slot)) || !writeBlob("looper.tmp", &slot, sizeof(slot)) ||
            !SD.rename("looper.tmp", "looper.id"))
            return false;
        kit = slot;
        return true;
    }
    return false;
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
FLASHMEM int loadTake(int i, const TakeRef &ref) {
    if (!ref.file)
        return -1;
    char path[64];
    audioPath(path, i, ref.file);
    File f = SD.open(path);
    if (!f || f.size() != 44 + ref.frames * 2 || !f.seek(44))
        return -2;
    int id = engine->reserve(ref.frames);
    if (id < 0)
        return -2;
    auto &c = engine->clips[id];
    for (unsigned n = 0; n < ref.frames; n += Page) {
        unsigned amount = std::min<unsigned>(Page, ref.frames - n) * 2;
        if (f.read(&engine->sample(id, n), amount) != int(amount)) {
            engine->release(id);
            return -2;
        }
        yield();
    }
    c.frames = ref.frames;
    c.steps = ref.steps;
    c.fileId = ref.file;
    return id;
}
FLASHMEM bool restoreTracks() {
    bool claimed[9]{};
    for (int i = 0; i < Tracks; ++i) {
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
        t.current = loadTake(i, m.active);
        t.previous = loadTake(i, m.undo);
        if (t.current == -2 || t.previous == -2)
            return false;
        voice[i] = m.voice;
        t.undoable = m.undoable;
        t.muted = m.muted;
        t.level = m.level;
        t.pitch = m.pitch;
        t.rate = powf(2.f, t.pitch / 12.f);
        t.stretch = m.stretch;
        t.grid = m.grid != 0;
        gridRepeats[i] = m.grid;
        gridBase[i] = m.reserved;
    }
    auto &pattern = appPattern();
    for (unsigned x = 1; x <= APP_PATTERN_STEPS; ++x)
        for (unsigned y = 1; y <= APP_PATTERN_ROWS; ++y) {
            unsigned ch = pattern.grid[x][y].channel;
            if (ch <= 8)
                claimed[ch] = true;
        }
    const uint8_t order[] = {1, 2, 4, 6, 7, 8, 3, 5};
    for (auto &ch : voice)
        if (!ch)
            for (auto candidate : order)
                if (!claimed[candidate]) {
                    claimed[candidate] = true;
                    ch = candidate;
                    break;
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
    retryAt = millis() + 3000;
}
FLASHMEM TakeRef refOf(int id) {
    if (id < 0)
        return {};
    auto &c = engine->clips[id];
    return {c.fileId, c.frames, c.steps};
}
FLASHMEM bool writeHeader(File &f, unsigned n) {
    uint8_t header[44] = {'R',  'I',  'F', 'F', 0, 0, 0,  0, 'W', 'A', 'V',  'E',  'f', 'm',
                          't',  ' ',  16,  0,   0, 0, 1,  0, 1,   0,   0x44, 0xac, 0,   0,
                          0x88, 0x58, 1,   0,   2, 0, 16, 0, 'd', 'a', 't',  'a'};
    uint32_t bytes = n * 2, riff = bytes + 36;
    memcpy(header + 4, &riff, 4);
    memcpy(header + 40, &bytes, 4);
    return f.write(header, 44) == 44;
}
// A rotated take may cross a non-contiguous RAM page or its wrap point.
FLASHMEM bool writeAudioChunk(File &out, int id) {
    const auto &c = engine->clips[id];
    unsigned source = c.sourceFrame(offset);
    unsigned count = std::min({Page - source % Page, c.frames - source, c.frames - offset});
    if (out.write(&engine->sample(id, source), count * 2) != count * 2)
        return false;
    offset += count;
    return true;
}
FLASHMEM void serviceKit() {
    if (storeError && int32_t(millis() - retryAt) < 0)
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
                            uint8_t(t.level),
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
        io = nextFile.active.file == disk[writing].active.file ? Io::Manifest : Io::Publish;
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
            engine->clips[pcmId].fileId = ref.file;
            io = Io::Assets;
        }
        return;
    }
    if (io == Io::Publish) {
        snprintf(standard, sizeof(standard), "kits/%u/%u.wav", kit, voice[writing]);
        snprintf(temporary, sizeof(temporary), "kits/%u/%u.loop-tmp", kit, voice[writing]);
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
        if (SD.exists(standard) && !SD.remove(standard)) {
            ioFailed(__LINE__);
            return;
        }
        if (!SD.rename(temporary, standard)) {
            ioFailed(__LINE__);
            return;
        }
        io = Io::Manifest;
        return;
    }
    char path[64];
    trackPath(path, writing, (nextFile.generation & 1) ? 'A' : 'B');
    TrackFile obsolete{};
    bool hadOld = readTrack(writing, (nextFile.generation & 1) ? 'A' : 'B', obsolete);
    nextFile.checksum = hashBytes(&nextFile, offsetof(TrackFile, checksum));
    if (!writeBlob(path, &nextFile, sizeof(nextFile))) {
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
                SD.remove(path);
            }
        }
    disk[writing] = nextFile;
    saved[writing] = snapshotRevision;
    writing = -1;
    io = Io::Idle;
    storeError = false;
}
