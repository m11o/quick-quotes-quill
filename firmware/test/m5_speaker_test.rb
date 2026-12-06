require "m5"

raise "zero frequency" unless M5::Speaker.tone(0, 100) == false
raise "negative frequency" unless M5::Speaker.tone(-1, 100) == false
raise "zero duration" unless M5::Speaker.tone(1000, 0) == false
raise "negative duration" unless M5::Speaker.tone(1000, -1) == false
raise "big duration" unless M5::Speaker.tone(1000, 4294967295) == false
raise "huge frequency" unless M5::Speaker.tone(10**30, 100) == false
raise "huge negative duration" unless M5::Speaker.tone(1000, -(10**30)) == false
raise "frequency overflow" unless M5::Speaker.tone(524288, 1) == false
raise "cycle overflow" unless M5::Speaker.tone(524287, 2147483647) == false
raise "sub-cycle duration" unless M5::Speaker.tone(999, 1) == false
raise "float accepted" unless (begin; M5::Speaker.tone(1000.5, 100); false; rescue TypeError; true; end)
raise "float duration accepted" unless (begin; M5::Speaker.tone(1000, 100.5); false; rescue TypeError; true; end)
raise "string accepted" unless (begin; M5::Speaker.tone(1000, "100"); false; rescue TypeError; true; end)
raise "one cycle rejected" unless M5::Speaker.tone(1000, 1) == true
sleep 0.1
raise "normal tone rejected" unless M5::Speaker.tone(1000, 200) == true
puts "M5 speaker tests passed"
