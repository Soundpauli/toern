// Shared pattern operations and DRAW / NEW pattern generators.

extern int genreType;
extern int genreLength;



void generateRhythmicPattern(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony);
void generateMelodicPattern(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony);
void generateBassOrMelody(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony);
void generateBassLine(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony);
void generateMainMelody(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony);
void generateBasicPattern(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony);
void generateGenreTrack();
void setGenreBPM();
void applyBPMDirectly(float bpm);
void generateTechnoPattern(unsigned int start, unsigned int end, unsigned int page);
void generateHipHopPattern(unsigned int start, unsigned int end, unsigned int page);
void generateDnBPattern(unsigned int start, unsigned int end, unsigned int page);
void generateHousePattern(unsigned int start, unsigned int end, unsigned int page);
void generateDeepPattern(unsigned int start, unsigned int end, unsigned int page);
void generateAmbientPattern(unsigned int start, unsigned int end, unsigned int page);

// ---- NEW/genre generation helpers (no RAM1 globals; no large locals) ----
static inline uint8_t clampVel(int v) {
  if (v < 1) return 1;
  if (v > 127) return 127;
  return (uint8_t)v;
}

static inline bool genCellOccupied(unsigned int c, int row) {
  if (note.bank) return noteBankCellOccupied(*note.bank, (uint16_t)c, (uint8_t)row);
  return note[c][row].channel != 0;
}

static inline bool genHasVoice(unsigned int c, int row, uint8_t ch) {
  if (note.bank) return noteBankHasVoice(*note.bank, (uint16_t)c, (uint8_t)row, ch);
  return note[c][row].channel == ch;
}

static inline void genSetPitch(unsigned int c, int row, uint8_t ch, uint8_t midi) {
  if (note.bank) {
    Note value{};
    if (!noteBankVoice(*note.bank, (uint16_t)c, (uint8_t)row, ch, value)) return;
    value.midiPitch = midi;
    noteBankPut(*note.bank, (uint16_t)c, (uint8_t)row, value);
    return;
  }
  note[c][row].midiPitch = midi;
}

static inline void placeGenNote(unsigned int c, int row, uint8_t ch, int vel, uint8_t prob = 100, uint8_t cond = 1) {
  // Always write probability/condition explicitly so generated notes don't inherit stale values.
  Note value{};
  value.channel = ch;
  value.velocity = clampVel(vel);
  value.probability = prob;
  value.condition = cond;
  value.midiPitch = NOTE_MIDI_PITCH_NONE;
  if (note.bank) {
    noteBankPut(*note.bank, (uint16_t)c, (uint8_t)row, value);
    return;
  }
  note[c][row] = value;
}

// drawRandoms / single-mode y=16: empty-slot only; always 100% probability + condition 1 (1/1).
static inline bool placeRandomNoteIfEmpty(unsigned int c, int row, uint8_t ch, int vel) {
  if (row < 1 || row > 16) return false;
  if (genCellOccupied(c, row)) return false;
  placeGenNote(c, row, ch, vel, 100, 1);  // 100% / always
  return true;
}

// 16-step pattern tiles across the page (maxX may be 16 or 32).
static inline int randStep16(unsigned int x_rel) {
  return (int)(((x_rel - 1u) % 16u) + 1u);
}

FLASHMEM static CompanionRole companionRoleForChannel(uint8_t channel) {
  channel=appPerformanceGenerationRole(channel);
  switch (channel) {
    case 1: return CompanionRole::Kick;
    case 2: return CompanionRole::Snare;
    case 3: return CompanionRole::ClosedHat;
    case 4: return CompanionRole::Clap;
    case 5: return CompanionRole::Tom;
    case 6:
    case 11: return CompanionRole::Bass;
    case 7:
    case 13:
    case 14: return CompanionRole::Keys;
    case 8: return CompanionRole::VocalsPad;
    default: return CompanionRole::Unknown;
  }
}

FLASHMEM bool companionChannelSupported(uint8_t channel) {
  return companionRoleForChannel(channel) != CompanionRole::Unknown;
}

FLASHMEM int companionEffectivePages() {
  int pages = (maxX > 0) ? (int)(MAX_STEPS / maxX) : 1;
  if (pages < 1) pages = 1;
  if (pages > (int)maxPages) pages = (int)maxPages;
  return pages;
}

FLASHMEM static int companionActivePages() {
  extern int loopLength;
  int pages = loopLength > 0 ? loopLength : (int)lastPage;
  if (pages < (int)GLOB.edit) pages = (int)GLOB.edit;
  int limit = companionEffectivePages();
  if (pages < 1) pages = 1;
  if (pages > limit) pages = limit;
  return pages;
}

FLASHMEM static void companionAddRoleWeight(CompanionContext &ctx, CompanionRole role,
                                   int phase, uint16_t weight) {
  switch (role) {
    case CompanionRole::Kick: ctx.kickWeight[phase] += weight; break;
    case CompanionRole::Snare: ctx.snareWeight[phase] += weight; break;
    case CompanionRole::Clap: ctx.clapWeight[phase] += weight; break;
    case CompanionRole::ClosedHat: ctx.hatWeight[phase] += weight; break;
    case CompanionRole::Tom: ctx.tomWeight[phase] += weight; break;
    case CompanionRole::Bass: ctx.bassWeight[phase] += weight; break;
    case CompanionRole::Keys:
    case CompanionRole::VocalsPad: ctx.harmonicWeight[phase] += weight; break;
    default: break;
  }
}

FLASHMEM int companionPitchClassForRow(uint8_t channel, int row) {
  int noteValue = row - 1;
  if (channel >= 1 && channel <= 8) {
    noteValue = 12 * SampleRate[channel] + row - (channel + 1);
    noteValue += (int)lroundf(detune[channel]) + (int)lroundf(channelOctave[channel]);
  } else if (channel == 11) {
    noteValue = 12 * (int)octave[0] + transpose + row - (11 + 1);
  } else if (channel == 13 || channel == 14) {
    noteValue = 48 + row - (channel + 1);
  }
  noteValue %= 12;
  return noteValue < 0 ? noteValue + 12 : noteValue;
}

FLASHMEM static int companionPitchClassForCell(const Note &cell, uint8_t channel, int row) {
  if (cell.midiPitch != NOTE_MIDI_PITCH_NONE && cell.midiPitch <= 127) {
    return (int)(cell.midiPitch % 12u);
  }
  return companionPitchClassForRow(channel, row);
}

FLASHMEM static uint8_t companionDefaultHomeRow(CompanionRole role) {
  switch (role) {
    case CompanionRole::Kick: return 3;
    case CompanionRole::Snare: return 5;
    case CompanionRole::ClosedHat: return 7;
    case CompanionRole::Clap: return 9;
    case CompanionRole::Tom: return 6;
    case CompanionRole::Bass: return 3;
    case CompanionRole::Keys: return 9;
    case CompanionRole::VocalsPad: return 10;
    default: return 5;
  }
}

// Analyze other voices over a bounded page range. The destination page carries
// the most weight, adjacent pages less, and distant pages establish style/key.
FLASHMEM CompanionContext analyzeCompanionContext(int firstPage, int lastSourcePage,
                                                int focusPage, uint8_t excludeChannel) {
  CompanionContext ctx;
  int limit = companionEffectivePages();
  firstPage = constrain(firstPage, 1, limit);
  lastSourcePage = constrain(lastSourcePage, firstPage, limit);
  focusPage = constrain(focusPage, 1, limit);

  uint16_t chRowHist[16][17] = {};
  uint32_t chVelSum[16] = {};
  uint32_t onBeatWeight = 0;
  uint32_t offBeatWeight = 0;

  for (int ch = 1; ch < 16; ch++) {
    ctx.channelHomeRow[ch] = companionDefaultHomeRow(companionRoleForChannel((uint8_t)ch));
    ctx.channelMeanVel[ch] = 96;
  }

  for (int page = firstPage; page <= lastSourcePage; page++) {
    int distance = abs(page - focusPage);
    uint16_t pageWeight = (distance == 0) ? 6 : ((distance == 1) ? 2 : 1);
    unsigned int start = (unsigned int)(page - 1) * maxX + 1;
    unsigned int end = min((unsigned int)MAX_STEPS + 1u, start + maxX);
    ctx.sourcePages++;

    for (unsigned int c = start; c < end; c++) {
      int phase = randStep16(c - start + 1) - 1;
      int bar = constrain(phase / 4, 0, 3);
      const int stepBegin = note.bank ? noteBankLowerBound(*note.bank, (uint16_t)c) : 1;
      const int stepEnd = note.bank ? note.bank->count : 17;
      for (int stepAt = stepBegin; stepAt < stepEnd; ++stepAt) {
        if (note.bank && note.bank->notes[stepAt].step != c) break;
        const Note cell = note.bank ? noteFromStored(note.bank->notes[stepAt]) : (Note)note[c][stepAt];
        const int row = note.bank ? note.bank->notes[stepAt].row : stepAt;
        uint8_t ch = cell.channel;
        if (ch == 0 || ch >= 16 || !companionChannelSupported(ch)) continue;

        // Always track each channel's own home row & mean velocity across pages
        // (even if excluded from companion accompaniment weights) so drums/voices stay anchored.
        chRowHist[ch][row] += pageWeight;
        chVelSum[ch] += cell.velocity;
        ctx.channelHitCount[ch]++;

        if (ch == excludeChannel) continue;

        uint16_t velocityWeight = (uint16_t)max(1, (int)cell.velocity / 20);
        uint16_t weight = pageWeight * velocityWeight;
        ctx.stepWeight[phase] += weight;
        ctx.stepVelocity[phase] += (uint32_t)cell.velocity * weight;
        CompanionRole role = companionRoleForChannel(ch);
        companionAddRoleWeight(ctx, role, phase, weight);
        ctx.totalWeight += weight;
        ctx.empty = false;

        if ((phase & 3) == 0) onBeatWeight += weight;
        else offBeatWeight += weight;

        if (distance <= 1) {
          if (role == CompanionRole::Kick) ctx.kickMask16 |= (uint16_t)(1u << phase);
          else if (role == CompanionRole::Snare || role == CompanionRole::Clap)
            ctx.snareMask16 |= (uint16_t)(1u << phase);
          else if (role == CompanionRole::Bass)
            ctx.bassMask16 |= (uint16_t)(1u << phase);
          else if (role == CompanionRole::Keys || role == CompanionRole::VocalsPad)
            ctx.harmonicMask16 |= (uint16_t)(1u << phase);
        }

        if (role == CompanionRole::Bass || role == CompanionRole::Keys ||
            role == CompanionRole::VocalsPad) {
          int pc = companionPitchClassForCell(cell, ch, row);
          uint16_t harmW = (role == CompanionRole::Bass) ? (weight * 2u) : weight;
          if ((phase & 3) == 0) harmW += pageWeight;  // downbeat harmonic anchor
          ctx.rowWeight[row] += weight;
          ctx.pitchClassWeight[pc] += harmW;
          if (distance == 0) {
            ctx.barPitchClassWeight[bar][pc] += harmW * 2u;
            if (role == CompanionRole::Bass) {
              ctx.barBassPcWeight[bar][pc] += harmW * 3u;
            }
          } else {
            ctx.barPitchClassWeight[bar][pc] += pageWeight;
            if (role == CompanionRole::Bass) {
              ctx.barBassPcWeight[bar][pc] += pageWeight * 2u;
            }
          }
        }
      }
    }
  }

  for (int ch = 1; ch < 16; ch++) {
    uint16_t bestR = 0;
    for (int r = 1; r <= 16; r++) {
      if (chRowHist[ch][r] > bestR) {
        bestR = chRowHist[ch][r];
        ctx.channelHomeRow[ch] = (uint8_t)r;
      }
    }
    if (ctx.channelHitCount[ch] > 0) {
      ctx.channelMeanVel[ch] = (uint8_t)constrain(
          (int)(chVelSum[ch] / ctx.channelHitCount[ch]), 40, 124);
    }
  }

  if (onBeatWeight + offBeatWeight > 0) {
    ctx.syncopationScore = (uint8_t)constrain(
        (int)(offBeatWeight * 100UL / (onBeatWeight + offBeatWeight)), 0, 100);
  }

  uint16_t best = 0;
  for (int row = 1; row <= 16; row++) {
    if (ctx.rowWeight[row] > best) {
      best = ctx.rowWeight[row];
      ctx.rootRow = (uint8_t)row;
    }
  }

  // Score tonic/mode candidates using Krumhansl-style tonal weights + bass root evidence.
  static const int8_t majorScale[] PROGMEM = {0, 2, 4, 5, 7, 9, 11};
  static const int8_t minorScale[] PROGMEM = {0, 2, 3, 5, 7, 8, 10};
  static const int8_t degreeWeights[7] PROGMEM = {6, 2, 4, 3, 5, 3, 2};
  int bestScore = -32768;
  int bestRootPc = (ctx.rootRow - 1) % 12;
  bool bestMinor = false;
  for (int root = 0; root < 12; root++) {
    for (int mode = 0; mode < 2; mode++) {
      const int8_t *scale = mode ? minorScale : majorScale;
      int score = 0;
      for (int pc = 0; pc < 12; pc++) {
        int degree = -1;
        for (int d = 0; d < 7; d++) {
          if ((root + scale[d]) % 12 == pc) {
            degree = d;
            break;
          }
        }
        int multiplier = (degree >= 0) ? degreeWeights[degree] : -4;
        score += (int)ctx.pitchClassWeight[pc] * multiplier;
      }
      // Strong bonus when bar 0 or overall bass emphasizes this root
      score += (int)ctx.barBassPcWeight[0][root] * 4;
      score += (int)ctx.barPitchClassWeight[0][root] * 2;
      if (score > bestScore) {
        bestScore = score;
        bestRootPc = root;
        bestMinor = mode != 0;
      }
    }
  }
  if (ctx.empty) bestRootPc = (ctx.rootRow - 1) % 12;
  ctx.rootRow = (uint8_t)(bestRootPc + 1);
  ctx.isMinor = bestMinor;
  return ctx;
}

FLASHMEM static void clearCompanionChannelPage(int page, uint8_t channel) {
  unsigned int start = (unsigned int)(page - 1) * maxX + 1;
  unsigned int end = min((unsigned int)MAX_STEPS + 1u, start + maxX);
  if (note.bank) {
    for (int i = note.bank->count - 1; i >= 0; --i) {
      const StoredNote &item = note.bank->notes[i];
      if (item.channel == channel && item.step >= start && item.step < end) noteBankEraseAt(*note.bank, i);
    }
    return;
  }
  for (unsigned int c = start; c < end; c++) {
    for (int row = 1; row <= 16; row++) {
      if (note[c][row].channel != channel) continue;
      note[c][row].channel = 0;
      note[c][row].velocity = defaultVelocity;
      note[c][row].probability = 100;
      note[c][row].condition = 1;
      note[c][row].midiPitch = NOTE_MIDI_PITCH_NONE;
    }
  }
}

FLASHMEM void clearCompanionPage(int page) {
  unsigned int start = (unsigned int)(page - 1) * maxX + 1;
  unsigned int end = min((unsigned int)MAX_STEPS + 1u, start + maxX);
  if (note.bank) {
    for (int i = note.bank->count - 1; i >= 0; --i) {
      const uint16_t step = note.bank->notes[i].step;
      if (step >= start && step < end) noteBankEraseAt(*note.bank, i);
    }
    return;
  }
  for (unsigned int c = start; c < end; c++) {
    for (int row = 1; row <= 16; row++) {
      note[c][row].channel = 0;
      note[c][row].velocity = defaultVelocity;
      note[c][row].probability = 100;
      note[c][row].condition = 1;
      note[c][row].midiPitch = NOTE_MIDI_PITCH_NONE;
    }
  }
}

FLASHMEM static int companionFreeRow(unsigned int step, int preferred, uint8_t channel);

FLASHMEM static int companionScaleRow(const CompanionContext &ctx, bool lowRegister, int motion) {
  static const int8_t majorIntervals[] PROGMEM = {0, 2, 4, 5, 7, 9, 11};
  static const int8_t minorIntervals[] PROGMEM = {0, 2, 3, 5, 7, 8, 10};
  const int8_t *scale = ctx.isMinor ? minorIntervals : majorIntervals;
  int root = ctx.empty ? random(1, 6) : (int)ctx.rootRow;
  int degree = motion % 7;
  if (degree < 0) degree += 7;
  int row = 1 + ((root - 1 + scale[degree]) % 12);
  if (lowRegister) {
    while (row > 8) row -= 7;
    if (row < 1) row = 1;
  } else {
    while (row < 5) row += 7;
    while (row > 16) row -= 12;
  }
  return constrain(row, 1, 16);
}

FLASHMEM static void companionFillScalePcs(const CompanionHarmony &harm, int8_t out[7]) {
  static const int8_t majorIntervals[] PROGMEM = {0, 2, 4, 5, 7, 9, 11};
  static const int8_t minorIntervals[] PROGMEM = {0, 2, 3, 5, 7, 8, 10};
  const int8_t *intervals = harm.isMinor ? minorIntervals : majorIntervals;
  for (int i = 0; i < 7; i++) {
    out[i] = (int8_t)((harm.rootPc + intervals[i]) % 12);
  }
}

FLASHMEM CompanionHarmony companionMakeHarmony(const CompanionContext &ctx, int variation) {
  CompanionHarmony harm;
  uint32_t tonalWeight = 0;
  for (int pc = 0; pc < 12; pc++) tonalWeight += ctx.pitchClassWeight[pc];
  bool noTonalContext = tonalWeight == 0;
  harm.rootPc = noTonalContext ? (uint8_t)((variation * 5) % 12)
                               : (uint8_t)((ctx.rootRow - 1) % 12);
  harm.isMinor = noTonalContext ? (((variation / 2) & 1) == 0) : ctx.isMinor;

  // Common diatonic loops (scale degrees 0..6). Minor defaults to i–VI–III–VII.
  static const uint8_t majorProg[][4] PROGMEM = {
      {0, 4, 5, 3},  // I V vi IV
      {0, 3, 4, 0},  // I IV V I
      {0, 5, 3, 4},  // I vi IV V
      {5, 3, 0, 4},  // vi IV I V
  };
  static const uint8_t minorProg[][4] PROGMEM = {
      {0, 5, 2, 6},  // i VI III VII
      {0, 3, 5, 4},  // i iv VI V
      {0, 5, 3, 4},  // i VI iv V
      {0, 2, 5, 6},  // i III VI VII
  };
  const uint8_t (*table)[4] = harm.isMinor ? minorProg : majorProg;
  const uint8_t *prog = table[(variation / 3) & 3];

  int8_t scale[7];
  companionFillScalePcs(harm, scale);

  // Per-bar harmonic locking: if existing bass/harmonic voices sound in a 4-step bar,
  // lock that bar's chord degree & root to the actual notes on the page.
  for (int bar = 0; bar < 4; bar++) {
    harm.degree[bar] = prog[bar];
    harm.chordRootPc[bar] = (uint8_t)scale[prog[bar] % 7];
    harm.barHasContext[bar] = false;

    uint32_t barTotal = 0;
    uint16_t bestBassW = 0;
    int bestBassPc = -1;
    for (int pc = 0; pc < 12; pc++) {
      barTotal += ctx.barPitchClassWeight[bar][pc];
      if (ctx.barBassPcWeight[bar][pc] > bestBassW) {
        bestBassW = ctx.barBassPcWeight[bar][pc];
        bestBassPc = pc;
      }
    }
    if (barTotal == 0) continue;
    harm.barHasContext[bar] = true;

    // Score each diatonic triad (deg, deg+2, deg+4) against the bar's pitch classes
    int bestDeg = prog[bar];
    int bestScore = -32768;
    for (int d = 0; d < 7; d++) {
      int rPc = scale[d];
      int tPc = scale[(d + 2) % 7];
      int fPc = scale[(d + 4) % 7];
      int sPc = scale[(d + 6) % 7];
      int sc = (int)ctx.barPitchClassWeight[bar][rPc] * 5 +
               (int)ctx.barPitchClassWeight[bar][tPc] * 3 +
               (int)ctx.barPitchClassWeight[bar][fPc] * 3 +
               (int)ctx.barPitchClassWeight[bar][sPc] * 1 +
               (int)ctx.barBassPcWeight[bar][rPc] * 6;
      if (d == (int)prog[bar]) sc += 2;  // gentle tie-breaker toward progression
      if (sc > bestScore) {
        bestScore = sc;
        bestDeg = d;
      }
    }
    harm.degree[bar] = (uint8_t)bestDeg;
    harm.chordRootPc[bar] = (uint8_t)((bestBassPc >= 0) ? bestBassPc : scale[bestDeg]);
  }
  return harm;
}

FLASHMEM static int companionChordPcs(const CompanionHarmony &harm, int bar, bool withSeventh,
                             int8_t out[4]) {
  int8_t scale[7];
  companionFillScalePcs(harm, scale);
  int b = constrain(bar, 0, 3);
  int deg = harm.degree[b] % 7;
  out[0] = harm.barHasContext[b] ? (int8_t)harm.chordRootPc[b] : scale[deg];
  out[1] = scale[(deg + 2) % 7];
  out[2] = scale[(deg + 4) % 7];
  if (!withSeventh) return 3;
  out[3] = scale[(deg + 6) % 7];
  return 4;
}

FLASHMEM static int companionPcToChannelRow(int pc, uint8_t channel, int lo, int hi, int prefer) {
  pc = ((pc % 12) + 12) % 12;
  lo = constrain(lo, 1, 16);
  hi = constrain(hi, lo, 16);
  prefer = constrain(prefer, lo, hi);
  int best = lo;
  int bestDist = 99;
  for (int row = lo; row <= hi; row++) {
    if (companionPitchClassForRow(channel, row) != pc) continue;
    int dist = abs(row - prefer);
    if (dist < bestDist) {
      bestDist = dist;
      best = row;
    }
  }
  if (bestDist < 99) return best;
  // A short row range may not contain every pitch class.
  return prefer;
}

// Pick pitch class from a scale-degree offset + harmonic role so motifs repeat coherently.
FLASHMEM static int companionDegreeToPc(const CompanionHarmony &harm, int bar,
                               CompanionRole role, int motifStep, bool strongBeat) {
  int8_t chord[4];
  bool seventh = (role == CompanionRole::Keys);
  int nChord = companionChordPcs(harm, bar, seventh, chord);
  int8_t scale[7];
  companionFillScalePcs(harm, scale);
  int baseDeg = harm.degree[constrain(bar, 0, 3)] % 7;

  if (role == CompanionRole::Bass) {
    if (strongBeat || motifStep == 0) return chord[0];
    if (motifStep == 1) return chord[2];  // fifth
    if (motifStep == 2) return chord[1];  // third
    return scale[(baseDeg + motifStep + 7) % 7];
  }
  if (role == CompanionRole::VocalsPad) {
    int idx = ((motifStep % 3) + 3) % 3;
    return chord[idx];
  }
  if (strongBeat) {
    int idx = ((motifStep % nChord) + nChord) % nChord;
    return chord[idx];
  }
  int deg = (baseDeg + motifStep + 14) % 7;
  return scale[deg];
}

// Channels 13+14 form one two-note voice-led dyad: each lane gets a distinct chord tone
// and stays close to its previous row for smooth voice leading.
FLASHMEM static int companionChordLaneRow(const CompanionHarmony &harm, int bar,
                                 uint8_t channel, int variation, int prevRow) {
  int8_t chord[4];
  bool seventh = ((variation + bar) % 3) == 0;
  int n = companionChordPcs(harm, bar, seventh, chord);
  int inversion = (variation / 3 + bar) % 3;
  int idx = channel == 13 ? (inversion % n) : ((inversion + 1 + (seventh ? 1 : 0)) % n);
  if (channel == 14 && chord[idx] == chord[inversion % n]) {
    idx = (idx + 1) % n;
  }
  int prefer = (prevRow >= 1 && prevRow <= 16) ? prevRow : (channel == 13 ? 7 : 11);
  int lo = (channel == 13) ? 3 : 6;
  int hi = (channel == 13) ? 12 : 16;
  return companionPcToChannelRow(chord[idx], channel, lo, hi, prefer);
}

FLASHMEM static bool companionEuclideanHit(int phase, int pulses, int rotation) {
  pulses = constrain(pulses, 0, 16);
  int shifted = (phase - rotation) % 16;
  if (shifted < 0) shifted += 16;
  return pulses > 0 && ((shifted * pulses) % 16) < pulses;
}

FLASHMEM static uint32_t companionMixHash(uint32_t value) {
  value ^= value >> 16;
  value *= 0x7feb352dUL;
  value ^= value >> 15;
  value *= 0x846ca68bUL;
  return value ^ (value >> 16);
}

FLASHMEM static int8_t companionSoftShift(uint32_t value) {
  // Keep half of anchors conventional; distribute the rest one step around it.
  int bucket = value % 4;
  return bucket == 0 ? -1 : (bucket == 3 ? 1 : 0);
}

FLASHMEM CompanionGroove companionMakeGroove(const CompanionContext &ctx,
                                           int page, int variation) {
  uint32_t hash = companionMixHash((uint32_t)variation * 131UL +
                                   (uint32_t)page * 977UL + ctx.totalWeight);
  for (int phase = 0; phase < 16; phase++) {
    hash = companionMixHash(hash + (uint32_t)ctx.stepWeight[phase] * (phase + 17));
  }

  CompanionGroove groove;
  groove.hatPulses = 3 + (hash & 3);  // E(3..6,16)
  groove.hatRotation = (hash >> 3) & 15;
  groove.clapPulses = 2 + ((hash >> 7) % 3);  // E(2..4,16)
  groove.clapRotation = (hash >> 11) & 15;
  groove.tomRotation = (hash >> 15) & 15;
  groove.snareShiftA = companionSoftShift(hash >> 19);
  groove.snareShiftB = companionSoftShift(hash >> 22);
  groove.secondHalfShift = companionSoftShift(hash >> 25);
  groove.secondHalfRotation = 3 + ((hash >> 28) % 7);
  return groove;
}

FLASHMEM static uint16_t companionMaxPhaseWeight(const uint16_t weights[16]) {
  uint16_t maximum = 0;
  for (int phase = 0; phase < 16; phase++) maximum = max(maximum, weights[phase]);
  return maximum;
}

FLASHMEM static int companionRelativeWeight(uint16_t value, uint16_t maximum) {
  if (maximum == 0) return 0;
  return constrain((int)((uint32_t)value * 100UL / maximum), 0, 100);
}

// Percussion pitch row: stay tightly anchored to the channel's established home row
// so drum samples keep their tuned character instead of jumping wildly across the grid.
FLASHMEM static int companionPercussionRow(uint8_t channel, CompanionRole role, int phase,
                                  bool structural, int variation, const CompanionContext &ctx) {
  int home = (channel < 16 && ctx.channelHomeRow[channel] >= 1)
                 ? (int)ctx.channelHomeRow[channel]
                 : (int)companionDefaultHomeRow(role);
  if (structural) return constrain(home, 1, 16);

  if (role == CompanionRole::Kick || role == CompanionRole::Snare ||
      role == CompanionRole::Clap) {
    // Pickups and ghost hits stay on home row (or at most ±1 on final turnaround step).
    if (phase >= 14 && ((variation + phase) % 4 == 0)) {
      return constrain(home + ((variation & 1) ? 1 : -1), 1, 16);
    }
    return constrain(home, 1, 16);
  }

  if (role == CompanionRole::ClosedHat) {
    // Subtle open/accented hat inflection (±1 row on off-beats)
    if ((phase & 3) == 2 && ((variation + phase) % 3 == 0)) {
      return constrain(home + 1, 1, 16);
    }
    return constrain(home, 1, 16);
  }

  if (role == CompanionRole::Tom) {
    // Toms can step across 3 adjacent pitch rows (high-mid-low turnaround)
    static const int8_t tomContour[4] PROGMEM = {1, 0, 0, -1};
    int delta = (phase >= 12) ? tomContour[phase - 12] : ((phase & 4) ? 0 : 1);
    return constrain(home + delta, 1, 16);
  }

  return constrain(home, 1, 16);
}

FLASHMEM static int companionFreeRow(unsigned int step, int preferred, uint8_t channel) {
  preferred = constrain(preferred, 1, 16);
  // The live bank keeps another voice on the row and adds this note beside it.
  // Dense AGENT pages still hold one note, so any occupied cell stays blocked.
  auto blocked = [&](int row) {
    if (note.bank) return genHasVoice(step, row, channel);
    return genCellOccupied(step, row);
  };
  if (!blocked(preferred)) return preferred;
  for (int distance = 1; distance <= 4; distance++) {
    int up = preferred + distance;
    int down = preferred - distance;
    if (up <= 16 && !blocked(up)) return up;
    if (down >= 1 && !blocked(down)) return down;
  }
  return 0;
}

FLASHMEM static int companionChannelStepLimit(uint8_t channel) {
  if (channel == 11) return 3;
  return 1;  // samples 1–8 and each 13/14 synth lane are monophonic
}

FLASHMEM static bool companionPlaceLimited(unsigned int step, int preferredRow,
                                  uint8_t channel, int velocity,
                                  uint8_t probability = 100,
                                  uint8_t condition = 1) {
  int used = 0;
  for (int row = 1; row <= 16; row++) {
    if (genHasVoice(step, row, channel)) used++;
  }
  if (used >= companionChannelStepLimit(channel)) return false;

  int freeRow = companionFreeRow(step, preferredRow, channel);
  if (freeRow == 0) return false;
  placeGenNote(step, freeRow, channel, velocity, probability, condition);
  return true;
}

FLASHMEM static int companionVelocity(const CompanionContext &ctx, int phase, int base) {
  int velocity = base;
  if (ctx.stepWeight[phase] > 0) {
    int weighted = (int)(ctx.stepVelocity[phase] / ctx.stepWeight[phase]);
    if (weighted > 0 && weighted <= 127) velocity = (velocity * 2 + weighted) / 3;
  }
  bool quarter = (phase == 0 || phase == 4 || phase == 8 || phase == 12);
  bool eighth = (phase & 1) == 0;
  velocity += quarter ? random(6, 13) : (eighth ? random(-4, 5) : random(-14, -3));
  return constrain(velocity, 28, 126);
}

FLASHMEM static int companionTempoDensity() {
  int bpm = constrain((int)SMP.bpm, 40, 300);
  if (bpm >= 190) return 58;
  if (bpm >= 155) return 72;
  if (bpm <= 65) return 88;
  if (bpm <= 90) return 96;
  return 100;
}

// Synthesize a coherent 16-step phrase with an 8-step seed motif (Call) and an 8-step Answer
// that locks tightly to the other voices' groove, bass, and per-bar harmony.
FLASHMEM void generateCompanionChannelPage(int page, uint8_t channel,
                                         const CompanionContext &ctx,
                                         const CompanionHarmony &harm,
                                         const CompanionGroove &groove,
                                         int variation) {
  CompanionRole role = companionRoleForChannel(channel);
  if (role == CompanionRole::Unknown) return;

  unsigned int start = (unsigned int)(page - 1) * maxX + 1;
  unsigned int end = min((unsigned int)MAX_STEPS + 1u, start + maxX);
  int tempoDensity = companionTempoDensity();
  uint32_t seedHash = companionMixHash((uint32_t)variation * 2654435761UL +
                                       (uint32_t)page * 40503UL +
                                       (uint32_t)channel * 977UL);

  // If Ch 6 already plays a dense bassline, Ch 11 acts as a polyphonic chord/arp companion
  // in mid register instead of clashing on a second low bassline.
  bool ch11AsPolyComp = (channel == 11 && ctx.channelHitCount[6] >= 3);
  if (ch11AsPolyComp) {
    role = CompanionRole::Keys;
  }

  // Build an 8-step rhythmic + melodic motif cell so the second half of the bar
  // repeats the rhythmic hook with a musical cadence/answer instead of random noise.
  static const int8_t motifContours[8][8] PROGMEM = {
      {0, 0, 2, 1, 0, 4, 2, 1},
      {0, 2, 4, 2, 0, -1, 1, 2},
      {0, 4, 2, 0, 2, 1, 0, -1},
      {2, 1, 0, 2, 4, 2, 1, 0},
      {0, 1, 2, 4, 2, 1, 0, 2},
      {4, 2, 1, 0, 2, 4, 3, 2},
      {0, 0, 4, 4, 2, 2, 1, 0},
      {0, 2, 1, 3, 2, 0, -1, 0},
  };
  const int8_t *contour = motifContours[seedHash & 7];

  uint8_t callMask8 = 0;
  for (int s = 0; s < 8; s++) {
    bool k = (ctx.kickWeight[s] > 0) || (ctx.kickWeight[s + 8] > 0);
    bool sn = (ctx.snareWeight[s] > 0) || (ctx.clapWeight[s] > 0) ||
              (ctx.snareWeight[s + 8] > 0) || (ctx.clapWeight[s + 8] > 0);
    bool bs = (ctx.bassWeight[s] > 0) || (ctx.bassWeight[s + 8] > 0);
    bool hm = (ctx.harmonicWeight[s] > 0) || (ctx.harmonicWeight[s + 8] > 0);
    uint32_t stepH = companionMixHash(seedHash + (uint32_t)s * 313UL);

    if (role == CompanionRole::Bass) {
      bool onKick = k && !sn;
      bool pocketSync = !k && !sn && (s == 2 || s == 3 || s == 6 || s == 7) &&
                        ((stepH % 100) < (uint32_t)(38 + ctx.syncopationScore / 3));
      if (s == 0 || onKick || pocketSync || (ctx.empty && (s == 0 || s == 3 || s == 6))) {
        callMask8 |= (uint8_t)(1u << s);
      }
    } else if (role == CompanionRole::Keys) {
      // Interlock with bass/kick: favor chord downbeats and empty syncopated pockets
      bool chordBeat = (s == 0 || s == 4);
      bool offPocket = !sn && (!bs || s == 2 || s == 6) &&
                       (s == 2 || s == 3 || s == 6 || s == 7) &&
                       ((stepH % 100) < (uint32_t)((channel == 7) ? 45 : 32));
      if (chordBeat && ((stepH % 100) < 82)) callMask8 |= (uint8_t)(1u << s);
      else if (offPocket && !hm) callMask8 |= (uint8_t)(1u << s);
    }
  }
  if (role == CompanionRole::Bass && (callMask8 & 0x0Fu) == 0) callMask8 |= 0x01u;
  if (role == CompanionRole::Keys && callMask8 == 0) callMask8 |= 0x11u;

  int prevRow = (channel < 16 && ctx.channelHomeRow[channel] >= 1)
                    ? (int)ctx.channelHomeRow[channel]
                    : (int)companionDefaultHomeRow(role);

  for (unsigned int c = start; c < end; c++) {
    unsigned int pageOffset = c - start;
    int segment = pageOffset / 16;
    int phase = randStep16(pageOffset + 1) - 1;
    int bar = phase / 4;  // four harmonic slots across one 16-step page
    int halfStep = phase & 7;
    bool secondHalf = (phase >= 8);
    bool isTurnaround = (phase >= 12);
    bool quarter = (phase & 3) == 0;
    int segmentShift = segment > 0 ? groove.secondHalfShift : 0;
    int snareAnchorA = constrain(4 + groove.snareShiftA + segmentShift, 3, 5);
    int snareAnchorB = constrain(12 + groove.snareShiftB - segmentShift, 11, 13);
    bool backbeat = (phase == snareAnchorA || phase == snareAnchorB);
    bool structural = false;
    bool pitchedPerc = false;
    int chance = 0;
    int row = prevRow;
    int baseVelocity = (channel < 16 && ctx.channelHitCount[channel] > 0)
                           ? (int)ctx.channelMeanVel[channel]
                           : 94;

    switch (role) {
      case CompanionRole::Kick: {
        pitchedPerc = true;
        baseVelocity = 114;
        bool onSnare = (ctx.snareWeight[phase] > 0 || ctx.clapWeight[phase] > 0 || backbeat);
        if (phase == 0) {
          chance = 98;
          structural = true;
        } else if (phase == 8 && !onSnare) {
          chance = (SMP.bpm >= 150 && (variation & 1)) ? 35 : 88;
          structural = (chance >= 80);
        } else if (ctx.bassWeight[phase] > 0 && !onSnare) {
          chance = 78;
          structural = (phase == 4 || phase == 12);
        } else if (!onSnare && (phase == 6 || phase == 10 || phase == 14 || phase == 15)) {
          // Pickup kicks leading into beat 3 or next bar
          bool preSnareOrBar = (phase + 1 == snareAnchorB || phase >= 14);
          chance = preSnareOrBar ? 38 : 18;
        } else if (!onSnare && phase == 4 && (variation % 3 == 0)) {
          chance = 76;  // 4-on-the-floor feel
          structural = true;
        }
        break;
      }

      case CompanionRole::Snare: {
        pitchedPerc = true;
        baseVelocity = 106;
        if (backbeat) {
          chance = ctx.clapWeight[phase] ? 72 : 94;
          structural = true;
        } else {
          int next = (phase + 1) & 15;
          bool pocketEmpty = (ctx.kickWeight[phase] == 0 && ctx.bassWeight[phase] == 0);
          bool ghostPocket = pocketEmpty && (phase == 7 || phase == 9 || phase == 11 || phase == 15);
          bool turnaroundFill = (phase >= 14 && (segment > 0 || (variation & 1)));
          if (turnaroundFill) {
            chance = 52;
            baseVelocity = 78;
          } else if (ghostPocket && ctx.kickWeight[next] == 0) {
            chance = 26;
            baseVelocity = 62;
          } else {
            chance = 0;
          }
        }
        break;
      }

      case CompanionRole::ClosedHat: {
        pitchedPerc = true;
        baseVelocity = 80;
        int pulses = groove.hatPulses + ((tempoDensity >= 90) ? 2 : 0);
        int rotation = (groove.hatRotation + (segment > 0 ? groove.secondHalfRotation : 0)) & 15;
        bool offbeat8th = ((phase & 3) == 2);
        bool even8th = ((phase & 1) == 0);
        bool euclid = companionEuclideanHit(phase, constrain(pulses, 4, 8), rotation);
        if (offbeat8th) {
          chance = 92;
          structural = true;
          baseVelocity = 88;
        } else if (even8th || euclid) {
          chance = (ctx.snareWeight[phase] > 0) ? 55 : 80;
          structural = true;
          baseVelocity = 74;
        } else {
          // 16th ghost ticks in empty gaps or before snare
          bool preSnare = (((phase + 1) & 15) == snareAnchorA || ((phase + 1) & 15) == snareAnchorB);
          chance = (preSnare || isTurnaround) ? 38 : 14;
          baseVelocity = 58;
        }
        break;
      }

      case CompanionRole::Clap: {
        pitchedPerc = true;
        baseVelocity = 96;
        int rotation = (groove.clapRotation + (segment > 0 ? groove.secondHalfRotation : 0)) & 15;
        bool euclid = companionEuclideanHit(phase, groove.clapPulses, rotation);
        if (backbeat) {
          chance = ctx.snareWeight[phase] ? 64 : 88;
          structural = true;
        } else if (euclid && ctx.kickWeight[phase] == 0 && (phase == 3 || phase == 6 || phase == 11 || phase == 14 || phase == 15)) {
          chance = 34;
          baseVelocity = 78;
        }
        break;
      }

      case CompanionRole::Tom: {
        pitchedPerc = true;
        baseVelocity = 88;
        bool pocketFree = (ctx.kickWeight[phase] == 0 && ctx.snareWeight[phase] == 0);
        if (isTurnaround && pocketFree && (phase == 13 || phase == 14 || phase == 15)) {
          chance = 58;
          structural = (phase == 14);
        } else if (pocketFree && (phase == 3 || phase == 6 || phase == 11) &&
                   companionEuclideanHit(phase, 3, groove.tomRotation)) {
          chance = 28;
        }
        break;
      }

      case CompanionRole::Bass: {
        baseVelocity = 106;
        bool motifHit = ((callMask8 >> halfStep) & 1u) != 0;
        if (secondHalf && isTurnaround) {
          // Answer phrase in bar 4: walk up or syncopate into the loop turnaround
          motifHit = (phase == 12 && ctx.snareWeight[12] == 0) ||
                     (phase == 14) ||
                     (phase == 15 && (variation & 1));
        }
        if (ctx.kickWeight[phase] > 0 && ctx.snareWeight[phase] == 0) {
          chance = 92;
          structural = true;
        } else if (motifHit && ctx.snareWeight[phase] == 0) {
          chance = secondHalf ? 82 : 88;
          structural = (phase == 0 || phase == 8);
        } else {
          chance = 0;
        }

        if (chance > 0) {
          int degStep = contour[halfStep];
          if (phase == 0 || phase == 8 || (ctx.kickWeight[phase] > 0 && quarter)) {
            degStep = 0;  // Lock root on primary kick downbeats
          } else if (phase == 14) {
            degStep = 4;  // Fifth on beat 4.5
          } else if (phase == 15) {
            degStep = 6;  // Leading scale tone into bar 0 root
          } else if (secondHalf) {
            degStep = contour[(halfStep + 2) & 7];  // Answered contour in second half
          }
          int pc = companionDegreeToPc(harm, bar, CompanionRole::Bass, degStep,
                                       quarter || ctx.kickWeight[phase] > 0);
          int prefer = (phase == 14 || ( !quarter && (halfStep & 1))) ? 5 : 3;
          row = companionPcToChannelRow(pc, channel, 1, 8, prefer);
          prevRow = row;
        }
        break;
      }

      case CompanionRole::Keys: {
        baseVelocity = ch11AsPolyComp ? 84 : 86;
        bool motifHit = ((callMask8 >> halfStep) & 1u) != 0;
        if (secondHalf && phase >= 13) {
          // Melodic/chord answer turnaround at end of phrase
          motifHit = (phase == 14) || (phase == 15 && (channel == 7));
        }
        // Keep 13 and 14 locked together as a 2-voice synth section
        if (channel == 13 || channel == 14) {
          bool chordStab = (phase == 0 || phase == 6 || phase == 8 || phase == 12 ||
                            (phase == 3 && (variation & 1)) ||
                            (phase == 14 && ((variation + segment) & 1)));
          if (ctx.snareWeight[phase] > 0 && !quarter) chordStab = false;
          if (!chordStab) continue;
          row = companionChordLaneRow(harm, bar, channel, variation + segment * 3, prevRow);
          prevRow = row;
          companionPlaceLimited(c, row, channel,
                                companionVelocity(ctx, phase, baseVelocity));
          continue;
        }

        if (ch11AsPolyComp) {
          // Polyphonic chord comping on Ch 11 in pockets around the bass/snare
          bool compHit = (phase == 0 || phase == 6 || phase == 8 || phase == 12 ||
                          (phase == 2 && ctx.bassWeight[2] == 0) ||
                          (phase == 14 && ctx.snareWeight[14] == 0));
          if (!compHit) continue;
          int8_t chord[4];
          int nChord = companionChordPcs(harm, bar, true, chord);
          int voices = (phase == 0 || phase == 8) ? 3 : 2;
          int vel = companionVelocity(ctx, phase, baseVelocity);
          for (int v = 0; v < voices; v++) {
            int pc = chord[(v + bar + (variation & 1)) % nChord];
            int targetPrefer = 6 + v * 3;
            int r = companionPcToChannelRow(pc, channel, 4, 15, targetPrefer);
            companionPlaceLimited(c, r, channel, max(36, vel - v * 6));
          }
          continue;
        }

        // Channel 7 (or Ch 11 when not poly-comping): motif-driven melodic hook with Call & Answer
        if (!motifHit) continue;
        int degStep = contour[halfStep];
        if (secondHalf) {
          // Answer phrase: step the contour by a 3rd in bars 3–4 and resolve to chord root/3rd on last hit
          degStep = isTurnaround ? ((phase == 14) ? 2 : 0) : (degStep + 2);
        }
        int pc = companionDegreeToPc(harm, bar, CompanionRole::Keys, degStep, quarter);
        int prefer = constrain(prevRow + ((degStep > 2) ? 1 : -1), 5, 14);
        row = companionPcToChannelRow(pc, channel, 3, 16, prefer);
        prevRow = row;
        companionPlaceLimited(c, row, channel,
                              companionVelocity(ctx, phase, baseVelocity));
        continue;
      }

      case CompanionRole::VocalsPad: {
        // Channel 8: sustained voice-led chord tones on harmonic boundaries
        baseVelocity = 74;
        bool padHit = (phase == 0 || phase == 8 ||
                       (phase == 12 && harm.degree[3] != harm.degree[2]));
        if (!padHit) continue;
        int toneIdx = (bar + (variation & 1) + segment) % 3;
        int pc = companionDegreeToPc(harm, bar, CompanionRole::VocalsPad, toneIdx, true);
        row = companionPcToChannelRow(pc, channel, 4, 15, prevRow);
        prevRow = row;
        companionPlaceLimited(c, row, channel,
                              companionVelocity(ctx, phase, baseVelocity));
        continue;
      }

      default:
        break;
    }

    if (chance <= 0) continue;
    if (!structural) chance = chance * tempoDensity / 100;
    chance = constrain(chance, 0, 100);
    if ((int)random(100) >= chance) continue;

    if (pitchedPerc) {
      row = companionPercussionRow(channel, role, phase, structural, variation, ctx);
    }
    companionPlaceLimited(c, row, channel,
                          companionVelocity(ctx, phase, baseVelocity));
  }
}

// One-level undo for FN+encoder 2 generation (page-row FN+0100 restores this).
static bool generationUndoValid = false;
void appInvalidateGenerationUndo() { generationUndoValid=false; }
static unsigned generationUndoPage = 0;
static unsigned generationUndoWidth = 0;

FLASHMEM static void captureGenerationUndo(int page) {
  extern NoteGridView pageTmp;
  const unsigned start = (unsigned)(page - 1) * maxX + 1;
  const unsigned end = min((unsigned)MAX_STEPS + 1u, start + maxX);
  const unsigned cols = end - start;
  if (note.bank && pageTmp.bank) {
    noteBankClear(*pageTmp.bank);
    for (uint16_t i = 0; i < note.bank->count; ++i) {
      const StoredNote &item = note.bank->notes[i];
      if (item.step < start || item.step >= end) continue;
      noteBankPut(*pageTmp.bank, (uint16_t)(item.step - start + 1), item.row, noteFromStored(item));
    }
  } else {
    for (unsigned i = 0; i < cols; ++i) {
      for (unsigned row = 1; row <= 16; ++row) {
        pageTmp[i + 1][row] = note[start + i][row];
      }
    }
  }
  generationUndoPage = (unsigned)page;
  generationUndoWidth = cols;
  generationUndoValid = true;
}

FLASHMEM bool undoLastGeneration() {
  if (!generationUndoValid) return false;
  extern NoteGridView pageTmp;
  const unsigned page = generationUndoPage;
  const unsigned cols = generationUndoWidth;
  const unsigned start = (page - 1) * maxX + 1;
  if (note.bank && pageTmp.bank) {
    for (int i = note.bank->count - 1; i >= 0; --i) {
      const uint16_t step = note.bank->notes[i].step;
      if (step >= start && step < start + cols) noteBankEraseAt(*note.bank, i);
    }
    for (uint16_t i = 0; i < pageTmp.bank->count; ++i) {
      const StoredNote &item = pageTmp.bank->notes[i];
      const unsigned step = start + item.step - 1;
      if (step > MAX_STEPS) continue;
      noteBankPut(*note.bank, (uint16_t)step, item.row, noteFromStored(item));
    }
  } else {
    for (unsigned i = 0; i < cols; ++i) {
      const unsigned step = start + i;
      if (step > MAX_STEPS) break;
      for (unsigned row = 1; row <= 16; ++row) {
        note[step][row] = pageTmp[i + 1][row];
      }
    }
  }
  generationUndoValid = false;
  updateLastPage();
  return true;
}

FLASHMEM void drawRandoms() {
  uint8_t channel = (uint8_t)GLOB.currentChannel;
  if (!companionChannelSupported(channel)) return;

  int page = constrain((int)GLOB.edit, 1, companionEffectivePages());
  int activePages = companionActivePages();
  CompanionContext context = analyzeCompanionContext(1, activePages, page, channel);
  int seed = random(0, 256);
  CompanionHarmony harm = companionMakeHarmony(context, seed);
  CompanionGroove groove = companionMakeGroove(context, page, seed);

  captureGenerationUndo(page);
  clearCompanionChannelPage(page, channel);
  generateCompanionChannelPage(page, channel, context, harm, groove, seed);
  updateLastPage();
}

// DRAW + FN + long-press encoder 2: preserve populated channels on this page
// and add a curated subset of complementary voices (not all voices at once)
// using the same context-aware companion engine so each generated voice locks to the previous ones.
FLASHMEM void drawRandomsMultiPage() {
  extern bool isChildVoiceDisabled(int channel);
  int page = constrain((int)GLOB.edit, 1, companionEffectivePages());
  int activePages = companionActivePages();
  int seed = random(1, 256);

  // Curated subset of voices 1..14 (typically 5–7 voices, never all 11 at once):
  // - Drums: Kick (1) + Snare (2) or Clap (4) (or both occasionally) + Hat (3) + optional Tom (5)
  // - Bass: Ch 6 or Ch 11 (or Ch 6 bass + Ch 11 poly comping occasionally)
  // - Melodic/Synth: one or two of {Ch 7 lead, Ch 13+14 synth dyad, Ch 8 pad}
  bool pick[16] = {};
  pick[1] = (random(100) < 90);  // Kick almost always anchors
  int backbeatPick = random(100);
  if (backbeatPick < 48) {
    pick[2] = true;              // Snare
  } else if (backbeatPick < 78) {
    pick[4] = true;              // Clap
  } else {
    pick[2] = true;              // Snare + Clap layered
    pick[4] = true;
  }
  pick[3] = (random(100) < 82);  // Closed hat
  pick[5] = (random(100) < 35);  // Occasional tom/percussion

  int bassPick = random(100);
  if (bassPick < 45) {
    pick[6] = true;              // Sample bass
  } else if (bassPick < 82) {
    pick[11] = true;             // Poly synth bass
  } else {
    pick[6] = true;              // Sample bass + Ch 11 poly chord comp
    pick[11] = true;
  }

  int harmPick = random(100);
  if (harmPick < 38) {
    pick[7] = true;              // Sample keys/melody
  } else if (harmPick < 76) {
    pick[13] = true;             // Paired mono synths
    pick[14] = true;
  } else {
    pick[7] = true;
    pick[8] = true;              // Melody + pad
  }
  if (!pick[8] && random(100) < 30) {
    pick[8] = true;              // Occasional pad glue
  }

  // Protect whole populated channels, including velocities, conditions and MIDI
  // pitches. Existing notes also remain available to the harmonic/groove analysis.
  uint16_t populated = 0;
  const unsigned start = (unsigned)(page - 1) * maxX + 1;
  const unsigned end = min((unsigned)MAX_STEPS + 1u, start + maxX);
  for (unsigned step = start; step < end; ++step) {
    for (unsigned row = 1; row <= 16; ++row) {
      if (note.bank) {
        for (int i = noteBankLowerBound(*note.bank, (uint16_t)step); i < note.bank->count && note.bank->notes[i].step == step; ++i) {
          const unsigned channel = note.bank->notes[i].channel;
          if (channel > 0 && channel < 16) populated |= (uint16_t)(1u << channel);
        }
        break;
      }
      const unsigned channel = note[step][row].channel;
      if (channel > 0 && channel < 16) populated |= (uint16_t)(1u << channel);
    }
  }

  captureGenerationUndo(page);

  CompanionContext baseCtx = analyzeCompanionContext(1, max(activePages, page), page, 0);
  CompanionHarmony pageHarm = companionMakeHarmony(baseCtx, seed);
  CompanionGroove pageGroove = companionMakeGroove(baseCtx, page, seed);

  // Generate in musical role order so each voice reacts to the voices already placed on this page
  static const uint8_t generationOrder[] PROGMEM = {1, 2, 4, 3, 5, 6, 11, 13, 14, 7, 8};
  for (uint8_t ch : generationOrder) {
    // Respect the displayed/edit page mute map, including PMOD NEXT while another page plays.
    if (!pick[ch] || (populated & (1u << ch)) || isChildVoiceDisabled(ch) || getMuteStateForUI(ch)) continue;
    CompanionContext ctx = analyzeCompanionContext(1, max(activePages, page), page, ch);
    generateCompanionChannelPage(page, ch, ctx, pageHarm, pageGroove, seed);
  }

  updateLastPage();
}

// Generate rhythmic patterns for channels 1-4
FLASHMEM void generateRhythmicPattern(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony) {
  // Define 4/4 time signature patterns with more sophisticated rhythms
  
  // Different rhythm patterns for different channels
  int patternType = (channel - 1) % 4;
  
  for(unsigned int c = start; c < end; c++) {
    int x_rel = c - start + 1;
    int beatPosition = randStep16((unsigned int)x_rel); // tile 16-step groove across maxX
    
    bool shouldPlay = false;
    int velocity = defaultVelocity;
    
    switch(patternType) {
      case 0: // Channel 1: Kick-like pattern
        shouldPlay = (beatPosition == 1 || beatPosition == 9); // Beat 1 and 3
        // Add some ghost notes for groove
        if(random(0, 100) < 20 && (beatPosition == 5 || beatPosition == 13)) {
          shouldPlay = true;
          velocity = 60; // Ghost note
        } else {
          velocity = 120; // Strong kick
        }
        break;
      case 1: // Channel 2: Snare-like pattern  
        shouldPlay = (beatPosition == 5 || beatPosition == 13); // Beat 2 and 4
        // Add some ghost snares
        if(random(0, 100) < 30 && (beatPosition == 3 || beatPosition == 7 || beatPosition == 11 || beatPosition == 15)) {
          shouldPlay = true;
          velocity = 70; // Ghost snare
        } else {
          velocity = 100; // Strong snare
        }
        break;
      case 2: // Channel 3: Hi-hat pattern
        shouldPlay = (beatPosition % 2 == 0); // Every other beat
        // Add some open hi-hats
        if(random(0, 100) < 15 && (beatPosition == 5 || beatPosition == 13)) {
          velocity = 90; // Open hi-hat
        } else {
          velocity = 80; // Closed hi-hat
        }
        break;
      case 3: // Channel 4: Percussion pattern
        // More musical percussion with accent patterns
        if(beatPosition == 1 || beatPosition == 9) {
          shouldPlay = true;
          velocity = 110; // Accent
        } else if(random(0, 100) < 40) {
          shouldPlay = true;
          velocity = 85; // Regular hit
        }
        break;
    }
    
    if(shouldPlay) {
      // Choose a rhythmically appropriate note with harmonic awareness
      int noteRow = 1; // Default to root
      if(harmony.hasRoot) {
        noteRow = harmony.rootNote;
        // Add some harmonic variation
        if(random(0, 100) < 20) {
          if(harmony.hasFifth) noteRow = 5;
          else if(harmony.hasThird) noteRow = (harmony.isMajor) ? 3 : 6;
        }
      } else if(harmony.hasFifth) {
        noteRow = 5;
      } else {
        noteRow = random(1, 9); // Random if no harmony detected
      }
      
      placeRandomNoteIfEmpty(c, noteRow, channel, velocity);
    }
  }
}

// Generate melodic patterns for channels 5-8
FLASHMEM void generateMelodicPattern(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony) {
  // Define scale notes based on harmonic analysis
  int scaleNotes[8];
  int scaleSize = 0;
  
  if(harmony.isMajor) {
    int majorScale[] = {1, 3, 5, 6, 8, 10, 12, 13};
    for(int i = 0; i < 8; i++) {
      scaleNotes[i] = majorScale[i];
    }
    scaleSize = 8;
  } else if(harmony.isMinor) {
    int minorScale[] = {6, 8, 10, 11, 13, 15, 1, 3};
    for(int i = 0; i < 8; i++) {
      scaleNotes[i] = minorScale[i];
    }
    scaleSize = 8;
  } else {
    // Default pentatonic scale
    int pentatonic[] = {1, 3, 5, 8, 10};
    for(int i = 0; i < 5; i++) {
      scaleNotes[i] = pentatonic[i];
    }
    scaleSize = 5;
  }
  
  // Different melodic styles for different voice channels
  int voiceType = (channel - 5) % 4;
  int phraseLength = 4; // 4-beat phrases
  int currentNote = 0;
  
  for(unsigned int c = start; c < end; c++) {
    int x_rel = c - start + 1;
    int beatPosition = randStep16((unsigned int)x_rel); // tile 16-step groove across maxX
    
    // Create melodic phrases with musical intervals
    if(beatPosition % phraseLength == 1) {
      // Start of phrase - choose a strong note
      currentNote = random(0, scaleSize);
    } else {
      // Continue phrase with musical motion
      int direction = random(0, 5); // More options for musical variety
      
      switch(voiceType) {
        case 0: // Voice 1: Smooth step-wise motion
          if(direction == 1 && currentNote < scaleSize - 1) currentNote++;
          else if(direction == 2 && currentNote > 0) currentNote--;
          else if(direction == 3 && currentNote < scaleSize - 2) currentNote += 2;
          else if(direction == 4 && currentNote > 1) currentNote -= 2;
          break;
        case 1: // Voice 2: More leaps and jumps
          if(direction == 1 && currentNote < scaleSize - 1) currentNote++;
          else if(direction == 2 && currentNote > 0) currentNote--;
          else if(direction == 3 && currentNote < scaleSize - 3) currentNote += 3;
          else if(direction == 4 && currentNote > 2) currentNote -= 3;
          break;
        case 2: // Voice 3: Arpeggio-like patterns
          if(direction == 1) currentNote = (currentNote + 2) % scaleSize;
          else if(direction == 2) currentNote = (currentNote + 3) % scaleSize;
          else if(direction == 3) currentNote = (currentNote + 4) % scaleSize;
          else if(direction == 4) currentNote = (currentNote - 1 + scaleSize) % scaleSize;
          break;
        case 3: // Voice 4: Sustained notes with occasional movement
          if(direction == 1 && currentNote < scaleSize - 1) currentNote++;
          else if(direction == 2 && currentNote > 0) currentNote--;
          // Otherwise stay on same note (sustained)
          break;
        }
      }
    
    // Add rhythmic variation based on voice type
    bool shouldPlay = false;
    int velocity = defaultVelocity;
    
    switch(voiceType) {
      case 0: // Voice 1: Regular rhythm
        if(beatPosition % 2 == 1) shouldPlay = true;
        else if(random(0, 100) < 30) shouldPlay = true;
        velocity += random(-15, 16);
        break;
      case 1: // Voice 2: Syncopated rhythm
        if(random(0, 100) < 60) shouldPlay = true;
        velocity += random(-10, 21);
        break;
      case 2: // Voice 3: Arpeggio rhythm
        if(beatPosition % 4 == 1) shouldPlay = true;
        else if(random(0, 100) < 25) shouldPlay = true;
        velocity += random(-5, 26);
        break;
      case 3: // Voice 4: Sustained notes
        if(beatPosition == 1 || beatPosition == 9) shouldPlay = true;
        else if(random(0, 100) < 20) shouldPlay = true;
        velocity += random(-5, 11); // Less velocity variation
        break;
    }
    
    if(shouldPlay && scaleSize > 0) {
      int noteRow = scaleNotes[currentNote];
      placeRandomNoteIfEmpty(c, noteRow, channel, velocity);
    }
  }
}

// Generate bass or main melody for channel 11
FLASHMEM void generateBassOrMelody(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony) {
  // Channel 11 should primarily be bass lines (80% bass, 20% melody)
  bool generateBass = (random(0, 100) < 80);
  
  if(generateBass) {
    // Generate bass line
    generateBassLine(start, end, channel, harmony);
  } else {
    // Generate main melody (with reduced chords)
    generateMainMelody(start, end, channel, harmony);
  }
}

// Generate bass line
FLASHMEM void generateBassLine(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony) {
  // Classic bass notes: root, third, fifth, octave (low register)
  int bassNotes[] = {1, 2, 3, 4, 5, 6, 7, 8}; // Low register (C3 to C4)
  int bassSize = 8;
  
  int currentBassNote = 0;
  int phraseLength = 4; // Shorter phrases for bass
  
  for(unsigned int c = start; c < end; c++) {
    int x_rel = c - start + 1;
    int beatPosition = randStep16((unsigned int)x_rel); // tile 16-step groove across maxX
    
    // Create bass phrases
    if(beatPosition % phraseLength == 1) {
      currentBassNote = random(0, bassSize);
    } else {
      // Bass motion - mostly stepwise with occasional leaps
      int direction = random(0, 6);
      if(direction == 1 && currentBassNote < bassSize - 1) currentBassNote++;
      else if(direction == 2 && currentBassNote > 0) currentBassNote--;
      else if(direction == 3 && currentBassNote < bassSize - 3) currentBassNote += 2; // Leap up
      else if(direction == 4 && currentBassNote > 2) currentBassNote -= 2; // Leap down
    }
    
    // Bass plays on strong beats with some off-beat variation
    bool shouldPlay = false;
    if(beatPosition == 1 || beatPosition == 5 || beatPosition == 9 || beatPosition == 13) {
      shouldPlay = true; // Strong beats
    } else if(random(0, 100) < 25) {
      shouldPlay = true; // Some off-beats
    }
    
    if(shouldPlay) {
      int noteRow = bassNotes[currentBassNote];
      placeRandomNoteIfEmpty(c, noteRow, channel, defaultVelocity + random(10, 31));
    }
  }
}

// Generate main melody
FLASHMEM void generateMainMelody(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony) {
  // Melody uses higher register and more complex patterns
  int melodyNotes[] = {10, 12, 13, 15, 1, 3, 5, 6};
  int melodySize = 8;
  
  int currentNote = 0;
  int phraseLength = 8; // Longer phrases for melody
  
  for(unsigned int c = start; c < end; c++) {
    int x_rel = c - start + 1;
    int beatPosition = randStep16((unsigned int)x_rel); // tile 16-step groove across maxX
    
    // Create melodic phrases
    if(beatPosition % phraseLength == 1) {
      currentNote = random(0, melodySize);
    } else {
      // Melodic motion with larger intervals
      int direction = random(0, 5); // More variation
      if(direction == 1 && currentNote < melodySize - 1) currentNote++;
      else if(direction == 2 && currentNote > 0) currentNote--;
      else if(direction == 3 && currentNote < melodySize - 2) currentNote += 2;
      else if(direction == 4 && currentNote > 1) currentNote -= 2;
    }
    
    // Melody plays more frequently
    bool shouldPlay = false;
    if(random(0, 100) < 70) shouldPlay = true;
    
    if(shouldPlay && melodySize > 0) {
      // Decide how many notes to play (mostly single notes, occasional chords)
      int noteCount;
      int chordChance = random(0, 100);
      if(chordChance < 80) {
        noteCount = 1; // 80% single notes
      } else if(chordChance < 95) {
        noteCount = 2; // 15% two-note chords
      } else {
        noteCount = 3; // 5% three-note chords
      }
      
      int rootNote = melodyNotes[currentNote];
      
      if(noteCount == 1) {
        placeRandomNoteIfEmpty(c, rootNote, channel, defaultVelocity + random(-10, 31));
      } else if(noteCount == 2) {
        // Two-note chord - convert rootNote (1-16) to piano index (0-15), add intervals, convert back
        int rootPianoIndex = rootNote - 1; // Convert 1-16 to 0-15
        int intervalChoice = random(0, 4); // 0-3 for different intervals
        int secondPianoIndex;
        
        switch(intervalChoice) {
          case 0: secondPianoIndex = rootPianoIndex + 3; break;  // Minor third (C-Eb)
          case 1: secondPianoIndex = rootPianoIndex + 5; break;  // Perfect fourth (C-F)
          case 2: secondPianoIndex = rootPianoIndex + 7; break;  // Perfect fifth (C-G)
          case 3: secondPianoIndex = rootPianoIndex + 12; break; // Perfect octave (C-C)
        }
        
        // Ensure piano index stays within valid range (0-15)
        if(secondPianoIndex > 15) secondPianoIndex -= 12;  // Octave down
        if(secondPianoIndex < 0) secondPianoIndex += 12;   // Octave up
        
        int secondNote = secondPianoIndex + 1; // Convert back to 1-16
        
        placeRandomNoteIfEmpty(c, rootNote, channel, defaultVelocity + random(-5, 21));
        placeRandomNoteIfEmpty(c, secondNote, channel, defaultVelocity + random(-10, 16));
      } else { // noteCount == 3
        // Three-note chord - 50% major, 50% minor (with occasional sus4)
        int chordType;
        if(random(0, 100) < 90) {
          // 90% chance for major or minor (45% each)
          chordType = random(0, 2); // 0 = major, 1 = minor
        } else {
          // 10% chance for sus4
          chordType = 2;
        }
        
        // Convert rootNote (1-16) to piano index (0-15)
        int rootPianoIndex = rootNote - 1;
        int secondPianoIndex, thirdPianoIndex;
        
        switch(chordType) {
          case 0: // Major triad (C-E-G)
            secondPianoIndex = rootPianoIndex + 4;  // Major third (C to E)
            thirdPianoIndex = rootPianoIndex + 7;   // Perfect fifth (C to G)
            break;
          case 1: // Minor triad (C-Eb-G)
            secondPianoIndex = rootPianoIndex + 3;  // Minor third (C to Eb)
            thirdPianoIndex = rootPianoIndex + 7;    // Perfect fifth (C to G)
            break;
          case 2: // Sus4 chord (C-F-G)
            secondPianoIndex = rootPianoIndex + 5;  // Perfect fourth (C to F)
            thirdPianoIndex = rootPianoIndex + 7;    // Perfect fifth (C to G)
            break;
        }
        
        // Ensure piano indices stay within valid range (0-15)
        if(secondPianoIndex > 15) secondPianoIndex -= 12;  // Octave down
        if(thirdPianoIndex > 15) thirdPianoIndex -= 12;    // Octave down
        if(secondPianoIndex < 0) secondPianoIndex += 12;   // Octave up
        if(thirdPianoIndex < 0) thirdPianoIndex += 12;      // Octave up
        
        int secondNote = secondPianoIndex + 1; // Convert back to 1-16
        int thirdNote = thirdPianoIndex + 1;   // Convert back to 1-16
        
        placeRandomNoteIfEmpty(c, rootNote, channel, defaultVelocity + random(-5, 21));
        placeRandomNoteIfEmpty(c, secondNote, channel, defaultVelocity + random(-10, 16));
        placeRandomNoteIfEmpty(c, thirdNote, channel, defaultVelocity + random(-10, 16));
      }
    }
  }
}

// Context-aware rhythmic pattern generation that preserves base page rhythm

// Context-aware melodic pattern generation that preserves base page melody

// Generate genre-based track from page 1 to selected length
FLASHMEM void generateGenreTrack() {
  if(patternFamilyBusy())return;
  beginNewPattern();
  // Clear ALL pages first (complete reset)
  if (note.bank) noteBankClear(*note.bank);
  else {
    for (unsigned int page = 1; page <= maxPages; page++) {
      unsigned int start = (page - 1) * 16 + 1;
      unsigned int end = page * 16;
      for (unsigned int c = start; c <= end; c++) {
        for (int row = 1; row <= 16; row++) {
          note[c][row].channel = 0;
          note[c][row].velocity = 0;
          note[c][row].probability = 100;
          note[c][row].condition = 1;
          note[c][row].midiPitch = NOTE_MIDI_PITCH_NONE;
        }
      }
    }
  }
  
  // Generate genre-specific patterns ONLY from page 1 to genreLength (exact count)
  for (unsigned int page = 1; page <= genreLength; page++) {
    unsigned int start = (page - 1) * 16 + 1;
    unsigned int end = page * 16;
    
    switch (genreType) {
      case 0: // BLNK - Already cleared above
        break;
        
      case 1: // TECH - Techno patterns
        generateTechnoPattern(start, end, page);
        break;
        
      case 2: // HIPH - Hip-hop patterns
        generateHipHopPattern(start, end, page);
        break;
        
      case 3: // DNB patterns
        generateDnBPattern(start, end, page);
        break;
        
      case 4: // HOUS - House patterns
        generateHousePattern(start, end, page);
        break;

      case 5: // DEEP - minimal deep house, the groove DEEP AGEN keeps
        generateDeepPattern(start, end, page);
        break;
        
      case 6: // AMBT - Ambient patterns
        generateAmbientPattern(start, end, page);
        break;
    }
  }
  
  // Set genre-appropriate BPM
  setGenreBPM();

  extern void resetAllChannelVolumesToDefault();
  resetAllChannelVolumesToDefault();
  if (genreType == 5) { // DEEP mixes like pattern 52: second kick and chords sit back
    extern void reapplyAllSampleChannelGains();
    SMP.channelVol[7] = 10; lastChannelVolBeforeMute[7] = 10;
    SMP.channelVol[11] = 11; lastChannelVolBeforeMute[11] = 11;
    reapplyAllSampleChannelGains();
  }
  // Fresh NEW/BLNK (and every genre template) must not inherit prior mutes.
  extern bool globalMutes[maxY];
  extern bool pageMutes[maxPages][maxY];
  for (int ch = 0; ch < maxY; ch++) {
    globalMutes[ch] = false;
    SMP.globalMutes[ch] = false;
    for (int page = 0; page < maxPages; page++) {
      pageMutes[page][ch] = false;
      SMP.pageMutes[page][ch] = false;
    }
    SMP.mute[ch] = 0;
  }
  unmuteAllChannels();
  updateLastPage();
  subpatternNotePagesLoaded();
  subpatternFinishHelperFill();
  
  // Auto close menu after generation
  switchMode(&draw);
}

// Set genre-appropriate BPM
FLASHMEM void setGenreBPM() {
  int targetBPM = 100; // Default BPM
  
  switch (genreType) {
    case 0: // BLNK
      targetBPM = 100; // Default
      break;
    case 1: // TECH - Techno
      targetBPM = 128 + random(-4, 5); // 124-132 BPM
      break;
    case 2: // HIPH - Hip-hop
      targetBPM = 85 + random(-3, 4); // 82-88 BPM
      break;
    case 3: // DNB pattern
      targetBPM = 174 + random(-4, 5); // 170-178 BPM
      break;
    case 4: // HOUS - House
      targetBPM = 124 + random(-4, 5); // 120-128 BPM
      break;
    case 5: // DEEP - minimal deep house
      targetBPM = 120;
      break;
    case 6: // AMBT - Ambient
      targetBPM = 70 + random(-5, 6); // 65-75 BPM
      break;
  }
  
  // Set the BPM directly in SMP.bpm and update the BPM mode
  SMP.bpm = targetBPM;
  
  // Update the BPM mode position
  syncBpmEncoderPositions();
  
  // If currently in BPM mode, update the encoder
  if (currentMode == &bpmMode) {
    Encoder[0].writeCounter((int32_t)bpmMode.pos[0]);
    Encoder[3].writeCounter((int32_t)bpmMode.pos[3]);
  }
  
  // Apply the BPM immediately by updating the playback timer
  applyBPMDirectly(targetBPM);
}

// Apply BPM directly without relying on MIDI clock condition
void applyBPMDirectly(float bpm) {
  if (bpm > 0) { // Avoid division by zero
    playNoteInterval = 60000000.0 / ((double)bpm * 4.0);
    playTimer.update(playNoteInterval);
    fillTimer.update(playNoteInterval / 4.0);
  }
}

// Beat templates (NEW > TECH/HIPH/DNB/HOUS/DEEP/AMBT) use the kit AGEN arranges:
// 1 kick, 2 snare, 3 closed hat, 4 clap, 5 tom, 6 bass sample (C2 at its own
// pitch), 7 second kick, 8 vocals, 11 chords, 13 lead. A sample on its home row
// (voice + 1) plays at its own pitch; pitched notes carry an explicit midiPitch.
// Samples retrigger on held cells, so only CH11 and CH13 hold notes.
struct GenreChord { uint8_t bass; uint8_t tones[3]; };

FLASHMEM static void genrePitched(unsigned c, uint8_t ch, int midi, int vel, uint8_t prob = 100, uint8_t cond = 1) {
  int row = (int)ch + 1 + midi - 60;
  while (row > 16) row -= 12;
  while (row < 1) row += 12;
  for (int d = 0; d < 16; ++d) {
    int r = row + d;
    if (r > 16 || genCellOccupied(c, r)) r = row - d;
    if (r < 1 || r > 16 || genCellOccupied(c, r)) continue;
    placeGenNote(c, r, ch, vel, prob, cond);
    genSetPitch(c, r, ch, (uint8_t)midi);
    return;
  }
}

FLASHMEM static void genreHit(unsigned c, uint8_t ch, int vel, uint8_t prob = 100, uint8_t cond = 1) {
  const int home = (int)ch + 1;
  if (!genCellOccupied(c, home)) placeGenNote(c, home, ch, vel, prob, cond);
  else genrePitched(c, ch, 60, vel, prob, cond);
}

FLASHMEM static void genreChord(unsigned c, const GenreChord &chord, int vel, uint8_t prob = 100, uint8_t cond = 1) {
  for (int tone = 0; tone < 3; ++tone) genrePitched(c, 11, chord.tones[tone], vel, prob, cond);
}

// A chord head followed by held cells; `steps` must stay inside the bar.
FLASHMEM static void genreHeldChord(unsigned c, const GenreChord &chord, int vel, unsigned steps) {
  for (unsigned s = 0; s < steps; ++s) genreChord(c + s, chord, vel, 100, s ? NOTE_CONDITION_GLIDE : 1);
}

FLASHMEM static void genreHeldLead(unsigned c, int midi, int vel, unsigned steps) {
  for (unsigned s = 0; s < steps; ++s) genrePitched(c + s, 13, midi, vel, 100, s ? NOTE_CONDITION_GLIDE : 1);
}

static inline int genreJitter(int vel) { return vel + (int)random(-4, 5); }

// Techno, A minor i–i–VI–VII: straight kick doubled by voice 7 on the one and
// three, clap backbeat, offbeat hats over soft sixteenths, offbeat bass, stabs.
FLASHMEM void generateTechnoPattern(unsigned int start, unsigned int end, unsigned int page) {
  static const GenreChord loop[] = {
    {57, {57, 60, 64}}, // Am
    {57, {57, 60, 64}}, // Am
    {53, {57, 60, 65}}, // F
    {55, {55, 59, 62}}  // G
  };
  const unsigned p = page - 1;
  const GenreChord &chord = loop[p & 3];
  for (unsigned c = start; c <= end; ++c) {
    const int beat = (int)(c - start) + 1;
    const bool quarter = beat % 4 == 1, offbeat = beat % 4 == 3;
    if (quarter) genreHit(c, 1, beat == 1 ? 120 : 112);
    if (beat == 1 || beat == 9) genreHit(c, 7, 96);
    if (beat == 5 || beat == 13) genreHit(c, 4, 104);
    if (offbeat) genreHit(c, 3, genreJitter(92));
    else if (beat % 2 == 0) genreHit(c, 3, genreJitter(50), 70);
    if ((p & 1) && (beat == 8 || beat == 15)) genreHit(c, 5, 72, 60);
    if (beat == 4 || beat == 11) genreChord(c, chord, 66, beat == 4 ? 70 : 100);
    if (offbeat) genrePitched(c, 6, chord.bass, 100);
    if ((p & 3) == 3 && beat == 16) genrePitched(c, 6, chord.bass + 12, 84, 70);
  }
}

// Hip-hop, D minor i–VI–iv–v in sevenths: boom-bap kick, hard backbeat, swung
// eighth hats, bass on the kick, held Rhodes-style chords, a short lead answer.
FLASHMEM void generateHipHopPattern(unsigned int start, unsigned int end, unsigned int page) {
  static const GenreChord loop[] = {
    {62, {60, 65, 69}}, // Dm7
    {58, {57, 62, 65}}, // Bbmaj7
    {55, {58, 62, 65}}, // Gm7
    {57, {60, 64, 67}}  // Am7
  };
  const unsigned p = page - 1;
  const GenreChord &chord = loop[p & 3];
  for (unsigned c = start; c <= end; ++c) {
    const int beat = (int)(c - start) + 1;
    if (beat == 1 || beat == 11) genreHit(c, 1, beat == 1 ? 118 : 108);
    if (beat == 8) genreHit(c, 1, 96);
    if ((p & 1) && beat == 15) genreHit(c, 1, 92, 70);
    if (beat == 5 || beat == 13) genreHit(c, 2, 112);
    if ((p & 1) && beat == 13) genreHit(c, 4, 78);
    if (beat % 2 == 1) genreHit(c, 3, genreJitter(beat % 4 == 1 ? 80 : 60));
    if (beat == 16) genreHit(c, 3, genreJitter(46), 50);
    if ((p & 3) == 3 && beat == 16) genreHit(c, 5, 76);
    if (beat == 1) genreHeldChord(c, chord, 64, 6);
    if (beat == 11) genreHeldChord(c, chord, 56, 4);
    if (beat == 1 || beat == 8 || beat == 11) genrePitched(c, 6, chord.bass, beat == 8 ? 88 : 100);
    if (p & 1) {
      if (beat == 3) genrePitched(c, 13, chord.tones[2] + 12, 70, 80);
      if (beat == 7) genrePitched(c, 13, chord.tones[1] + 12, 64, 80);
      if (beat == 15) genrePitched(c, 13, chord.tones[0] + 12, 66, 80);
    }
    if ((p & 3) == 3 && beat == 9) genreHit(c, 8, 100);
  }
}

// Drum and bass, E minor i–VI–III–VII: two-step kick, snare on two and four with
// ghosts, busy hats, bass on the kicks, a pad held through each bar.
FLASHMEM void generateDnBPattern(unsigned int start, unsigned int end, unsigned int page) {
  static const GenreChord loop[] = {
    {64, {59, 64, 67}}, // Em
    {60, {60, 64, 67}}, // C
    {55, {59, 62, 67}}, // G
    {62, {57, 62, 66}}  // D
  };
  const unsigned p = page - 1;
  const GenreChord &chord = loop[p & 3];
  const bool fill = (p & 3) == 3;
  for (unsigned c = start; c <= end; ++c) {
    const int beat = (int)(c - start) + 1;
    if (beat == 1 || beat == 11) genreHit(c, 1, beat == 1 ? 120 : 110);
    if ((p & 1) && beat == 3) genreHit(c, 1, 90, 60);
    if (beat == 5 || beat == 13) genreHit(c, 2, 116);
    if (beat == 8 || beat == 15) genreHit(c, 2, 48, 55);
    if (beat % 2 == 1) genreHit(c, 3, genreJitter(beat % 4 == 1 ? 82 : 66));
    else genreHit(c, 3, genreJitter(44), 60);
    if (fill && beat >= 13) genreHit(c, 5, 70 + 8 * (beat - 13));
    if (beat == 1) genreHeldChord(c, chord, 54, 16);
    if (beat == 1 || beat == 11) genrePitched(c, 6, chord.bass, beat == 1 ? 108 : 100);
    if (beat == 4) genrePitched(c, 6, chord.bass, 88, 70);
    if (beat == 14) genrePitched(c, 6, chord.bass, 84, 60);
  }
}

// House, IVmaj7–iii7–ii7–Imaj7 in C: four on the floor, clap backbeat, offbeat
// hats, offbeat bass with an octave pickup, offbeat piano stabs, a rare vocal.
FLASHMEM void generateHousePattern(unsigned int start, unsigned int end, unsigned int page) {
  static const GenreChord loop[] = {
    {65, {57, 64, 65}}, // Fmaj7
    {64, {62, 64, 67}}, // Em7
    {62, {60, 62, 65}}, // Dm7
    {60, {59, 64, 67}}  // Cmaj7
  };
  const unsigned p = page - 1;
  const GenreChord &chord = loop[p & 3];
  for (unsigned c = start; c <= end; ++c) {
    const int beat = (int)(c - start) + 1;
    const bool quarter = beat % 4 == 1, offbeat = beat % 4 == 3;
    if (quarter) genreHit(c, 1, beat == 1 ? 118 : 110);
    if (beat == 5 || beat == 13) genreHit(c, 4, 100);
    if (beat == 13) genreHit(c, 2, 64, 50);
    if (offbeat) genreHit(c, 3, genreJitter(96));
    else if (beat % 2 == 0) genreHit(c, 3, genreJitter(54), 80);
    if ((p & 1) && beat == 16) genreHit(c, 5, 60, 50);
    if (beat == 3 || beat == 11 || ((p & 1) && beat == 8)) genreChord(c, chord, 74);
    if (offbeat) genrePitched(c, 6, chord.bass, 100);
    if ((p & 1) && beat == 8) genrePitched(c, 6, chord.bass + 12, 80, 70);
    if ((p & 7) == 4 && beat == 1) genreHit(c, 8, 96);
  }
}

// Minimal deep house, pattern 52 cell for cell: a two-bar loop with odd pages on
// the first bar and even pages on the second. Kick on 1 and 9 with voice 7 under
// it, voice 6 pumping octaves, voice 5 the melody, high held CH11 chords in the
// first bar and one rare vocal. This is the grid DEEP AGEN keeps.
struct GenreCell { uint8_t step, row, ch, vel, prob, cond, midi; };
static const GenreCell deepLoop[] = {
  {1, 2, 1, 116, 100, 1, 255}, {1, 3, 6, 114, 100, 1, 255}, {1, 7, 6, 66, 100, 1, 48}, {1, 8, 7, 60, 100, 1, 255},
  {1, 9, 5, 75, 100, 1, 48}, {1, 10, 8, 127, 50, 19, 255}, {1, 12, 11, 58, 100, 1, 84}, {1, 15, 11, 83, 100, 1, 87},
  {2, 7, 11, 75, 100, 22, 91}, {2, 12, 11, 58, 100, 22, 84}, {2, 15, 11, 83, 100, 22, 87},
  {3, 4, 3, 62, 100, 1, 255}, {3, 7, 6, 49, 100, 1, 60}, {3, 12, 11, 58, 100, 22, 84}, {3, 15, 11, 83, 100, 22, 87},
  {4, 7, 11, 75, 100, 22, 91}, {4, 12, 11, 58, 100, 22, 84}, {4, 15, 11, 83, 100, 22, 87},
  {5, 3, 2, 76, 100, 1, 255}, {5, 7, 6, 71, 100, 1, 48}, {5, 12, 11, 58, 100, 22, 84}, {5, 15, 11, 83, 100, 22, 87},
  {7, 2, 6, 89, 100, 1, 255}, {7, 4, 3, 62, 100, 1, 255}, {7, 7, 6, 41, 100, 1, 60},
  {8, 2, 6, 86, 100, 1, 255}, {8, 7, 11, 74, 100, 1, 67}, {8, 12, 11, 55, 100, 1, 60},
  {9, 2, 1, 110, 100, 1, 255}, {9, 7, 6, 69, 100, 1, 48}, {9, 8, 7, 60, 100, 1, 255}, {9, 12, 11, 55, 100, 22, 60},
  {11, 4, 3, 62, 100, 1, 255}, {11, 7, 6, 44, 100, 1, 60}, {11, 12, 11, 69, 100, 1, 60},
  {13, 7, 6, 74, 100, 1, 48},
  {15, 4, 3, 62, 100, 1, 255}, {15, 7, 6, 45, 100, 1, 60},
  {16, 5, 6, 100, 100, 1, 255},
  {17, 2, 1, 116, 100, 1, 255}, {17, 3, 6, 113, 100, 1, 255}, {17, 7, 6, 44, 100, 1, 48}, {17, 8, 7, 60, 100, 1, 255},
  {17, 9, 5, 74, 100, 1, 48},
  {19, 4, 3, 62, 100, 1, 255}, {19, 7, 6, 46, 100, 1, 60},
  {21, 3, 2, 76, 100, 1, 255}, {21, 7, 6, 63, 100, 1, 48},
  {23, 2, 6, 89, 100, 1, 255}, {23, 4, 3, 62, 100, 1, 255}, {23, 7, 6, 38, 100, 1, 60},
  {24, 2, 6, 81, 100, 1, 255},
  {25, 2, 1, 110, 100, 1, 255}, {25, 3, 5, 89, 100, 1, 54}, {25, 7, 6, 62, 100, 1, 48}, {25, 8, 7, 60, 100, 1, 255},
  {27, 4, 3, 62, 100, 1, 255}, {27, 7, 6, 40, 100, 1, 60},
  {29, 3, 2, 76, 100, 1, 255}, {29, 7, 6, 65, 100, 1, 48}, {29, 8, 7, 60, 100, 1, 255},
  {30, 8, 7, 60, 100, 1, 255},
  {31, 4, 3, 62, 100, 1, 255}, {31, 7, 6, 43, 100, 1, 60},
  {32, 5, 6, 93, 100, 1, 255},
};

FLASHMEM void generateDeepPattern(unsigned int start, unsigned int end, unsigned int page) {
  const unsigned first = (page & 1) ? 1 : 17;
  for (const GenreCell &cell : deepLoop) {
    if (cell.step < first || cell.step >= first + 16) continue;
    const unsigned c = start + cell.step - first;
    if (c > end) continue;
    placeGenNote(c, cell.row, cell.ch, cell.vel, cell.prob, cell.cond);
    genSetPitch(c, cell.row, cell.ch, cell.midi);
  }
}

// Ambient, D minor i–VI–III–VII: pads held through each bar, a soft root, a slow
// lead line, sparse hat and tom, a vocal every fourth bar. No kick or snare.
FLASHMEM void generateAmbientPattern(unsigned int start, unsigned int end, unsigned int page) {
  static const GenreChord loop[] = {
    {62, {62, 65, 69}}, // Dm
    {58, {62, 65, 70}}, // Bb
    {53, {60, 65, 69}}, // F
    {60, {60, 64, 67}}  // C
  };
  const unsigned p = page - 1;
  const GenreChord &chord = loop[p & 3];
  for (unsigned c = start; c <= end; ++c) {
    const int beat = (int)(c - start) + 1;
    if (beat == 1) genreHeldChord(c, chord, 50, 16);
    if (beat == 1) genrePitched(c, 6, chord.bass, 70, 90);
    if ((p & 1) && beat == 11) genrePitched(c, 6, chord.bass, 56, 60);
    if ((p & 1) && beat == 5) genreHeldLead(c, chord.tones[2] + 12, 58, 4);
    if (!(p & 1) && beat == 9) genreHeldLead(c, chord.tones[1] + 12, 54, 4);
    if (beat == 7 || beat == 15) genreHit(c, 3, genreJitter(34), 45);
    if (beat == 12) genreHit(c, 5, 40, 35);
    if ((p & 3) == 3 && beat == 9) genreHit(c, 8, 72);
  }
}

// Fallback basic pattern for other channels
FLASHMEM void generateBasicPattern(unsigned int start, unsigned int end, unsigned int channel, HarmonicAnalysis harmony) {
  // Tile 16-step strong beats across page (fixes maxX=32 only-first-half bug)
  for(unsigned int c = start; c < end; c++) {
    int x_rel = c - start + 1;
    int s = randStep16((unsigned int)x_rel);

    if(s == 1 || s == 5 || s == 9 || s == 13) {
      int noteRow = random(1, 9);
      placeRandomNoteIfEmpty(c, noteRow, channel, defaultVelocity);
    }
  }
}


// Shift a preserved MIDI pitch or grid row along the active diatonic scale by `degDelta` scale degrees.
FLASHMEM static void companionStepPitch(const CompanionHarmony &harm, uint8_t channel,
                               int degDelta, int &ioRow, uint8_t &ioMidiPitch) {
  int8_t scale[7];
  companionFillScalePcs(harm, scale);

  int curPc = (ioMidiPitch != NOTE_MIDI_PITCH_NONE && ioMidiPitch <= 127)
                  ? (int)(ioMidiPitch % 12u)
                  : companionPitchClassForRow(channel, ioRow);

  int bestDeg = 0;
  int bestDist = 99;
  for (int d = 0; d < 7; d++) {
    int diff = abs(((scale[d] - curPc + 18) % 12) - 6);
    if (diff < bestDist) {
      bestDist = diff;
      bestDeg = d;
    }
  }

  int targetDeg = (bestDeg + degDelta) % 7;
  if (targetDeg < 0) targetDeg += 7;
  int octaveShift = (bestDeg + degDelta >= 7) ? 1 : ((bestDeg + degDelta < 0) ? -1 : 0);
  int targetPc = scale[targetDeg];

  if (ioMidiPitch != NOTE_MIDI_PITCH_NONE && ioMidiPitch <= 127) {
    int semitoneDelta = ((targetPc - curPc + 18) % 12) - 6 + octaveShift * 12;
    int nextMidi = constrain((int)ioMidiPitch + semitoneDelta, 24, 108);
    ioMidiPitch = (uint8_t)nextMidi;
  }

  int lo = (companionRoleForChannel(channel) == CompanionRole::Bass) ? 1 : 2;
  int hi = (companionRoleForChannel(channel) == CompanionRole::Bass) ? 9 : 16;
  int prefer = constrain(ioRow + degDelta, lo, hi);
  ioRow = companionPcToChannelRow(targetPc, channel, lo, hi, prefer);
}

// Place a note while preserving midiPitch, probability, and condition.
FLASHMEM bool companionPlaceCellLimited(unsigned int step, int preferredRow,
                                      uint8_t channel, int velocity,
                                      uint8_t probability, uint8_t condition,
                                      uint8_t midiPitch) {
  int used = 0;
  for (int row = 1; row <= 16; row++) {
    if (genHasVoice(step, row, channel)) used++;
  }
  if (used >= companionChannelStepLimit(channel)) return false;

  int freeRow = companionFreeRow(step, preferredRow, channel);
  if (freeRow == 0) return false;
  placeGenNote(step, freeRow, channel, velocity, probability, condition);
  // If row had to move because of collision and midiPitch wasn't set, keep row pitch;
  // if midiPitch was set and row didn't move (or channel uses midiPitch), preserve it.
  genSetPitch(step, freeRow, channel, midiPitch);
  return true;
}

// Evolve a single voice on `dstPage` from `srcPage` according to its 4-bar phrase arc role:
// arcRole 0 = Groove A' (subtle micro-variation, 90% faithful)
// arcRole 1 = Response B (call in steps 1-8, melodic/syncopated answer in steps 9-16)
// arcRole 2 = Lift / Development (harmonic inversion, octave energy, hat propulsion)
// arcRole 3 = Turnaround / Fill (grounded steps 1-11, coordinated fill + walkup on steps 12-16)
FLASHMEM void evolveCompanionChannelFromBase(int srcPage, int dstPage, uint8_t channel,
                                           int arcRole, bool isFinalPage,
                                           const CompanionContext &ctx,
                                           const CompanionHarmony &harm,
                                           int variation) {
  CompanionRole role = companionRoleForChannel(channel);
  if (role == CompanionRole::Unknown) return;

  unsigned int srcStart = (unsigned int)(srcPage - 1) * maxX + 1;
  unsigned int dstStart = (unsigned int)(dstPage - 1) * maxX + 1;
  unsigned int steps = min((unsigned int)maxX, (unsigned int)(MAX_STEPS + 1u - dstStart));

  // Collect source events for this channel on srcPage
  struct SrcEvent {
    uint8_t stepOffset;
    uint8_t row;
    uint8_t velocity;
    uint8_t probability;
    uint8_t condition;
    uint8_t midiPitch;
  };
  SrcEvent events[48];
  int eventCount = 0;
  uint32_t occupiedMask = 0;
  uint8_t homeRow = ctx.channelHomeRow[channel];
  uint8_t sampleMidiPitch = NOTE_MIDI_PITCH_NONE;

  for (unsigned int s = 0; s < steps; s++) {
    for (int r = 1; r <= 16; r++) {
      Note cell{};
      if (note.bank) {
        if (!noteBankVoice(*note.bank, (uint16_t)(srcStart + s), (uint8_t)r, channel, cell)) continue;
      } else {
        cell = note[srcStart + s][r];
        if (cell.channel != channel) continue;
      }
      occupiedMask |= (1UL << (s & 31));
      homeRow = (uint8_t)r;
      if (cell.midiPitch != NOTE_MIDI_PITCH_NONE) sampleMidiPitch = cell.midiPitch;
      if (eventCount < 48) {
        events[eventCount++] = {(uint8_t)s, (uint8_t)r, cell.velocity,
                                cell.probability, cell.condition, cell.midiPitch};
      }
    }
  }

  if (eventCount == 0) return;

  uint32_t varHash = companionMixHash((uint32_t)variation * 2246822519UL +
                                      (uint32_t)dstPage * 3266489917UL +
                                      (uint32_t)channel * 668265263UL);

  // 1. Copy and mutate existing source events
  for (int i = 0; i < eventCount; i++) {
    SrcEvent ev = events[i];
    int phase = randStep16(ev.stepOffset + 1) - 1;
    bool secondHalf = (phase >= 8);
    bool inTurnaround = (phase >= 12);
    bool quarter = (phase & 3) == 0;
    uint32_t h = companionMixHash(varHash + (uint32_t)i * 374761393UL);

    int dstOffset = (int)ev.stepOffset;
    int dstRow = (int)ev.row;
    int dstVel = (int)ev.velocity;
    uint8_t dstProb = ev.probability;
    uint8_t dstCond = ev.condition;
    uint8_t dstMidi = ev.midiPitch;

    if (role == CompanionRole::Kick || role == CompanionRole::Snare ||
        role == CompanionRole::ClosedHat || role == CompanionRole::Clap ||
        role == CompanionRole::Tom) {
      // Drums: never break primary downbeats/backbeats; vary turnaround & off-beats
      if (arcRole == 3 && inTurnaround && role == CompanionRole::ClosedHat && phase >= 14) {
        // Thin hats slightly during big snare/tom turnaround fill
        dstVel = max(32, dstVel - 18);
      } else if (arcRole == 1 && secondHalf && !quarter && phase != 12 && (h % 100) < 22) {
        // Response B: subtle 16th syncopation shift on off-beat percussion if pocket is free
        int candidate = constrain(dstOffset + ((h & 1) ? 1 : -1), 0, (int)steps - 1);
        if ((occupiedMask & (1UL << (candidate & 31))) == 0 && (candidate & 3) != 0) {
          dstOffset = candidate;
        }
      }
      // Gentle velocity humanization (±4) so repeats breathe
      dstVel = constrain(dstVel + (int)(h % 9) - 4, 24, 127);
    } else if (role == CompanionRole::Bass) {
      // Bass: keep beat 1 & main groove intact; evolve second half / turnaround
      if (arcRole == 1 && secondHalf && !quarter) {
        // Response B: answer phrase steps up/down to 5th or 3rd
        int delta = ((h & 3) == 0) ? 2 : (((h & 1) != 0) ? 4 : -1);
        companionStepPitch(harm, channel, delta, dstRow, dstMidi);
      } else if (arcRole == 2 && ((phase == 6 || phase == 10 || phase == 14) || (!quarter && (h % 100) < 45))) {
        // Lift: octave / fifth energy on off-beats
        companionStepPitch(harm, channel, 4, dstRow, dstMidi);
        dstVel = constrain(dstVel + 6, 36, 127);
      } else if ((arcRole == 3 || isFinalPage) && inTurnaround && phase > 12) {
        // Turnaround walkup toward the root
        int walkDeg = (phase == 13) ? 2 : ((phase == 14) ? 4 : 6);
        companionStepPitch(harm, channel, walkDeg, dstRow, dstMidi);
      }
    } else if (role == CompanionRole::Keys || role == CompanionRole::VocalsPad) {
      // Melodic / Synth / Chords: keep call (steps 1-8) recognizable, evolve answer & inversions
      if (arcRole == 0 && inTurnaround && !quarter && (h % 100) < 40) {
        companionStepPitch(harm, channel, (h & 1) ? 1 : -1, dstRow, dstMidi);
      } else if (arcRole == 1 && secondHalf) {
        // Call & Response: answer the motif in bars 3-4 with a diatonic 3rd/2nd contour shift
        int delta = inTurnaround ? ((phase >= 14) ? 0 : -1) : ((h & 1) ? 2 : -2);
        companionStepPitch(harm, channel, delta, dstRow, dstMidi);
      } else if (arcRole == 2) {
        // Development / Lift: shift chord inversion / upper extension (+2 scale degrees)
        int delta = quarter ? 2 : ((h & 1) ? 2 : 1);
        companionStepPitch(harm, channel, delta, dstRow, dstMidi);
        dstVel = constrain(dstVel + 5, 32, 124);
      } else if (arcRole == 3 || isFinalPage) {
        if (inTurnaround) {
          // Cadence resolution toward chord root/fifth at bar end
          int delta = (phase >= 14) ? 0 : 4;
          companionStepPitch(harm, channel, delta, dstRow, dstMidi);
        }
      }
    }

    companionPlaceCellLimited(dstStart + (unsigned int)dstOffset, dstRow, channel,
                              dstVel, dstProb, dstCond, dstMidi);
  }

  // 2. Add role-specific variations (ghost pickups, hat propulsion, turnaround fills, answer notes)
  for (unsigned int s = 0; s < steps; s++) {
    int phase = randStep16(s + 1) - 1;
    int bar = phase / 4;
    uint32_t stepH = companionMixHash(varHash + s * 198491317UL);
    bool alreadyHasHit = false;
    for (int r = 1; r <= 16; r++) {
      if (genHasVoice(dstStart + s, r, channel)) {
        alreadyHasHit = true;
        break;
      }
    }
    if (alreadyHasHit) continue;

    int meanVel = ctx.channelMeanVel[channel];
    if (role == CompanionRole::Kick) {
      // Add a pickup kick on step 15 (or 11 in Response/Turnaround) leading into downbeat
      bool pickup = ((arcRole == 1 || arcRole == 3) && (phase == 14 || phase == 15) &&
                     ctx.snareWeight[phase] == 0 && (stepH % 100) < 42);
      if (pickup) {
        companionPlaceCellLimited(dstStart + s, homeRow, channel,
                                  constrain(meanVel - 16, 55, 108), 100, 1, sampleMidiPitch);
      }
    } else if (role == CompanionRole::Snare || role == CompanionRole::Clap) {
      // Turnaround snare/clap fill on steps 14-16, or subtle ghost note in Response/Lift
      bool turnaroundRoll = (arcRole == 3 || isFinalPage) &&
                            (phase == 13 || phase == 14 || phase == 15) &&
                            ((stepH % 100) < (uint32_t)(phase == 15 ? 78 : 52));
      bool ghostAdd = (arcRole == 1 || arcRole == 2) && (phase == 7 || phase == 11 || phase == 15) &&
                      ctx.kickWeight[phase] == 0 && ((stepH % 100) < 28);
      if (turnaroundRoll || ghostAdd) {
        int vel = turnaroundRoll
                      ? constrain(meanVel - 22 + (phase - 13) * 10, 48, 112)
                      : constrain(meanVel - 32, 38, 82);
        companionPlaceCellLimited(dstStart + s, homeRow, channel, vel, 100, 1, sampleMidiPitch);
      }
    } else if (role == CompanionRole::ClosedHat) {
      // Lift (arcRole 2) or Turnaround (arcRole 3): add 16th off-beat propulsion ticks
      bool add16th = ((arcRole == 2 && (phase & 1) == 1 && (stepH % 100) < 35) ||
                      (arcRole == 3 && phase >= 12 && (stepH % 100) < 55));
      if (add16th) {
        companionPlaceCellLimited(dstStart + s, homeRow, channel,
                                  constrain(meanVel - 22, 36, 78), 100, 1, sampleMidiPitch);
      }
    } else if (role == CompanionRole::Tom) {
      // Turnaround tom fill across steps 13-16
      if ((arcRole == 3 || isFinalPage) && phase >= 13 && ctx.snareWeight[phase] == 0 &&
          (stepH % 100) < 62) {
        int fillRow = constrain((int)homeRow + (14 - phase), 1, 16);
        companionPlaceCellLimited(dstStart + s, fillRow, channel,
                                  constrain(meanVel - 8 + (phase - 13) * 6, 52, 114),
                                  100, 1, sampleMidiPitch);
      }
    } else if (role == CompanionRole::Bass) {
      // Add an octave/fifth pickup on step 14 or 15 in Response/Turnaround bars
      if ((arcRole >= 1) && (phase == 14 || phase == 15) && ctx.snareWeight[phase] == 0 &&
          (stepH % 100) < 48) {
        int deg = (phase == 14) ? 4 : 6;
        int pc = companionDegreeToPc(harm, bar, CompanionRole::Bass, deg, false);
        int row = companionPcToChannelRow(pc, channel, 1, 8, homeRow);
        uint8_t mp = sampleMidiPitch;
        if (mp != NOTE_MIDI_PITCH_NONE) {
          int rTmp = homeRow;
          companionStepPitch(harm, channel, (phase == 14) ? 4 : -1, rTmp, mp);
        }
        companionPlaceCellLimited(dstStart + s, row, channel,
                                  constrain(meanVel - 10, 58, 110), 100, 1, mp);
      }
    } else if (role == CompanionRole::Keys) {
      // Add a passing/answer ornament on step 6 or 14 when sparse
      if ((arcRole == 1 || arcRole == 2) && (phase == 6 || phase == 14) &&
          eventCount <= 6 && (stepH % 100) < 45) {
        int deg = (phase == 14) ? 2 : 4;
        int pc = companionDegreeToPc(harm, bar, CompanionRole::Keys, deg, false);
        int row = companionPcToChannelRow(pc, channel, 3, 16, homeRow);
        uint8_t mp = sampleMidiPitch;
        if (mp != NOTE_MIDI_PITCH_NONE) {
          int rTmp = homeRow;
          companionStepPitch(harm, channel, 2, rTmp, mp);
        }
        companionPlaceCellLimited(dstStart + s, row, channel,
                                  constrain(meanVel - 12, 42, 102), 100, 1, mp);
      }
    }
  }
}
