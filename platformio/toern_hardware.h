#pragma once

// Hardware selector: the default is capacitive; teensy41-modulr overrides it.
// Set TOERN_EXT_TOUCH when building for another unit:
// false: capacitive pads, no faders, standard 100 kHz I2C.
// true:  grounded buttons A–D, optional NeoSliders, and approximately 25 kHz I2C
//        for the remote panel. Encoder addresses stay 0x01, 0x41, 0x20, 0x61.
#ifndef TOERN_EXT_TOUCH
#define TOERN_EXT_TOUCH 0
#endif
#ifndef TOERN_FIELD_DEBUG
#define TOERN_FIELD_DEBUG 0
#endif
#ifndef TOERN_BUILD_COMMIT
#define TOERN_BUILD_COMMIT "local"
#endif
static constexpr bool exttouch = TOERN_EXT_TOUCH != 0;

// Keep faders functional; independently suppress their NeoPixel traffic.
#ifndef TOERN_NEOSLIDERS
#define TOERN_NEOSLIDERS 1
#endif
static constexpr bool neoSlidersEnabled = TOERN_NEOSLIDERS != 0;
#ifndef TOERN_NEOSLIDER_LEDS
#define TOERN_NEOSLIDER_LEDS 0
#endif
static constexpr bool neoSliderLedsEnabled = TOERN_NEOSLIDER_LEDS != 0;

// All four positions remain enabled.
// Set a bit only when deliberately excluding a faulty unit-specific position.
static constexpr unsigned int neoSliderDisabledMask = 0;
