require "m5"

unless M5::Display.ready?
  puts "M5::Display not ready"
  return
end

w = M5::Display.width
h = M5::Display.height

M5::Display.clear
M5::Display.set_text_color(0xFFFF)
M5::Display.set_text_size(2)
M5::Display.set_cursor(0, 0)
M5::Display.println("hello from Ruby")
M5::Display.println("picoruby-m5")
M5::Display.println("#{w}x#{h}")

puts "drew on LCD #{w}x#{h}"
