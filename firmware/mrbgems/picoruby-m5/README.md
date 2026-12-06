# picoruby-m5

M5Stack CoreS3 peripherals via M5Unified for PicoRuby. Display (LCD text), Touch, Power (battery), Speaker and Rtc.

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

## Power

Each getter reads the PMIC (AXP2101) over I2C; `M5.update` is not needed.
`battery_level` / `battery_voltage` return `nil` when no battery is attached or the read fails.

```ruby
require "m5"

M5::Power.ready?            # PMIC detected
M5::Power.battery_present?
M5::Power.battery_level     # 0..100 (%) or nil
M5::Power.battery_voltage   # mV or nil
M5::Power.charging?         # true only while charging
```

## Speaker

Queue a beep using integer frequency in Hz and duration in milliseconds. Frequency must
be 1..524287, duration 1..2147483647, and their product must represent at least one
wave cycle and fit M5Unified's finite cycle count. These are numeric safety limits,
not a guarantee that every frequency is audible. Returns `true` when M5Unified accepts
playback; invalid values, an uninitialized board, or a rejected playback request return
`false`. Non-integer arguments raise `TypeError`.

```ruby
require "m5"

M5::Speaker.tone(1000, 200) # 1 kHz for 200 ms
```

The speaker and microphone share I2S, so this API does not coordinate playback with recording.
For on-device input checks, transfer `firmware/test/m5_speaker_test.rb` and run it
from the device shell.

## Rtc

The RTC (BM8563) keeps **UTC**. At boot, `m5_board_init` sets the system clock from the RTC,
so `Time.now` follows it. Set `ENV['TZ']` to display local time.
`now` returns `nil` when the RTC cannot be read or has lost its time (voltage-low flag).
`set` writes both the RTC and the system clock.

```ruby
require "m5"

ENV['TZ'] = "JST-9"
M5::Rtc.ready?
M5::Rtc.now                 # Time or nil
M5::Rtc.set(Time.local(2026, 12, 4, 12, 0, 0))  # => true / false
M5::Rtc.set(1796353200)     # UTC unix seconds also work (same instant)
M5::Rtc.unixtime            # UTC unix seconds or nil
```

To set the clock for the first time, run `irb` in the shell and call `M5::Rtc.set` as above.
