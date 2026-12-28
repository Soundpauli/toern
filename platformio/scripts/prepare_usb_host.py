"""Generate a private USBHost_t36 from the pinned Teensy package before LDF."""
from pathlib import Path


def replace(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Unexpected USBHost_t36 source around {old!r}")
    return text.replace(old, new)


def patch(name, text):
    if name == 'USBHost_t36.h':
        text = replace(text, 'class USBHost {\npublic:', '''class USBHost {
public:
    static void finishBegin();
    static uint8_t rootStatus(bool retry);''')
        text = replace(text, '    void write_packed(uint32_t data);', '''    void write_packed(uint32_t data);
    bool tryPacket(uint32_t data);
public:
    void pumpOutput();
    unsigned outputSpace() const;
protected:''')
        return replace(text, '        if (hasTerm)', '''        if ((length + (hasTerm ? 2u : 4u)) / 3u > outputSpace()) return;
        if (hasTerm)''')
    if name == 'ehci.cpp':
        text = replace(text, '\tdelay(10);\n\n\t// now with the PHY', '''}

void USBHost::finishBegin()
{
    // now with the PHY''')
        # Discharge switched VBUS during the foreground startup interval.
        # Apply power only after EHCI has installed its port-change handler.
        text = replace(text, 'GPIO8_DR_SET = 1<<26;', 'GPIO8_DR_CLEAR = 1<<26;')
        text = replace(text, 'USBHS_PORTSC1 |= USBHS_PORTSC_PP;', '''USBHS_PORTSC1 = (USBHS_PORTSC1 &
            ~(USBHS_PORTSC_OCC | USBHS_PORTSC_PEC | USBHS_PORTSC_CSC)) | USBHS_PORTSC_PP;''')
        text = replace(text, 'USBHS_USBINTR |= USBHS_USBINTR_UPIE | USBHS_USBINTR_UAIE;', '''USBHS_USBINTR |= USBHS_USBINTR_UPIE | USBHS_USBINTR_UAIE;
#if defined(ARDUINO_TEENSY41)
        GPIO8_DR_SET = 1<<26;
#endif''')
        # Some full-speed controllers need longer after reset before GET_DESCRIPTOR.
        text = replace(text, 'USBHS_GPTIMER0LD = 10000;', 'USBHS_GPTIMER0LD = 100000;')
        return text + '\n' + Path(__file__).with_name('usb_root.inc').read_text()
    if name == 'midi.cpp':
        start = text.index('void MIDIDeviceBase::write_packed(')
        end = text.index('void MIDIDeviceBase::timer_event', start)
        # Keep the upstream double-buffer logic, but attempt it only once.
        body = text[text.index('uint32_t tx1 = tx1_count;', start):text.index('// TODO: call yield()', start)]
        body = body[:body.rindex('__enable_irq();')]
        if body.count('__enable_irq();') != 2:
            raise ValueError('Unexpected MIDI transmit layout')
        body = body.replace('__enable_irq();', '').replace('return;', 'return true;')
        text = text[:start] + Path(__file__).with_name('usb_tx.inc').read_text().replace('/* upstream */', body) + text[end:]
        return replace(text, 'void MIDIDeviceBase::disconnect()\n{', '''void MIDIDeviceBase::disconnect()
{
    txtimer.stop();
    tx1_count = tx2_count = 0;
    clearOutput();''').replace('void MIDIDeviceBase::disconnect()', 'static void clearOutput();\nvoid MIDIDeviceBase::disconnect()')
    return text


def prepare(source, target):
    for path in source.rglob('*'):
        rel = path.relative_to(source)
        if rel.parts[0] == 'examples' or not path.is_file():
            continue
        out = target / rel
        data = path.read_bytes()
        if path.name in ('USBHost_t36.h', 'midi.cpp', 'ehci.cpp'):
            data = patch(path.name, data.decode()).encode()
        if not out.exists() or out.read_bytes() != data:
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(data)
