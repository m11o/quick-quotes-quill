# picoruby-m5

M5Stack CoreS3 peripherals via M5Unified for PicoRuby. Display (LCD text) and Touch.

- mruby VM only (`rake picoruby:build`)
- C++ / M5Unified stays in `components/m5_board/`; this gem is the Ruby binding over that C API
- No `ports/esp32` — declarations in `include/m5.h`, implementation in `m5_board.cpp`
- Do not open the internal I2C bus (G11/G12) with `picoruby-i2c`

## Display

Colors are RGB565 integers. Origin is top-left.

```ruby
require "m5"

M5::Display.clear                       # black by default
M5::Display.clear(0x001F)
M5::Display.set_text_color(0xFFFF)      # fg only
M5::Display.set_text_color(0xFFFF, 0x0000)
M5::Display.set_text_size(2)
M5::Display.set_cursor(0, 0)
M5::Display.print("hello")
M5::Display.println("world")
M5::Display.width
M5::Display.height
M5::Display.ready?
```

## Touch

Call `M5.update` once per loop before reading state. Getters do not call `update`
(edge detection for `was_pressed?` / `was_released?` stays correct). Origin is top-left.
When not pressed, `x` / `y` keep the last sample — gate with `pressed?`.

```ruby
require "m5"

loop do
  M5.update
  if M5::Touch.pressed?
    puts "x=#{M5::Touch.x} y=#{M5::Touch.y}"
  end
  sleep 0.05
end
```
