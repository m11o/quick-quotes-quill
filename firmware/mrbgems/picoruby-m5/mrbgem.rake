MRuby::Gem::Specification.new('picoruby-m5') do |spec|
  spec.license = 'MIT'
  spec.author  = 'Masahito Osako'
  spec.summary = 'M5Stack CoreS3 peripherals via M5Unified for PicoRuby'

  # バインディングは mruby C API のため、mruby/c（femtoruby）ビルドには入れない
  raise 'picoruby-m5 supports only the mruby VM (rake picoruby:build)' unless build.picoruby?
end
