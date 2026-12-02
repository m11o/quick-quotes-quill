require "m5"

unless M5::Display.ready?
  puts "M5::Display not ready"
  return
end

w = M5::Display.width
h = M5::Display.height

# RGB565: cyan / magenta
COLOR_WIDTH = 0x07FF
COLOR_HEIGHT = 0xF81F
COLOR_LABEL = 0xFFFF

M5::Display.clear
M5::Display.set_text_size(2)
M5::Display.set_cursor(0, 0)

M5::Display.set_text_color(COLOR_LABEL)
M5::Display.println("hello from Ruby")
M5::Display.println("picoruby-m5")

M5::Display.set_text_color(COLOR_WIDTH)
M5::Display.print(w.to_s)
M5::Display.set_text_color(COLOR_LABEL)
M5::Display.print("x")
M5::Display.set_text_color(COLOR_HEIGHT)
M5::Display.println(h.to_s)

puts "drew on LCD #{w}x#{h} (width=cyan, height=magenta)"
