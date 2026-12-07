# Pico Template Library (ptl)

**A modern C++26 library for the Raspberry Pi Pico SDK.**

ptl wraps the RP2040 and RP2350 hardware (GPIO, I2C, SPI, UART, ADC, PIO, timers,
IRQ handling and more) in a type-safe C++ interface. Pins and peripherals are
fixed at compile time, so the compiler can remove the runtime checks and lookups
the C SDK has to do.

## Design principles

### Errors are values: `std::expected`, not error codes or exceptions
Every operation that can fail returns a `std::expected`. Failures carry a typed
error code, they cannot be silently ignored, and they cost nothing extra on the
success path. No exceptions, no magic return values, no global error state.

```cpp
if (auto result = I2c::probe_for(address, 10ms); not result)
{
   std::printf("probe failed: %s\n", ptl::to_string(result.error().code).data());
}
```

### Checked at compile time, not at runtime
Pins, peripheral instances and configuration are template parameters, so they
are checked by the compiler with concepts and `static_assert`. An invalid pin,
a peripheral the chip doesn't have, or a wrong buffer type is a compile error,
not a runtime assert or a silent misconfiguration on the device.

```cpp
using Led  = ptl::Gpio<PICO_DEFAULT_LED_PIN>;   // validated at compile time
using I2c  = ptl::I2c<PICO_DEFAULT_I2C>;        // ptl::I2c<7> does not compile

Led::init();
Led::set_direction_output();
Led::output_high();
```

### Runtime branches compile away
Because the hardware a call targets is known at compile time, ptl resolves
register addresses, instance selection and feature checks during compilation.
What reaches the binary is the register access itself: no lookup tables, no
`switch (instance)`, no defensive checks against values that are already
known to be valid.

## Requirements
- A C++26 compiler (ARM GCC 15+ or Clang 20+)
- CMake 3.27+
- Raspberry Pi Pico SDK (included as a submodule in `deps/pico-sdk`)
