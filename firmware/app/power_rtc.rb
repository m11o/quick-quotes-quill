require "m5"

unless M5::Display.ready? && M5::Power.ready? && M5::Rtc.ready?
  puts "M5 Display/Power/Rtc not ready"
  return
end

# RTC は UTC。表示は JST
ENV['TZ'] = "JST-9"

# RGB565: white label / cyan value / yellow warning
COLOR_LABEL = 0xFFFF
COLOR_VALUE = 0x07FF
COLOR_WARN = 0xFFE0
COLOR_BG = 0x0000
# text size 2 = 12px/char。320px に収まる桁数で前回の表示を空白で上書きする
LINE_CHARS = 26

def pad(text)
  rest = LINE_CHARS - text.size
  rest > 0 ? text + " " * rest : text
end

def battery_text
  level = M5::Power.battery_level
  return "no battery" unless level

  state = M5::Power.charging? ? "charging" : "not charging"
  "#{level}% #{M5::Power.battery_voltage}mV #{state}"
end

M5::Display.clear
M5::Display.set_text_size(2)
M5::Display.set_cursor(0, 0)
M5::Display.set_text_color(COLOR_LABEL, COLOR_BG)
M5::Display.println("power / rtc")

puts "power_rtc: ready"

loop do
  battery = battery_text
  now = M5::Rtc.now

  M5::Display.set_cursor(0, 48)
  M5::Display.set_text_color(COLOR_VALUE, COLOR_BG)
  M5::Display.println(pad(battery))
  if now
    M5::Display.println(pad(now.to_s))
  else
    M5::Display.set_text_color(COLOR_WARN, COLOR_BG)
    M5::Display.println(pad("rtc: not set"))
  end

  puts "battery=#{battery} rtc=#{now || 'not set'} time=#{Time.now}"
  sleep 1
end
