require "m5"

if M5::Speaker.tone(1000, 200)
  puts "speaker tone queued"
else
  puts "speaker tone was not queued"
end
