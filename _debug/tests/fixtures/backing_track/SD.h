#pragma once
#include "Arduino.h"
#include <vector>
#include <map>
#include <string>
#include <memory>
struct Node { std::vector<uint8_t> bytes; bool directory=false; std::vector<std::string> entries; };
inline std::map<std::string, std::shared_ptr<Node>> fs;
class File {
 std::shared_ptr<Node> node; std::string path; uint32_t pos=0, index=0;
public:
 File() = default;
 File(const std::string &p):node(fs.count(p) ? fs[p] : nullptr),path(p) {}
 explicit operator bool() const { return bool(node); }
 bool available() { return node && pos<node->bytes.size(); }
 int read(void *out,uint32_t n) { if(!node) return 0; n=min(n,uint32_t(node->bytes.size())-pos); memcpy(out,node->bytes.data()+pos,n); pos+=n; return n; }
 bool seek(uint32_t p) { if(!node || p>node->bytes.size()) return false; pos=p; return true; }
 uint32_t position() { return pos; }
 uint32_t size() { return node ? node->bytes.size() : 0; }
 void close() { node.reset(); }
 bool isDirectory() { return node && node->directory; }
 const char *name() { return path.c_str(); }
 File openNextFile() { return node && index<node->entries.size() ? File(node->entries[index++]) : File(); }
};
struct SDClass { File open(const char *p) { return File(p); } };
inline SDClass SD;
