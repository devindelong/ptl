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

Using `std::expected` as return values also allows for chained monadic
operations. This is useful for communication protocols such as i2c, where reading
a register from a sensor involves a register write, followed by a read, which is
then followed by a transform of the bytes returned.

```cpp
template <typename I2c>
auto Max17048<I2c>::read_register_(std::byte reg) noexcept -> Expected<RegisterValue>
{
   // Select the register and keep the bus, then read it back after a repeated START.
   return I2c::write_for(address, std::array{reg}, transfer_timeout, I2cBegin::start, I2cEnd::hold)
      .and_then(
         [] { return I2c::template read_for<2>(address, transfer_timeout, I2cBegin::restart); })
      .transform([](auto raw) { return big_to_native(from_bytes<RegisterValue>(raw)); });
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
Because each pin and peripheral is a template parameter, ptl resolves
register addresses, instance selection and feature checks during compilation.
What reaches the binary is the register access itself: no lookup tables, no
`switch (instance)`, no defensive checks against values that are already
known to be valid.

## Requirements
- A C++26 compiler (ARM GCC 15+ or Clang 20+)
- CMake 3.27+
- Raspberry Pi Pico SDK (included as a submodule in `deps/pico-sdk`)
