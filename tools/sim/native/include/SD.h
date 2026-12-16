#pragma once
#include <cstdio>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

constexpr int FILE_WRITE_BEGIN = 1;
class File {
    std::shared_ptr<FILE> stream;
public:
    explicit File(FILE* f = nullptr) : stream(f, [](FILE* p){ if (p) fclose(p); }) {}
    explicit operator bool() const { return bool(stream); }
    int read(void *bytes, size_t count) { return fread(bytes, 1, count, stream.get()); }
    size_t write(const void *bytes, size_t count) { return fwrite(bytes, 1, count, stream.get()); }
    size_t size() const {
        struct stat st{};
        fflush(stream.get());
        return fstat(fileno(stream.get()), &st) == 0 ? st.st_size : 0;
    }
    bool truncate() { return ftruncate(fileno(stream.get()), 0) == 0; }
    void close() { stream.reset(); }
};
struct BrowserSD {
    bool exists(const char *p) { return access(p, F_OK) == 0; }
    bool mkdir(const char *p) { return ::mkdir(p, 0777) == 0; }
    bool rename(const char *a, const char *b) { return ::rename(a,b) == 0; }
    bool remove(const char *p) { return ::remove(p) == 0; }
    File open(const char *p, int mode = 0) { return File(fopen(p, mode ? "wb+" : "rb")); }
};
inline BrowserSD SD;
