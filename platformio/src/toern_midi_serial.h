#pragma once

#include <Arduino.h>

// Capture bytes immediately after the core UART ISR has emptied the hardware
// FIFO. MIDI callbacks still execute in loop(), using these receive timestamps.
// Only the external DIN pulse divider bypasses the foreground parser.
namespace toern_midi {
struct ReceivedByte { uint32_t us; uint8_t value; };
// DIN MIDI at 31,250 baud delivers at most 3,125 bytes/s. Keep 1.31 s
// of full-rate traffic in RAM2, independent of the outgoing MIDI buffers.
static constexpr uint16_t rxCapacity = 4096;
static constexpr uint16_t rxMask = rxCapacity - 1;
static_assert((rxCapacity & rxMask) == 0, "RX ring must be a power of two");
static DMAMEM ReceivedByte rxBytes[rxCapacity];
static volatile bool rxLost = false;
static volatile uint32_t droppedStops = 0;
static volatile uint16_t rxHead = 0, rxTail = 0;
static volatile uint32_t rxOverruns = 0;
static uint32_t parsedByteUs = 0;
// UART and parser counters are sampled by REMOTE PERF, never printed in the ISR.
static volatile uint32_t startsReceived = 0;
static volatile uint32_t continuesReceived = 0;
static uint32_t startsHandled = 0, continuesHandled = 0;
static uint32_t lastStartRxUs = 0, lastStartHandledUs = 0;
static uint32_t firstStartClockUs = 0, firstStartStepUs = 0, maxQueueAgeUs = 0;
static uint32_t transportStarts = 0;
static volatile bool masterClockGuardEnabled = false;
static volatile bool clockPulseActive = false;
static bool clockPulseReady = false;
static uint32_t serial8TxMux = 0;
static void (*coreSerial8Handler)() = nullptr;
static void (*onRealtimeRx)(uint8_t, uint32_t) = nullptr;
static volatile uint32_t txRejected = 0, realtimeRejected = 0;
static volatile uint8_t rtTxBuf[32];
static volatile uint8_t rtTxHead = 0, rtTxTail = 0;
static DMAMEM uint8_t normTxBuf[512];
static volatile uint16_t normTxHead = 0, normTxTail = 0;

#ifdef IMXRT_LPUART5
static inline uint8_t lpuart5TxCount() {
  return (uint8_t)((IMXRT_LPUART5.WATER >> 8) & 0x7u);
}

// Keep the UART wire 100% idle when GPT2 is about to emit 0xF8:
// - Never put more than 1 byte in the hardware TX FIFO (TXCOUNT == 0).
// - Never load while a hardware-timed 0xF8 pulse is on the wire.
// - Within 375 us of GPT2_OCR1, hold normal note/CC bytes until after 0xF8.
// - Within 730 us of GPT2_OCR1, only load a normal byte if the shift register
//   is already empty (TC == 1) so the 320 us byte finishes before 0xF8.
static inline bool canLoadNormByte() {
  if (clockPulseActive) return false;
  if (lpuart5TxCount() != 0u) return false;
#ifdef IMXRT_GPT2
  if (masterClockGuardEnabled && (GPT2_CR & GPT_CR_EN)) {
    const uint32_t ocr = GPT2_OCR1;
    const uint32_t cnt = GPT2_CNT;
    const uint32_t rem = (ocr > cnt) ? (ocr - cnt) : 0u;
    if (rem < 9000u) return false;  // < 375 us at 24 MHz
    if (rem < 17500u && !(IMXRT_LPUART5.STAT & LPUART_STAT_TC)) return false;
  }
#endif
  return true;
}
#endif

// Emit 0xF8 (8N1 LSB-first = Start + 3 zero bits = 128 us LOW, then 192 us HIGH)
// directly on Pin 35 from GPT2 OF1/OF2/OF3 so the Start-bit edge bypasses
// LPUART5's free-running 32 us (1x baud) TX clock quantization.
static inline bool startHardwareClockPulse() {
#if defined(IMXRT_LPUART5) && defined(IMXRT_GPT2) && defined(CORE_PIN35_CONFIG)
  if (!clockPulseReady) return false;
  uint32_t primask;
  __asm__ volatile("mrs %0, primask" : "=r"(primask) :: "memory");
  __disable_irq();
  if (!clockPulseActive && rtTxHead == rtTxTail &&
      lpuart5TxCount() == 0u && (IMXRT_LPUART5.STAT & LPUART_STAT_TC)) {
    CORE_PIN35_PORTCLEAR = CORE_PIN35_BITMASK;
    CORE_PIN35_CONFIG = 5u;  // ALT5 = GPIO7_IO28 (glitchless HIGH -> LOW)
    clockPulseActive = true;
    if (!primask) __enable_irq();
    return true;
  }
  if (!primask) __enable_irq();
#endif
  return false;
}

static inline void finishHardwareClockLow() {
#if defined(IMXRT_LPUART5) && defined(CORE_PIN35_CONFIG)
  CORE_PIN35_PORTSET = CORE_PIN35_BITMASK;
  CORE_PIN35_CONFIG = serial8TxMux;  // Back to LPUART5_TX (idle HIGH)
#endif
}

static inline void finishHardwareClockByte() {
#if defined(IMXRT_LPUART5)
  uint32_t primask;
  __asm__ volatile("mrs %0, primask" : "=r"(primask) :: "memory");
  __disable_irq();
  clockPulseActive = false;
  if (rtTxHead != rtTxTail || normTxHead != normTxTail) {
    IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
  }
  if (!primask) __enable_irq();
#endif
}

static inline void abortHardwareClockPulse() {
#if defined(IMXRT_LPUART5) && defined(CORE_PIN35_CONFIG)
  if (clockPulseActive) {
    CORE_PIN35_PORTSET = CORE_PIN35_BITMASK;
    if (clockPulseReady) CORE_PIN35_CONFIG = serial8TxMux;
    clockPulseActive = false;
  }
#endif
}

static inline void setMasterClockGuard(bool enabled) {
  masterClockGuardEnabled = enabled;
#ifdef IMXRT_LPUART5
  if (!enabled) {
    uint32_t primask;
    __asm__ volatile("mrs %0, primask" : "=r"(primask) :: "memory");
    __disable_irq();
    if (!clockPulseActive && normTxHead != normTxTail) {
      IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
    }
    if (!primask) __enable_irq();
  }
#endif
}

// Send a MIDI System Real-Time byte (0xF8/0xFA/0xFB/0xFC) directly to LPUART5
// ahead of any queued note/CC bytes. Safe to call from any ISR (including GPT2).
static inline void sendRealtimeByte(uint8_t value) {
#ifdef IMXRT_LPUART5
  uint32_t primask;
  __asm__ volatile("mrs %0, primask" : "=r"(primask) :: "memory");
  __disable_irq();
  if (!clockPulseActive && rtTxHead == rtTxTail && (IMXRT_LPUART5.STAT & LPUART_STAT_TDRE)) {
    IMXRT_LPUART5.DATA = value;
    if (normTxHead != normTxTail) {
      IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
    }
  } else {
    const uint8_t next = (rtTxHead + 1u) & 31u;
    // Keep room for transport behind a clock burst, including a final Stop.
    const unsigned free = (rtTxTail - rtTxHead - 1u) & 31u;
    if (free > (value == 0xF8 ? 3u : value == 0xFC ? 0u : 1u)) {
      rtTxBuf[rtTxHead] = value;
      rtTxHead = next;
      if (!clockPulseActive) IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
    } else {
      ++realtimeRejected; // Full queue already ends in Stop.
    }
  }
  if (!primask) __enable_irq();
#else
  Serial8.write(value);
#endif
}

static void receiveSerial8() {
#ifdef IMXRT_LPUART5
  if (!clockPulseActive) {
    // 1. Drain priority realtime bytes first.
    while (rtTxHead != rtTxTail && (IMXRT_LPUART5.STAT & LPUART_STAT_TDRE)) {
      IMXRT_LPUART5.DATA = rtTxBuf[rtTxTail];
      rtTxTail = (rtTxTail + 1u) & 31u;
    }
    // 2. Feed at most ONE normal MIDI byte when FIFO is empty and clock is not imminent.
    if (rtTxHead == rtTxTail && normTxHead != normTxTail && canLoadNormByte()) {
      IMXRT_LPUART5.DATA = normTxBuf[normTxTail];
      normTxTail = (normTxTail + 1u) & 511u;
    }
  }
#endif
  coreSerial8Handler();
#ifdef IMXRT_LPUART5
  if (clockPulseActive) {
    IMXRT_LPUART5.CTRL &= ~LPUART_CTRL_TIE;
  } else if (rtTxHead != rtTxTail) {
    IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
  } else if (normTxHead != normTxTail) {
    if (lpuart5TxCount() > 0u || canLoadNormByte()) {
      IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
    } else {
      IMXRT_LPUART5.CTRL &= ~LPUART_CTRL_TIE;
    }
  } else {
    IMXRT_LPUART5.CTRL &= ~LPUART_CTRL_TIE;
  }
#endif
  const uint32_t now = micros();
  while (Serial8.available()) {
    const uint8_t value = Serial8.read();
    if (value >= 0xF8 && onRealtimeRx) onRealtimeRx(value, now);
    if (value == 0xFA) ++startsReceived;
    else if (value == 0xFB) ++continuesReceived;
    const uint16_t next = (rxHead + 1u) & rxMask;
    if (rxLost || next == rxTail) {
      rxLost = true;
      ++rxOverruns;
      if (value == 0xfc) ++droppedStops;
      continue;
    }
    rxBytes[rxHead] = { now, value };
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    rxHead = next;
  }
}

// After data loss, never join the tail of one message to the next one.
// Quarantine the damaged backlog and preserve Stop even if it did not fit.
static bool recoverRx(bool &stop) {
  if (!rxLost) return false;
  while (rxTail != rxHead) {
    if (rxBytes[rxTail].value == 0xfc) stop = true;
    rxTail = (rxTail + 1u) & rxMask;
  }
  // Only the ISR sets this monotonic counter. A new overrun after reopening
  // the ring is handled on the next pass, without clearing an ISR flag late.
  static uint32_t seenStops = 0;
  rxLost = false;
  const uint32_t dropped = droppedStops;
  if (dropped != seenStops) stop = true;
  seenStops = dropped;
  return true;
}

class TimestampedSerial {
 public:
  void begin(long baud) {
    // MIDI.begin() also resets parser state after an overrun. Do not
    // restart the UART, replace its vector or interrupt outgoing clocks.
    if (_VectorsRam[IRQ_LPUART5 + 16] == receiveSerial8) return;
    Serial8.begin(baud);
#ifdef IMXRT_LPUART5
    // Trigger TDRE as soon as TXCOUNT == 0 so our 1-byte feeder stays responsive.
    IMXRT_LPUART5.WATER = (IMXRT_LPUART5.WATER & ~0x3u);
#ifdef CORE_PIN35_CONFIG
    CORE_PIN35_PORTSET = CORE_PIN35_BITMASK;
    CORE_PIN35_DDRREG |= CORE_PIN35_BITMASK;
    serial8TxMux = CORE_PIN35_CONFIG;
    clockPulseReady = true;
#endif
#endif
    // Serial8.begin installs the core vector. Keep the core RX/TX handler and
    // layer timestamp capture around it; this also works in Arduino IDE builds.
    if (_VectorsRam[IRQ_LPUART5 + 16] != receiveSerial8)
      coreSerial8Handler = _VectorsRam[IRQ_LPUART5 + 16];
    attachInterruptVector(IRQ_LPUART5, receiveSerial8);
    NVIC_SET_PRIORITY(IRQ_LPUART5, 32);
  }
  unsigned available() const { return (rxHead - rxTail) & rxMask; }
  int read() {
    if (rxHead == rxTail) return -1;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    const ReceivedByte byte = rxBytes[rxTail];
    parsedByteUs = byte.us;
    const uint32_t age = micros() - byte.us;
    if (age > maxQueueAgeUs) maxQueueAgeUs = age;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    rxTail = (rxTail + 1u) & rxMask;
    return byte.value;
  }
  size_t write(uint8_t value) {
    if (value >= 0xF8) { sendRealtimeByte(value); return 1; }
    return enqueue(&value, 1, 48);
  }

  bool note(bool on, uint8_t pitch, uint8_t velocity, uint8_t channel) {
    const uint8_t bytes[] = {uint8_t((on ? 0x90 : 0x80) | (channel - 1)), pitch, velocity};
    // At most sixteen outstanding notes. Never spend the release reserve on attacks.
    return enqueue(bytes, 3, on ? 48 : 0);
  }

private:
  bool enqueue(const uint8_t *bytes, unsigned count, unsigned reserve) {
#ifdef IMXRT_LPUART5
    uint32_t primask;
    __asm__ volatile("mrs %0, primask" : "=r"(primask) :: "memory");
    __disable_irq();
    if (((normTxTail - normTxHead - 1u) & 511u) < count + reserve) {
      ++txRejected;
      if (!primask) __enable_irq();
      return 0;
    }
    uint16_t next = normTxHead;
    for (unsigned i = 0; i < count; ++i) {
      normTxBuf[next] = bytes[i];
      next = (next + 1u) & 511u;
    }
    normTxHead = next;
    if (rtTxHead == rtTxTail && canLoadNormByte()) {
      IMXRT_LPUART5.DATA = normTxBuf[normTxTail];
      normTxTail = (normTxTail + 1u) & 511u;
    }
    if (!clockPulseActive) {
      if (rtTxHead != rtTxTail) {
        IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
      } else if (normTxHead != normTxTail) {
        if (lpuart5TxCount() > 0u || canLoadNormByte()) {
          IMXRT_LPUART5.CTRL |= LPUART_CTRL_TIE;
        } else {
          IMXRT_LPUART5.CTRL &= ~LPUART_CTRL_TIE;
        }
      }
    }
    if (!primask) __enable_irq();
    return 1;
#else
    for (unsigned i = 0; i < count; ++i) Serial8.write(bytes[i]);
    return true;
#endif
  }
};
}  // namespace toern_midi
