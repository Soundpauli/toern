#pragma once
// The browser host serializes control and block callbacks on one thread.
#define NVIC_IS_ENABLED(irq) false
#define NVIC_DISABLE_IRQ(irq) ((void)0)
#define NVIC_ENABLE_IRQ(irq) ((void)0)
#define __DSB() ((void)0)
#define __ISB() ((void)0)
