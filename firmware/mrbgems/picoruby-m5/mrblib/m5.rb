module M5
  module Display
    def self.println(text = "")
      print("#{text}\n")
    end
  end

  module Rtc
    # RTC は UTC で保持する。表示のタイムゾーンは ENV['TZ'] で決まる
    def self.now
      sec = unixtime
      sec && Time.at(sec)
    end

    def self.set(time)
      set_unixtime(time.to_i)
    end
  end
end
