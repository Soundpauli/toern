// Foreground only. Never reset a configured device (including a hub).
// The root control pipe is the only pipe before SET_CONFIGURATION completes.
uint8_t USBHost::rootStatus(bool retry)
{
    NVIC_DISABLE_IRQ(IRQ_USBHS);
    asm volatile("dsb" ::: "memory");
    const uint32_t port = USBHS_PORTSC1;
    uint8_t status = 0;
    if (port & USBHS_PORTSC_CCS) {
        status = rootdev && rootdev->enum_state >= 10 ? 2 : 1;
        if (status == 1 && (retry || port_state == PORT_STATE_DISCONNECTED)
            && !(port & (USBHS_PORTSC_CSC | USBHS_PORTSC_PR))
            && !(USBHS_USBSTS & (USBHS_USBSTS_UAI | USBHS_USBSTS_UEI | USBHS_USBSTS_PCI))) {
            // Quiesce the single control queue across passes before freeing it.
            USBHS_USBCMD &= ~USBHS_USBCMD_ASE;
            if (!(USBHS_USBSTS & USBHS_USBSTS_AS)) {
                if (rootdev) disconnect_Device(rootdev);
                rootdev = nullptr;
                enumeration_busy = false;
                port_state = PORT_STATE_DEBOUNCE;
                USBHS_GPTIMER0LD = 100000;
                USBHS_GPTIMER0CTL = USBHS_GPTIMERCTL_RST | USBHS_GPTIMERCTL_RUN;
                status = 3;
            }
        }
    }
    NVIC_ENABLE_IRQ(IRQ_USBHS);
    return status;
}
