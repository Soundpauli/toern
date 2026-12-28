// TŒRN owns one shared host MIDI driver. Only the foreground produces and
// drains packets. Disconnect runs on USBHS and discards stale peer data.
static DMAMEM uint32_t outQueue[1024];
static volatile unsigned outRead, outWrite;
static void clearOutput() { outRead = outWrite = 0; }

unsigned MIDIDeviceBase::outputSpace() const {
    return txpipe ? (outRead - outWrite - 1) & 1023u : 0;
}

void MIDIDeviceBase::write_packed(uint32_t data) {
    NVIC_DISABLE_IRQ(IRQ_USBHS);
    if (outputSpace()) {
        outQueue[outWrite] = data;
        outWrite = (outWrite + 1) & 1023u;
    }
    NVIC_ENABLE_IRQ(IRQ_USBHS);
}

void MIDIDeviceBase::pumpOutput() {
    for (unsigned budget = 0; budget < 16; ++budget) {
        NVIC_DISABLE_IRQ(IRQ_USBHS);
        bool sent = outRead != outWrite && tryPacket(outQueue[outRead]);
        if (sent) outRead = (outRead + 1) & 1023u;
        NVIC_ENABLE_IRQ(IRQ_USBHS);
        if (!sent) break;
    }
}

bool MIDIDeviceBase::tryPacket(uint32_t data) {
    if (!txpipe || tx_size < 4) return false;
    const uint32_t tx_max = tx_size / 4;
    /* upstream */
    return false;
}
