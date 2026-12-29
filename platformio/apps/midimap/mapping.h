#pragma once
#include "../smcmix/smcmix_midi.h"
#include <string.h>

namespace midimap {
using smcmix::Action;
using smcmix::Event;
constexpr unsigned capacity = 128;
constexpr char header[] = "TOERN-MIDIMAP,1";
enum Kind : uint8_t { Note, CC, Bend, Program };
enum ModeType : uint8_t { Button, Absolute, Sign, Twos, Offset };
enum Command : uint8_t {
  MapVolume, MapTurn, MapMute, MapSingle, MapFilter, MapPlay, MapPause, MapRecord,
  MapFn, MapLeft, MapRight, MapDown, MapUp, MapMenu, MapBack
};
struct Binding {
  uint8_t kind, channel, number, action, target, mode, led;
  int8_t previous = -1, light = -1;
};

inline int token(const char *s, const char *list) {
  for (int i = 0; ; ++i) {
    auto end = strchr(list, ',');
    size_t n = end ? size_t(end - list) : strlen(list);
    if (strlen(s) == n && !memcmp(s, list, n)) return i;
    if (!end) return -1;
    list = end + 1;
  }
}
inline int number(const char *s) {
  if (!*s) return -1;
  int n = 0;
  while (*s) {
    if (*s < '0' || *s > '9') return -1;
    n = n * 10 + *s++ - '0';
    if (n > 127) return -1;
  }
  return n;
}
struct Map {
  Binding rows[capacity];
  unsigned count = 0;
  bool add(char *line) {
    if (count >= capacity) return false;
    char *f[7];
    for (unsigned i = 0; i < 7; ++i) {
      f[i] = line;
      char *comma = strchr(line, ',');
      if (i == 6) { if (comma) return false; break; }
      if (!comma) return false;
      *comma = 0;
      line = comma + 1;
    }
    int k = token(f[0], "note,cc,bend,program"), ch = number(f[1]), n = number(f[2]);
    int a = token(f[3], "volume,turn,mute,single,filter,play,pause,record,fn,left,right,down,up,menu,back");
    int t = number(f[4]), m = token(f[5], "button,absolute,sign,twos,offset"), l = number(f[6]);
    if (k < 0 || ch < 1 || ch > 16 || n < 0 || a < 0 || m < 0 || l < 0 || l > 1 ||
        (a <= MapFilter ? t < 1 || t > 8 : t != 0)) return false;
    if (k == Bend && (n || a != MapVolume)) return false;
    if (a == MapVolume ? (m != Absolute || (k != CC && k != Bend)) :
        a == MapTurn ? (m == Button || k != CC) : m != Button) return false;
    if ((a == MapRecord || a == MapFn) && k == Program) return false;
    if (l && (k > CC || a < MapMute || (a >= MapLeft && a != MapMenu))) return false;
    for (unsigned i = 0; i < count; ++i) {
      auto &b = rows[i];
      if (b.kind == k && b.channel == ch && b.number == n) return false;
    }
    rows[count++] = {uint8_t(k),uint8_t(ch),uint8_t(n),uint8_t(a),uint8_t(t),uint8_t(m),uint8_t(l)};
    return true;
  }
  void reset() {
    for (unsigned i = 0; i < count; ++i) rows[i].previous = rows[i].light = -1;
  }
  Event decode(uint8_t type, uint8_t ch, uint8_t n, uint8_t v) {
    if (n > 127 || v > 127) return {Action::None};
    int k;
    int position = v;
    switch (type) {
      case 0x80: v = 0; k = Note; break;
      case 0x90: k = Note; break;
      case 0xb0: k = CC; break;
      case 0xc0: k = Program; v = 127; break;
      case 0xe0: k = Bend; position = (v << 7) | n; n = 0; break;
      default: return {Action::None};
    }
    for (unsigned i = 0; i < count; ++i) {
      auto &b = rows[i];
      if (b.kind != k || b.channel != ch || b.number != n) continue;
      static constexpr Action actions[] = {Action::Volume,Action::Turn,Action::Mute,Action::Single,
        Action::Filter,Action::Play,Action::Pause,Action::RecHold,Action::FnHold,Action::CursorX,
        Action::CursorX,Action::CursorY,Action::CursorY,Action::Menu,Action::Back};
      Action a = actions[b.action];
      if (a == Action::Volume) {
        int maxValue = k == Bend ? 16383 : 127;
        int level = (position * 16 + maxValue / 2) / maxValue;
        return {a, b.target, position && !level ? 1 : level};
      }
      int last = b.previous;
      b.previous = v;
      if (a == Action::Turn) {
        int delta = b.mode == Sign ? ((v & 64) ? -(v & 63) : v) :
                    b.mode == Twos ? (v < 64 ? int(v) : int(v)-128) :
                    b.mode == Offset ? int(v)-64 : last < 0 ? 0 : v-last;
        return delta ? Event{a,b.target,delta} : Event{Action::None};
      }
      if (k != Program && (last > 0) == (v > 0)) return {Action::None};
      if (a == Action::RecHold || a == Action::FnHold) {
        for (unsigned j = 0; j < count; ++j)
          if (j != i && rows[j].action == b.action && rows[j].previous > 0) return {Action::None};
        return {a,0,v != 0};
      }
      if (!v) return {Action::None};
      return {a,b.target,b.action == MapLeft || b.action == MapDown ? -1 : 1};
    }
    return {Action::None};
  }
};
}
