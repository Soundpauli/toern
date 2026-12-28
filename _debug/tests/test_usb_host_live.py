"""Simulate slow enumeration, disconnect and a completely stalled MIDI sink."""
from pathlib import Path
import subprocess, sys, tempfile
root = Path(__file__).resolve().parents[2] / 'platformio'
tx = (root/'scripts/usb_tx.inc').read_text()
retry = (root/'scripts/usb_root.inc').read_text()
code = r'''
#include <cassert>
#include <cstdint>
#include "src/usb_retry.h"
#define NVIC_DISABLE_IRQ(x)
#define NVIC_ENABLE_IRQ(x)
#define DMAMEM
struct MIDIDeviceBase {
 bool txpipe=true,blocked=true;
 int tx_size=64;
 unsigned next=0;
 unsigned outputSpace()const;
 void write_packed(uint32_t);
 bool tryPacket(uint32_t);
 void pumpOutput();
};
struct Device {unsigned enum_state;} dev, *rootdev=&dev;
constexpr unsigned USBHS_PORTSC_CCS=1,USBHS_PORTSC_CSC=2,USBHS_PORTSC_PR=4,
 USBHS_USBSTS_UAI=8,USBHS_USBSTS_UEI=16,USBHS_USBSTS_PCI=32,USBHS_USBSTS_AS=64,
 USBHS_USBCMD_ASE=128,PORT_STATE_DISCONNECTED=0,PORT_STATE_DEBOUNCE=1,
 USBHS_GPTIMERCTL_RST=1,USBHS_GPTIMERCTL_RUN=2;
unsigned USBHS_PORTSC1=1,USBHS_USBSTS,USBHS_USBCMD=128,USBHS_GPTIMER0LD,USBHS_GPTIMER0CTL;
unsigned port_state=4,disconnected;
bool enumeration_busy=true;
struct USBHost {
 static void disconnect_Device(Device*){++disconnected;}
 static uint8_t rootStatus(bool);
};
''' + retry.replace('asm volatile("dsb" ::: "memory");','') + tx.replace('/* upstream */','if (!blocked) { assert(data==next++);return true; }') + r'''
int main(){
 UsbRetry r;
 uint32_t t=0xffffff00u;
 r.observe(1,t);
 for(unsigned i=1;i<=3;i++){
   assert(!r.due(t+1199)&&r.due(t+1200));
   USBHS_USBSTS=64;assert(USBHost::rootStatus(true)==1&&disconnected==i-1);
   USBHS_USBSTS=0;assert(USBHost::rootStatus(true)==3&&disconnected==i);
   assert(USBHS_GPTIMER0LD==100000);
   r.observe(3,t+=1200);rootdev=&dev;port_state=4;
 }
 assert(!r.due(t+9000));r.observe(0,t);assert(!r.attempts);
 dev.enum_state=10;assert(USBHost::rootStatus(true)==2&&disconnected==3);
 USBHS_PORTSC1=0;assert(!USBHost::rootStatus(true));
 MIDIDeviceBase m;
 for(int i=0;i<2000;++i)m.write_packed(i);
 assert(m.outputSpace()==0);
 for(int i=0;i<100;++i)m.pumpOutput();
 assert(!m.next);m.blocked=false;m.pumpOutput();assert(m.next==16);
 for(int i=0;i<100;++i)m.pumpOutput();
 assert(m.next==1023&&m.outputSpace()==1023);
 m.write_packed(9999);clearOutput();m.pumpOutput();assert(m.next==1023);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/'host.cpp'
    src.write_text(code)
    flags=['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'] if sys.platform=='darwin' else []
    subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',*flags,'-I',root,src,'-o',src.with_suffix('')],check=True)
    subprocess.run([src.with_suffix('')],check=True)
