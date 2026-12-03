require "m5"

unless M5::Display.ready? && M5::Touch.ready?
  puts "M5 Display/Touch not ready"
  return
end

# RGB565: white label / cyan value
COLOR_LABEL = 0xFFFF
COLOR_VALUE = 0x07FF
COLOR_BG = 0x0000

M5::Display.clear
M5::Display.set_text_size(2)
M5::Display.set_cursor(0, 0)
M5::Display.set_text_color(COLOR_LABEL, COLOR_BG)
M5::Display.println("touch coords")
M5::Display.println("tap the screen")

puts "touch_coords: ready (#{M5::Display.width}x#{M5::Display.height})"

last = nil
loop do
  M5.update

  # pressed: [x, y] / released: nil
  cur = M5::Touch.pressed? ? [M5::Touch.x, M5::Touch.y] : nil
  if cur != last
    M5::Display.set_cursor(0, 48)
    if cur
      M5::Display.set_text_color(COLOR_VALUE, COLOR_BG)
      M5::Display.println("x=#{cur[0]} y=#{cur[1]}     ")
      puts "pressed x=#{cur[0]} y=#{cur[1]}"
    else
      M5::Display.set_text_color(COLOR_LABEL, COLOR_BG)
      M5::Display.println("released          ")
      puts "released" if last
    end
    last = cur
  end

  sleep 0.05
end
